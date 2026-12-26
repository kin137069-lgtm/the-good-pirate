#import "AC4Log.h"
#include <stdarg.h>
#include <pthread.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>
#include <time.h>
#include <execinfo.h>
#include <stdarg.h>
#include "ac4_log_trim.h" /* round26 line-aligned tail trim */

/* Cap the mirror so perf ticks (every 2 s) cannot grow it without
 * bound across launches: past the cap the old file rotates to
 * ac4.prev.log (one generation kept for crash evidence) and a fresh
 * ac4.log starts. Within a launch we only ever append. */
/* Phase 66: Hamza sends logs from phone; keep each file small.
 * At launch keep only the tail, delete .prev generations. */
static NSString *ac4_log_path(NSString *name);
static void ac4_log_trim_tail(NSString *name, unsigned long long keep){
    NSString *path=ac4_log_path(name); if(!path)return;
    NSFileManager *fm=NSFileManager.defaultManager;
    unsigned long long sz=[fm attributesOfItemAtPath:path error:nil].fileSize;
    if(sz<=keep)return;
    NSFileHandle *h=[NSFileHandle fileHandleForReadingAtPath:path];
    if(!h)return; [h seekToFileOffset:sz-keep];
    NSData *tail=[h readDataToEndOfFile]; [h closeFile];
    /* Round26: cut at sz-keep starts mid-line (mid-UTF-8 too);
     * align to the next whole line. Atomic replace so a kill
     * during the launch/session trim cannot leave a torn log. */
    NSUInteger start=ac4_log_tail_start(tail.bytes,tail.length);
    if(start) tail=[tail subdataWithRange:
        NSMakeRange(start,tail.length-start)];
    [tail writeToFile:path atomically:YES]; }

static NSFileHandle *g_handle;
static NSDateFormatter *g_stamp;
static BOOL g_started;
static pthread_mutex_t g_mutex = PTHREAD_MUTEX_INITIALIZER;

/* Phase 67 runtime log cap: launch tail-keep alone let stderr grow
 * 256KB retained + ~290KB new = 547KB in one 0.65 run. stdout/stderr
 * now go through a pipe drained by one writer thread that owns the
 * file fd; past 240KB it rewrites keeping the last 160KB tail, so
 * the file stays <256KB at all times (240KB trigger + one 8KB read
 * chunk) and the crash-relevant tail survives. Pipe failure falls
 * back to the exact prior direct-fd capture. ac4.log gets the same
 * 240/160KB trim under g_mutex in AC4Log. */
static const unsigned long long kAC4LogRuntimeCap = 240ull*1024;
static const unsigned long long kAC4LogRuntimeKeep = 160ull*1024;
static int g_err_fd = -1;
static unsigned long long g_err_size = 0;
/* Returns the file size after trimming (== size when no trim
 * happened or the trim could not start), so callers' size
 * tracking stays truthful on short reads / write failures --
 * round26: callers used to assume exactly `keep` even when
 * pread came up short, corrupting the next trim's offset.
 * Sole-writer fds only: O_APPEND pwrites append sequentially
 * after the truncate, which is the order written here. */
static unsigned long long ac4_trim_fd_tail(int fd,
        unsigned long long size, unsigned long long keep){
    if(fd<0||size<=keep)return size;
    char *tail=malloc((size_t)keep); if(!tail)return size;
    size_t got=0;
    while(got<(size_t)keep){
        ssize_t r=pread(fd,tail+got,(size_t)keep-got,
                        (off_t)(size-keep+got));
        if(r<0){ if(errno==EINTR)continue; break; }
        if(r==0)break;
        got+=(size_t)r; }
    if(got==0){ free(tail); return size; }
    size_t start=ac4_log_tail_start(tail,got); /* whole lines */
    if(ftruncate(fd,0)!=0){ free(tail); return size; }
    size_t off=0;
    while(off<got-start){
        ssize_t w=pwrite(fd,tail+start+off,got-start-off,(off_t)off);
        if(w<0){ if(errno==EINTR)continue; break; }
        if(w==0)break;
        off+=(size_t)w; }
    lseek(fd,0,SEEK_END);
    free(tail);
    return (unsigned long long)off; }
