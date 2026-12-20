#import "AC4Log.h"
#include <stdarg.h>
#include <pthread.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <execinfo.h>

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
    [tail writeToFile:path atomically:NO]; }

static NSFileHandle *g_handle;
static NSDateFormatter *g_stamp;
static BOOL g_started;
static pthread_mutex_t g_mutex = PTHREAD_MUTEX_INITIALIZER;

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
        ac4_log_trim_tail(@"ac4.log",256ull*1024);
        ac4_log_trim_tail(@"ac4-bake.log",256ull*1024);
        ac4_log_trim_tail(@"ac4-crash.log",128ull*1024);
        [fm removeItemAtPath:ac4_log_path(@"ac4.prev.log") error:nil];
        [fm removeItemAtPath:ac4_log_path(@"ac4-stderr.prev.log") error:nil];
        if (![fm fileExistsAtPath:path])
            [fm createFileAtPath:path contents:nil attributes:nil];
        g_handle = [NSFileHandle fileHandleForWritingAtPath:path];
        [g_handle seekToEndOfFile];
        /* Phase 55: runtime abort reasons go to stderr, which iOS
         * discards; capture stdout+stderr unbuffered to Documents. */
        NSString *epath = ac4_log_path(@"ac4-stderr.log");
        /* Phase 58: stderr appended across launches without bound
         * (2.1MB in one 0.56 session). Rotate past 16MB like ac4.log. */
        ac4_log_trim_tail(@"ac4-stderr.log",256ull*1024);
        int efd = epath ? open(epath.UTF8String,
            O_WRONLY|O_CREAT|O_APPEND,0644) : -1;
        if (efd >= 0) { dup2(efd,1); dup2(efd,2); if (efd>2) close(efd);
            setvbuf(stdout,NULL,_IONBF,0); setvbuf(stderr,NULL,_IONBF,0);
            fprintf(stderr,"AC4 stderr capture start\n"); }
    }
    pthread_mutex_unlock(&g_mutex);
    if (!first) return;
    NSDictionary *info = NSBundle.mainBundle.infoDictionary;
    AC4Log(@"AC4 launch: %@ %@ (%@)", info[@"CFBundleDisplayName"],
           info[@"CFBundleShortVersionString"], info[@"CFBundleVersion"]);
}

void AC4Log(NSString *format, ...) {
    va_list ap;
    va_start(ap, format);
    NSString *line = [[NSString alloc] initWithFormat:format arguments:ap];
    va_end(ap);
    NSLog(@"%@", line);
    if (!g_started) AC4LogStart();
    pthread_mutex_lock(&g_mutex);
    if (g_handle) {
        NSString *stamped = [NSString stringWithFormat:@"%@ %@\n",
            [g_stamp stringFromDate:[NSDate date]], line];
        @try {
            [g_handle seekToEndOfFile];
            [g_handle writeData:
                [stamped dataUsingEncoding:NSUTF8StringEncoding]];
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
static int g_crash_fd=-1;
static void ac4_write_file_sync(NSString *name, NSString *text, BOOL append){
    NSString *p=ac4_log_path(name); if(!p)return;
    int fd=open(p.UTF8String,O_WRONLY|O_CREAT|(append?O_APPEND:O_TRUNC),0644);
    if(fd<0)return; const char *b=text.UTF8String;
    write(fd,b,strlen(b)); fsync(fd); close(fd);}
void AC4StageSet(const char *stage){
    if(!stage)return; strncpy(g_stage,stage,sizeof(g_stage)-1);
    if(!g_started)AC4LogStart();
    ac4_write_file_sync(@"ac4-stage.txt",
        [NSString stringWithFormat:@"%@ stage=%s\n",
         [g_stamp stringFromDate:[NSDate date]],g_stage],NO);
    AC4Log(@"AC4 stage: %s",g_stage);}
void AC4LogBake(NSString *format,...){
    va_list ap;va_start(ap,format);
    NSString *line=[[NSString alloc]initWithFormat:format arguments:ap];va_end(ap);
    if(!g_started)AC4LogStart();
    ac4_write_file_sync(@"ac4-bake.log",
        [NSString stringWithFormat:@"%@ %@\n",
         [g_stamp stringFromDate:[NSDate date]],line],YES);
    AC4Log(@"%@",line);}
static void ac4_signal_handler(int sig){
    if(g_crash_fd>=0){
        char buf[512]; int n=snprintf(buf,sizeof buf,
          "CRASH signal=%d stage=%s\n",sig,g_stage);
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
    int sigs[]={SIGSEGV,SIGABRT,SIGBUS,SIGILL,SIGFPE,SIGTRAP};
    for(int i=0;i<6;i++) signal(sigs[i],ac4_signal_handler);
    AC4StageSet("crash-handler-installed");}