static void *ac4_stderr_writer(void *arg){
    int rfd=(int)(long)arg; char buf[8192];
    for(;;){
        ssize_t n=read(rfd,buf,sizeof buf);
        if(n<0){ if(errno==EINTR)continue; break; }
        if(n==0)break;
        ssize_t off=0;
        while(off<n){ ssize_t w=write(g_err_fd,buf+off,(size_t)(n-off));
            if(w<0){ if(errno==EINTR)continue; break; } off+=w; }
        g_err_size+=(unsigned long long)off; /* written, not read */
        /* Phase88: flush stderr file at most every ~2s so an
         * early grab/kill does not lose the buffered tail. */
        { static long last_sync; struct timespec ts;
          clock_gettime(CLOCK_MONOTONIC,&ts);
          if(ts.tv_sec-last_sync>=2){ last_sync=ts.tv_sec;
              fsync(g_err_fd); } }
        if(g_err_size>kAC4LogRuntimeCap)
            g_err_size=ac4_trim_fd_tail(g_err_fd,g_err_size,
                                        kAC4LogRuntimeKeep);
    }
    return NULL; }

static int g_marker_fd = -1;
static unsigned long long g_marker_size = 0;
static pthread_mutex_t g_marker_mutex = PTHREAD_MUTEX_INITIALIZER;
void AC4Marker(const char *format, ...) {
    char buf[512]; va_list ap; va_start(ap, format);
    int n = vsnprintf(buf, sizeof buf, format, ap); va_end(ap);
    if (n <= 0) return;
    if (n >= (int)sizeof buf) n = (int)sizeof buf - 1;
    pthread_mutex_lock(&g_marker_mutex);
    if (g_marker_fd >= 0) {
        ssize_t off = 0;
        while (off < n) { ssize_t w = write(g_marker_fd, buf + off, n - off);
            if (w < 0) { if (errno == EINTR) continue; break; }
            if (w == 0) break; off += w; }
        g_marker_size += (unsigned long long)off;
        /* Round26: marker log had only the launch 128KB trim, so
         * a marker-heavy session (pipeline-create markers) grew
         * past the <256KB sendable cap unbounded. Same runtime
         * 240/160KB line-aligned cap as ac4.log/stderr, under
         * the marker mutex (sole writer), before the fsync. */
        if (g_marker_size > kAC4LogRuntimeCap)
            g_marker_size = ac4_trim_fd_tail(g_marker_fd,
                g_marker_size, kAC4LogRuntimeKeep);
        fsync(g_marker_fd);
    }
    pthread_mutex_unlock(&g_marker_mutex);
    fprintf(stderr, "%s", buf); fflush(stderr);
}
static NSString *ac4_log_path(NSString *name) {
    NSString *docs = NSSearchPathForDirectoriesInDomains(
        NSDocumentDirectory, NSUserDomainMask, YES).firstObject;
    return docs ? [docs stringByAppendingPathComponent:name] : nil;
}

void AC4LogStart(void) {
    BOOL first = NO;
    pthread_mutex_lock(&g_mutex);
    if (!g_started) {
        first = YES;
        g_started = YES;
        g_stamp = [NSDateFormatter new];
        g_stamp.dateFormat = @"yyyy-MM-dd HH:mm:ss.SSS";
        NSString *path = ac4_log_path(@"ac4.log");
        if (!path) { pthread_mutex_unlock(&g_mutex); return; }
        NSFileManager *fm = NSFileManager.defaultManager;
        ac4_log_trim_tail(@"ac4.log",128ull*1024);
        ac4_log_trim_tail(@"ac4-bake.log",128ull*1024);
        ac4_log_trim_tail(@"ac4-crash.log",128ull*1024);
        ac4_log_trim_tail(@"ac4-marker.log",128ull*1024);
        { NSString *mp = ac4_log_path(@"ac4-marker.log");
          if (mp) { g_marker_fd = open(mp.UTF8String,
              O_RDWR|O_CREAT|O_APPEND, 0644); /* RDWR: trim preads */
            if (g_marker_fd >= 0) { off_t msz =
                lseek(g_marker_fd, 0, SEEK_END);
              g_marker_size = msz > 0 ?
                (unsigned long long)msz : 0; } } }
        [fm removeItemAtPath:ac4_log_path(@"ac4.prev.log") error:nil];
        [fm removeItemAtPath:ac4_log_path(@"ac4-stderr.prev.log") error:nil];
        if (![fm fileExistsAtPath:path])
            [fm createFileAtPath:path contents:nil attributes:nil];
        /* Round26: Updating (O_RDWR), not Writing (O_WRONLY):
         * the runtime trim preads the tail, which fails EBADF
         * on a write-only fd, so ac4.log never actually trimmed
         * in-session and grew past the sendable cap. */
        g_handle = [NSFileHandle fileHandleForUpdatingAtPath:path];
        [g_handle seekToEndOfFile];
        /* Phase 55: runtime abort reasons go to stderr, which iOS
         * discards; capture stdout+stderr unbuffered to Documents. */
        NSString *epath = ac4_log_path(@"ac4-stderr.log");
        /* Phase 58: stderr appended across launches without bound
         * (2.1MB in one 0.56 session). Rotate past 16MB like ac4.log. */
        ac4_log_trim_tail(@"ac4-stderr.log",128ull*1024);
        int efd = epath ? open(epath.UTF8String,
            O_RDWR|O_CREAT|O_APPEND,0644) : -1;
        if (efd >= 0) {
            off_t sz=lseek(efd,0,SEEK_END);
            g_err_size=sz>0?(unsigned long long)sz:0;
            int pfd[2]={-1,-1}; pthread_t wth;
            if(pipe(pfd)==0){
                signal(SIGPIPE,SIG_IGN); /* log pipe must never kill */
                g_err_fd=efd;
                if(pthread_create(&wth,NULL,ac4_stderr_writer,
                                  (void*)(long)pfd[0])==0){
                    pthread_detach(wth);
                    dup2(pfd[1],1); dup2(pfd[1],2);
                    if(pfd[1]>2)close(pfd[1]);
                } else { /* exact prior direct capture */
                    close(pfd[0]); close(pfd[1]);
                    dup2(efd,1); dup2(efd,2); if(efd>2)close(efd); }
            } else { dup2(efd,1); dup2(efd,2); if(efd>2)close(efd); }
            setvbuf(stdout,NULL,_IONBF,0); setvbuf(stderr,NULL,_IONBF,0);
            fprintf(stderr,"AC4 stderr capture start cap=240KB\n"); }
    }
    pthread_mutex_unlock(&g_mutex);
    if (!first) return;
    NSDictionary *info = NSBundle.mainBundle.infoDictionary;
    AC4Log(@"AC4 launch: %@ %@ (%@)", info[@"CFBundleDisplayName"],
           info[@"CFBundleShortVersionString"], info[@"CFBundleVersion"]);
    /* Phase88: previous session verdict summary first thing, so
     * logs grabbed ~1s after guest entry still tell last
     * session gameplay (0.84/0.85 grabs ended at guest entry). */
    { NSString *prev=[NSString stringWithContentsOfFile:
          ac4_log_path(@"ac4-session.log")
          encoding:NSUTF8StringEncoding error:nil];
      NSArray *lines=[prev componentsSeparatedByString:@"\n"];
      for(NSString *l in lines.reverseObjectEnumerator)
          if(l.length){ AC4Log(@"AC4 previous session: %@",l); break; } }
}

void AC4Log(NSString *format, ...) {
    va_list ap;
    va_start(ap, format);
    NSString *line = [[NSString alloc] initWithFormat:format arguments:ap];
    va_end(ap);
    /* phase104: a malformed census format returned nil and the
     * whole part2 line logged as (null) in 1.02; never again. */
    if (!line) line = @"AC4LOG-FORMAT-NIL (format/args mismatch)";
    NSLog(@"%@", line);
    if (!g_started) AC4LogStart();
    pthread_mutex_lock(&g_mutex);
    if (g_handle) {
        NSString *stamped = [NSString stringWithFormat:@"%@ %@\n",
            [g_stamp stringFromDate:[NSDate date]], line];
        @try {
            unsigned long long end=[g_handle seekToEndOfFile];
            NSData *data=[stamped dataUsingEncoding:NSUTF8StringEncoding];
            [g_handle writeData:data];
            if(end+data.length>kAC4LogRuntimeCap){
                /* phase67: same runtime cap as stderr, mutex held */
                int fd=g_handle.fileDescriptor;
                ac4_trim_fd_tail(fd,end+data.length,
                                 kAC4LogRuntimeKeep);
                [g_handle seekToEndOfFile]; }
            [g_handle synchronizeFile];
        } @catch (NSException *e) {
            g_handle = nil; /* disk full / revoked: NSLog still works */
        }
    }
    pthread_mutex_unlock(&g_mutex);
}

/* Phase 52: stage/bake/crash mechanism. ac4-stage.txt always holds the
 * last stage entered (fsynced); ac4-bake.log per-pipeline bake lines;
 * ac4-crash.log written by signal/exception handler with last stage.
 * Next launch reports a previous crash/stage in ac4.log. Logging only. */
static char g_stage[256]="boot";
/* Round27: g_stage + g_stamp were raced (perfTick heartbeat on main
 * vs boot-thread AC4StageSet; NSDateFormatter is not thread-safe and
 * AC4LogBake/AC4SessionAppend formatted outside g_mutex). Stage
 * writes serialize on g_stage_mutex (held across file write + AC4Log,
 * lock order stage->g only; AC4Log never takes the stage mutex);
 * stamp formatting serializes on g_mutex like AC4Log already did. */
static pthread_mutex_t g_stage_mutex = PTHREAD_MUTEX_INITIALIZER;
static uint64_t g_stage_gen = 0;
static int g_hb_pending = 0;
static NSString *ac4_stamp_now(void){
    pthread_mutex_lock(&g_mutex);
    NSString *s=g_stamp?[g_stamp stringFromDate:[NSDate date]]:@"";
    pthread_mutex_unlock(&g_mutex);
    return s;}
static int g_crash_fd=-1;
static void ac4_write_file_sync(NSString *name, NSString *text, BOOL append){
    NSString *p=ac4_log_path(name); if(!p)return;
    int fd=open(p.UTF8String,O_RDWR|O_CREAT|(append?O_APPEND:O_TRUNC),0644);
    if(fd<0)return; const char *b=text.UTF8String;
    size_t len=strlen(b), off=0;
    while(off<len){ ssize_t w=write(fd,b+off,len-off);
        if(w<0){ if(errno==EINTR)continue; break; }
        if(w==0)break; off+=(size_t)w; }
    if(append){ off_t sz=lseek(fd,0,SEEK_END);
        if(sz>(off_t)kAC4LogRuntimeCap)
            ac4_trim_fd_tail(fd,(unsigned long long)sz,
                             kAC4LogRuntimeKeep); }
    fsync(fd); close(fd);}
/* Caller holds g_stage_mutex. */
static void ac4_stage_write_locked(const char *stage){
    strncpy(g_stage,stage,sizeof(g_stage)-1);
    g_stage[sizeof(g_stage)-1]='\0';
    if(!g_started)AC4LogStart();
    ac4_write_file_sync(@"ac4-stage.txt",
        [NSString stringWithFormat:@"%@ stage=%s\n",
         ac4_stamp_now(),g_stage],NO);
    AC4Log(@"AC4 stage: %s",g_stage);}
void AC4StageSet(const char *stage){
    if(!stage)return;
    pthread_mutex_lock(&g_stage_mutex);
    g_stage_gen++; /* supersedes any queued heartbeat */
    ac4_stage_write_locked(stage);
    pthread_mutex_unlock(&g_stage_mutex);}
void AC4StageHeartbeat(const char *stage){
    if(!stage)return;
    NSString *copy=[NSString stringWithUTF8String:stage];
    if(!copy)return;
    pthread_mutex_lock(&g_stage_mutex);
    if(g_hb_pending){pthread_mutex_unlock(&g_stage_mutex);return;}
    g_hb_pending=1;
    uint64_t gen=g_stage_gen;
    pthread_mutex_unlock(&g_stage_mutex);
    static dispatch_queue_t q; static dispatch_once_t once;
    dispatch_once(&once,^{q=dispatch_queue_create(
        "ac4.stage-heartbeat",DISPATCH_QUEUE_SERIAL);});
    dispatch_async(q,^{
        pthread_mutex_lock(&g_stage_mutex);
        g_hb_pending=0;
        if(gen==g_stage_gen){g_stage_gen++;
            ac4_stage_write_locked(copy.UTF8String);}
        pthread_mutex_unlock(&g_stage_mutex);});}
void AC4LogBake(NSString *format,...){
    va_list ap;va_start(ap,format);
    NSString *line=[[NSString alloc]initWithFormat:format arguments:ap];va_end(ap);
    if(!g_started)AC4LogStart();
    ac4_write_file_sync(@"ac4-bake.log",
        [NSString stringWithFormat:@"%@ %@\n",
         ac4_stamp_now(),line],YES);
    AC4Log(@"%@",line);}
static void ac4_signal_handler(int sig,siginfo_t*si,void*uc){
    (void)uc;
    if(g_crash_fd>=0){
        /* Phase117: fault address + code, so the next crash
         * log names the exact wild guest/host address instead
         * of only a backtrace (1.15 SIGBUS had neither). */
        char buf[512]; int n=snprintf(buf,sizeof buf,
          "CRASH signal=%d code=%d fault=%p stage=%s\n",sig,
          si?si->si_code:0,si?si->si_addr:NULL,g_stage);
        write(g_crash_fd,buf,n);
        void *bt[32]; int bn=backtrace(bt,32);
        backtrace_symbols_fd(bt,bn,g_crash_fd);
        fsync(g_crash_fd);}
    signal(sig,SIG_DFL); raise(sig);}
static void ac4_exception_handler(NSException *e){
    ac4_write_file_sync(@"ac4-crash.log",
      [NSString stringWithFormat:@"CRASH exception=%@ reason=%@ stage=%s\n%@\n",
       e.name,e.reason,g_stage,e.callStackSymbols],YES);}
void AC4CrashInstall(void){
    if(!g_started)AC4LogStart();
    NSString *docs=NSSearchPathForDirectoriesInDomains(NSDocumentDirectory,
        NSUserDomainMask,YES).firstObject;
    if(docs) setenv("AC4_LOG_DIR",docs.UTF8String,1);
    NSString *prevCrash=[NSString stringWithContentsOfFile:
        ac4_log_path(@"ac4-crash.log") encoding:NSUTF8StringEncoding error:nil];
    NSString *prevStage=[NSString stringWithContentsOfFile:
        ac4_log_path(@"ac4-stage.txt") encoding:NSUTF8StringEncoding error:nil];
    if(prevCrash.length) AC4Log(@"AC4 previous crash report:\n%@",prevCrash);
    if(prevStage.length) AC4Log(@"AC4 previous last stage: %@",prevStage);
    NSString *cp=ac4_log_path(@"ac4-crash.log");
    if(cp) g_crash_fd=open(cp.UTF8String,O_WRONLY|O_CREAT|O_APPEND,0644);
    NSSetUncaughtExceptionHandler(ac4_exception_handler);
    /* Phase 68: alternate signal stack, so a guest-thread stack
     * overflow (silent-kill class: handler cannot run on the
     * exhausted stack) still writes the crash report. */
    static char alt_stack[256*1024];
    stack_t ss; ss.ss_sp=alt_stack; ss.ss_size=sizeof alt_stack;
    ss.ss_flags=0; sigaltstack(&ss,NULL);
    struct sigaction sa; memset(&sa,0,sizeof sa);
    sa.sa_sigaction=ac4_signal_handler;
    sa.sa_flags=SA_ONSTACK|SA_SIGINFO;
    sigemptyset(&sa.sa_mask);
    int sigs[]={SIGSEGV,SIGABRT,SIGBUS,SIGILL,SIGFPE,SIGTRAP};
    for(int i=0;i<6;i++) sigaction(sigs[i],&sa,NULL);
    AC4StageSet("crash-handler-installed");}

void AC4SessionAppend(NSString *line){
    if(!g_started)AC4LogStart();
    NSString *stamped=[NSString stringWithFormat:@"%@ %@\n",
        ac4_stamp_now(),line];
    ac4_write_file_sync(@"ac4-session.log",stamped,YES);
    /* ac4_write_file_sync caps at runtime 240KB; session file is
     * one short line per verdict, trim harder to 32KB tail. */
    ac4_log_trim_tail(@"ac4-session.log",32ull*1024);
}
