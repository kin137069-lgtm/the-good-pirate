/* AC4 iOS native port - KERNEL32 shims (phase 4B). See kernel32.h for the
 * calling convention. Simplifications are documented at each shim; nothing
 * silently fakes success on a path that matters (unknown handles/paths,
 * bad pointers and unimplemented semantics fail with a Win32 error code,
 * CreateThread/RaiseException log loudly).
 *
 * Host layer: POSIX stdio/pthread/clock. Real iOS build uses the SDK
 * headers; AC4_IOS_SHIM (tools/ios-shim, SDK-less compile proof on this
 * Linux box) substitutes minimal declarations - that path is compile-only
 * and never runs. */
#include "kernel32.h"
#include "imports.h"
#include "threads.h"
#include "runtime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef AC4_IOS_SHIM
/* Minimal declarations for the freestanding shim headers (compile proof). */
typedef struct DIR DIR;
struct dirent { char d_name[256]; };
struct timespec { long tv_sec; long tv_nsec; };
typedef long time_t;
struct tm { int tm_sec,tm_min,tm_hour,tm_mday,tm_mon,tm_year,tm_wday,tm_yday,tm_isdst; long tm_gmtoff; const char*tm_zone; };
struct tm*localtime_r(const time_t*,struct tm*);
struct tm*gmtime_r(const time_t*,struct tm*);
time_t timegm(struct tm*);
typedef struct { long _opaque[8]; } pthread_mutex_t;
typedef struct { long _opaque[8]; } pthread_mutexattr_t;
typedef unsigned long pthread_t;
FILE*fopen(const char*,const char*); int fclose(FILE*);
size_t fread(void*,size_t,size_t,FILE*); size_t fwrite(const void*,size_t,size_t,FILE*);
int fseek(FILE*,long,int); long ftell(FILE*); int fflush(FILE*);
int remove(const char*); int rename(const char*,const char*);
int mkdir(const char*,unsigned int); int rmdir(const char*);
int fileno(FILE*); int ftruncate(int,long long); int fsync(int);
DIR*opendir(const char*); struct dirent*readdir(DIR*); int closedir(DIR*);
int clock_gettime(int,struct timespec*); int nanosleep(const struct timespec*,struct timespec*);
int sched_yield(void); int getpid(void); void exit(int);
void*malloc(size_t); void*calloc(size_t,size_t); void*realloc(void*,size_t); void free(void*);
long strtol(const char*,char**,int);
size_t strlen(const char*); char*strcpy(char*,const char*); char*strncpy(char*,const char*,size_t);
int strcmp(const char*,const char*); int strncmp(const char*,const char*,size_t);
char*strchr(const char*,int); char*strrchr(const char*,int);
int snprintf(char*,size_t,const char*,...);
int pthread_mutex_init(pthread_mutex_t*,const pthread_mutexattr_t*);
int pthread_mutex_destroy(pthread_mutex_t*); int pthread_mutex_lock(pthread_mutex_t*);
int pthread_mutex_unlock(pthread_mutex_t*); int pthread_mutex_trylock(pthread_mutex_t*);
int pthread_mutexattr_init(pthread_mutexattr_t*); int pthread_mutexattr_destroy(pthread_mutexattr_t*);
int pthread_mutexattr_settype(pthread_mutexattr_t*,int);
typedef struct { long _opaque[8]; } pthread_cond_t;
int pthread_cond_init(pthread_cond_t*,const void*);
int pthread_cond_destroy(pthread_cond_t*);
int pthread_cond_wait(pthread_cond_t*,pthread_mutex_t*);
int pthread_cond_timedwait(pthread_cond_t*,pthread_mutex_t*,const struct timespec*);
int pthread_cond_broadcast(pthread_cond_t*);
int setvbuf(FILE*,char*,int,size_t);
#ifndef _IOFBF
#define _IOFBF 0
#endif
pthread_t pthread_self(void); int pthread_equal(pthread_t,pthread_t);
int *__error(void);
#define PTHREAD_MUTEX_RECURSIVE 2
#ifndef SEEK_SET
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#endif
extern FILE*stdout; /* stderr comes from shim stdio.h */
struct stat { long st_dev; long st_ino; unsigned int st_mode;
              unsigned int st_nlink; long st_atime;
              long st_mtime; long st_ctime; long st_size; };
typedef long long off_t;
int fseeko(FILE*,off_t,int); off_t ftello(FILE*); int ferror(FILE*);
int lstat(const char*,struct stat*);
struct utimbuf { long actime; long modtime; };
int utime(const char*,const struct utimbuf*);
int stat(const char*,struct stat*); int fstat(int,struct stat*);
#else
#include <dirent.h>
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <sys/stat.h>
#include <time.h>
#include <utime.h>
#include <unistd.h>
#endif

#if defined(__APPLE__)
#define AC4_CLOCK_MONOTONIC 6
#define AC4_CLOCK_REALTIME 0
#else
#define AC4_CLOCK_MONOTONIC 1
#define AC4_CLOCK_REALTIME 0
#endif

/* Win32 constants used below */
enum { ERR_SUCCESS=0, ERR_FILE_NOT_FOUND=2, ERR_PATH_NOT_FOUND=3,
       ERR_ACCESS_DENIED=5, ERR_INVALID_HANDLE=6, ERR_NOT_ENOUGH_MEMORY=8,
       ERR_INVALID_PARAMETER=87, ERR_INSUFFICIENT_BUFFER=122,
       ERR_ALREADY_EXISTS=183, ERR_FILE_EXISTS=80, ERR_PROC_NOT_FOUND=127,
       ERR_MOD_NOT_FOUND=126, ERR_NO_MORE_FILES=18, ERR_ENVVAR_NOT_FOUND=203,
       ERR_TOO_MANY_POSTS=298 };
#define INVALID_HANDLE_VALUE 0xffffffffu
#define WAIT_OBJECT_0 0u
#define WAIT_TIMEOUT  0x102u
#define WAIT_FAILED   0xffffffffu

/* ---- global shim state (single guest process) ---- */
#define MAX_HANDLES 4096
#define MAX_CS 8192 /* phase 7: 606+ CS inits in boot trace */
#define MAX_MODULES 64
enum HType { H_FREE=0, H_FILE, H_FIND, H_THREAD, H_EVENT, H_MUTEX, H_SEMAPHORE };
typedef struct { char name[256]; char dir[512]; } FindEntry;
typedef struct {
    int type; FILE*f; DIR*d; char pattern[128]; char dirpath[1024];
    /* Round15 merged FindFirst snapshot (save+game, deduped);
     * d stays NULL for snapshot handles. Freed on every close. */
    FindEntry*find_list; int find_n, find_idx;
    int signaled, manual_reset; int32_t count, max_count;
    uint64_t bytes_read; /* phase 10: forge streaming census (dirpath=rel path) */
    /* Phase93 round6: per-handle file lock + pin refs. The old
     * single global lock serialized forge streaming, Wwise .pck
     * reads and save fsync against each other for the whole
     * transfer; now only same-handle seek+transfer serializes
     * (shared FILE position), different handles run parallel.
     * refs includes the owner ref dropped by CloseHandle; a
     * slot with refs>0 is never reused/memset. */
    pthread_mutex_t*flock; int refs, closing;
    /* Round28: CreateFile access/share/flags + host target, so
     * overlapped/append/delete-on-close/write-through/dir-handle
     * semantics are per-handle truth instead of ignored args. */
    uint32_t access, share, flags; int is_dir, append_only;
    char hostpath[1024];
    uint32_t start_va, param, tid; pthread_t owner; int owner_valid;
    uint32_t owner_tid, last_set_tid, last_set_ret; /* phase25 diag */
    Ac4Thread*thread;
} Handle;
typedef struct { uint32_t base, size; int kind; /*0 heap 1 virtual*/
                 uint32_t protect; int committed, used;
                 /* Round22 per-page commit bitmap (VA only): the old
                  * alloc-wide flag meant committing page range B
                  * after range A left B's stale bytes unzeroed and
                  * VirtualQuery reported the whole reservation. */
                 uint8_t*commit_map; uint32_t commit_pages; } Alloc;
typedef struct { uint32_t guest_addr; pthread_mutex_t mtx; pthread_cond_t cond;
                 pthread_t owner; int owner_valid, recursion, used;
                 int refs, deleted;
                 /* phase25 diag: guest-tid owner + waiter census */
                 uint32_t owner_tid, last_enter_tid, last_enter_ret;
                 int waiters; uint64_t hold_since_ms; } CritSec;
typedef struct { char name[64]; uint32_t base; } Module;

static struct {
    char game_root[1024], save_root[1024], cwd_rel[512];
    Handle handles[MAX_HANDLES];
    Alloc *allocs; int nallocs, capallocs;
    uint32_t heap_bump, va_bump; unsigned heap_allocs,heap_frees,heap_free_fails,va_allocs,va_frees;
    CritSec **css; int ncss, capcss;
    Module modules[MAX_MODULES]; int nmodules;
    uint64_t tls_used; /* 64 slots in guest TLS array */
    uint32_t next_tid, next_heap, unhandled_filter, cmdline_a, cmdline_w;
    uint64_t start_mono_us;
    pthread_mutex_t lock; int lock_init;
} G;

/* Phase 67 log sampling: first N then every Mth per counter slot.
 * Slots: 0 file-open 1 affinity 2 priority 3 loadlibrary
 * 4 raise-thread-name 5 file-close. FAIL/forge lines bypass. */
static int log_sample(int slot,unsigned first,unsigned every){
    static unsigned n[8];
    unsigned k=__atomic_add_fetch(&n[slot],1,__ATOMIC_RELAXED);
    return k<=first||(every&&k%every==0); }
static void glock(void){ if(!G.lock_init){ pthread_mutex_init(&G.lock,NULL); G.lock_init=1; }
                         pthread_mutex_lock(&G.lock); }
static void gunlock(void){ pthread_mutex_unlock(&G.lock); }
static int host_errno(void){
#ifdef AC4_IOS_SHIM
    return *__error();
#else
    return errno;
#endif
}
static uint64_t mono_us(void){
    struct timespec ts; clock_gettime(AC4_CLOCK_MONOTONIC,&ts);
    return (uint64_t)ts.tv_sec*1000000ull + (uint64_t)(ts.tv_nsec/1000);
}
/* Phase93 round6 IO/wait timing (see kernel32.h Ac4IoStats). */
static Ac4IoStats io_stats;
static void io_add(uint64_t*f,uint64_t v){
    __atomic_fetch_add(f,v,__ATOMIC_RELAXED); }
static void io_max(uint64_t*f,uint64_t v){
    uint64_t cur=__atomic_load_n(f,__ATOMIC_RELAXED);
    while(v>cur&&!__atomic_compare_exchange_n(f,&cur,v,0,
        __ATOMIC_RELAXED,__ATOMIC_RELAXED)){} }
void ac4_k32_io_stats(Ac4IoStats*out){
    if(!out) return;
    uint64_t*dst=(uint64_t*)out; const uint64_t*src=(const uint64_t*)&io_stats;
    for(unsigned i=0;i<sizeof(Ac4IoStats)/sizeof(uint64_t);i++)
        dst[i]=__atomic_load_n(&src[i],__ATOMIC_RELAXED); }
/* Round22 census: kernel32 half here, USER32/GDI/registry half in
 * bootshims (ac4_boot_win22_stats adds into the same struct). */
static Ac4Win22Stats win22;
#define W22(f) io_add(&win22.f,1)
#define W22N(f,n) io_add(&win22.f,(uint64_t)(n))
void ac4_boot_win22_stats(Ac4Win22Stats*out);
void ac4_win22_stats(Ac4Win22Stats*out){
    if(!out) return; memset(out,0,sizeof*out);
    uint64_t*dst=(uint64_t*)out; const uint64_t*src=(const uint64_t*)&win22;
    for(unsigned i=0;i<sizeof(Ac4Win22Stats)/sizeof(uint64_t);i++)
        dst[i]=__atomic_load_n(&src[i],__ATOMIC_RELAXED);
    ac4_boot_win22_stats(out); }
/* Round24 kernel32 half: PhysX/Apex/CUDA LoadLibrary census +
 * GetProcAddress module strictness (bootshims owns the rest). */
static Ac4Net24Stats net24k;
#define N24K(f) io_add(&net24k.f,1)
void ac4_k32_net24_stats(Ac4Net24Stats*out){
    if(!out) return;
    uint64_t*dst=(uint64_t*)out; const uint64_t*src=(const uint64_t*)&net24k;
    for(unsigned i=0;i<sizeof(Ac4Net24Stats)/sizeof(uint64_t);i++)
        dst[i]+=__atomic_load_n(&src[i],__ATOMIC_RELAXED); }
static Ac4Io28Stats io28;
#define IO28(f) io_add(&io28.f,1)
void ac4_io28_stats(Ac4Io28Stats*out){
    if(!out) return;
    uint64_t*dst=(uint64_t*)out; const uint64_t*src=(const uint64_t*)&io28;
    for(unsigned i=0;i<sizeof(Ac4Io28Stats)/sizeof(uint64_t);i++)
        dst[i]=__atomic_load_n(&src[i],__ATOMIC_RELAXED); }
static int ci_contains(const char*hay,const char*needle);
static void loadlib_classify(const char*name,int ok){
    if(ok||!name) return;
    if(ci_contains(name,"physx")) N24K(load_physx);
    else if(ci_contains(name,"apex")) N24K(load_apex);
    else if(ci_contains(name,"cuda")||ci_contains(name,"nvcuda"))
        N24K(load_cuda);
    else N24K(load_other_fail); }
/* Round22: one epoch for GetTickCount/QPC/timeGetTime/MSG.time.
 * Before, tick was start-relative while QPC/timeGetTime/MSG used
 * absolute host monotonic: guest cross-clock deltas were garbage. */
uint64_t ac4_k32_qpc_us(void){
    uint64_t now=mono_us();
    return now>G.start_mono_us?now-G.start_mono_us:0; }
uint64_t ac4_k32_tick_ms(void){ return ac4_k32_qpc_us()/1000; }
static void sleep_ms(uint32_t ms){
    struct timespec ts; ts.tv_sec=ms/1000; ts.tv_nsec=(long)(ms%1000)*1000000l;
    nanosleep(&ts,NULL);
}
/* Round11: guest waits were 1ms polls (wait_one/WFMO/WFMOEx):
 * avg +0.5ms per job handoff and ~1000 wakeups/s per waiter
 * churning glock against CS/heap. One condvar on glock instead:
 * every state change that can signal a handle broadcasts while
 * holding glock (SetEvent/ReleaseSemaphore/overlapped hEvent),
 * thread exit broadcasts via ac4_k32_notify_waiters after the
 * done flag is set (glock taken there, never under thread mtx,
 * so no lock-order inversion with the waiter's glock->t.mtx
 * done check). wait_polls now counts condvar wakeups. */
#ifdef AC4_IOS_SHIM
static pthread_cond_t wait_cond = {{0}};
#else
static pthread_cond_t wait_cond = PTHREAD_COND_INITIALIZER;
#endif
static void wait_broadcast_locked(void){ pthread_cond_broadcast(&wait_cond); }
void ac4_k32_notify_waiters(void){ glock(); wait_broadcast_locked(); gunlock(); }
static void wait_deadline(struct timespec*ts,uint32_t timeout_ms){
    clock_gettime(AC4_CLOCK_REALTIME,ts);
    ts->tv_sec+=(long)(timeout_ms/1000);
    ts->tv_nsec+=(long)(timeout_ms%1000)*1000000l;
    if(ts->tv_nsec>=1000000000l){ ts->tv_sec++; ts->tv_nsec-=1000000000l; }
}
/* Caller holds glock. timeout 0xffffffff = infinite. */
static void wait_cond_sleep(uint32_t timeout_ms,uint64_t deadline_mono){
    io_add(&io_stats.wait_polls,1);
    if(timeout_ms==0xffffffffu){ pthread_cond_wait(&wait_cond,&G.lock); return; }
    uint64_t now=mono_us();
    if(now>=deadline_mono) return;
    struct timespec ts; wait_deadline(&ts,(uint32_t)((deadline_mono-now+999)/1000));
    pthread_cond_timedwait(&wait_cond,&G.lock,&ts);
}

/* ---- guest memory helpers ---- */
static int guest_ok(Cpu*c,uint32_t a,uint64_t n){ /* phase151 64-bit span */
    return a && (uint64_t)a+n <= c->mem_size;
}
static uint32_t arg(Cpu*c,int n){ return mem_r32(c,c->esp+4+4*(uint32_t)n); }
static void ret_stdcall(Cpu*c,uint32_t val,int nargs){
    c->eax=val; c->eip=mem_r32(c,c->esp); c->esp += 4+4*(uint32_t)nargs;
}
static void set_err(Cpu*c,uint32_t e){ ac4_teb_w32(c,0x34,e); }
static uint32_t get_err(Cpu*c){ return ac4_teb_r32(c,0x34); }
/* Bounded guest C string -> host buffer. Returns length or -1. */
static int guest_str(Cpu*c,uint32_t a,char*out,int cap){
    if(!a || a>=c->mem_size) return -1;
    int i=0; while(i<cap-1 && (uint64_t)a+(uint32_t)i<c->mem_size && c->mem[a+i]) /* phase150 */{ out[i]=(char)c->mem[a+i]; i++; }
    out[i]=0; return ((uint64_t)a+(uint32_t)i<c->mem_size && c->mem[a+i]) ? -1 : i;
}
static int guest_wstr(Cpu*c,uint32_t a,char*out,int cap){ /* UTF-16 -> UTF-8 (BMP) */
    if(!a || (uint64_t)a+1>=c->mem_size) return -1; /* phase150 wrap */
    int i=0; uint32_t p=a;
    while((uint64_t)p+1<c->mem_size){ uint16_t w=mem_r16(c,p); p+=2; if(!w) break;
        if(w>=0xd800 && w<0xdc00 && (uint64_t)p+1<c->mem_size){ uint16_t w2=mem_r16(c,p);
            if(w2>=0xdc00 && w2<0xe000){ p+=2;
                uint32_t cp=0x10000+(((uint32_t)w-0xd800)<<10)+(w2-0xdc00);
                if(i+4>=cap) return -1;
                out[i++]=(char)(0xf0|(cp>>18)); out[i++]=(char)(0x80|((cp>>12)&0x3f));
                out[i++]=(char)(0x80|((cp>>6)&0x3f)); out[i++]=(char)(0x80|(cp&0x3f));
                continue; } }
        if(w<0x80){ if(i+1>=cap) return -1; out[i++]=(char)w; }
        else if(w<0x800){ if(i+2>=cap) return -1;
            out[i++]=(char)(0xc0|(w>>6)); out[i++]=(char)(0x80|(w&0x3f)); }
        else { if(i+3>=cap) return -1;
            out[i++]=(char)(0xe0|(w>>12)); out[i++]=(char)(0x80|((w>>6)&0x3f));
            out[i++]=(char)(0x80|(w&0x3f)); } }
    out[i]=0; return i;
}
static void guest_put_str(Cpu*c,uint32_t a,const char*s,uint32_t cap){
    if(!a) return; uint32_t i=0;
    while(s[i] && i+1<cap && (uint64_t)a+i<c->mem_size){ c->mem[a+i]=(uint8_t)s[i]; i++; } /* phase150 */
    if((uint64_t)a+i<c->mem_size) c->mem[a+i]=0;
}
static void guest_put_wstr(Cpu*c,uint32_t a,const char*s,uint32_t cap_chars){
    if(!a) return; uint32_t i=0;
    while(s[i] && i+1<cap_chars && (uint64_t)a+2*(uint64_t)i+1<c->mem_size){ /* phase150 */
        mem_w16(c,a+2*i,(uint8_t)s[i]); i++; }
    if((uint64_t)a+2*(uint64_t)i+1<c->mem_size) mem_w16(c,a+2*i,0);
}
static int ci_eq(const char*a,const char*b){
    while(*a && *b){ char x=*a++,y=*b++;
        if(x>='A'&&x<='Z')x+=32; if(y>='A'&&y<='Z')y+=32; if(x!=y) return 0; }
    return *a==*b;
}
static int ci_contains(const char*hay,const char*needle){
    if(!hay||!needle||!*needle) return 0;
    size_t nl=strlen(needle);
    for(const char*h=hay;*h;h++){ size_t i=0;
        while(i<nl&&h[i]){ char x=h[i],y=needle[i];
            if(x>='A'&&x<='Z')x+=32; if(y>='A'&&y<='Z')y+=32;
            if(x!=y) break; i++; }
        if(i==nl) return 1; }
    return 0; }
/* Round15 open census classification (counters only). */
static void io_classify_open(const char*rel,int ok){
    if(!rel) return;
    if(ci_contains(rel,".pck")) io_add(ok?&io_stats.pck_opens:&io_stats.pck_open_fails,1);
    if(ci_contains(rel,".bnk")) io_add(ok?&io_stats.bnk_opens:&io_stats.sound_open_fails,1);
    if(ci_contains(rel,"dlc_")) io_add(ok?&io_stats.dlc_opens:&io_stats.dlc_open_fails,1);
    if(ci_contains(rel,"sounddata")||ci_contains(rel,"sounds_"))
        io_add(ok?&io_stats.sound_opens:&io_stats.sound_open_fails,1);
}

/* ---- guest arena allocator (heap + VirtualAlloc share the table) ---- */
/* Phase 22 profile counters (under G.lock at call sites). */
static unsigned long long prof_arena_calls,prof_arena_scan,prof_find_calls,prof_find_scan;
/* Phase 22 exact-order indexes. Profile proof (trace22_hash1):
 * arena_alloc scan 99.9M iters/16.1k calls, alloc_find 61.1M/7.8k.
 * Free list holds freed alloc indices sorted by table index, so
 * first-fit chooses exactly the block the old full-table scan chose.
 * Base hash maps (base,kind)->index for alloc_find; stale entries
 * (freed/replaced) fall back to the old scan and refresh. All under
 * G.lock, same as before. */
static int *free_idx[2]; static int nfree_idx[2], capfree_idx[2];
static void free_idx_add(int kind,int idx){
    int n=nfree_idx[kind];
    if(n==capfree_idx[kind]){ capfree_idx[kind]=capfree_idx[kind]?capfree_idx[kind]*2:64;
        free_idx[kind]=realloc(free_idx[kind],(size_t)capfree_idx[kind]*sizeof(int)); }
    int pos=n; while(pos>0&&free_idx[kind][pos-1]>idx){ free_idx[kind][pos]=free_idx[kind][pos-1]; pos--; }
    free_idx[kind][pos]=idx; nfree_idx[kind]=n+1;
}
static void free_idx_remove_at(int kind,int pos){
    memmove(&free_idx[kind][pos],&free_idx[kind][pos+1],
            (size_t)(nfree_idx[kind]-pos-1)*sizeof(int));
    nfree_idx[kind]--;
}
#define ALLOC_HASH_SIZE 32768
static int alloc_hash[ALLOC_HASH_SIZE];
static void alloc_hash_put(uint32_t base,int kind,int idx){
    unsigned h=((base>>4)^(uint32_t)kind*0x9e3779b9u)&(ALLOC_HASH_SIZE-1);
    for(unsigned k=0;k<ALLOC_HASH_SIZE;k++){ unsigned i=(h+k)&(ALLOC_HASH_SIZE-1);
        if(!alloc_hash[i]){ alloc_hash[i]=idx+1; return; }
        Alloc*a=&G.allocs[alloc_hash[i]-1];
        if(a->base==base&&a->kind==kind){ alloc_hash[i]=idx+1; return; } }
}
static void alloc_release(Alloc*a){
    a->used=0; a->committed=0;
    free(a->commit_map); a->commit_map=NULL; a->commit_pages=0;
    /* Round11: freed blocks never coalesced, so adjacent frees
     * stayed split forever -- fragmentation grew the bump and
     * large allocs failed/reused worse despite total free bytes.
     * Merge physically adjacent free blocks of the same kind
     * (caller holds glock; free list is the only scan). Orphaned
     * entries keep size 0 and leave the free list; stale hash
     * entries fall back to the alloc_find scan as before. */
    int merged=1;
    while(merged){ merged=0;
        for(int fi=0;fi<nfree_idx[a->kind];fi++){
            Alloc*b=&G.allocs[free_idx[a->kind][fi]];
            if(b->used||!b->size) continue;
            if(b->base==a->base+a->size||a->base==b->base+b->size){
                if(b->base<a->base) a->base=b->base;
                a->size+=b->size; b->size=0;
                free_idx_remove_at(a->kind,fi);
                io_add(&io_stats.heap_coalesce,1);
                merged=1; break; } } }
    free_idx_add(a->kind,(int)(a-G.allocs));
}
static Alloc*alloc_new(void){
    if(G.nallocs==G.capallocs){ G.capallocs=G.capallocs?G.capallocs*2:256;
        G.allocs=realloc(G.allocs,(size_t)G.capallocs*sizeof(Alloc)); }
    Alloc*a=&G.allocs[G.nallocs++]; memset(a,0,sizeof *a); return a;
}
static int range_free(uint32_t base,uint32_t size,int kind){
    for(int i=0;i<G.nallocs;i++){ Alloc*a=&G.allocs[i];
        if(a->used && a->kind==kind && base < a->base+a->size && a->base < base+size)
            return 0; }
    return 1;
}
/* First-fit over freed blocks, else bump. Caller holds G.lock. */
static uint32_t arena_alloc(Cpu*c,int kind,uint32_t size,uint32_t align,
                            uint32_t lo,uint32_t hi){
    if(!size) size=align;
    size=(size+align-1)&~(align-1);
    if(hi>c->mem_size) hi=c->mem_size;
    if(lo>=hi || size>hi-lo) return 0;
    prof_arena_calls++;
    for(int fi=0;fi<nfree_idx[kind];fi++){ int i=free_idx[kind][fi];
        Alloc*a=&G.allocs[i]; prof_arena_scan++;
        if(!a->used && a->size>=size && a->base>=lo && a->base+size<=hi){
            uint32_t base=a->base, rest=a->size-size;
            free_idx_remove_at(kind,fi);
            a->used=1; a->size=size; a->committed=0; a->protect=0;
            /* Round28: coalescing may have moved a->base; the
             * hash still pointed at the pre-merge base, so every
             * alloc_find on the reused block fell back to a full
             * table scan. Refresh on reuse. */
            alloc_hash_put(base,kind,i);
            if(rest>=align){ Alloc*b=alloc_new(); b->base=base+size; b->size=rest;
                             b->kind=kind; b->used=0;
                             free_idx_add(kind,G.nallocs-1);
                             alloc_hash_put(b->base,kind,G.nallocs-1); }
            return base; } }
    uint32_t *bump = kind? &G.va_bump : &G.heap_bump;
    if(*bump<lo) *bump=lo;
    uint32_t base=(*bump+align-1)&~(align-1);
    if(base+size<base || base+size>hi) return 0;
    Alloc*a=alloc_new(); a->base=base; a->size=size; a->kind=kind; a->used=1;
    alloc_hash_put(base,kind,G.nallocs-1);
    *bump=base+size; return base;
}
static Alloc*alloc_find(uint32_t base,int kind){
    prof_find_calls++;
    unsigned h=((base>>4)^(uint32_t)kind*0x9e3779b9u)&(ALLOC_HASH_SIZE-1);
    for(unsigned k=0;k<ALLOC_HASH_SIZE;k++){ unsigned i=(h+k)&(ALLOC_HASH_SIZE-1);
        if(!alloc_hash[i]) break;
        Alloc*a=&G.allocs[alloc_hash[i]-1]; prof_find_scan++;
        if(a->base==base&&a->kind==kind&&a->used) return a;
        if(a->base==base&&a->kind==kind) break; }
    for(int i=0;i<G.nallocs;i++){ Alloc*a=&G.allocs[i]; prof_find_scan++;
        if(a->used && a->kind==kind && a->base==base){
            alloc_hash_put(base,kind,i); return a; } }
    return NULL;
}
static Alloc*alloc_containing(uint32_t addr,int kind){
    for(int i=0;i<G.nallocs;i++){ Alloc*a=&G.allocs[i];
        if(a->used && a->kind==kind && addr>=a->base && addr<a->base+a->size) return a; }
    return NULL;
}
/* Heap blocks carry a 16-byte guest header: magic, user size, total, flags. */
#define HEAP_MAGIC 0xac4bea9u
static uint32_t heap_alloc_raw(Cpu*c,uint32_t size,int zero){
    uint32_t total=16+((size+15u)&~15u); if(total<32) total=32;
    glock();
    uint32_t base=arena_alloc(c,0,total,16,AC4_HEAP_BASE,AC4_HEAP_END);
    gunlock();
    /* Round11: header+zero after unlock -- the pointer is not
     * guest-visible yet, and zeroing a large block under glock
     * stalled every CS/heap/wait on other threads. */
    if(base){ mem_w32(c,base,HEAP_MAGIC); mem_w32(c,base+4,size);
              mem_w32(c,base+8,total); mem_w32(c,base+12,0);
              if(zero) memset(c->mem+base+16,0,total-16); }
    return base? base+16 : 0;
}
uint32_t ac4_heap_alloc(Cpu*c,uint32_t size,int zero){ return heap_alloc_raw(c,size,zero); }
static int heap_valid(Cpu*c,uint32_t p){
    return p>=AC4_HEAP_BASE+16 && p<AC4_HEAP_END && guest_ok(c,p-16,16)
        && mem_r32(c,p-16)==HEAP_MAGIC;
}
int ac4_heap_free(Cpu*c,uint32_t p){
    if(!heap_valid(c,p)) return 0;
    glock(); Alloc*a=alloc_find(p-16,0);
    int ok=0; if(a){ alloc_release(a); mem_w32(c,p-16,0); ok=1; } gunlock(); return ok;
}

/* ---- guest path mapping ----
 * Guest "C:\dir\file.forge", "\dir\file", "dir/file" and relative paths
 * (against the guest cwd) all normalize to a root-relative path; ".."
 * is clamped at the root so a guest path can never escape the bundle.
 * Reads resolve case-insensitively under save_root first (saved files
 * shadow bundle files), then game_root, then by basename under each.
 * Creates/writes land under save_root (parents created). Deletes only
 * touch save_root: the bundle is never modified. */
static void normalize_rel(const char*guest,char*out,int cap){
    char tmp[1024]; int ti=0;
    const char*p=guest;
    /* Round22: \\?\C:\... and \\.\ prefixes, UNC \\srv\share\...
     * (share becomes root), drive-relative C:file (relative to
     * cwd, old code treated as drive-root absolute). */
    int unc=0;
    if(p[0]=='\\'&&p[1]=='\\'&&(p[2]=='?'||p[2]=='.')&&p[3]=='\\') p+=4;
    else if(p[0]=='\\'&&p[1]=='\\') unc=1;
    int drive_rel=0;
    if(p[0]&&p[1]==':'){ drive_rel=!(p[2]=='\\'||p[2]=='/'); p+=2; }
    int absolute=(*p=='\\'||*p=='/');
    int install_root=absolute&&!unc;
    if((!absolute||drive_rel)&&G.cwd_rel[0]){
        snprintf(tmp,sizeof tmp,"%s/%s",G.cwd_rel,p);
    } else snprintf(tmp,sizeof tmp,"%s",p);
    if(strlen(tmp)>=sizeof tmp-1) W22(path_trunc);
    char comps[64][128]; int nc=0;
    char work[1024]; snprintf(work,sizeof work,"%s",tmp);
    char*s=work;
    while(*s){
        while(*s=='\\'||*s=='/') s++;
        if(!*s) break;
        char*e=s; while(*e&&*e!='\\'&&*e!='/') e++;
        int len=(int)(e-s);
        /* Win32 strips trailing dots/spaces per component
         * ("file.forge." == "file.forge"), except . and .. */
        while(len>2&&(s[len-1]=='.'||s[len-1]==' ')) len--;
        if(len>127){ W22(path_trunc); len=127; }
        if(nc>=64){ W22(path_trunc); break; }
        if(len==1&&s[0]=='.'){ }
        else if(len==2&&s[0]=='.'&&s[1]=='.'){ if(nc>0) nc--; }
        else if(len>0){ memcpy(comps[nc],s,(size_t)len);
            comps[nc][len]=0; nc++; }
        s=e;
    }
    /* UNC: drop server+share. Install root C:\AC4 maps to bundle
     * root (phase11) -- only for absolute paths; a relative
     * AC4\file under cwd is a real subdir (old code dropped it). */
    int start=0;
    if(unc) start=nc>=2?2:nc;
    else if(install_root&&nc>0&&ci_eq(comps[0],"AC4")) start=1;
    out[0]=0; ti=0;
    for(int i=start;i<nc;i++){
        int l=(int)strlen(comps[i]);
        if(ti+l+2>=cap){ W22(path_trunc); break; }
        if(i>start) out[ti++]='/';
        memcpy(out+ti,comps[i],(size_t)l); ti+=l; out[ti]=0;
    }
}
/* Case-insensitive resolve of rel under root; 1 + host path if it exists. */
static int resolve_ci(const char*root,const char*rel,char*out,int cap){
    char cur[1024]; snprintf(cur,sizeof cur,"%s",root);
    if(!rel[0]){ snprintf(out,(size_t)cap,"%s",root); return 1; }
    char work[1024]; snprintf(work,sizeof work,"%s",rel);
    char*s=work;
    while(*s){
        char*e=s; while(*e && *e!='/') e++;
        int last=(*e==0); *e=0;
        /* Round28 exact-case fast path: exact match already won
         * over ci matches in the scan below, so a direct stat
         * hit is the identical result without opendir+readdir
         * over the whole forge directory on every open/probe.
         * A dangling-symlink exact name (stat fails, readdir
         * would find it) falls through to the scan unchanged. */
        { char direct[1024]; struct stat dst;
          snprintf(direct,sizeof direct,"%s/%s",cur,s);
          if(stat(direct,&dst)==0){ IO28(resolve_exact);
              snprintf(cur,sizeof cur,"%s",direct);
              if(last) break;
              s=e+1; continue; } }
        IO28(resolve_scan);
        DIR*d=opendir(cur); if(!d){ IO28(resolve_miss); return 0; }
        struct dirent*de; char found[256]; int ok=0,exact=0,ci_n=0;
        /* Round22: exact-case match wins; old code took first
         * readdir hit, nondeterministic when two entries differ
         * only by case. Ambiguity + ci-only hits censused. */
        while((de=readdir(d))){
            if(!strcmp(de->d_name,s)){
                snprintf(found,sizeof found,"%s",de->d_name);
                ok=1; exact=1; break; }
            if(ci_eq(de->d_name,s)){ ci_n++;
                if(!ok){ snprintf(found,sizeof found,"%s",de->d_name);
                    ok=1; } } }
        closedir(d);
        if(ok&&!exact) W22(path_ci);
        if(ci_n>1) W22(path_ambig);
        if(!ok){ IO28(resolve_miss); return 0; }
        char next[1024]; snprintf(next,sizeof next,"%s/%s",cur,found);
        snprintf(cur,sizeof cur,"%s",next);
        if(last) break;
        s=e+1;
    }
    snprintf(out,(size_t)cap,"%s",cur); return 1;
}
static int is_dir_path(const char*path){ DIR*d=opendir(path); if(d){ closedir(d); return 1; } return 0; }
static int resolve_read(const char*rel,char*out,int cap){
    if(resolve_ci(G.save_root,rel,out,cap)) return 1;
    if(resolve_ci(G.game_root,rel,out,cap)) return 1;
    const char*base=strrchr(rel,'/'); base=base?base+1:rel;
    if(base!=rel){ W22(path_basename); /* fallback exposure */
        if(resolve_ci(G.save_root,base,out,cap)) return 1;
        if(resolve_ci(G.game_root,base,out,cap)) return 1;
    }
    return 0;
}
static void save_path_for(const char*rel,char*out,int cap){
    /* reuse an existing save file even if case differs */
    if(resolve_ci(G.save_root,rel,out,cap)) return;
    snprintf(out,(size_t)cap,"%s/%s",G.save_root,rel);
}
static void make_parents(char*path){ /* mkdir -p on the dirname part */
    for(char*p=path+1;*p;p++) if(*p=='/'){ *p=0; mkdir(path,0755); *p='/'; }
}
static void make_dirs(char*path){
    for(char*p=path+1;*p;p++) if(*p=='/'){ *p=0; mkdir(path,0755); *p='/'; }
    mkdir(path,0755);
}
static int copy_file(const char*src,const char*dst){
    /* Round28: old copy ignored fwrite/fclose errors (a short
     * write reported success with a torn save/COW file) and
     * CopyFile onto itself (case variant, failIfExists=0)
     * truncated the source before reading it, destroying it.
     * Small files (save slots/ini) copy via tmp+fsync+rename so
     * a crash cannot leave a half-written slot; large COW forge
     * copies stay direct (no second full-size tmp) but checked. */
    struct stat ss,ds;
    if(stat(src,&ss)!=0){ IO28(copy_fail); return 0; }
    if(stat(dst,&ds)==0&&ss.st_dev==ds.st_dev&&ss.st_ino==ds.st_ino){
        IO28(copy_same); return 1; } /* same file: no-op success */
    FILE*in=fopen(src,"rb"); if(!in){ IO28(copy_fail); return 0; }
    char tmp[1024]; snprintf(tmp,sizeof tmp,"%s",dst); make_parents(tmp);
    int atomic=ss.st_size>=0&&ss.st_size<=(64ll<<20);
    char tmppath[1100];
    const char*outpath=dst;
    if(atomic){ static unsigned seq;
        unsigned k=__atomic_add_fetch(&seq,1,__ATOMIC_RELAXED);
        snprintf(tmppath,sizeof tmppath,"%s.ac4tmp%u-%u",dst,
                 (unsigned)getpid(),k);
        outpath=tmppath; }
    FILE*out=fopen(outpath,"wb");
    if(!out){ fclose(in); IO28(copy_fail); return 0; }
    char buf[16384]; size_t n; int ok=1;
    while((n=fread(buf,1,sizeof buf,in))>0)
        if(fwrite(buf,1,n,out)!=n){ ok=0; break; }
    if(ferror(in)) ok=0;
    if(ok&&fflush(out)!=0) ok=0;
    if(ok&&atomic&&fsync(fileno(out))!=0) ok=0;
    if(fclose(out)!=0) ok=0;
    fclose(in);
    if(ok&&atomic&&rename(tmppath,dst)!=0) ok=0;
    if(!ok){ if(atomic) remove(tmppath); IO28(copy_fail); return 0; }
    if(atomic) IO28(copy_atomic); else IO28(copy_direct);
    return 1;
}

/* Round22 host stat -> FILETIME (100ns since 1601). FindFirst/
 * GetFileTime/GetFileInformationByHandle reported zero times
 * (1601) for every file. */
static uint64_t filetime_of(time_t t){
    return t>0?((uint64_t)t+11644473600ull)*10000000ull:0; }
static int stat_times(const char*path,uint64_t*cr,uint64_t*ac,uint64_t*wr){
    struct stat st; if(stat(path,&st)!=0) return 0;
    if(cr)*cr=filetime_of(st.st_ctime);
    if(ac)*ac=filetime_of(st.st_atime);
    if(wr)*wr=filetime_of(st.st_mtime);
    W22(filetime_fill); return 1; }
/* ---- handle table ---- */
static uint32_t handle_new(int type){
    for(int i=0;i<MAX_HANDLES;i++) if(G.handles[i].type==H_FREE
        &&G.handles[i].refs==0){ /* round6: pinned slot not reused */
        memset(&G.handles[i],0,sizeof(Handle)); G.handles[i].type=type;
        return 0x100u+4u*(uint32_t)i; }
    return 0;
}
static Handle*handle_get(uint32_t h){
    if(h<0x100u || (h&3u)) return NULL;
    uint32_t i=(h-0x100u)/4u;
    if(i>=MAX_HANDLES || G.handles[i].type==H_FREE) return NULL;
    return &G.handles[i];
}
#define STD_IN_HANDLE 0x10u
#define STD_OUT_HANDLE 0x14u
#define STD_ERR_HANDLE 0x18u

static void cs_hash_clear(void); /* defined with the CS table */
/* ---- init / shutdown ---- */
int ac4_kernel32_init(Cpu*c,const char*game_root,const char*save_root){
    for(int i=0;i<MAX_HANDLES;i++){ Handle*h=&G.handles[i];
        if(h->type==H_FILE && h->f) fclose(h->f);
        if(h->flock){ pthread_mutex_destroy(h->flock); free(h->flock); }
        if(h->type==H_FIND && h->d) closedir(h->d); free(h->find_list); h->find_list=NULL; }
    for(int i=0;i<G.ncss;i++){ pthread_mutex_destroy(&G.css[i]->mtx);
        pthread_cond_destroy(&G.css[i]->cond); free(G.css[i]); }
    free(G.css); G.css=NULL; G.ncss=G.capcss=0;
    cs_hash_clear(); /* round11: hash was dangling after re-init */
    memset(G.handles,0,sizeof G.handles);
    for(int i=0;i<G.nallocs;i++) free(G.allocs[i].commit_map);
    free(G.allocs); G.allocs=NULL; G.nallocs=G.capallocs=0;
    free(free_idx[0]); free(free_idx[1]);
    free_idx[0]=free_idx[1]=NULL; nfree_idx[0]=nfree_idx[1]=capfree_idx[0]=capfree_idx[1]=0;
    memset(alloc_hash,0,sizeof alloc_hash);
    G.heap_bump=AC4_HEAP_BASE; G.va_bump=AC4_VA_BASE;
    G.tls_used=1; /* slot 0 = PE TLS template block (loader) */ G.next_tid=0x1004; G.next_heap=1; G.unhandled_filter=0;
    G.cwd_rel[0]=0; G.nmodules=0;
    snprintf(G.game_root,sizeof G.game_root,"%s",game_root?game_root:".");
    if(save_root) snprintf(G.save_root,sizeof G.save_root,"%s",save_root);
    else snprintf(G.save_root,sizeof G.save_root,"%s/save",G.game_root);
    G.start_mono_us=mono_us();
    /* module table from the import DLLs (fake bases, identity only) */
    for(int i=0;i<AC4_IMPORT_COUNT && G.nmodules<MAX_MODULES;i++){
        const char*dll=ac4_imports[i].dll; int seen=0;
        for(int j=0;j<G.nmodules;j++) if(ci_eq(G.modules[j].name,dll)) seen=1;
        if(!seen){ snprintf(G.modules[G.nmodules].name,64,"%s",dll);
            G.modules[G.nmodules].base=0x60000000u+0x100000u*(uint32_t)G.nmodules;
            G.nmodules++; } }
    if(c && c->mem){
        /* IAT slots point at themselves so indirect calls dispatch. */
        for(int i=0;i<AC4_IMPORT_COUNT;i++){
            uint32_t va=ac4_imports[i].iat_va;
            if(guest_ok(c,va,4)) mem_w32(c,va,va); }
        if(guest_ok(c,AC4_TEB_VA,0x38)){
            ac4_teb_w32(c,0x20,(uint32_t)getpid());
            if(!ac4_teb_r32(c,0x24)) ac4_teb_w32(c,0x24,0x1000);
            ac4_teb_w32(c,0x34,0); }
        const char*cmd="\"C:\\AC4\\AC4BFSP.exe\"";
        G.cmdline_a=heap_alloc_raw(c,(uint32_t)strlen(cmd)+1,0);
        if(G.cmdline_a) guest_put_str(c,G.cmdline_a,cmd,(uint32_t)strlen(cmd)+1);
        G.cmdline_w=heap_alloc_raw(c,2*((uint32_t)strlen(cmd)+1),0);
        if(G.cmdline_w) guest_put_wstr(c,G.cmdline_w,cmd,(uint32_t)strlen(cmd)+1);
    }
    fprintf(stderr,"AC4 kernel32 init: game=%s save=%s (%d modules)\n",
            G.game_root,G.save_root,G.nmodules);
    return 0;
}
void ac4_kernel32_shutdown(Cpu*c){ (void)c;
    for(int i=0;i<MAX_HANDLES;i++){ Handle*h=&G.handles[i];
        if(h->type==H_FILE && h->f) fclose(h->f);
        if(h->flock){ pthread_mutex_destroy(h->flock);
            free(h->flock); h->flock=NULL; }
        h->refs=0; h->closing=0;
        if(h->type==H_FIND && h->d) closedir(h->d); free(h->find_list); h->find_list=NULL; h->type=H_FREE; }
}


void ac4_arena_stats(Ac4ArenaStats*out){
    if(!out) return; memset(out,0,sizeof*out);
    glock();
    for(int i=0;i<G.nallocs;i++){ Alloc*a=&G.allocs[i];
        if(!a->used){ if(a->size){ if(a->kind) out->va_free+=a->size;
            else { out->heap_free+=a->size;
                   if(a->size>out->heap_largest_free)
                       out->heap_largest_free=a->size; } } continue; }
        if(a->kind){ out->va_used+=a->size; out->va_n++; }
        else { out->heap_used+=a->size; out->heap_n++; } }
    out->nallocs=(uint32_t)G.nallocs;
    gunlock(); }
void ac4_arena_stats_dump(void){
    uint64_t heap_used=0,va_used=0; int heap_n=0,va_n=0;
    for(int i=0;i<G.nallocs;i++){ Alloc*a=&G.allocs[i]; if(!a->used) continue;
        if(a->kind){ va_used+=a->size; va_n++; } else { heap_used+=a->size; heap_n++; } }
    fprintf(stderr,"[arena21] heap_bump=0x%x heap_used=%lluMB n=%d va_bump=0x%x va_used=%lluMB n=%d nallocs=%d\n",
        G.heap_bump,(unsigned long long)(heap_used>>20),heap_n,
        G.va_bump,(unsigned long long)(va_used>>20),va_n,G.nallocs);
    fprintf(stderr,"[arena21] heap_allocs=%u frees=%u free_fails=%u\n",G.heap_allocs,G.heap_frees,G.heap_free_fails);
    fprintf(stderr,"[prof22] arena_alloc calls=%llu scan=%llu avg=%.1f alloc_find calls=%llu scan=%llu avg=%.1f\n",
        prof_arena_calls,prof_arena_scan,
        prof_arena_calls?(double)prof_arena_scan/(double)prof_arena_calls:0.0,
        prof_find_calls,prof_find_scan,
        prof_find_calls?(double)prof_find_scan/(double)prof_find_calls:0.0);
}
/* ---- heap ---- */
void ac4_k32_GetProcessHeap(Cpu*c){ ret_stdcall(c,AC4_PROCESS_HEAP,0); }
void ac4_k32_HeapCreate(Cpu*c){ /* all heaps share the one guest arena */
    /* phase245: ac4_metal_heap_create_ok inlined; was
     * flOptions/dwInitialSize/dwMaximumSize all ignored.
     * Valid calls exact prior, invalid NULL/87 and no
     * heap handle issued (next_heap unchanged). */
    if((arg(c,0)&~0x00040005u)!=0u||
       (arg(c,2)!=0u&&arg(c,1)>arg(c,2))){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,3); return; }
    ret_stdcall(c,AC4_PROCESS_HEAP+0x100u*(G.next_heap++),3); }
/* phase244: ac4_metal_heap_handle_ok inlined; HeapAlloc/
 * Free/ReAlloc/Size never read arg(c,0), so NULL/garbage/
 * unissued heaps allocated/freed/realloc'd/sized real
 * arena blocks. Issued heaps (phase243 set) exact prior. */
static int heap_handle_ok(Cpu*c){
    return arg(c,0)>=AC4_PROCESS_HEAP &&
        ((arg(c,0)-AC4_PROCESS_HEAP)%0x100u)==0 &&
        ((arg(c,0)-AC4_PROCESS_HEAP)/0x100u)<G.next_heap; }
void ac4_k32_HeapAlloc(Cpu*c){
    /* phase246: ac4_metal_heap_flags_ok inlined; was
     * unknown dwFlags bits ignored. Documented Alloc
     * mask 1|4|8 exact prior, else NULL/87, no alloc. */
    if(!heap_handle_ok(c)||(arg(c,1)&~0xdu)!=0u){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,3); return; }
    uint32_t flags=arg(c,1), size=arg(c,2);
    uint32_t p=heap_alloc_raw(c,size,!!(flags&0x8)); G.heap_allocs++; /* HEAP_ZERO_MEMORY */
    if(!p) set_err(c,ERR_NOT_ENOUGH_MEMORY);
    ret_stdcall(c,p,3);
}
void ac4_k32_HeapFree(Cpu*c){
    uint32_t p=arg(c,2); uint32_t ok=0;
    /* phase246: Free dwFlags NO_SERIALIZE(1) only. */
    if(heap_handle_ok(c)&&(arg(c,1)&~1u)==0u&&heap_valid(c,p)){ glock(); Alloc*a=alloc_find(p-16,0);
        if(a){ alloc_release(a); mem_w32(c,p-16,0); ok=1; } gunlock(); }
    if(ok) G.heap_frees++; else G.heap_free_fails++;
    if(!ok) set_err(c,ERR_INVALID_PARAMETER);
    ret_stdcall(c,ok,3);
}
void ac4_k32_HeapReAlloc(Cpu*c){
    /* phase246: ReAlloc mask 1|4|8|0x10 exact prior. */
    if(!heap_handle_ok(c)||(arg(c,1)&~0x1du)!=0u){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,4); return; }
    uint32_t flags=arg(c,1), p=arg(c,2), size=arg(c,3); uint32_t np=0;
    if(!p) np=heap_alloc_raw(c,size,!!(flags&0x8));
    else if(heap_valid(c,p)){
        uint32_t old=mem_r32(c,p-12);
        /* Round11: shrink/same-size realloc always alloc+copy+
         * free. Keep the block in place (total unchanged, user
         * size updated; HeapSize reports the new size).
         * HEAP_REALLOC_IN_PLACE_ONLY (0x10) growth must fail
         * rather than move -- the old code moved anyway. */
        if(size<=old){ mem_w32(c,p-12,size);
            io_add(&io_stats.realloc_inplace,1);
            ret_stdcall(c,p,4); return; }
        if(flags&0x10u){ set_err(c,ERR_NOT_ENOUGH_MEMORY);
            ret_stdcall(c,0,4); return; }
        np=heap_alloc_raw(c,size,0);
        if(np){ memcpy(c->mem+np,c->mem+p,old<size?old:size);
            if((flags&0x8) && size>old) memset(c->mem+np+old,0,size-old);
            glock(); Alloc*a=alloc_find(p-16,0);
            if(a){ alloc_release(a); mem_w32(c,p-16,0); } gunlock(); } }
    if(!np) set_err(c,ERR_NOT_ENOUGH_MEMORY);
    ret_stdcall(c,np,4);
}
void ac4_k32_HeapSize(Cpu*c){
    uint32_t p=arg(c,2);
    /* phase246: Size dwFlags NO_SERIALIZE(1) only. */
    if(!heap_handle_ok(c)||(arg(c,1)&~1u)!=0u||!heap_valid(c,p)){ set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0xffffffffu,3); return; }
    ret_stdcall(c,mem_r32(c,p-12),3);
}
void ac4_k32_LocalAlloc(Cpu*c){ /* LMEM_FIXED only; movable handles = ptr */
    /* phase247: ac4_metal_local_alloc_flags_ok inlined;
     * was unknown uFlags bits ignored. LMEM_VALID_FLAGS
     * 0x0f72 exact prior, else NULL/87, no alloc. */
    if((arg(c,0)&~0x0f72u)!=0u){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,2); return; }
    uint32_t flags=arg(c,0), size=arg(c,1);
    uint32_t p=heap_alloc_raw(c,size,!!(flags&0x40)); /* LMEM_ZEROINIT */
    if(!p) set_err(c,ERR_NOT_ENOUGH_MEMORY);
    ret_stdcall(c,p,2);
}
void ac4_k32_LocalFree(Cpu*c){ /* returns NULL on success */
    uint32_t p=arg(c,0); uint32_t r=p;
    if(heap_valid(c,p)){ glock(); Alloc*a=alloc_find(p-16,0);
        if(a){ alloc_release(a); mem_w32(c,p-16,0); r=0; } gunlock(); }
    /* phase249: ac4_metal_local_free_error inlined; was
     * failure handle with stale last-error. Success and
     * NULL exact prior, invalid/double-free now also
     * ERROR_INVALID_HANDLE(6), nothing freed. */
    if(r) set_err(c,ERR_INVALID_HANDLE);
    ret_stdcall(c,r,1);
}

/* ---- VirtualAlloc family ----
 * Reservations live in AC4_VA_BASE..AC4_VA_END. Round22 per-page
 * commit bitmap: first commit of a page zeroes it, recommit
 * preserves, decommit clears+zeroes only its range, VirtualQuery
 * reports the contiguous same-state region. Protection recorded,
 * not enforced (flat guest memory). Invalid type/protect and
 * commit ranges escaping the reservation fail (old code memset
 * past the reservation end into neighbouring allocations). */
static int va_protect_ok(uint32_t p){
    uint32_t base=p&0xffu;
    if(p&~0x7ffu) return 0; /* GUARD|NOCACHE|WRITECOMBINE ok */
    return base==0x01||base==0x02||base==0x04||base==0x08||
           base==0x10||base==0x20||base==0x40||base==0x80; }
/* caller holds glock; ensure bitmap covers alloc size */
static int va_map_ensure(Alloc*a){
    uint32_t pages=(a->size+0xfffu)>>12;
    if(a->commit_map&&a->commit_pages>=pages) return 1;
    uint8_t*m=calloc((pages+7)/8,1); if(!m) return 0;
    if(a->commit_map){ memcpy(m,a->commit_map,(a->commit_pages+7)/8);
        free(a->commit_map); }
    a->commit_map=m; a->commit_pages=pages; return 1; }
static int va_page_committed(Alloc*a,uint32_t page){
    if(!a->commit_map) return a->committed;
    if(page>=a->commit_pages) return 0;
    return (a->commit_map[page>>3]>>(page&7))&1; }
static void va_page_set(Alloc*a,uint32_t page,int v){
    if(page>=a->commit_pages) return;
    if(v) a->commit_map[page>>3]|=(uint8_t)(1u<<(page&7));
    else a->commit_map[page>>3]&=(uint8_t)~(1u<<(page&7)); }
void ac4_k32_VirtualAlloc(Cpu*c){
    uint32_t addr=arg(c,0), size=arg(c,1), type=arg(c,2), protect=arg(c,3);
    uint32_t result=0; W22(va_alloc);
    if(!size||size>0x7ff00000u){ W22(va_bad);
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,4); return; }
    /* phase250: ac4_metal_virtual_alloc_type_ok inlined;
     * was unknown flAllocationType bits ignored, still
     * allocating. Documented types exact prior, else
     * NULL/87, no allocation. */
    if(!(type&0x83000u)||(type&~0x21783000u)){ W22(va_bad);
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,4); return; }
    if(protect&&!va_protect_ok(protect)){ W22(va_bad);
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,4); return; }
    uint32_t psize=(size+0xfffu)&~0xfffu;
    /* zero ranges collected under lock, memset after unlock */
    uint32_t zbase[8]={0}, zsize[8]={0}; int nz=0;
    glock();
    Alloc*in = addr? alloc_containing(addr,1) : NULL;
    if(in){
        uint32_t base=addr&~0xfffu;
        if((uint64_t)base+psize>(uint64_t)in->base+in->size){
            W22(va_bad); gunlock();
            set_err(c,487); /* ERROR_INVALID_ADDRESS */
            ret_stdcall(c,0,4); return; }
        if(!va_map_ensure(in)){ gunlock();
            set_err(c,ERR_NOT_ENOUGH_MEMORY); ret_stdcall(c,0,4); return; }
        uint32_t p0=(base-in->base)>>12, np=psize>>12;
        if(type&0x80000u){ /* MEM_RESET: contents discarded, stays committed */
            zbase[0]=base; zsize[0]=psize; nz=1; W22N(va_recommit_pages,np);
        } else if(type&0x1000u){
            uint32_t run=0;
            for(uint32_t i=0;i<=np;i++){
                int isnew=i<np&&!va_page_committed(in,p0+i);
                if(isnew){ va_page_set(in,p0+i,1); W22(va_new_pages); run++; }
                else { if(i<np) W22(va_recommit_pages);
                    if(run){ if(nz<8){ zbase[nz]=base+(i-run)*0x1000u;
                                zsize[nz]=run*0x1000u; nz++; }
                             else W22(va_bad); /* >8 runs: counted */
                             run=0; } } }
        }
        in->committed=1; if(protect) in->protect=protect;
        result=base;
    } else if(addr){
        uint32_t base=addr&~0xffffu;
        uint32_t total=(addr-base+psize+0xffffu)&~0xffffu;
        if(base>=AC4_VA_BASE&&(uint64_t)base+total<=AC4_VA_END
           &&(uint64_t)base+total<=c->mem_size&&range_free(base,total,1)){
            Alloc*a=alloc_new(); a->base=base; a->size=total; a->kind=1;
            a->used=1; a->protect=protect;
            a->committed=!!(type&0x1000u);
            alloc_hash_put(base,1,G.nallocs-1);
            if(type&0x1000u){ va_map_ensure(a);
                for(uint32_t i=0;i<total>>12;i++) va_page_set(a,i,1);
                W22N(va_new_pages,total>>12);
                zbase[0]=base; zsize[0]=total; nz=1; }
            else W22(va_reserve);
            result=base; }
    } else {
        uint32_t total=(psize+0xffffu)&~0xffffu;
        uint32_t base=arena_alloc(c,1,total,0x10000,AC4_VA_BASE,AC4_VA_END);
        if(base){ Alloc*a=alloc_find(base,1);
            if(a){ a->protect=protect; a->committed=!!(type&0x1000u);
                if(type&0x1000u){ va_map_ensure(a);
                    for(uint32_t i=0;i<total>>12;i++) va_page_set(a,i,1);
                    W22N(va_new_pages,total>>12); } }
            if(type&0x1000u){ zbase[0]=base; zsize[0]=total; nz=1; }
            else W22(va_reserve);
            result=base; }
    }
    if(!result){ W22(va_fail); static unsigned nf; if(++nf<=20)
        fprintf(stderr,"AC4 VirtualAlloc FAIL addr=0x%x size=0x%x type=0x%x va_bump=0x%x nallocs=%d\n",
                addr,size,type,G.va_bump,G.nallocs); }
    gunlock();
    for(int i=0;i<nz;i++)
        if(zsize[i]&&guest_ok(c,zbase[i],zsize[i]))
            memset(c->mem+zbase[i],0,zsize[i]);
    if(!result) set_err(c,ERR_NOT_ENOUGH_MEMORY);
    ret_stdcall(c,result,4);
}
void ac4_k32_VirtualFree(Cpu*c){
    uint32_t addr=arg(c,0), size=arg(c,1), type=arg(c,2);
    uint32_t ok=0, zero_base=0, zero_n=0; W22(va_free);
    /* phase248: ac4_metal_virtual_free_type_ok inlined;
     * was combined/unknown dwFreeType bits ignored.
     * Exactly MEM_DECOMMIT/MEM_RELEASE exact prior, else
     * FALSE/87, no decommit/release. */
    if(type!=0x4000u&&type!=0x8000u){ W22(va_bad);
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,3); return; }
    glock(); Alloc*a=addr?alloc_containing(addr,1):NULL;
    if(a&&(type&0x8000u)){ /* MEM_RELEASE: whole reservation */
        if(addr==a->base&&size==0){ alloc_release(a); ok=1; }
        else W22(va_bad); }
    else if(a&&(type&0x4000u)){ /* MEM_DECOMMIT */
        uint32_t base=addr&~0xfffu;
        uint32_t end=size?((addr+size+0xfffu)&~0xfffu):a->base+a->size;
        if(end>a->base+a->size){ W22(va_bad); }
        else { va_map_ensure(a);
            for(uint32_t p=(base-a->base)>>12;p<(end-a->base)>>12;p++){
                if(va_page_committed(a,p)) W22(decommit_pages);
                va_page_set(a,p,0); }
            zero_base=base; zero_n=end-base; ok=1; } }
    else W22(va_bad);
    gunlock();
    if(zero_n&&guest_ok(c,zero_base,zero_n))
        memset(c->mem+zero_base,0,zero_n);
    if(!ok) set_err(c,ERR_INVALID_PARAMETER);
    ret_stdcall(c,ok,3);
}
void ac4_k32_VirtualProtect(Cpu*c){
    uint32_t addr=arg(c,0), size=arg(c,1), prot=arg(c,2), oldp=arg(c,3);
    uint32_t ok=0, old=0x04; W22(vprotect);
    if(!size||!va_protect_ok(prot)){ W22(va_bad);
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,4); return; }
    if(!oldp) W22(va_bad); /* Win32 requires it; counted, kept working */
    /* phase268: ac4_metal_old_protect_ok inlined; was
     * silently skipping a non-NULL unreadable
     * lpflOldProtect, changing protection and returning
     * success. NULL and readable outs exact prior;
     * non-NULL unreadable now 0/87 before any change.
     * Checked after bad size/prot so those stay exact. */
    if(oldp&&!guest_ok(c,oldp,4)){ W22(va_bad);
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,4); return; }
    glock(); Alloc*a=addr?alloc_containing(addr,1):NULL;
    if(a){ if((uint64_t)addr+size>(uint64_t)a->base+a->size) W22(va_bad);
        old=a->protect?a->protect:0x04; a->protect=prot; ok=1; }
    else if(addr>=AC4_IMAGE_BASE&&addr<AC4_HEAP_BASE){ ok=1; }
    gunlock();
    if(ok&&guest_ok(c,oldp,4)) mem_w32(c,oldp,old);
    if(!ok) set_err(c,ERR_INVALID_PARAMETER);
    ret_stdcall(c,ok,4);
}
void ac4_k32_VirtualQuery(Cpu*c){
    uint32_t addr=arg(c,0), buf=arg(c,1), len=arg(c,2);
    if(!guest_ok(c,buf,28)||len<28){ set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,3); return; }
    uint32_t page=addr&~0xfffu, base=page, alloc_base=page, region=0x1000;
    uint32_t state=0x10000, prot=0x01, alloc_prot=0, type=0;
    glock(); Alloc*a=alloc_containing(addr,1);
    if(!a) a=alloc_containing(addr,0);
    if(a){ alloc_base=a->base; alloc_prot=a->protect?a->protect:0x04;
        type=0x20000; /* MEM_PRIVATE */
        if(a->kind==1&&a->commit_map){
            uint32_t p=(page-a->base)>>12;
            int com=va_page_committed(a,p);
            uint32_t lo=p,hi=p;
            while(lo>0&&va_page_committed(a,lo-1)==com) lo--;
            while(hi+1<a->commit_pages&&va_page_committed(a,hi+1)==com) hi++;
            base=a->base+lo*0x1000u; region=(hi-lo+1)*0x1000u;
            if(region>a->base+a->size-base) region=a->base+a->size-base;
            state=com?0x1000:0x2000;
            prot=com?alloc_prot:0x01; /* reserved = PAGE_NOACCESS */
            io_add(com?&win22.vquery_commit:&win22.vquery_reserve,1);
        } else { base=a->base; region=a->size;
            state=a->committed?0x1000:0x2000; prot=alloc_prot;
            io_add(a->committed?&win22.vquery_commit:&win22.vquery_reserve,1); }
    } else { W22(vquery_free);
        /* free region extends to next used alloc / arena end */
        uint32_t hi=AC4_VA_END;
        if(addr<AC4_VA_BASE) hi=AC4_VA_BASE;
        for(int i=0;i<G.nallocs;i++){ Alloc*b=&G.allocs[i];
            if(b->used&&b->base>page&&b->base<hi) hi=b->base; }
        if(hi>page) region=hi-page; }
    gunlock();
    mem_w32(c,buf+0,base); mem_w32(c,buf+4,alloc_base);
    mem_w32(c,buf+8,alloc_prot); mem_w32(c,buf+12,region);
    mem_w32(c,buf+16,state); mem_w32(c,buf+20,prot);
    mem_w32(c,buf+24,type);
    ret_stdcall(c,28,3);
}

/* ---- phase 36 guest-watch file census (AC4_TRACE_WATCH36, default OFF).
 * Per-path opens/write-opens/fails, read/write bytes, max read/write end
 * offset (forge streaming extent), plus immediate WRITE-EVENT lines for
 * any write-access open, WriteFile/Ex, delete/move/copy/mkdir/profile
 * write, so a save attempt cannot hide between samples. Counters only;
 * answers unchanged. assassin.sav is the exe's save filename (strings);
 * UPLAY_SAVE_* is counted in bootshims (its Write stub writes nothing). */
int ac4_watch36_on(void){ static int v=-1;
    if(v<0){ const char*e=getenv("AC4_TRACE_WATCH36");
        v=(e&&e[0]&&e[0]!='0')?1:0; } return v; }
#define W36_MAXPATH 96
typedef struct { char path[256]; unsigned opens,write_opens,fails;
    unsigned long long rbytes,wbytes; unsigned long long max_rend,max_wend;
    unsigned reads,writes; } W36Path;
static W36Path w36_paths[W36_MAXPATH]; static int w36_npaths;
static unsigned w36_write_events, w36_overflow;
#ifdef AC4_IOS_SHIM
static pthread_mutex_t w36_lock = {{0}};
#else
static pthread_mutex_t w36_lock = PTHREAD_MUTEX_INITIALIZER;
#endif
static W36Path* w36_get(const char*path){
    for(int i=0;i<w36_npaths;i++) if(!strcmp(w36_paths[i].path,path))
        return &w36_paths[i];
    if(w36_npaths>=W36_MAXPATH){ w36_overflow++; return NULL; }
    W36Path*p=&w36_paths[w36_npaths++];
    memset(p,0,sizeof*p); snprintf(p->path,sizeof p->path,"%s",path);
    return p; }
static void w36_open(const char*path,uint32_t access,uint32_t disp,int ok){
    if(!ac4_watch36_on()) return;
    int wr=!!(access&0x40000000u);
    pthread_mutex_lock(&w36_lock);
    W36Path*p=w36_get(path);
    if(p){ if(ok)p->opens++; else p->fails++; if(ok&&wr)p->write_opens++; }
    if(wr) w36_write_events++;
    pthread_mutex_unlock(&w36_lock);
    if(wr) fprintf(stderr,"[watch36] WRITE-EVENT open %s access=0x%x disp=%u ok=%d\n",
                   path,access,disp,ok); }
static void w36_io(const char*path,int is_write,int64_t pos,uint32_t n){
    if(!ac4_watch36_on()||!path) return;
    pthread_mutex_lock(&w36_lock);
    W36Path*p=w36_get(path);
    if(p){ unsigned long long end=pos>0?(unsigned long long)pos+n:n;
        if(is_write){ p->writes++; p->wbytes+=n;
            if(end>p->max_wend)p->max_wend=end; }
        else { p->reads++; p->rbytes+=n;
            if(end>p->max_rend)p->max_rend=end; } }
    if(is_write) w36_write_events++;
    pthread_mutex_unlock(&w36_lock);
    if(is_write) fprintf(stderr,"[watch36] WRITE-EVENT write %s pos=%lld bytes=%u\n",
                         path,(long long)pos,n); }
static void w36_event(const char*what,const char*a,const char*b){
    if(!ac4_watch36_on()) return;
    pthread_mutex_lock(&w36_lock); w36_write_events++;
    pthread_mutex_unlock(&w36_lock);
    fprintf(stderr,"[watch36] WRITE-EVENT %s %s %s\n",what,a?a:"",b?b:""); }
void ac4_watch36_file_dump(const char*tag){
    if(!ac4_watch36_on()) return;
    pthread_mutex_lock(&w36_lock);
    unsigned opens=0,wopens=0,fails=0,reads=0,writes=0;
    unsigned long long rb=0,wb=0;
    for(int i=0;i<w36_npaths;i++){ W36Path*p=&w36_paths[i];
        opens+=p->opens; wopens+=p->write_opens; fails+=p->fails;
        reads+=p->reads; writes+=p->writes; rb+=p->rbytes; wb+=p->wbytes; }
    fprintf(stderr,"[watch36] files %s paths=%d opens=%u write_opens=%u "
        "fails=%u reads=%u rbytes=%llu writes=%u wbytes=%llu "
        "write_events=%u overflow=%u\n",tag,w36_npaths,opens,wopens,fails,
        reads,rb,writes,wb,w36_write_events,w36_overflow);
    for(int i=0;i<w36_npaths;i++){ W36Path*p=&w36_paths[i];
        fprintf(stderr,"[watch36]   %s opens=%u wopens=%u fails=%u reads=%u "
            "rbytes=%llu max_rend=0x%llx writes=%u wbytes=%llu max_wend=0x%llx\n",
            p->path,p->opens,p->write_opens,p->fails,p->reads,p->rbytes,
            p->max_rend,p->writes,p->wbytes,p->max_wend); }
    pthread_mutex_unlock(&w36_lock); }

/* ---- file I/O ---- */
/* Round28 access/flag bits (Win32): generic + specific rights.
 * Old code saw only GENERIC_WRITE: a FILE_APPEND_DATA-only save
 * open got a read-only stream and every WriteFile failed; a
 * FILE_WRITE_DATA open likewise. Flags/share were dropped. */
#define ACC_READ  0x80000001u /* GENERIC_READ|FILE_READ_DATA */
#define ACC_WRITE 0x40000002u /* GENERIC_WRITE|FILE_WRITE_DATA */
#define ACC_APPEND 0x00000004u /* FILE_APPEND_DATA */
#define ACC_ALL   0x10000000u /* GENERIC_ALL */
#define FLG_WRITE_THROUGH 0x80000000u
#define FLG_OVERLAPPED    0x40000000u
#define FLG_NO_BUFFERING  0x20000000u
#define FLG_RANDOM_ACCESS 0x10000000u
#define FLG_DELETE_ON_CLOSE 0x04000000u
#define FLG_BACKUP_SEMANTICS 0x02000000u
static int acc_can_read(uint32_t a){ return !!(a&(ACC_READ|ACC_ALL)); }
static int acc_can_write(uint32_t a){
    return !!(a&(ACC_WRITE|ACC_APPEND|ACC_ALL)); }
static uint32_t create_file_inner(Cpu*c,const char*guest,uint32_t access,
                                   uint32_t share,uint32_t disposition,
                                   uint32_t flags){
    char rel[1024], host[1024];
    normalize_rel(guest,rel,sizeof rel);
    int want_write=acc_can_write(access);
    int append_only=!!(access&ACC_APPEND)&&!(access&(ACC_WRITE|ACC_ALL));
    /* Round22 reserved device names: NUL/CON/AUX/PRN/COMn/LPTn
     * (any extension) are devices on Win32, not bundle files. */
    { char stem[16]; int si=0;
      while(rel[si]&&rel[si]!='.'&&rel[si]!='/'&&si<15){ stem[si]=rel[si]; si++; }
      stem[si]=0;
      if(!strchr(rel,'/')&&(ci_eq(stem,"NUL")||ci_eq(stem,"CON")
         ||ci_eq(stem,"AUX")||ci_eq(stem,"PRN")
         ||(si==4&&(ci_eq(stem,"COM1")||ci_eq(stem,"LPT1"))))){
        W22(path_device);
        FILE*df=fopen("/dev/null","r+b");
        if(df){ pthread_mutex_t*fl=malloc(sizeof*fl);
            if(fl) pthread_mutex_init(fl,NULL);
            glock(); uint32_t hh=fl?handle_new(H_FILE):0;
            if(hh){ Handle*hd=handle_get(hh); hd->f=df; hd->flock=fl;
                    hd->refs=1; hd->access=access; hd->share=share;
                    hd->flags=flags; hd->append_only=append_only;
                    snprintf(hd->dirpath,sizeof hd->dirpath,"NUL");
                    snprintf(hd->hostpath,sizeof hd->hostpath,"/dev/null"); }
            gunlock();
            if(hh) return hh;
            if(fl){ pthread_mutex_destroy(fl); free(fl); } fclose(df); }
        set_err(c,ERR_ACCESS_DENIED); return INVALID_HANDLE_VALUE; } }
    if((disposition==2||disposition==5)&&!want_write&&access)
        W22(trunc_nowrite);
    /* Round28: TRUNCATE_EXISTING without write access fails on
     * Win32; old code truncated the save shadow anyway, so a
     * read-only probe could destroy a save slot. CREATE_ALWAYS
     * keeps prior semantics (access 0 truncates on Win32 too). */
    if(disposition==5&&!want_write){ IO28(trunc_denied);
        set_err(c,ERR_ACCESS_DENIED); return INVALID_HANDLE_VALUE; }
    int exists_read=resolve_read(rel,host,sizeof host);
    char save[1024]; save_path_for(rel,save,sizeof save);
    int exists_save=resolve_ci(G.save_root,rel,host,sizeof host);
    const char*mode=NULL; char target[1024];
    switch(disposition){
    case 1: /* CREATE_NEW */
        if(exists_read){ set_err(c,ERR_FILE_EXISTS); return INVALID_HANDLE_VALUE; }
        snprintf(target,sizeof target,"%s",save); mode="w+b"; break;
    case 2: /* CREATE_ALWAYS */
        snprintf(target,sizeof target,"%s",save); mode="w+b";
        if(exists_read) set_err(c,ERR_ALREADY_EXISTS); break;
    case 3: /* OPEN_EXISTING */
        if(!exists_read){ io_classify_open(rel,0); w36_open(rel,access,disposition,0);
            fprintf(stderr,"AC4 file open FAIL %s access=0x%x disp=%u (not found)\n",rel,access,disposition);
            set_err(c,ERR_FILE_NOT_FOUND); return INVALID_HANDLE_VALUE; }
        if(want_write && !exists_save){
            /* copy-on-write: never modify the bundle */
            char src[1024]; resolve_read(rel,src,sizeof src);
            if(!copy_file(src,save)){ set_err(c,ERR_ACCESS_DENIED);
                return INVALID_HANDLE_VALUE; }
            snprintf(target,sizeof target,"%s",save);
        } else resolve_read(rel,target,sizeof target);
        mode=want_write?"r+b":"rb"; break;
    case 4: /* OPEN_ALWAYS */
        if(exists_save){ snprintf(target,sizeof target,"%s",host);
            mode=want_write?"r+b":"rb";
            set_err(c,ERR_ALREADY_EXISTS); }
        else if(exists_read && !want_write){
            resolve_read(rel,target,sizeof target); mode="rb";
            set_err(c,ERR_ALREADY_EXISTS); }
        else if(exists_read && want_write){
            char src[1024]; resolve_read(rel,src,sizeof src);
            if(!copy_file(src,save)){ set_err(c,ERR_ACCESS_DENIED);
                return INVALID_HANDLE_VALUE; }
            snprintf(target,sizeof target,"%s",save); mode="r+b";
            set_err(c,ERR_ALREADY_EXISTS); }
        else { snprintf(target,sizeof target,"%s",save); mode="w+b"; }
        break;
    case 5: /* TRUNCATE_EXISTING */
        if(!exists_read){ set_err(c,ERR_FILE_NOT_FOUND); return INVALID_HANDLE_VALUE; }
        snprintf(target,sizeof target,"%s",save); mode="w+b"; break;
    default:
        set_err(c,ERR_INVALID_PARAMETER); return INVALID_HANDLE_VALUE;
    }
    if(is_dir_path(target)){
        /* Round28: FILE_FLAG_BACKUP_SEMANTICS opens a directory
         * handle (query/close only); without it, prior denial. */
        if(!(flags&FLG_BACKUP_SEMANTICS)||
           (disposition!=3&&disposition!=4)){
            set_err(c,ERR_ACCESS_DENIED); return INVALID_HANDLE_VALUE; }
        pthread_mutex_t*dfl=malloc(sizeof*dfl);
        if(dfl) pthread_mutex_init(dfl,NULL);
        glock(); uint32_t dh=dfl?handle_new(H_FILE):0;
        if(dh){ Handle*hd=handle_get(dh); hd->f=NULL; hd->is_dir=1;
                hd->flock=dfl; hd->refs=1; hd->access=access;
                hd->share=share; hd->flags=flags;
                snprintf(hd->dirpath,sizeof hd->dirpath,"%s",rel);
                snprintf(hd->hostpath,sizeof hd->hostpath,"%s",target); }
        gunlock();
        if(!dh){ if(dfl){ pthread_mutex_destroy(dfl); free(dfl); }
            set_err(c,ERR_NOT_ENOUGH_MEMORY); return INVALID_HANDLE_VALUE; }
        IO28(dir_handle); io_classify_open(rel,1);
        w36_open(rel,access,disposition,1);
        return dh; }
    { char tmp[1024]; snprintf(tmp,sizeof tmp,"%s",target); make_parents(tmp); }
    FILE*f=fopen(target,mode);
    /* Round11: forge/pck streaming reads are 256KB chunks
     * (phase58) plus small index reads; the stdio default
     * buffer (4-8KB) turns sequential small reads into a
     * syscall each. 256KB buffer on read-only handles only
     * (write/save handles keep exact prior flushing). */
    if(f&&mode[0]=='r'&&mode[1]=='b') setvbuf(f,NULL,_IOFBF,262144);
    if(!f){ io_classify_open(rel,0); w36_open(rel,access,disposition,0);
        fprintf(stderr,"AC4 file open FAIL %s access=0x%x disp=%u (fopen)\n",rel,access,disposition);
        set_err(c,host_errno()==2?ERR_FILE_NOT_FOUND:ERR_ACCESS_DENIED);
        return INVALID_HANDLE_VALUE; }
    pthread_mutex_t*flock=malloc(sizeof*flock);
    if(flock) pthread_mutex_init(flock,NULL);
    glock(); uint32_t h=flock?handle_new(H_FILE):0;
    if(h){ Handle*hd=handle_get(h); hd->f=f; hd->bytes_read=0;
           hd->flock=flock; hd->refs=1; hd->closing=0;
           hd->access=access; hd->share=share; hd->flags=flags;
           hd->append_only=append_only;
           snprintf(hd->dirpath,sizeof hd->dirpath,"%s",rel);
           snprintf(hd->hostpath,sizeof hd->hostpath,"%s",target);
           /* Share-mode exposure census only (never fail: guest
            * forge/save opens were proven against lax sharing;
            * count opens that Win32 sharing would have blocked
            * so a device log proves whether enforcement is safe). */
           for(int i=0;i<MAX_HANDLES;i++){ Handle*o=&G.handles[i];
               if(o==hd||o->type!=H_FILE||o->closing) continue;
               if(strcmp(o->hostpath,target)) continue;
               int mine_w=acc_can_write(access), mine_r=acc_can_read(access);
               int oth_w=acc_can_write(o->access), oth_r=acc_can_read(o->access);
               if((mine_w&&!(o->share&2))||(mine_r&&!(o->share&1))||
                  (oth_w&&!(share&2))||(oth_r&&!(share&1))){
                   IO28(share_would_block); break; } } }
    gunlock();
    if(!h){ if(flock){ pthread_mutex_destroy(flock); free(flock); }
        fclose(f); set_err(c,ERR_NOT_ENOUGH_MEMORY); return INVALID_HANDLE_VALUE; }
    io_classify_open(rel,1); w36_open(rel,access,disposition,1);
    if(strstr(rel,".forge")||log_sample(0,40,50))
        fprintf(stderr,"AC4 file open %s access=0x%x disp=%u h=0x%x\n",
            rel,access,disposition,h);
    return h;
}
static uint32_t create_file_common(Cpu*c,const char*guest,uint32_t access,
                                   uint32_t share,uint32_t disposition,
                                   uint32_t flags){
    uint64_t t0=mono_us();
    uint32_t h=create_file_inner(c,guest,access,share,disposition,flags);
    uint64_t dt=mono_us()-t0;
    io_add(&io_stats.open_calls,1); io_add(&io_stats.open_us,dt);
    io_max(&io_stats.open_max_us,dt);
    return h;
}
int ac4_k32_read_bundle_file(const char*guest_path,void*buf,int cap){
    char rel[1024],host[1024]; normalize_rel(guest_path,rel,sizeof rel);
    if(!resolve_read(rel,host,sizeof host)) return -1;
    FILE*f=fopen(host,"rb"); if(!f) return -1;
    size_t n=fread(buf,1,(size_t)cap,f); fclose(f); return (int)n;
}
/* Round15: offline-profile persistence under save_root only.
 * rel must be a plain relative path (reject drive/absolute/..)
 * so a caller bug can never write into the bundle or outside. */
static int save_rel_ok(const char*rel){
    if(!rel||!rel[0]||rel[0]=='/'||rel[0]=='\\') return 0;
    if(rel[1]==':') return 0;
    return !strstr(rel,"..")&&!strchr(rel,'\\');
}
#ifdef AC4_IOS_SHIM
static pthread_mutex_t save_append_lock = {{0}};
#else
static pthread_mutex_t save_append_lock = PTHREAD_MUTEX_INITIALIZER;
#endif
int ac4_k32_save_append(const char*rel,const char*text){
    if(!save_rel_ok(rel)||!text||!G.save_root[0]) return 0;
    char host[1024]; snprintf(host,sizeof host,"%s/%s",G.save_root,rel);
    char tmp[1024]; snprintf(tmp,sizeof tmp,"%s",host); make_parents(tmp);
    /* Round28: concurrent persist calls (achievement + save
     * metadata threads) could interleave partial lines; and
     * the profile grew unbounded (Startup reads only 8KB, so
     * past that the loaded-line census silently undercounted).
     * Serialize appends; rotate at 256KB to <rel>.1. */
    pthread_mutex_lock(&save_append_lock);
    { struct stat st;
      if(stat(host,&st)==0&&st.st_size>(256ll<<10)){
          char rot[1100]; snprintf(rot,sizeof rot,"%s.1",host);
          if(rename(host,rot)==0) IO28(save_rotate); } }
    FILE*f=fopen(host,"ab");
    if(!f){ pthread_mutex_unlock(&save_append_lock); return 0; }
    size_t n=strlen(text); int ok=fwrite(text,1,n,f)==n;
    if(fflush(f)!=0) ok=0;
    if(fsync(fileno(f))!=0) ok=0;
    if(fclose(f)!=0) ok=0;
    pthread_mutex_unlock(&save_append_lock);
    return ok;
}
int ac4_k32_save_read(const char*rel,char*buf,int cap){
    if(!save_rel_ok(rel)||!buf||cap<=1||!G.save_root[0]) return -1;
    char host[1024];
    if(!resolve_ci(G.save_root,rel,host,sizeof host)) return -1;
    FILE*f=fopen(host,"rb"); if(!f) return -1;
    size_t n=fread(buf,1,(size_t)cap-1,f); fclose(f);
    buf[n]=0; return (int)n;
}

/* Phase115 binary save helpers (Uplay SAVE_* shim). */
int ac4_k32_save_file_size(const char*rel){
    if(!save_rel_ok(rel)||!G.save_root[0]) return -1;
    char host[1024];
    if(!resolve_ci(G.save_root,rel,host,sizeof host)) return -1;
    struct stat st; if(stat(host,&st)!=0) return -1;
    return (int)st.st_size; }
int ac4_k32_save_read_bin(const char*rel,void*buf,int cap,int off){
    if(!save_rel_ok(rel)||!buf||cap<0||off<0||!G.save_root[0]) return -1;
    char host[1024];
    if(!resolve_ci(G.save_root,rel,host,sizeof host)) return -1;
    FILE*f=fopen(host,"rb"); if(!f) return -1;
    if(fseek(f,off,SEEK_SET)!=0){ fclose(f); return -1; }
    size_t n=fread(buf,1,(size_t)cap,f); fclose(f);
    return (int)n; }
int ac4_k32_save_write_bin(const char*rel,const void*buf,int n,int off,int trunc){
    if(!save_rel_ok(rel)||!buf||n<0||off<0||!G.save_root[0]) return 0;
    char host[1024]; snprintf(host,sizeof host,"%s/%s",G.save_root,rel);
    char tmp[1024]; snprintf(tmp,sizeof tmp,"%s",host); make_parents(tmp);
    FILE*f=fopen(host,trunc?"wb":"r+b");
    if(!f) f=fopen(host,"wb");
    if(!f) return 0;
    int ok=fseek(f,off,SEEK_SET)==0&&fwrite(buf,1,(size_t)n,f)==(size_t)n;
    if(fflush(f)!=0) ok=0;
    if(fsync(fileno(f))!=0) ok=0;
    if(fclose(f)!=0) ok=0;
    return ok; }
int ac4_k32_save_remove_file(const char*rel){
    if(!save_rel_ok(rel)||!G.save_root[0]) return 0;
    char host[1024];
    if(!resolve_ci(G.save_root,rel,host,sizeof host)) return 0;
    return remove(host)==0; }
void ac4_k32_CreateFileA(Cpu*c){
    char path[1024];
    if(guest_str(c,arg(c,0),path,sizeof path)<0){ set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,INVALID_HANDLE_VALUE,7); return; }
    ret_stdcall(c,create_file_common(c,path,arg(c,1),arg(c,2),arg(c,4),arg(c,5)),7);
}
void ac4_k32_CreateFileW(Cpu*c){
    char path[1024];
    if(guest_wstr(c,arg(c,0),path,sizeof path)<0){ set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,INVALID_HANDLE_VALUE,7); return; }
    ret_stdcall(c,create_file_common(c,path,arg(c,1),arg(c,2),arg(c,4),arg(c,5)),7);
}

/* ---- overlapped I/O (phase 8) ----
 * Boot deadlock evidence: async forge ReadFile (overlapped, bytes-out
 * NULL) never completed from the game's viewpoint because ReadFile
 * ignored the OVERLAPPED offset and never signaled hEvent / set
 * Internal+InternalHigh; the streaming worker then waited forever on
 * its completion event while main waited on the job event. We do the
 * I/O synchronously (correct data at the requested offset), then
 * publish completion exactly as Win32 does: Internal=STATUS_SUCCESS
 * (or ERROR_HANDLE_EOF), InternalHigh=bytes transferred, hEvent set.
 * A file lock serializes seek+transfer on shared FILE* handles. */
#ifdef AC4_IOS_SHIM
static pthread_mutex_t ac4_file_lock = {{0}};
#else
static pthread_mutex_t ac4_file_lock = PTHREAD_MUTEX_INITIALIZER;
#endif
/* Phase93 round6 pin protocol: ac4_file_lock now only guards
 * handle lookup/pin/close bookkeeping (brief); seek+transfer
 * runs under the per-handle flock, so forge streaming, Wwise
 * .pck reads and a save fsync on different handles proceed in
 * parallel instead of serializing on one global lock held for
 * the whole fread/fwrite/fsync. Same-handle order is exact
 * prior semantics. Close marks closing + drops the owner ref;
 * the flock is destroyed by whoever drops the last ref, and a
 * pinned slot (refs>0) is never reused by handle_new. */
static Handle*file_pin(uint32_t h,char*dirpath,int dir_cap){
    pthread_mutex_lock(&ac4_file_lock);
    Handle*hd=handle_get(h);
    if(!hd||hd->type!=H_FILE||(!hd->f&&!hd->is_dir)||!hd->flock||hd->closing){
        pthread_mutex_unlock(&ac4_file_lock); return NULL; }
    hd->refs++;
    if(dirpath) snprintf(dirpath,(size_t)dir_cap,"%s",hd->dirpath);
    pthread_mutex_unlock(&ac4_file_lock);
    return hd;
}
static void file_unpin(Handle*hd){
    pthread_mutex_t*dead=NULL;
    pthread_mutex_lock(&ac4_file_lock);
    if(--hd->refs==0&&hd->closing){ dead=hd->flock; hd->flock=NULL; }
    pthread_mutex_unlock(&ac4_file_lock);
    if(dead){ pthread_mutex_destroy(dead); free(dead); }
}
/* Lock the handle flock (timed); 0 if closed under us. */
static int file_lock_handle(Handle*hd){
    uint64_t t0=mono_us();
    pthread_mutex_lock(hd->flock);
    io_add(&io_stats.lock_wait_us,mono_us()-t0);
    if(hd->closing){ pthread_mutex_unlock(hd->flock); return 0; }
    return 1;
}
/* Round28 byte-range locks (LockFile/Ex/UnlockFile were
 * unconditional TRUE: a save-slot lock protected nothing, and
 * UnlockFile of a never-locked range reported success).
 * In-memory table keyed by host path; conflicts are per-handle
 * as on NT (a second handle in this process still conflicts).
 * Close releases the handle's locks, as Win32 does. */
typedef struct { int used; uint32_t handle; char hostpath[1024];
                 uint64_t off,len; int exclusive; } FileLock;
static FileLock file_locks[256];
#ifdef AC4_IOS_SHIM
static pthread_mutex_t file_locks_lock = {{0}};
#else
static pthread_mutex_t file_locks_lock = PTHREAD_MUTEX_INITIALIZER;
#endif
static int file_lock_conflict(uint32_t h,const char*hostpath,
                              uint64_t off,uint64_t len,int exclusive){
    for(int i=0;i<256;i++){ FileLock*l=&file_locks[i];
        if(!l->used||strcmp(l->hostpath,hostpath)) continue;
        if(off>=l->off+l->len||l->off>=off+len) continue;
        if(exclusive||l->exclusive) return 1;
        if(l->handle==h) return 1; /* re-lock own range */
    }
    return 0;
}
static int file_lock_acquire(uint32_t h,const char*hostpath,
                             uint64_t off,uint64_t len,int exclusive){
    pthread_mutex_lock(&file_locks_lock);
    int ok=0;
    if(!file_lock_conflict(h,hostpath,off,len,exclusive)){
        for(int i=0;i<256;i++) if(!file_locks[i].used){
            FileLock*l=&file_locks[i]; l->used=1; l->handle=h;
            snprintf(l->hostpath,sizeof l->hostpath,"%s",hostpath);
            l->off=off; l->len=len; l->exclusive=exclusive; ok=1; break; }
    }
    pthread_mutex_unlock(&file_locks_lock);
    return ok;
}
static int file_lock_release(uint32_t h,uint64_t off,uint64_t len){
    pthread_mutex_lock(&file_locks_lock);
    int ok=0;
    for(int i=0;i<256;i++){ FileLock*l=&file_locks[i];
        if(l->used&&l->handle==h&&l->off==off&&l->len==len){
            l->used=0; ok=1; break; } }
    pthread_mutex_unlock(&file_locks_lock);
    return ok;
}
static void file_locks_release_handle(uint32_t h){
    pthread_mutex_lock(&file_locks_lock);
    for(int i=0;i<256;i++)
        if(file_locks[i].used&&file_locks[i].handle==h)
            file_locks[i].used=0;
    pthread_mutex_unlock(&file_locks_lock);
}
static int io_is_save_path(const char*path){
    return path&&(strstr(path,".sav")||strstr(path,".SAV")); }
/* Round11 streaming census: guest-internal forge hash/LZO/cache
 * are lifted code, not host -- read-size histogram + forge/pck
 * split is what the host can prove (index reads vs chunk reads,
 * Wwise .pck share) before any prefetch/queue change. */
static void io_read_hist(const char*path,uint32_t req,uint32_t n){
    io_add(req<=4096?&io_stats.read_hist_4k:
           req<=65536?&io_stats.read_hist_64k:
           req<=262144?&io_stats.read_hist_256k:
           &io_stats.read_hist_big,1);
    if(path&&ci_contains(path,".pck")){ io_add(&io_stats.pck_read_calls,1);
        io_add(&io_stats.pck_read_bytes,n); }
    if(path&&ci_contains(path,".bnk")) io_add(&io_stats.bnk_read_bytes,n);
    if(path&&ci_contains(path,"dlc_")) io_add(&io_stats.dlc_read_bytes,n); }
/* Phase 29 texcorr helpers (see kernel32.h). */
int ac4_texcorr_on(void){ static int v=-1;
    if(v<0){ const char*e=getenv("AC4_TRACE_TEXCORR");
        v=(e&&e[0]&&!(e[0]=='0'&&!e[1]))?1:0; } return v; }
unsigned long long ac4_texcorr_seq(void){
    static unsigned long long seq;
    return __atomic_fetch_add(&seq,1,__ATOMIC_RELAXED); }
uint64_t ac4_texcorr_fnv64(Cpu*c,uint32_t va,uint32_t len){
    uint64_t h=1469598103934665603ull;
    if(!guest_ok(c,va,len)) return 0;
    for(uint32_t i=0;i<len;i++){ h^=c->mem[va+i]; h*=1099511628211ull; }
    return h; }
static int texcorr_is_forge(const char*path){
    if(!path) return 0; size_t n=strlen(path);
    if(n<6) return 0; const char*e=path+n-6;
    return (e[0]=='.'&&(e[1]=='f'||e[1]=='F')&&(e[2]=='o'||e[2]=='O')
        &&(e[3]=='r'||e[3]=='R')&&(e[4]=='g'||e[4]=='G')
        &&(e[5]=='e'||e[5]=='E')); }
static void texcorr_log_read(Cpu*c,uint32_t h,const char*file,int64_t off,
        uint32_t req,uint32_t bytes,uint32_t buf){
    if(!ac4_texcorr_on()||!texcorr_is_forge(file)) return;
    char head[33]; int hn=bytes<16?(int)bytes:16;
    for(int i=0;i<hn;i++) snprintf(head+i*2,3,"%02x",c->mem[buf+i]);
    head[hn*2]=0;
    fprintf(stderr,"[texcorr] read seq=%llu tid=%u h=0x%x file=%s "
        "off=0x%llx req=%u bytes=%u buf=0x%x fnv=%016llx head=%s\n",
        ac4_texcorr_seq(),ac4_teb_r32(c,0x24),h,file,
        (unsigned long long)off,req,bytes,buf,
        (unsigned long long)ac4_texcorr_fnv64(c,buf,bytes),head); }
/* Phase 58 crash guard: overlapped completion logging was one
 * unbuffered stderr line per 256KB forge chunk (+2 per
 * GetOverlappedResult) -- thousands of lines, file IO on the
 * streaming path. Sample: first 20, then every 1000th; errors
 * always. AC4_OVERLAPPED_LOG=1 restores full logging. */
/* Phase 68: return the sample sequence (k) when logging, -1 when
 * sampled out, so a device tail line names its exact position in
 * the streaming sequence (0.66 last line was the k=2000 sampled
 * GetOverlappedResult, not the last guest call). Same sampling
 * points as before: first 20, then every 1000th; errors/verbose
 * always (seq still counted). */
static long overlapped_log_sample(int is_err){
    static unsigned n; static int verbose=-1;
    if(verbose<0){ const char*e=getenv("AC4_OVERLAPPED_LOG");
        verbose=(e&&e[0]&&e[0]!='0')?1:0; }
    unsigned k=__atomic_fetch_add(&n,1,__ATOMIC_RELAXED);
    if(verbose||is_err||k<20||k%1000==0) return (long)k;
    return -1; }
/* Seek with bounds: offset past EOF is EOF (0 bytes), never a
 * wild fseek; negative/huge guest offsets are rejected. Returns
 * position or -1 on seek failure (caller treats as EOF/error). */
static int64_t overlapped_seek(FILE*f,int64_t off){
    if(off<0) return -1;
    if(fseeko(f,(off_t)off,SEEK_SET)!=0) return -1;
    return off; }
static void overlapped_complete(Cpu*c,uint32_t ov,uint32_t bytes,uint32_t err,const char*file,int64_t off){
    if(!ov || !guest_ok(c,ov,20)) return;
    /* Round28: every error used to publish STATUS_END_OF_FILE,
     * so a write failure looked like EOF to GetOverlappedResult
     * and to guest code polling Internal. Map by Win32 error. */
    uint32_t status=!err?0u:err==38?0xc0000011u: /* END_OF_FILE */
        err==5?0xc0000022u:0xc0000001u; /* ACCESS_DENIED/UNSUCCESSFUL */
    mem_w32(c,ov+0,status); /* Internal */
    mem_w32(c,ov+4,bytes);              /* InternalHigh */
    uint32_t hev=mem_r32(c,ov+16);
    { long seq=overlapped_log_sample(err!=0);
      if(seq>=0)
        fprintf(stderr,"AC4 overlapped complete seq=%ld ov=0x%x bytes=%u err=%u hEvent=0x%x file=%s off=0x%llx tid=%u\n",
            seq,ov,bytes,err,hev,file?file:"?",(unsigned long long)off,
            ac4_teb_r32(c,0x24)); }
    if(hev){ Handle*hd=handle_get(hev);
        if(hd && hd->type==H_EVENT){ glock(); hd->signaled=1;
            wait_broadcast_locked(); gunlock(); } }
}
/* Round28 overlapped validation: a non-NULL but unreadable
 * OVERLAPPED, or an offset with the sign bit set, used to fall
 * back to a current-position transfer and report success --
 * archive bytes from the wrong offset with no error. Fail
 * INVALID_PARAMETER instead. Returns offset or -1 (no ov);
 * *bad=1 on invalid ov. */
static int64_t overlapped_offset_checked(Cpu*c,uint32_t ov,int*bad){
    *bad=0;
    if(!ov) return -1;
    if(!guest_ok(c,ov,20)){ *bad=1; return -1; }
    uint64_t u=((uint64_t)mem_r32(c,ov+12)<<32)|mem_r32(c,ov+8);
    if(u>0x7fffffffffffffffull){ *bad=1; return -1; }
    return (int64_t)u;
}
void ac4_k32_ReadFile(Cpu*c){
    uint32_t h=arg(c,0), buf=arg(c,1), count=arg(c,2), outp=arg(c,3);
    if(guest_ok(c,outp,4)) mem_w32(c,outp,0);
    if(h==STD_IN_HANDLE){
        /* phase271: see below; stdin EOF path too. */
        if(outp&&!guest_ok(c,outp,4)){
            set_err(c,ERR_INVALID_PARAMETER);
            ret_stdcall(c,0,5); return; }
        ret_stdcall(c,1,5); return; } /* no stdin: EOF */
    if(count && !guest_ok(c,buf,count)){ set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,5); return; }
    /* Phase68 use-after-close guard, round6 per-handle: pin
     * under the brief global lock, transfer under this
     * handle's flock only (parallel across handles). */
    char dirpath[1024];
    Handle*hd=file_pin(h,dirpath,sizeof dirpath);
    if(!hd){ set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0,5); return; }
    if(!file_lock_handle(hd)){ file_unpin(hd);
        set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0,5); return; }
    uint32_t ov=arg(c,4); int ov_bad=0;
    int64_t off=overlapped_offset_checked(c,ov,&ov_bad);
    /* Round28: dir handle / no-read-access / bad OVERLAPPED
     * fail instead of transferring (old code read through a
     * write-only r+b stream and from the wrong offset). */
    if(hd->is_dir||!acc_can_read(hd->access)||ov_bad){
        if(ov_bad) IO28(ov_bad); else IO28(read_denied);
        pthread_mutex_unlock(hd->flock); file_unpin(hd);
        set_err(c,ov_bad?ERR_INVALID_PARAMETER:ERR_ACCESS_DENIED);
        ret_stdcall(c,0,5); return; }
    /* phase271: ac4_metal_bytes_read_ok inlined; was
     * silently skipping a non-NULL unreadable
     * lpNumberOfBytesRead, then transferring and
     * returning TRUE, so the caller never learned how
     * many bytes were read (file pointer still moved).
     * NULL and readable outs exact prior; non-NULL
     * unreadable now FALSE/87 before any transfer.
     * Checked after bad-buffer/handle/dir/access/ov
     * errors so those stay exact. */
    if(outp&&!guest_ok(c,outp,4)){
        pthread_mutex_unlock(hd->flock); file_unpin(hd);
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,5); return; }
    if(!ov&&(hd->flags&FLG_OVERLAPPED)) IO28(ov_no_ov_on_ov_handle);
    uint64_t t0=mono_us();
    size_t n; int seek_ok=1;
    /* Round28: an overlapped transfer does not move the file
     * pointer (forge handle is OVERLAPPED|NO_BUFFERING|
     * RANDOM_ACCESS, phase8). Old seek+fread left the pointer
     * at off+n, corrupting any later current-position read or
     * FILE_CURRENT seek on the same handle. Restore it. */
    int64_t saved_pos=ov?(int64_t)ftello(hd->f):-1;
    if(off>=0&&overlapped_seek(hd->f,off)<0) seek_ok=0;
    int64_t pos_before=off>=0?off:(int64_t)ftello(hd->f);
    n=(count&&seek_ok)?fread(c->mem+buf,1,count,hd->f):0;
    int read_err=(n<count&&count&&ferror(hd->f))?1:0;
    if(ov&&saved_pos>=0&&fseeko(hd->f,(off_t)saved_pos,SEEK_SET)==0)
        IO28(ov_pos_restored);
    hd->bytes_read+=n;
    w36_io(dirpath,0,pos_before,(uint32_t)n);
    texcorr_log_read(c,h,dirpath,pos_before,count,(uint32_t)n,buf);
    uint64_t dt=mono_us()-t0;
    pthread_mutex_unlock(hd->flock);
    file_unpin(hd);
    io_add(&io_stats.read_calls,1); io_add(&io_stats.read_bytes,n);
    io_add(&io_stats.read_us,dt); io_max(&io_stats.read_max_us,dt);
    if(texcorr_is_forge(dirpath)){
        io_add(&io_stats.forge_read_calls,1);
        io_add(&io_stats.forge_read_bytes,n);
        io_add(&io_stats.forge_read_us,dt); }
    io_read_hist(dirpath,count,(uint32_t)n);
    if(guest_ok(c,outp,4)) mem_w32(c,outp,(uint32_t)n);
    /* Round28 partial-EOF: a read that returns some bytes then
     * hits EOF succeeds with n<count on Win32; only a read
     * starting at/past EOF is ERROR_HANDLE_EOF. Old code
     * published EOF for every short read, so the last archive
     * chunk/index read looked like a failed transfer to
     * GetOverlappedResult and Internal pollers. */
    uint32_t oerr=0;
    if(ov){ IO28(ov_read);
        if(read_err) oerr=5;
        else if(count&&n==0){ oerr=38; IO28(ov_eof); }
        else if(n<count) IO28(ov_partial_eof);
        overlapped_complete(c,ov,(uint32_t)n,oerr,dirpath,off); }
    if(read_err) set_err(c,ERR_ACCESS_DENIED);
    ret_stdcall(c,read_err?0:1,5); /* EOF is success with 0 bytes */
}
void ac4_k32_WriteFile(Cpu*c){
    uint32_t h=arg(c,0), buf=arg(c,1), count=arg(c,2), outp=arg(c,3);
    if(guest_ok(c,outp,4)) mem_w32(c,outp,0);
    if(count && !guest_ok(c,buf,count)){ set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,5); return; }
    if(h==STD_OUT_HANDLE || h==STD_ERR_HANDLE){
        /* phase272: stdout/stderr path too, see below. */
        if(outp&&!guest_ok(c,outp,4)){
            set_err(c,ERR_INVALID_PARAMETER);
            ret_stdcall(c,0,5); return; }
        fwrite(c->mem+buf,1,count,h==STD_OUT_HANDLE?stdout:stderr);
        if(guest_ok(c,outp,4)) mem_w32(c,outp,count);
        ret_stdcall(c,1,5); return; }
    char dirpath[1024];
    Handle*hd=file_pin(h,dirpath,sizeof dirpath);
    if(!hd){ set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0,5); return; }
    if(!file_lock_handle(hd)){ file_unpin(hd);
        set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0,5); return; }
    uint32_t ov=arg(c,4); int ov_bad=0;
    int64_t off=overlapped_offset_checked(c,ov,&ov_bad);
    if(hd->is_dir||!acc_can_write(hd->access)||ov_bad){
        if(ov_bad) IO28(ov_bad); else IO28(write_denied);
        pthread_mutex_unlock(hd->flock); file_unpin(hd);
        set_err(c,ov_bad?ERR_INVALID_PARAMETER:ERR_ACCESS_DENIED);
        ret_stdcall(c,0,5); return; }
    /* phase272: ac4_metal_bytes_written_ok inlined;
     * was silently skipping non-NULL unreadable
     * lpNumberOfBytesWritten, then writing and
     * returning TRUE, caller never learned bytes
     * written (file pointer still moved). NULL and
     * readable exact prior; non-NULL unreadable now
     * FALSE/87 before any write. Checked after
     * bad-buffer/handle/dir/access/ov errors. */
    if(outp&&!guest_ok(c,outp,4)){
        pthread_mutex_unlock(hd->flock); file_unpin(hd);
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,5); return; }
    if(!ov&&(hd->flags&FLG_OVERLAPPED)) IO28(ov_no_ov_on_ov_handle);
    uint64_t t0=mono_us();
    size_t n; int seek_ok=1;
    int64_t saved_pos=ov?(int64_t)ftello(hd->f):-1;
    if(hd->append_only){
        /* FILE_APPEND_DATA: every write lands at EOF, the
         * OVERLAPPED offset is ignored (Win32). */
        if(fseeko(hd->f,0,SEEK_END)!=0) seek_ok=0;
        IO28(append_write);
    } else if(off>=0&&overlapped_seek(hd->f,off)<0) seek_ok=0;
    int64_t wpos=hd->append_only?(int64_t)ftello(hd->f)
                 :off>=0?off:(int64_t)ftello(hd->f);
    n=(count&&seek_ok)?fwrite(c->mem+buf,1,count,hd->f):0;
    if(n==count&&(hd->flags&FLG_WRITE_THROUGH)){
        fflush(hd->f); fsync(fileno(hd->f)); IO28(write_through); }
    if(ov&&saved_pos>=0&&fseeko(hd->f,(off_t)saved_pos,SEEK_SET)==0)
        IO28(ov_pos_restored);
    uint64_t dt=mono_us()-t0;
    pthread_mutex_unlock(hd->flock);
    file_unpin(hd);
    io_add(&io_stats.write_calls,1); io_add(&io_stats.write_bytes,n);
    io_add(&io_stats.write_us,dt); io_max(&io_stats.write_max_us,dt);
    if(io_is_save_path(dirpath)) io_add(&io_stats.save_write_bytes,n);
    w36_io(dirpath,1,wpos,(uint32_t)n);
    if(guest_ok(c,outp,4)) mem_w32(c,outp,(uint32_t)n);
    if(ov){ IO28(ov_write);
        overlapped_complete(c,ov,(uint32_t)n,n==count?0:5,dirpath,off); }
    if(n!=count) set_err(c,ERR_ACCESS_DENIED);
    ret_stdcall(c,n==count?1:0,5);
}
void ac4_k32_SetFilePointer(Cpu*c){
    uint32_t h=arg(c,0); int32_t dist=(int32_t)arg(c,1);
    uint32_t highp=arg(c,2), method=arg(c,3);
    Handle*hd=file_pin(h,NULL,0);
    if(!hd){ set_err(c,ERR_INVALID_HANDLE);
        ret_stdcall(c,0xffffffffu,4); return; }
    if(!file_lock_handle(hd)){ file_unpin(hd);
        set_err(c,ERR_INVALID_HANDLE);
        ret_stdcall(c,0xffffffffu,4); return; }
    int64_t off=dist;
    if(guest_ok(c,highp,4)) off=((int64_t)(int32_t)mem_r32(c,highp)<<32)|(uint32_t)dist;
    int whence=method==0?SEEK_SET:method==1?SEEK_CUR:method==2?SEEK_END:-1;
    /* Round28: fseeko/ftello (forge offsets past 2GB are exact
     * on every host, not just LP64) and ERROR_NEGATIVE_SEEK
     * (131) for a result before byte 0, not INVALID_PARAMETER. */
    if(hd->is_dir||whence<0){
        pthread_mutex_unlock(hd->flock); file_unpin(hd);
        set_err(c,hd->is_dir?ERR_ACCESS_DENIED:ERR_INVALID_PARAMETER);
        ret_stdcall(c,0xffffffffu,4); return; }
    /* phase266: ac4_metal_file_pointer_high_ok inlined;
     * was silently ignoring a non-NULL unreadable
     * lpDistanceToMoveHigh, seeking with the low dword
     * only and returning ERROR_SUCCESS without writing
     * the high position. NULL and readable in/outs exact
     * prior; non-NULL unreadable now
     * INVALID_SET_FILE_POINTER/87 before any seek.
     * Checked after bad-handle (6), dir (5) and bad
     * method (87) so those errors stay exact. */
    if(highp&&!guest_ok(c,highp,4)){
        pthread_mutex_unlock(hd->flock); file_unpin(hd);
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0xffffffffu,4); return; }
    if(fseeko(hd->f,(off_t)off,whence)!=0){
        int neg=(whence==SEEK_SET&&off<0)||host_errno()==22;
        if(neg) IO28(neg_seek);
        pthread_mutex_unlock(hd->flock); file_unpin(hd);
        set_err(c,neg?131:ERR_INVALID_PARAMETER);
        ret_stdcall(c,0xffffffffu,4); return; }
    int64_t pos=(int64_t)ftello(hd->f);
    pthread_mutex_unlock(hd->flock); file_unpin(hd);
    if(guest_ok(c,highp,4)) mem_w32(c,highp,(uint32_t)((uint64_t)pos>>32));
    set_err(c,ERR_SUCCESS);
    ret_stdcall(c,(uint32_t)pos,4);
}
static int64_t file_size_of(FILE*f){
    /* Round28: fstat, not seek-to-END-and-back. The seek
     * discarded the 256KB stdio buffer on a streaming forge
     * handle, so a mid-stream GetFileSize forced the next
     * index/chunk read to refill from disk. */
    if(!f) return -1;
    struct stat st;
    if(fstat(fileno(f),&st)!=0) return -1;
    return (int64_t)st.st_size;
}
void ac4_k32_GetFileSize(Cpu*c){
    uint32_t highp=arg(c,1);
    Handle*hd=file_pin(arg(c,0),NULL,0);
    if(!hd){ set_err(c,ERR_INVALID_HANDLE);
        ret_stdcall(c,0xffffffffu,2); return; }
    if(!file_lock_handle(hd)){ file_unpin(hd);
        set_err(c,ERR_INVALID_HANDLE);
        ret_stdcall(c,0xffffffffu,2); return; }
    if(hd->f&&acc_can_write(hd->access)) fflush(hd->f);
    int64_t sz=file_size_of(hd->f);
    pthread_mutex_unlock(hd->flock); file_unpin(hd);
    if(sz<0){ set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0xffffffffu,2); return; }
    /* phase265: ac4_metal_file_size_high_ok inlined; was
     * silently skipping a non-NULL unreadable
     * lpFileSizeHigh, then returning the low size with
     * ERROR_SUCCESS. NULL and readable outs exact prior;
     * non-NULL unreadable now INVALID_FILE_SIZE/87.
     * Checked after bad-handle (6) and size failure (87)
     * so those errors stay exact; nothing written. */
    if(highp&&!guest_ok(c,highp,4)){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0xffffffffu,2); return; }
    if(guest_ok(c,highp,4)) mem_w32(c,highp,(uint32_t)((uint64_t)sz>>32));
    set_err(c,ERR_SUCCESS);
    ret_stdcall(c,(uint32_t)sz,2);
}
void ac4_k32_GetFileSizeEx(Cpu*c){
    uint32_t outp=arg(c,1);
    Handle*hd=file_pin(arg(c,0),NULL,0);
    /* phase259: ac4_metal_file_size_ex_error inlined;
     * was ERROR_INVALID_HANDLE for a valid handle with
     * an unreadable out pointer too. Bad handle exact
     * prior (6, first), bad out alone now 87, nothing
     * written either way; valid calls exact prior. */
    if(!hd || !guest_ok(c,outp,8)){ if(hd) file_unpin(hd);
        set_err(c,hd?ERR_INVALID_PARAMETER:ERR_INVALID_HANDLE);
        ret_stdcall(c,0,2); return; }
    if(!file_lock_handle(hd)){ file_unpin(hd);
        set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0,2); return; }
    if(hd->f&&acc_can_write(hd->access)) fflush(hd->f);
    int64_t sz=file_size_of(hd->f);
    pthread_mutex_unlock(hd->flock); file_unpin(hd);
    if(sz<0){ set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,2); return; }
    mem_w64(c,outp,(uint64_t)sz); ret_stdcall(c,1,2);
}
void ac4_k32_CloseHandle(Cpu*c){
    uint32_t h=arg(c,0);
    if(h==STD_IN_HANDLE||h==STD_OUT_HANDLE||h==STD_ERR_HANDLE
       || h==0xffffffffu /* GetCurrentProcess pseudo */ || h==0xfffffffeu){
        ret_stdcall(c,1,1); return; } /* pseudo/std: no-op (documented) */
    /* Round6: file handles close via pin protocol (closing +
     * owner-ref drop; in-flight transfers on this handle finish
     * or abort, other handles never block). Other handle types
     * keep the exact prior file->global order. */
    pthread_mutex_lock(&ac4_file_lock);
    Handle*hd=handle_get(h);
    if(hd&&hd->type==H_FILE&&(hd->f||hd->is_dir)&&hd->flock){
        char dirpath[1024],hostpath[1024];
        snprintf(dirpath,sizeof dirpath,"%s",hd->dirpath);
        snprintf(hostpath,sizeof hostpath,"%s",hd->hostpath);
        uint64_t br=hd->bytes_read;
        uint32_t flags=hd->flags;
        hd->type=H_FREE; hd->closing=1;
        pthread_mutex_unlock(&ac4_file_lock);
        if(strstr(dirpath,".forge")||log_sample(5,40,50))
            fprintf(stderr,"AC4 file close %s bytes_read=%llu\n",
                    dirpath,(unsigned long long)br);
        pthread_mutex_lock(hd->flock);
        if(hd->f) fclose(hd->f); hd->f=NULL;
        pthread_mutex_unlock(hd->flock);
        file_locks_release_handle(h);
        /* Round28 FILE_FLAG_DELETE_ON_CLOSE: only ever under
         * save_root (hostpath check), bundle never deleted. */
        if((flags&FLG_DELETE_ON_CLOSE)&&hostpath[0]&&
           !strncmp(hostpath,G.save_root,strlen(G.save_root))){
            if(remove(hostpath)==0) IO28(delete_on_close); }
        file_unpin(hd); /* owner ref */
        ret_stdcall(c,1,1); return;
    }
    glock(); uint32_t ok=0;
    { static int te=-1; if(te<0) te=getenv("AC4_TRACE_EVENTS")?1:0;
      if(te&&hd&&hd->type==H_EVENT) fprintf(stderr,"[ev18] close-event h=%x ret=%x\n",
        h,mem_r32(c,c->esp)); }
    if(hd){ if(hd->type==H_FIND && hd->d) closedir(hd->d); free(hd->find_list); hd->find_list=NULL;
            hd->type=H_FREE; hd->f=NULL; hd->d=NULL; ok=1; }
    gunlock();
    pthread_mutex_unlock(&ac4_file_lock);
    if(!ok) set_err(c,ERR_INVALID_HANDLE);
    ret_stdcall(c,ok,1);
}
void ac4_k32_GetFileType(Cpu*c){
    uint32_t h=arg(c,0); uint32_t t=0; /* FILE_TYPE_UNKNOWN */
    if(h==STD_IN_HANDLE||h==STD_OUT_HANDLE||h==STD_ERR_HANDLE) t=2; /* CHAR */
    else { pthread_mutex_lock(&ac4_file_lock);
           Handle*hd=handle_get(h);
           if(hd && hd->type==H_FILE) t=1; /* DISK */
           pthread_mutex_unlock(&ac4_file_lock); }
    if(!t) set_err(c,ERR_INVALID_HANDLE);
    ret_stdcall(c,t,1);
}
void ac4_k32_SetEndOfFile(Cpu*c){
    Handle*hd=file_pin(arg(c,0),NULL,0);
    if(!hd){ set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0,1); return; }
    if(!file_lock_handle(hd)){ file_unpin(hd);
        set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0,1); return; }
    if(hd->is_dir||!acc_can_write(hd->access)){
        pthread_mutex_unlock(hd->flock); file_unpin(hd);
        set_err(c,ERR_ACCESS_DENIED); ret_stdcall(c,0,1); return; }
    fflush(hd->f); int64_t pos=(int64_t)ftello(hd->f);
    int ok=ftruncate(fileno(hd->f),(off_t)pos)==0;
    pthread_mutex_unlock(hd->flock); file_unpin(hd);
    if(!ok) set_err(c,ERR_ACCESS_DENIED);
    ret_stdcall(c,ok?1:0,1);
}
void ac4_k32_FlushFileBuffers(Cpu*c){
    Handle*hd=file_pin(arg(c,0),NULL,0);
    if(!hd){ set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0,1); return; }
    if(!file_lock_handle(hd)){ file_unpin(hd);
        set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0,1); return; }
    if(hd->is_dir){
        pthread_mutex_unlock(hd->flock); file_unpin(hd);
        set_err(c,ERR_ACCESS_DENIED); ret_stdcall(c,0,1); return; }
    uint64_t t0=mono_us();
    fflush(hd->f); fsync(fileno(hd->f));
    uint64_t dt=mono_us()-t0;
    pthread_mutex_unlock(hd->flock); file_unpin(hd);
    io_add(&io_stats.flush_calls,1); io_add(&io_stats.flush_us,dt);
    ret_stdcall(c,1,1);
}
static uint32_t delete_file_common(Cpu*c,const char*guest){
    char rel[1024], host[1024]; normalize_rel(guest,rel,sizeof rel);
    w36_event("delete",rel,NULL);
    if(!resolve_ci(G.save_root,rel,host,sizeof host)){
        /* bundle files are never deleted */
        set_err(c,resolve_ci(G.game_root,rel,host,sizeof host)
                  ?ERR_ACCESS_DENIED:ERR_FILE_NOT_FOUND);
        return 0; }
    if(is_dir_path(host)){ set_err(c,ERR_ACCESS_DENIED); return 0; }
    if(remove(host)!=0){ set_err(c,ERR_ACCESS_DENIED); return 0; }
    return 1;
}
void ac4_k32_DeleteFileA(Cpu*c){ char p[1024];
    if(guest_str(c,arg(c,0),p,sizeof p)<0){ set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,1); return; }
    ret_stdcall(c,delete_file_common(c,p),1); }
void ac4_k32_DeleteFileW(Cpu*c){ char p[1024];
    if(guest_wstr(c,arg(c,0),p,sizeof p)<0){ set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,1); return; }
    ret_stdcall(c,delete_file_common(c,p),1); }
/* Phase 16 track B: AC4_TRACE_PROBES=1 logs profile/save existence
 * probes (GetFileAttributes/FindFirstFile) that CreateFile logging
 * cannot see. Logging only; answers unchanged. */
static void probe_log(Cpu*c,const char*what,const char*path,uint32_t ret){
    static int on=-1; if(on<0) on=getenv("AC4_TRACE_PROBES")?1:0;
    if(on) fprintf(stderr,"[probe16] %s %s caller=%x -> %x\n",
                   what,path,mem_r32(c,c->esp),ret);
}
static uint32_t file_attrs_common(Cpu*c,const char*guest){
    char rel[1024], host[1024]; normalize_rel(guest,rel,sizeof rel);
    W22(attrs);
    if(!rel[0]) return 0x10; /* root directory */
    if(!resolve_read(rel,host,sizeof host)){
        /* Win32: missing parent component = PATH_NOT_FOUND (3),
         * missing final component = FILE_NOT_FOUND (2). */
        char parent[1024]; snprintf(parent,sizeof parent,"%s",rel);
        char*slash=strrchr(parent,'/');
        int pathnf=0;
        if(slash){ *slash=0;
            pathnf=!resolve_read(parent,host,sizeof host); }
        if(pathnf) W22(attrs_pathnf);
        set_err(c,pathnf?ERR_PATH_NOT_FOUND:ERR_FILE_NOT_FOUND);
        return 0xffffffffu; }
    return is_dir_path(host)?0x10u:0x80u; /* DIRECTORY / NORMAL */
}
void ac4_k32_GetFileAttributesA(Cpu*c){ char p[1024];
    if(guest_str(c,arg(c,0),p,sizeof p)<0){ set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0xffffffffu,1); return; }
    uint32_t r=file_attrs_common(c,p); probe_log(c,"GetFileAttributesA",p,r);
    ret_stdcall(c,r,1); }
void ac4_k32_GetFileAttributesW(Cpu*c){ char p[1024];
    if(guest_wstr(c,arg(c,0),p,sizeof p)<0){ set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0xffffffffu,1); return; }
    uint32_t r=file_attrs_common(c,p); probe_log(c,"GetFileAttributesW",p,r);
    ret_stdcall(c,r,1); }

/* FindFirst/Next: wildcard * and ? on the LAST component only
 * (Win32 semantics: a wildcard directory component such as
 * dlc_*\*.forge is PATH_NOT_FOUND on Windows too -- the guest
 * enumerates dlc_* dirs first, then <dir>\*.forge; round15
 * counts the rejected shape instead of inventing a merged
 * result whose filenames would lose their directory).
 * Round15 fix: listing is a merged save+game snapshot
 * (save first, case-insensitive dedup, save shadows game --
 * same precedence as resolve_read). Before, root listed game
 * only (save files invisible to enumeration) and a save subdir
 * shadowed the whole game subdir. Timestamps zero (documented;
 * sizes/attrs real, from the entry's own directory). */
static int wild_match(const char*pat,const char*name){
    /* Round22 DOS semantics: *.* matches extensionless names,
     * *. matches only extensionless (plain glob gets both wrong). */
    if(!strcmp(pat,"*.*")){ W22(find_dos); return 1; }
    if(!strcmp(pat,"*.")){ W22(find_dos); return !strchr(name,'.'); }
    while(*pat){ char pc=*pat++;
        if(pc=='*'){ if(!*pat) return 1;
            for(const char*n=name;;n++){ if(wild_match(pat,n)) return 1; if(!*n) return 0; } }
        if(!*name) return 0;
        char nc=*name++;
        if(pc>='A'&&pc<='Z')pc+=32; if(nc>='A'&&nc<='Z')nc+=32;
        if(pc!='?' && pc!=nc) return 0; }
    return *name==0;
}
static void fill_find_data(Cpu*c,uint32_t buf,const char*dirpath,const char*name){
    if(!guest_ok(c,buf,318)) return;
    memset(c->mem+buf,0,318);
    char full[1024]; snprintf(full,sizeof full,"%s/%s",dirpath,name);
    /* Round28: one stat for dir/size/times. Old code opendir'd
     * (is_dir_path), fopen'd every enumerated forge file to
     * seek-size it, then stat'd again for times -- enumeration
     * of the archive directory opened every archive. */
    struct stat fst; int have_stat=stat(full,&fst)==0;
    int dir=have_stat?is_dir_path(full):0;
    uint64_t sz=(have_stat&&!dir&&fst.st_size>0)?(uint64_t)fst.st_size:0;
    mem_w32(c,buf+0,dir?0x10u:0x80u);
    { uint64_t cr=0,ac=0,wr=0;
      if(stat_times(full,&cr,&ac,&wr)){
        mem_w64(c,buf+4,cr); mem_w64(c,buf+12,ac); mem_w64(c,buf+20,wr); } }
    mem_w32(c,buf+28,(uint32_t)(sz>>32));
    mem_w32(c,buf+32,(uint32_t)sz);
    guest_put_str(c,buf+44,name,260);
}
static int find_next_entry(Cpu*c,Handle*hd,uint32_t buf){
    if(hd->find_list){
        if(hd->find_idx>=hd->find_n) return 0;
        FindEntry*e=&hd->find_list[hd->find_idx++];
        fill_find_data(c,buf,e->dir,e->name); return 1; }
    struct dirent*de;
    while(hd->d&&(de=readdir(hd->d))){
        if(!strcmp(de->d_name,".")||!strcmp(de->d_name,"..")) continue;
        if(!wild_match(hd->pattern,de->d_name)) continue;
        fill_find_data(c,buf,hd->dirpath,de->d_name); return 1; }
    return 0;
}
#define FIND_SNAPSHOT_CAP 4096
static unsigned find_name_hash(const char*name){
    unsigned h=2166136261u;
    for(const unsigned char*p=(const unsigned char*)name;*p;p++){
        unsigned ch=*p; if(ch>='A'&&ch<='Z') ch+=32;
        h=(h^ch)*16777619u; }
    return h;
}
static int find_collect(FindEntry**list,int*n,int*cap,const char*dirpath,
                        const char*pattern,int is_save){
    DIR*d=opendir(dirpath); if(!d) return 0;
    /* Round28: ci hash dedup (was O(n^2) ci_eq over the merged
     * snapshot; root enumeration is hundreds of forge/DLC/save
     * names). Table rebuilt per collect from the existing list,
     * insertion order unchanged (save first, dedup shadow). */
    enum { FH_SIZE=8192 };
    int*fh=malloc(FH_SIZE*sizeof(int));
    if(!fh){ closedir(d); return 0; }
    for(int i=0;i<FH_SIZE;i++) fh[i]=-1;
    for(int i=0;i<*n;i++){
        unsigned h=find_name_hash((*list)[i].name)&(FH_SIZE-1);
        while(fh[h]>=0) h=(h+1)&(FH_SIZE-1);
        fh[h]=i; }
    int added=0; struct dirent*de;
    while((de=readdir(d))){
        if(!strcmp(de->d_name,".")||!strcmp(de->d_name,"..")) continue;
        if(!wild_match(pattern,de->d_name)) continue;
        int dup=0;
        { unsigned h=find_name_hash(de->d_name)&(FH_SIZE-1);
          while(fh[h]>=0){
              if(ci_eq((*list)[fh[h]].name,de->d_name)){ dup=1; break; }
              h=(h+1)&(FH_SIZE-1); } }
        if(dup){ io_add(&io_stats.find_deduped,1);
                 IO28(find_hash_dedup); continue; }
        if(*n>=FIND_SNAPSHOT_CAP) break;
        if(*n>=*cap){ int nc=*cap?*cap*2:64;
            FindEntry*nl=realloc(*list,(size_t)nc*sizeof(FindEntry));
            if(!nl) break; *list=nl; *cap=nc; }
        snprintf((*list)[*n].name,sizeof (*list)[*n].name,"%s",de->d_name);
        snprintf((*list)[*n].dir,sizeof (*list)[*n].dir,"%s",dirpath);
        { unsigned h=find_name_hash(de->d_name)&(8192-1);
          while(fh[h]>=0) h=(h+1)&(8192-1);
          fh[h]=*n; }
        (*n)++; added++;
        io_add(is_save?&io_stats.find_save_entries
                       :&io_stats.find_game_entries,1);
    }
    closedir(d); free(fh); return added;
}
void ac4_k32_FindFirstFileA(Cpu*c){
    char guest[1024], rel[1024];
    /* phase171: required WIN32_FIND_DATAA out must fit
     * guest (ac4_metal_find_data_ok, inlined via
     * guest_ok) or no handle is published. */
    if(!guest_ok(c,arg(c,1),318)){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,INVALID_HANDLE_VALUE,2); return; }
    if(guest_str(c,arg(c,0),guest,sizeof guest)<0){
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,INVALID_HANDLE_VALUE,2); return; }
    normalize_rel(guest,rel,sizeof rel);
    probe_log(c,"FindFirstFileA",rel,0);
    io_add(&io_stats.find_calls,1);
    char *slash=strrchr(rel,'/');
    const char*pattern=slash?slash+1:rel;
    char dirrel[1024]; snprintf(dirrel,sizeof dirrel,"%s",rel);
    if(slash) dirrel[slash-rel]=0; else dirrel[0]=0;
    if(strchr(dirrel,'*')||strchr(dirrel,'?')){
        io_add(&io_stats.find_wild_dir_rejected,1);
        fprintf(stderr,"AC4 FindFirstFileA wildcard directory %s "
                "(Win32 PATH_NOT_FOUND)\n",rel);
        set_err(c,ERR_PATH_NOT_FOUND);
        ret_stdcall(c,INVALID_HANDLE_VALUE,2); return; }
    const char*pat=pattern[0]?pattern:"*";
    FindEntry*list=NULL; int n=0,cap=0,any_dir=0;
    if(!dirrel[0]){
        any_dir=find_collect(&list,&n,&cap,G.save_root,pat,1)>=0;
        find_collect(&list,&n,&cap,G.game_root,pat,0);
        any_dir=1; /* roots always exist as directories */
    } else {
        char dirpath[1024];
        if(resolve_ci(G.save_root,dirrel,dirpath,sizeof dirpath)&&
           is_dir_path(dirpath)){ any_dir=1;
            find_collect(&list,&n,&cap,dirpath,pat,1); }
        if(resolve_ci(G.game_root,dirrel,dirpath,sizeof dirpath)&&
           is_dir_path(dirpath)){ any_dir=1;
            find_collect(&list,&n,&cap,dirpath,pat,0); }
        if(!any_dir&&resolve_read(dirrel,dirpath,sizeof dirpath)&&
           is_dir_path(dirpath)){ any_dir=1;
            find_collect(&list,&n,&cap,dirpath,pat,0); }
    }
    if(!any_dir){ free(list); set_err(c,ERR_PATH_NOT_FOUND);
        ret_stdcall(c,INVALID_HANDLE_VALUE,2); return; }
    if(!n){ free(list); set_err(c,ERR_FILE_NOT_FOUND);
        ret_stdcall(c,INVALID_HANDLE_VALUE,2); return; }
    glock(); uint32_t h=handle_new(H_FIND); Handle*hd=h?handle_get(h):NULL;
    if(hd){ hd->d=NULL; hd->find_list=list; hd->find_n=n; hd->find_idx=0;
            snprintf(hd->pattern,sizeof hd->pattern,"%s",pat);
            snprintf(hd->dirpath,sizeof hd->dirpath,"%s",dirrel); }
    gunlock();
    if(!hd){ free(list); set_err(c,ERR_NOT_ENOUGH_MEMORY);
        ret_stdcall(c,INVALID_HANDLE_VALUE,2); return; }
    if(!find_next_entry(c,hd,arg(c,1))){
        set_err(c,ERR_FILE_NOT_FOUND);
        glock(); free(hd->find_list); hd->find_list=NULL;
        hd->type=H_FREE; gunlock();
        ret_stdcall(c,INVALID_HANDLE_VALUE,2); return; }
    ret_stdcall(c,h,2);
}
void ac4_k32_FindNextFileA(Cpu*c){
    Handle*hd=handle_get(arg(c,0));
    if(!hd || hd->type!=H_FIND){ set_err(c,ERR_INVALID_HANDLE);
        ret_stdcall(c,0,2); return; }
    /* phase171: truncated find-data out fails without
     * consuming the next entry. */
    if(!guest_ok(c,arg(c,1),318)){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,2); return; }
    if(!find_next_entry(c,hd,arg(c,1))){ set_err(c,ERR_NO_MORE_FILES);
        ret_stdcall(c,0,2); return; }
    ret_stdcall(c,1,2);
}
void ac4_k32_FindClose(Cpu*c){ /* same close path as CloseHandle */
    uint32_t h=arg(c,0); glock(); Handle*hd=handle_get(h); uint32_t ok=0;
    if(hd && hd->type==H_FIND){ if(hd->d) closedir(hd->d);
        free(hd->find_list); hd->find_list=NULL; hd->d=NULL;
        hd->type=H_FREE; ok=1; }
    gunlock(); if(!ok) set_err(c,ERR_INVALID_HANDLE);
    ret_stdcall(c,ok,1);
}
static uint32_t create_dir_common(Cpu*c,const char*guest){
    char rel[1024], host[1024]; normalize_rel(guest,rel,sizeof rel);
    if(!rel[0] || resolve_read(rel,host,sizeof host)){
        set_err(c,ERR_ALREADY_EXISTS); return 0; }
    char target[1024]; snprintf(target,sizeof target,"%s/%s",G.save_root,rel);
    make_dirs(target); /* parents created too (documented deviation) */
    if(!is_dir_path(target)){ set_err(c,ERR_PATH_NOT_FOUND); return 0; }
    return 1;
}
void ac4_k32_CreateDirectoryA(Cpu*c){ char p[1024];
    if(guest_str(c,arg(c,0),p,sizeof p)<0){ set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,2); return; }
    ret_stdcall(c,create_dir_common(c,p),2); }
void ac4_k32_CreateDirectoryW(Cpu*c){ char p[1024];
    if(guest_wstr(c,arg(c,0),p,sizeof p)<0){ set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,2); return; }
    ret_stdcall(c,create_dir_common(c,p),2); }
static void guest_cwd_string(char*out,int cap){
    if(!G.cwd_rel[0]){ snprintf(out,(size_t)cap,"C:\\"); return; }
    snprintf(out,(size_t)cap,"C:\\%s",G.cwd_rel);
    for(char*p=out;*p;p++) if(*p=='/') *p='\\';
}
void ac4_k32_GetCurrentDirectoryA(Cpu*c){
    uint32_t cap=arg(c,0), buf=arg(c,1); char cwd[600];
    guest_cwd_string(cwd,sizeof cwd);
    uint32_t need=(uint32_t)strlen(cwd)+1;
    if(!buf || cap<need){ ret_stdcall(c,need,2); return; }
    if(!guest_ok(c,buf,need)){ /* phase167 str-out span */
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,2); return; }
    guest_put_str(c,buf,cwd,cap);
    ret_stdcall(c,need-1,2);
}
void ac4_k32_GetCurrentDirectoryW(Cpu*c){
    uint32_t cap=arg(c,0), buf=arg(c,1); char cwd[600];
    guest_cwd_string(cwd,sizeof cwd);
    uint32_t need=(uint32_t)strlen(cwd)+1;
    if(!buf || cap<need){ ret_stdcall(c,need,2); return; }
    if(!guest_ok(c,buf,2ull*need)){ /* phase167 */
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,2); return; }
    guest_put_wstr(c,buf,cwd,cap);
    ret_stdcall(c,need-1,2);
}
void ac4_k32_SetCurrentDirectoryA(Cpu*c){
    char guest[1024], rel[1024], host[1024];
    if(guest_str(c,arg(c,0),guest,sizeof guest)<0){
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,1); return; }
    /* normalize against current cwd, then verify it is a real directory */
    char saved[512]; snprintf(saved,sizeof saved,"%s",G.cwd_rel);
    normalize_rel(guest,rel,sizeof rel);
    if(rel[0] && (!resolve_read(rel,host,sizeof host) || !is_dir_path(host))){
        snprintf(G.cwd_rel,sizeof G.cwd_rel,"%s",saved);
        set_err(c,ERR_PATH_NOT_FOUND); ret_stdcall(c,0,1); return; }
    snprintf(G.cwd_rel,sizeof G.cwd_rel,"%s",rel);
    ret_stdcall(c,1,1);
}

/* ---- TLS (slots in the CALLING thread's guest TLS array; fs:[0x2c]).
 * Phase 6 fix: shims previously used the main thread array for every
 * guest thread, so worker TlsSetValue overwrote main-thread slots and
 * the engine read another thread's per-thread struct (wild vsnprintf
 * buffer 0x555e6250). Slot 0 is reserved for the PE TLS template. ---- */
static uint32_t tls_array(Cpu*c){ return c->tls_array_va?c->tls_array_va:AC4_TLS_ARRAY_VA; }
/* Round23: TlsAlloc/TlsFree must NULL the slot in every existing
 * thread (Windows initializes the slot to NULL for all threads);
 * old code cleared only the caller, so a freed+reallocated slot
 * resurrected another thread's stale pointer. Slot 0 is the PE TLS
 * template index (loader-owned): TlsFree(0) previously freed it and
 * the next TlsAlloc handed out 0, overwriting the template pointer. */
static void tls_clear_all(Cpu*c,uint32_t i){
    uint32_t arrays[256]; int n=ac4_tls_array_list(arrays,256);
    int cleared=0;
    for(int k=0;k<n;k++) if(guest_ok(c,arrays[k],4ull*i+4)){ /* phase151 */
        mem_w32(c,arrays[k]+4*i,0); cleared++; }
    if(guest_ok(c,tls_array(c),4ull*i+4)) mem_w32(c,tls_array(c)+4*i,0); /* phase151 */
    __atomic_fetch_add(&ac4_crt23.tls_clear_threads,(uint64_t)cleared,__ATOMIC_RELAXED);
}
void ac4_k32_TlsAlloc(Cpu*c){
    glock(); uint32_t r=0xffffffffu;
    for(int i=1;i<64;i++) if(!(G.tls_used&(1ull<<i))){
        G.tls_used|=1ull<<i; r=(uint32_t)i; break; }
    if(r!=0xffffffffu) tls_clear_all(c,r);
    gunlock();
    AC23(tls_alloc);
    if(r==0xffffffffu){ set_err(c,ERR_NOT_ENOUGH_MEMORY); AC23(tls_bad); }
    ret_stdcall(c,r,0);
}
void ac4_k32_TlsGetValue(Cpu*c){
    uint32_t i=arg(c,0); AC23(tls_get);
    if(i>=64 || !(G.tls_used&(1ull<<i))){ set_err(c,ERR_INVALID_PARAMETER);
        AC23(tls_bad); ret_stdcall(c,0,1); return; }
    set_err(c,ERR_SUCCESS); /* CRT distinguishes stored NULL via last-error */
    ret_stdcall(c,mem_r32(c,tls_array(c)+4*i),1);
}
void ac4_k32_TlsSetValue(Cpu*c){
    uint32_t i=arg(c,0); AC23(tls_set);
    if(i>=64 || !(G.tls_used&(1ull<<i))){ set_err(c,ERR_INVALID_PARAMETER);
        AC23(tls_bad); ret_stdcall(c,0,2); return; }
    mem_w32(c,tls_array(c)+4*i,arg(c,1));
    ret_stdcall(c,1,2);
}
void ac4_k32_TlsFree(Cpu*c){
    uint32_t i=arg(c,0); AC23(tls_free);
    if(i==0){ AC23(tls_free_template_blocked);
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,1); return; }
    if(i>=64 || !(G.tls_used&(1ull<<i))){ set_err(c,ERR_INVALID_PARAMETER);
        AC23(tls_bad); ret_stdcall(c,0,1); return; }
    glock(); G.tls_used&=~(1ull<<i); tls_clear_all(c,i); gunlock();
    ret_stdcall(c,1,1);
}


/* Phase 23: sampled contention logging (AC4_TRACE_SPIN23). Off by
 * default. 8175c0 = WaitForSingleObject([ecx],INFINITE) wrapper and
 * 8162d0 = SwitchToThread tail-jmp (disassembly-proven), so the
 * phase-22 "spin" is one SwitchToThread spinner + blocked waiters.
 * Log who spins (tid/ret), who waits on what handle, hot CS addrs. */
static int spin23_on(void){ static int v=-1;
    if(v<0){ const char*e=getenv("AC4_TRACE_SPIN23"); v=(e&&e[0]&&e[0]!='0')?1:0; }
    return v; }
static void spin23_log(Cpu*c,const char*what,uint32_t a,uint32_t b){
    static unsigned long n[4]; static const char*names[4];
    int slot=-1; for(int i=0;i<4;i++){ if(names[i]==what){slot=i;break;}
        if(!names[i]){names[i]=what;slot=i;break;} }
    unsigned long k=__atomic_add_fetch(&n[slot],1,__ATOMIC_RELAXED);
    if(k<=20||k%200000==0)
        fprintf(stderr,"[spin23] %s #%lu tid=%u a=%x b=%x ret=%x ecx=%x ncss=%d\n",
            what,k,ac4_teb_r32(c,0x24),a,b,mem_r32(c,c->esp),c->ecx,G.ncss);
}


/* Phase 25: deadlock identification (AC4_TRACE_CS25, off default).
 * Wait registry: every guest thread currently blocked in EnterCS /
 * WFSO / WFMO(Ex) / Sleep(Ex) records kind+addr/handle+ret+since, so
 * a SIGTERM dump names the CS tid4112 waits on, its holder (owner_tid
 * in the CritSec table + guest RTL_CRITICAL_SECTION fields), and what
 * the holder itself waits on -- the full wait chain, proving deadlock
 * cycle vs slow/starved. Registry updates take glock briefly (never
 * held across the blocking wait); the dump is lock-free (signal-handler
 * context, racy snapshot like prof22) and only prints when env on.
 * No lock/wait semantics change: same pthread_mutex_lock, same polls. */
static int cs25_on(void){ static int v=-1;
    if(v<0){ const char*e=getenv("AC4_TRACE_CS25"); v=(e&&e[0]&&e[0]!='0')?1:0; }
    return v; }
#define CS25_MAX_WAITERS 64
typedef struct { uint32_t tid; const char*kind; uint32_t addr, aux, ret, ecx;
                 uint32_t handles[8]; int nhandles, active;
                 uint64_t since_ms; } Cs25Wait;
static Cs25Wait cs25_waits[CS25_MAX_WAITERS];
static uint8_t*cs25_mem; static uint32_t cs25_mem_size;
static int cs25_wait_begin(Cpu*c,const char*kind,uint32_t addr,uint32_t aux){
    if(!cs25_on()) return -1;
    uint32_t tid=ac4_teb_r32(c,0x24); int slot=-1;
    glock();
    cs25_mem=c->mem; cs25_mem_size=c->mem_size;
    for(int i=0;i<CS25_MAX_WAITERS;i++)
        if(cs25_waits[i].tid==tid){ slot=i; break; }
    if(slot<0) for(int i=0;i<CS25_MAX_WAITERS;i++)
        if(!cs25_waits[i].tid){ slot=i; break; }
    if(slot>=0){ Cs25Wait*w=&cs25_waits[slot];
        w->tid=tid; w->kind=kind; w->addr=addr; w->aux=aux;
        w->ret=mem_r32(c,c->esp); w->ecx=c->ecx; w->nhandles=0;
        w->since_ms=(mono_us()-G.start_mono_us)/1000; w->active=1; }
    gunlock(); return slot;
}
static void cs25_wait_handles(int slot,Cpu*c,uint32_t count,uint32_t arr){
    if(slot<0) return; glock();
    Cs25Wait*w=&cs25_waits[slot]; w->nhandles=0;
    for(uint32_t i=0;i<count&&i<8;i++) w->handles[w->nhandles++]=mem_r32(c,arr+4*i);
    gunlock();
}
static void cs25_wait_end(int slot){
    if(slot<0) return; glock(); cs25_waits[slot].active=0; gunlock();
}
void ac4_cs25_dump(void){
    if(!cs25_on()) return;
    uint64_t now=(mono_us()-G.start_mono_us)/1000;
    fprintf(stderr,"[cs25] dump t=%llums ncss=%d\n",(unsigned long long)now,G.ncss);
    for(int i=0;i<CS25_MAX_WAITERS;i++){ Cs25Wait*w=&cs25_waits[i];
        if(!w->tid||!w->active) continue;
        fprintf(stderr,"[cs25] wait tid=%u kind=%s addr=%x aux=%x ret=%x ecx=%x waited=%llums handles=",
            w->tid,w->kind,w->addr,w->aux,w->ret,w->ecx,
            (unsigned long long)(now-w->since_ms));
        for(int j=0;j<w->nhandles;j++) fprintf(stderr,"%x ",w->handles[j]);
        fprintf(stderr,"\n"); }
    for(int i=0;i<G.ncss;i++){ CritSec*cs=G.css[i]; if(!cs) continue;
        int waiters=__atomic_load_n(&cs->waiters,__ATOMIC_RELAXED);
        if(!cs->recursion&&!waiters) continue;
        uint32_t g[6]={0,0,0,0,0,0};
        if(cs25_mem&&cs->guest_addr+24<=cs25_mem_size)
            memcpy(g,cs25_mem+cs->guest_addr,24);
        fprintf(stderr,"[cs25] cs addr=%x owner_tid=%u recursion=%d waiters=%d refs=%d deleted=%d last_enter tid=%u ret=%x hold_ms=%lld guest[dbg=%x lockcnt=%d reccnt=%u owning=%u sem=%x spin=%x]\n",
            cs->guest_addr,cs->owner_tid,cs->recursion,waiters,
            __atomic_load_n(&cs->refs,__ATOMIC_RELAXED),cs->deleted,
            cs->last_enter_tid,cs->last_enter_ret,
            cs->recursion?(long long)(now-cs->hold_since_ms):-1LL,
            g[0],(int)g[1],g[2],g[3],g[4],g[5]); }
    for(int i=0;i<MAX_HANDLES;i++){ Handle*h=&G.handles[i];
        if(h->type<H_THREAD||h->type>H_SEMAPHORE) continue;
        fprintf(stderr,"[cs25] handle=%x type=%d sig=%d manual=%d count=%d max=%d owner_tid=%u thread_tid=%u start=%x last_set tid=%u ret=%x\n",
            0x100u+4u*(uint32_t)i,h->type,h->signaled,h->manual_reset,
            h->count,h->max_count,h->owner_tid,h->tid,h->start_va,
            h->last_set_tid,h->last_set_ret); }
    fflush(stderr);
}

/* ---- critical sections: host recursive pthread mutex keyed by guest
 * address; guest RTL_CRITICAL_SECTION fields kept plausible for code
 * that peeks at LockCount/RecursionCount/OwningThread. ---- */
/* Phase 20: CS host-mutex lifetime. Slots are individually allocated,
 * never destroyed or reused for a different guest address during the
 * process, and the table grows instead of the old MAX_CS no-slot path
 * that returned from EnterCriticalSection WITHOUT locking. The old
 * init/delete path destroyed the pthread mutex even while another
 * thread owned or was blocked on it (cs_find dropped glock before
 * pthread_mutex_lock), which breaks mutual exclusion for every guest
 * lock at a recycled address -- owner/pool CS included. Init/delete
 * of an in-use CS is guest UB on Windows too; preserving the mutex
 * identity keeps exclusion intact instead of compounding it. */
/* Phase 23: addr->CritSec hash. Proven cost: ncss=890 at title load,
 * 4.2M+ Enter calls from one deserialize thread, each Enter+Leave
 * linear-scanned the table under the global glock (~445 avg compares
 * x 8.4M ops). Same slot identity/semantics; scan kept as fallback. */
#define CS_HASH_SIZE 8192
static CritSec*cs_hash[CS_HASH_SIZE];
static void cs_hash_clear(void){ memset(cs_hash,0,sizeof cs_hash); }
static CritSec*cs_find(uint32_t addr,int create){
    unsigned h=(addr*2654435761u)>>(32-13);
    for(unsigned k=0;k<CS_HASH_SIZE;k++){ unsigned i=(h+k)&(CS_HASH_SIZE-1);
        CritSec*cs=__atomic_load_n(&cs_hash[i],__ATOMIC_ACQUIRE);
        if(!cs) break;
        if(cs->guest_addr==addr) return cs; }
    for(int i=0;i<G.ncss;i++)
        if(G.css[i]->guest_addr==addr) return G.css[i];
    if(!create) return NULL;
    if(G.ncss==G.capcss){ G.capcss=G.capcss?G.capcss*2:1024;
        G.css=realloc(G.css,(size_t)G.capcss*sizeof(CritSec*)); }
    CritSec*cs=calloc(1,sizeof(CritSec));
    pthread_mutex_init(&cs->mtx,NULL);
    pthread_cond_init(&cs->cond,NULL);
    cs->guest_addr=addr; cs->used=1;
    G.css[G.ncss++]=cs;
    { unsigned h=(addr*2654435761u)>>(32-13);
      for(unsigned k=0;k<CS_HASH_SIZE;k++){ unsigned i=(h+k)&(CS_HASH_SIZE-1);
          if(!__atomic_load_n(&cs_hash[i],__ATOMIC_RELAXED)){
              __atomic_store_n(&cs_hash[i],cs,__ATOMIC_RELEASE); break; } } }
    if(G.ncss==MAX_CS+1) fprintf(stderr,
        "AC4 CS table past old cap %d (addr 0x%x): old shim skipped locking here\n",
        MAX_CS,addr);
    return cs;
}
static CritSec*cs_ref(uint32_t addr,int create){
    /* Round11: every Enter/Leave took glock just to hash-lookup
     * (4.2M enters from one deserialize thread, phase23), so
     * glock serialized all guest locking against heap/waits.
     * CS slots are never freed/reused for another address and
     * publish with release store, so the hit path is lock-free;
     * only a miss/create takes glock (double-checked there). */
    unsigned h=(addr*2654435761u)>>(32-13);
    for(unsigned k=0;k<CS_HASH_SIZE;k++){ unsigned i=(h+k)&(CS_HASH_SIZE-1);
        CritSec*cs=__atomic_load_n(&cs_hash[i],__ATOMIC_ACQUIRE);
        if(!cs) break;
        if(cs->guest_addr==addr){
            __atomic_add_fetch(&cs->refs,1,__ATOMIC_RELAXED);
            return cs; } }
    glock(); CritSec*cs=cs_find(addr,create);
    if(cs) __atomic_add_fetch(&cs->refs,1,__ATOMIC_RELAXED);
    gunlock(); return cs;
}
static void cs_unref(CritSec*cs){
    if(cs) __atomic_add_fetch(&cs->refs,-1,__ATOMIC_RELAXED);
}
static void cs_anomaly(const char*what,CritSec*cs,Cpu*c){
    static unsigned n; if(++n>40) return;
    fprintf(stderr,"AC4 CS anomaly #%u %s addr=0x%x recursion=%d owner_valid=%d refs=%d deleted=%d tid=%u ret=0x%x\n",
        n,what,cs->guest_addr,cs->recursion,cs->owner_valid,
        __atomic_load_n(&cs->refs,__ATOMIC_RELAXED),cs->deleted,
        ac4_teb_r32(c,0x24),mem_r32(c,c->esp));
}
static void cs_write_guest(Cpu*c,CritSec*cs){
    uint32_t a=cs->guest_addr;
    if(!guest_ok(c,a,24)) return;
    mem_w32(c,a+0,0xffffffffu);                 /* DebugInfo */
    mem_w32(c,a+4,cs->recursion?cs->recursion-1:0xffffffffu); /* LockCount */
    mem_w32(c,a+8,(uint32_t)cs->recursion);     /* RecursionCount */
    mem_w32(c,a+12,cs->recursion?cs->owner_tid:0);           /* OwningThread */
    mem_w32(c,a+16,0);                          /* LockSemaphore */
    /* SpinCount at +20 left as guest set it */
}
static void cs_init_common(Cpu*c,uint32_t addr,uint32_t spin){
    CritSec*cs=cs_ref(addr,1);
    if(!cs) return;
    if(cs->recursion>0||cs->owner_valid||
       __atomic_load_n(&cs->refs,__ATOMIC_RELAXED)>1)
        cs_anomaly("InitializeCriticalSection on in-use CS, mutex identity kept",cs,c);
    else { cs->recursion=0; cs->owner_valid=0; cs->owner_tid=0; }
    cs->deleted=0;
    if(guest_ok(c,addr,24)){ memset(c->mem+addr,0,24);
        mem_w32(c,addr+20,spin); cs_write_guest(c,cs); }
    cs_unref(cs);
}
void ac4_k32_InitializeCriticalSection(Cpu*c){ cs_init_common(c,arg(c,0),0);
    ret_stdcall(c,0,1); }
void ac4_k32_InitializeCriticalSectionAndSpinCount(Cpu*c){
    cs_init_common(c,arg(c,0),arg(c,1)&0xffffffu); ret_stdcall(c,1,2); }
/* Phase 10: guest entered a CS at 0x18 (null object + field offset)
 * during abstergo_logo; writing guest CS fields there faults on the
 * uncommitted null page. Log loudly (once per address) and skip the
 * lock instead of crashing - the upstream null object is the real
 * bug to find, this keeps the trace alive to find it. */
static int cs_addr_invalid(uint32_t addr,const char*what){
    /* Phase 13: garbage CS pointers (null-object field 0xc, misaligned
     * holder 0x30001a0e -> CS 0x7e10b000 in an uncommitted page) crashed
     * cs_write_guest. A real RTL_CRITICAL_SECTION lives in the image,
     * heap/VA arenas, a stack, or the TEB page, 4-aligned. Anything
     * else is upstream object corruption: log loudly, skip the lock,
     * keep the trace alive to find it (phase 10 precedent). */
    if(!(addr&3u) && ((addr>=0x400000u&&addr<0x8000000u)||
        (addr>=AC4_HEAP_BASE&&addr<AC4_VA_END)||
        (addr>=0x60000000u&&addr<0x70000000u)||
        (addr>=0x7ffde000u&&addr<0x7ffe0000u))) return 0;
    static uint32_t seen[16]; static int nseen;
    for(int i=0;i<nseen;i++) if(seen[i]==addr) return 1;
    if(nseen<16) seen[nseen++]=addr;
    fprintf(stderr,"AC4 %s: invalid CS addr 0x%x (null object?), skipped\n",
            what,addr);
    return 1;
}
void ac4_k32_EnterCriticalSection(Cpu*c){
    uint32_t addr=arg(c,0);
    if(cs_addr_invalid(addr,"EnterCriticalSection")){ ret_stdcall(c,0,1); return; }
    CritSec*cs=cs_ref(addr,1); /* auto-init if CRT skipped it */
    if(!cs){ fprintf(stderr,"AC4 EnterCriticalSection: alloc failed 0x%08x\n",addr);
        ret_stdcall(c,0,1); return; }
    if(cs->deleted){ cs_anomaly("EnterCriticalSection after Delete, mutex identity kept",cs,c);
        cs->deleted=0; }
    if(spin23_on()) spin23_log(c,"cs-enter",addr,0);
    int w25=cs25_wait_begin(c,"enter-cs",addr,cs->owner_tid);
    if(w25>=0){
        if(cs->owner_valid&&cs->owner_tid!=ac4_teb_r32(c,0x24)){
            static unsigned n25; unsigned k=__atomic_add_fetch(&n25,1,__ATOMIC_RELAXED);
            if(k<=40||k%100000==0) fprintf(stderr,
              "[cs25] contended enter #%u tid=%u cs=%x owner_tid=%u recursion=%d ret=%x ecx=%x\n",
              k,ac4_teb_r32(c,0x24),addr,cs->owner_tid,cs->recursion,
              mem_r32(c,c->esp),c->ecx); } }
    /* Phase 25 root-cause fix: guest uses this CS cross-thread
     * (enter tid4112, leave from another thread via 56b800/ac6580;
     * old shim refused non-owner Leave, CS stayed owned forever,
     * waiter tid4116 blocked 371s, holder blocked on job event).
     * Windows RtlLeaveCriticalSection decrements LockCount without
     * an owner check in the fast path, so model the CS with a
     * condvar + owner_tid/recursion instead of a pthread recursive
     * mutex (whose unlock by a non-owner is UB). Host mtx is held
     * only around field updates, never across guest code. */
    io_add(&io_stats.cs_enter,1);
    { uint32_t self=ac4_teb_r32(c,0x24);
      pthread_mutex_lock(&cs->mtx);
      if(cs->recursion>0&&cs->owner_tid!=self){
          io_add(&io_stats.cs_contended,1);
          uint64_t cw0=mono_us();
          while(cs->recursion>0&&cs->owner_tid!=self){
              __atomic_add_fetch(&cs->waiters,1,__ATOMIC_RELAXED);
              pthread_cond_wait(&cs->cond,&cs->mtx);
              __atomic_add_fetch(&cs->waiters,-1,__ATOMIC_RELAXED); }
          io_add(&io_stats.cs_wait_us,mono_us()-cw0); }
      cs->owner=pthread_self(); cs->owner_valid=1; cs->recursion++;
      cs->owner_tid=self;
      cs->last_enter_tid=self; cs->last_enter_ret=mem_r32(c,c->esp);
      if(cs->recursion==1) cs->hold_since_ms=(mono_us()-G.start_mono_us)/1000;
      cs_write_guest(c,cs);
      pthread_mutex_unlock(&cs->mtx); }
    cs25_wait_end(w25);
    cs_unref(cs);
    ret_stdcall(c,0,1);
}
void ac4_k32_LeaveCriticalSection(Cpu*c){
    uint32_t addr=arg(c,0);
    if(cs_addr_invalid(addr,"LeaveCriticalSection")){ ret_stdcall(c,0,1); return; }
    CritSec*cs=cs_ref(addr,0);
    if(!cs){ fprintf(stderr,"AC4 LeaveCriticalSection: unknown 0x%08x\n",addr);
        ret_stdcall(c,0,1); return; }
    pthread_mutex_lock(&cs->mtx);
    if(cs->recursion<=0){
        fprintf(stderr,"AC4 LeaveCriticalSection: not owned 0x%08x caller_tid=%u owner_tid=%u recursion=%d ret=0x%x\n",
            addr,ac4_teb_r32(c,0x24),cs->owner_tid,cs->recursion,mem_r32(c,c->esp));
        pthread_mutex_unlock(&cs->mtx); cs_unref(cs); ret_stdcall(c,0,1); return; }
    if(cs25_on()&&cs->owner_tid!=ac4_teb_r32(c,0x24)){
        static unsigned nx; unsigned k=__atomic_add_fetch(&nx,1,__ATOMIC_RELAXED);
        if(k<=40||k%100000==0) fprintf(stderr,
          "[cs25] cross-thread leave #%u cs=%x caller_tid=%u owner_tid=%u recursion=%d ret=%x\n",
          k,addr,ac4_teb_r32(c,0x24),cs->owner_tid,cs->recursion,mem_r32(c,c->esp)); }
    cs->recursion--;
    if(!cs->recursion){ cs->owner_valid=0; cs->owner_tid=0;
        pthread_cond_broadcast(&cs->cond); }
    cs_write_guest(c,cs);
    pthread_mutex_unlock(&cs->mtx);
    cs_unref(cs);
    ret_stdcall(c,0,1);
}
void ac4_k32_TryEnterCriticalSection(Cpu*c){
    uint32_t addr=arg(c,0);
    if(cs_addr_invalid(addr,"TryEnterCriticalSection")){ ret_stdcall(c,0,1); return; }
    CritSec*cs=cs_ref(addr,1);
    if(!cs){ ret_stdcall(c,0,1); return; }
    { uint32_t self=ac4_teb_r32(c,0x24);
      pthread_mutex_lock(&cs->mtx);
      if(cs->recursion>0&&cs->owner_tid!=self){
          pthread_mutex_unlock(&cs->mtx); cs_unref(cs);
          ret_stdcall(c,0,1); return; }
      cs->owner=pthread_self(); cs->owner_valid=1; cs->recursion++;
      cs->owner_tid=self;
      cs->last_enter_tid=self; cs->last_enter_ret=mem_r32(c,c->esp);
      if(cs->recursion==1) cs->hold_since_ms=(mono_us()-G.start_mono_us)/1000;
      cs_write_guest(c,cs);
      pthread_mutex_unlock(&cs->mtx); }
    cs_unref(cs);
    ret_stdcall(c,1,1);
}
void ac4_k32_DeleteCriticalSection(Cpu*c){
    uint32_t addr=arg(c,0);
    if(cs_addr_invalid(addr,"DeleteCriticalSection")){ ret_stdcall(c,0,1); return; }
    CritSec*cs=cs_ref(addr,0);
    if(cs){ if(cs->recursion>0||cs->owner_valid||
               __atomic_load_n(&cs->refs,__ATOMIC_RELAXED)>1)
            cs_anomaly("DeleteCriticalSection on in-use CS, mutex identity kept",cs,c);
        cs->deleted=1; }
    cs_unref(cs); ret_stdcall(c,0,1);
}

/* ---- threads & sync objects ----
 * CreateThread does NOT run the guest thread yet (needs per-thread Cpu/
 * TEB/stack + lifted entry dispatch): it logs loudly and returns a fake
 * handle. WaitForSingleObject on it reports WAIT_OBJECT_0 so boot code
 * that joins a worker does not hang forever, but the worker's work has
 * NOT happened - this is the main boot-path blocker after KERNEL32. */
void ac4_k32_CreateThread(Cpu*c){
    uint32_t stack_size=arg(c,1), start=arg(c,2), param=arg(c,3);
    uint32_t flags=arg(c,4), tidp=arg(c,5);
    /* phase264: ac4_metal_create_thread_id_ok inlined; was
     * silently skipping a non-NULL unreadable lpThreadId,
     * then creating the thread and returning its handle.
     * NULL and readable outs exact prior; non-NULL
     * unreadable now NULL/87 before any thread creation. */
    if(tidp&&!guest_ok(c,tidp,4)){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,6); return; }
    uint32_t tid=0;
    Ac4Thread*t=ac4_thread_create(c,start,param,stack_size,
                                  (flags&0x4u)!=0,&tid); /* CREATE_SUSPENDED */
    if(!t){ set_err(c,ERR_NOT_ENOUGH_MEMORY); ret_stdcall(c,0,6); return; }
    glock(); uint32_t h=handle_new(H_THREAD); Handle*hd=h?handle_get(h):NULL;
    if(hd){ hd->start_va=start; hd->param=param; hd->tid=tid; hd->thread=t; }
    gunlock();
    fprintf(stderr,"AC4 CreateThread start=0x%08x param=0x%x tid=%u handle=0x%x%s\n",
            start,param,tid,h,(flags&4)?" suspended":"");
    io_add(&io_stats.thr_created,1);
    if(guest_ok(c,tidp,4)) mem_w32(c,tidp,tid);
    ret_stdcall(c,h,6);
}
static int wait_one(Handle*hd,uint32_t timeout_ms){
    /* returns 1 signaled (consuming where Win32 does), 0 timeout.
     * Round11 condvar on glock (was 1ms poll): state check and
     * sleep are atomic under glock, broadcasters hold glock. */
    uint64_t deadline=mono_us()+(uint64_t)timeout_ms*1000ull;
    glock();
    for(;;){
        int sig=0;
        switch(hd->type){
        case H_THREAD: sig=hd->thread?ac4_thread_done(hd->thread):1; break;
        case H_EVENT: sig=hd->signaled;
            if(sig && !hd->manual_reset) hd->signaled=0; break;
        case H_MUTEX:
            if(!hd->owner_valid || pthread_equal(hd->owner,pthread_self())){
                hd->owner=pthread_self(); hd->owner_valid=1; hd->count++; sig=1; }
            break;
        case H_SEMAPHORE:
            if(hd->count>0){ hd->count--; sig=1; } break;
        default: sig=1; break; /* file/std handles: always ready */
        }
        if(sig){ gunlock(); return 1; }
        if(timeout_ms==0){ gunlock(); return 0; }
        if(timeout_ms!=0xffffffffu && mono_us()>=deadline){
            gunlock(); return 0; }
        wait_cond_sleep(timeout_ms,deadline);
    }
}

/* Phase 17: APC queue for ReadFileEx/WriteFileEx completion routines.
 * Win32 queues the routine to the issuing thread; it runs only in an
 * alertable wait, which then returns WAIT_IO_COMPLETION (0xc0). The
 * Wwise streaming thread (0xd44bb0) is built for exactly that and
 * fired ReadFileEx 1,369x in a cap-5000 run; inline delivery before
 * ReadFileEx returned was a proven spec violation. Queue is
 * thread-local: issuer and deliverer are the same guest thread. */
#define WAIT_IO_COMPLETION 0xc0u
static uint32_t call_guest_stdcall(Cpu*c,uint32_t va,const uint32_t*args,int nargs);
typedef struct { uint32_t cb,err,bytes,ov; } Ac4Apc;
/* Phase 68: the fixed 64-entry ring DROPPED the completion when
 * full (the log line claimed inline delivery; the code returned
 * without queueing or delivering). A lost ReadFileEx completion
 * hangs the Wwise streaming thread waiting in an alertable wait.
 * Growable thread-local queue instead: same order, same alertable
 * delivery points, never dropped. Delivery copies each entry out
 * before calling guest code, so a callback that queues more APCs
 * (realloc) cannot invalidate the drain loop. */
static __thread Ac4Apc *apc_queue;
static __thread unsigned apc_head, apc_tail, apc_cap;
static void apc_queue_current(uint32_t cb,uint32_t err,uint32_t bytes,uint32_t ov){
    if(apc_tail==apc_cap){
        if(apc_head>0){ /* compact before growing */
            memmove(apc_queue,apc_queue+apc_head,
                    (apc_tail-apc_head)*sizeof(Ac4Apc));
            apc_tail-=apc_head; apc_head=0; }
        if(apc_tail==apc_cap){
            unsigned ncap=apc_cap?apc_cap*2:64;
            Ac4Apc*nq=realloc(apc_queue,ncap*sizeof(Ac4Apc));
            if(!nq){ fprintf(stderr,"AC4 APC queue grow failed cb=0x%x\n",cb);
                return; }
            apc_queue=nq; apc_cap=ncap; } }
    apc_queue[apc_tail++]=(Ac4Apc){cb,err,bytes,ov};
}
static int apc_pending(void){ return apc_head!=apc_tail; }
static int apc_deliver_current(Cpu*c){
    int n=0;
    while(apc_head!=apc_tail){
        Ac4Apc a=apc_queue[apc_head++];
        if(apc_head==apc_tail) apc_head=apc_tail=0;
        uint32_t args[3]={a.err,a.bytes,a.ov};
        call_guest_stdcall(c,a.cb,args,3); n++;
    }
    return n;
}
void ac4_k32_WaitForSingleObject(Cpu*c){
    uint32_t h=arg(c,0), timeout=arg(c,1);
    if(h==STD_IN_HANDLE||h==STD_OUT_HANDLE||h==STD_ERR_HANDLE){
        ret_stdcall(c,WAIT_OBJECT_0,2); return; }
    Handle*hd=handle_get(h);
    if(!hd){ set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,WAIT_FAILED,2); return; }
    { static int te=-1; if(te<0) te=getenv("AC4_TRACE_EVENTS")?1:0;
      if(te&&timeout==0xffffffffu) fprintf(stderr,"[ev18] wait h=%x type=%d manual=%d sig=%d ret=%x\n",
        h,hd->type,hd->manual_reset,hd->signaled,mem_r32(c,c->esp)); }
    if(spin23_on()&&timeout==0xffffffffu) spin23_log(c,"wfso-infinite",h,(uint32_t)hd->type);
    int w25=cs25_wait_begin(c,"wfso",h,timeout);
    uint64_t wt0=mono_us();
    int r=wait_one(hd,timeout);
    uint64_t wdt=mono_us()-wt0;
    io_add(&io_stats.wait_calls,1); io_add(&io_stats.wait_us,wdt);
    io_max(&io_stats.wait_max_us,wdt);
    cs25_wait_end(w25);
    if(r&&hd->type==H_MUTEX) hd->owner_tid=ac4_teb_r32(c,0x24);
    { static int te=-1; if(te<0) te=getenv("AC4_TRACE_EVENTS")?1:0;
      if(te&&timeout==0xffffffffu) fprintf(stderr,"[ev18] wait-done h=%x r=%d sig=%d ret=%x\n",
        h,r,hd->signaled,mem_r32(c,c->esp)); }
    ret_stdcall(c,r?WAIT_OBJECT_0:WAIT_TIMEOUT,2);
}

/* Phase 21: WFMO peek+consume must be atomic under G.lock. The old
 * peek-then-wait_one(0) shape let two waiters both observe an
 * auto-reset event/semaphore signaled, one consumed it, the other
 * ignored wait_one's 0 and still returned WAIT_OBJECT_0 -- a double
 * wake Win32 never delivers, which can run the same job twice.
 * Returns 1 consumed (*first set), 0 not signaled, -1 invalid. */
static int wfmo_try_consume_locked(Cpu*c,uint32_t count,uint32_t arr,
                            uint32_t wait_all,uint32_t*first){
    Handle*hs[64]; int sig[64];
    for(uint32_t i=0;i<count;i++){ hs[i]=handle_get(mem_r32(c,arr+4*i));
        if(!hs[i]) return -1; }
    int all=1; *first=WAIT_TIMEOUT;
    for(uint32_t i=0;i<count;i++){ Handle*hd=hs[i];
        sig[i]= hd->type==H_THREAD ? (hd->thread?ac4_thread_done(hd->thread):1)
            : hd->type==H_EVENT ? hd->signaled
            : hd->type==H_SEMAPHORE ? hd->count>0
            : hd->type==H_MUTEX ? (!hd->owner_valid
                || pthread_equal(hd->owner,pthread_self())) : 1;
        if(sig[i] && *first==WAIT_TIMEOUT) *first=i;
        if(!sig[i]) all=0; }
    if(!(wait_all?all:*first!=WAIT_TIMEOUT)) return 0;
    for(uint32_t i=0;i<count;i++){
        if(!wait_all && i!=*first) continue;
        Handle*hd=hs[i];
        if(hd->type==H_EVENT && !hd->manual_reset) hd->signaled=0;
        else if(hd->type==H_SEMAPHORE) hd->count--;
        else if(hd->type==H_MUTEX){ hd->owner=pthread_self();
            hd->owner_valid=1; hd->count++; } }
    return 1;
}
void ac4_k32_WaitForMultipleObjects(Cpu*c){
    uint32_t count=arg(c,0), arr=arg(c,1), wait_all=arg(c,2), timeout=arg(c,3);
    if(!count || count>64 || !guest_ok(c,arr,4*count)){
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,WAIT_FAILED,4); return; }
    int w25=cs25_wait_begin(c,wait_all?"wfmo-all":"wfmo-any",arr,timeout);
    cs25_wait_handles(w25,c,count,arr);
    uint64_t deadline=mono_us()+(uint64_t)timeout*1000ull;
    uint64_t wt0=mono_us();
    glock();
    for(;;){
        uint32_t first=WAIT_TIMEOUT;
        int r=wfmo_try_consume_locked(c,count,arr,wait_all,&first);
        if(r<0){ gunlock(); cs25_wait_end(w25);
            set_err(c,ERR_INVALID_HANDLE);
            ret_stdcall(c,WAIT_FAILED,4); return; }
        if(r){ gunlock(); cs25_wait_end(w25);
            io_add(&io_stats.wait_calls,1);
            io_add(&io_stats.wait_us,mono_us()-wt0);
            ret_stdcall(c,WAIT_OBJECT_0+(wait_all?0:first),4); return; }
        if(timeout==0||(timeout!=0xffffffffu&&mono_us()>=deadline)){
            gunlock(); cs25_wait_end(w25);
            io_add(&io_stats.wait_calls,1);
            io_add(&io_stats.wait_us,mono_us()-wt0);
            ret_stdcall(c,WAIT_TIMEOUT,4); return; }
        wait_cond_sleep(timeout,deadline);
    }
}
static uint32_t event_common(Cpu*c,int manual,int initial){
    glock(); uint32_t h=handle_new(H_EVENT); Handle*hd=h?handle_get(h):NULL;
    if(hd){ hd->manual_reset=manual; hd->signaled=initial; }
    gunlock(); if(!h) set_err(c,ERR_NOT_ENOUGH_MEMORY);
    { static int te=-1; if(te<0) te=getenv("AC4_TRACE_EVENTS")?1:0;
      if(te) fprintf(stderr,"[ev18] create h=%x manual=%d initial=%d ret=%x\n",
        h,manual,initial,mem_r32(c,c->esp)); }
    return h;
}
void ac4_k32_CreateEventA(Cpu*c){ ret_stdcall(c,event_common(c,arg(c,1),arg(c,2)),4); }
void ac4_k32_CreateEventW(Cpu*c){ ret_stdcall(c,event_common(c,arg(c,1),arg(c,2)),4); }
void ac4_k32_SetEvent(Cpu*c){ Handle*hd=handle_get(arg(c,0));
    { static int te=-1; if(te<0) te=getenv("AC4_TRACE_EVENTS")?1:0;
      if(te) fprintf(stderr,"[ev18] set h=%x type=%d ret=%x\n",
        arg(c,0),hd?hd->type:-1,mem_r32(c,c->esp)); }
    if(!hd||hd->type!=H_EVENT){ set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0,1); return; }
    glock(); hd->signaled=1; hd->last_set_tid=ac4_teb_r32(c,0x24);
    hd->last_set_ret=mem_r32(c,c->esp);
    wait_broadcast_locked(); gunlock(); ret_stdcall(c,1,1); }
/* Round20: signal a guest event handle from the D3D layer
 * (IDXGIDevice1::EnqueueSetEvent was a no-op: the event was
 * never signalled and a guest wait hung). 1 = signalled. */
int ac4_k32_signal_event_handle(uint32_t h){
    Handle*hd=handle_get(h);
    if(!hd||hd->type!=H_EVENT) return 0;
    glock(); hd->signaled=1; wait_broadcast_locked(); gunlock();
    return 1; }
void ac4_k32_ResetEvent(Cpu*c){ Handle*hd=handle_get(arg(c,0));
    { static int te=-1; if(te<0) te=getenv("AC4_TRACE_EVENTS")?1:0;
      if(te) fprintf(stderr,"[ev18] reset h=%x type=%d ret=%x\n",
        arg(c,0),hd?hd->type:-1,mem_r32(c,c->esp)); }
    if(!hd||hd->type!=H_EVENT){ set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0,1); return; }
    glock(); hd->signaled=0; hd->last_set_tid=ac4_teb_r32(c,0x24);
    hd->last_set_ret=mem_r32(c,c->esp); gunlock(); ret_stdcall(c,1,1); }
void ac4_k32_CreateMutexW(Cpu*c){
    glock(); uint32_t h=handle_new(H_MUTEX); Handle*hd=h?handle_get(h):NULL;
    if(hd && arg(c,1)){ hd->owner=pthread_self(); hd->owner_valid=1; hd->count=1;
        hd->owner_tid=ac4_teb_r32(c,0x24); }
    gunlock(); if(!h) set_err(c,ERR_NOT_ENOUGH_MEMORY);
    ret_stdcall(c,h,3);
}
void ac4_k32_CreateSemaphoreA(Cpu*c){
    /* phase236: ac4_metal_semaphore_counts_ok inlined;
     * was any initial/maximum pair issuing a handle.
     * Valid counts exact prior. */
    int32_t initial=(int32_t)arg(c,1),maximum=(int32_t)arg(c,2);
    if(!(initial>=0&&maximum>0&&initial<=maximum)){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,4); return; }
    glock(); uint32_t h=handle_new(H_SEMAPHORE); Handle*hd=h?handle_get(h):NULL;
    if(hd){ hd->count=initial; hd->max_count=maximum; }
    gunlock(); if(!h) set_err(c,ERR_NOT_ENOUGH_MEMORY);
    ret_stdcall(c,h,4);
}
void ac4_k32_ReleaseSemaphore(Cpu*c){
    Handle*hd=handle_get(arg(c,0)); uint32_t prevp=arg(c,2);
    int32_t release=(int32_t)arg(c,1);
    if(!hd||hd->type!=H_SEMAPHORE){ set_err(c,ERR_INVALID_HANDLE);
        ret_stdcall(c,0,3); return; }
    glock();
    /* phase237: ac4_metal_semaphore_release_ok inlined;
     * was zero/negative counts shrinking the semaphore and
     * over-maximum releases silently clamping, both TRUE.
     * Valid releases exact prior; rejects write nothing. */
    if(release<=0){ gunlock();
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,3); return; }
    if(!(hd->count>=0&&hd->max_count>0
            &&release<=hd->max_count-hd->count)){ gunlock();
        set_err(c,ERR_TOO_MANY_POSTS);
        ret_stdcall(c,0,3); return; }
    /* phase263: ac4_metal_semaphore_prev_ok inlined; was
     * silently skipping a non-NULL unreadable
     * lpPreviousCount, then releasing with TRUE. NULL
     * and readable outs exact prior; non-NULL unreadable
     * now FALSE/87 before any release, count unchanged.
     * Checked after the count bounds above so bad-count
     * (87) and over-maximum (298) errors stay exact. */
    if(prevp&&!guest_ok(c,prevp,4)){ gunlock();
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,3); return; }
    if(guest_ok(c,prevp,4)) mem_w32(c,prevp,(uint32_t)hd->count);
    hd->count+=release;
    wait_broadcast_locked(); gunlock(); ret_stdcall(c,1,3);
}
void ac4_k32_GetExitCodeThread(Cpu*c){
    Handle*hd=handle_get(arg(c,0)); uint32_t outp=arg(c,1);
    /* phase257: ac4_metal_exit_code_thread_ok inlined;
     * was issued handles only, so the GetCurrentThread
     * pseudo handle failed. Calling thread is running,
     * so pseudo writes STILL_ACTIVE(259). Issued and
     * invalid handles exact prior. */
    int issued=hd&&hd->type==H_THREAD;
    /* phase262: ac4_metal_exit_code_thread_error inlined;
     * was ERROR_INVALID_HANDLE(6) for both failure modes,
     * so a valid/pseudo handle with only the out
     * unreadable reported a bad handle. Bad handle stays
     * 6 checked first, bad out alone now 87, valid exact
     * prior, nothing written on failure. */
    int handle_ok=(arg(c,0)==0xfffffffeu||issued);
    if(!handle_ok||!guest_ok(c,outp,4)){
        set_err(c,handle_ok?ERR_INVALID_PARAMETER
                           :ERR_INVALID_HANDLE);
        ret_stdcall(c,0,2); return; }
    mem_w32(c,outp,arg(c,0)==0xfffffffeu?259u
        :(hd->thread?ac4_thread_exit_code(hd->thread):0));
    ret_stdcall(c,1,2);
}
void ac4_k32_Sleep(Cpu*c){ uint32_t ms=arg(c,0);
    if(ms==0) sched_yield();
    else { int w25=cs25_wait_begin(c,"sleep",ms,0); sleep_ms(ms);
           cs25_wait_end(w25); }
    ret_stdcall(c,0,1); }
void ac4_k32_SleepEx(Cpu*c){ uint32_t ms=arg(c,0), alertable=arg(c,1);
    if(alertable&&apc_pending()){ apc_deliver_current(c);
        ret_stdcall(c,WAIT_IO_COMPLETION,2); return; }
    if(ms==0) sched_yield();
    else sleep_ms(ms); /* alertable: APCs queue same-thread only
     * (checked above), none can arrive mid-sleep; was 1ms poll */
    ret_stdcall(c,0,2); }
void ac4_k32_SwitchToThread(Cpu*c){
    if(spin23_on()) spin23_log(c,"switch",0,0);
    /* Phase 24: sampled async-task fields for the 4069a3 waiter.
     * Struct base ebp-0xd8; spin while [base+0x38]>0 || [base+0x48]!=0.
     * Off unless AC4_TRACE_SPIN23. Counters over time, not snapshots. */
    if(spin23_on() && mem_r32(c,c->esp)==0x4069bc){
        static unsigned long n24;
        unsigned long k=__atomic_add_fetch(&n24,1,__ATOMIC_RELAXED);
        if(k<=5||k%1000000==0){
            uint32_t b=c->ebp-0xd8;
            fprintf(stderr,"[spin24] t=%llums switch#%lu tid=%u base=%x f38=%d f48=%d f50=%d f54=%d vt=%x\n",
              (unsigned long long)((mono_us()-G.start_mono_us)/1000),k,
              ac4_teb_r32(c,0x24),b,(int)mem_r32(c,b+0x38),(int)mem_r32(c,b+0x48),
              (int)mem_r32(c,b+0x50),(int)mem_r32(c,b+0x54),mem_r32(c,b));
        }
    }
    sched_yield(); ret_stdcall(c,1,0); }
void ac4_k32_GetCurrentThreadId(Cpu*c){
    uint32_t tid=guest_ok(c,AC4_TEB_VA+0x24,4)?ac4_teb_r32(c,0x24):0;
    ret_stdcall(c,tid?tid:0x1000,0); }
void ac4_k32_GetCurrentProcessId(Cpu*c){ ret_stdcall(c,(uint32_t)getpid(),0); }
void ac4_k32_GetCurrentProcess(Cpu*c){ ret_stdcall(c,0xffffffffu,0); }
void ac4_k32_GetCurrentThread(Cpu*c){ ret_stdcall(c,0xfffffffeu,0); }

/* ---- timing ---- */
void ac4_k32_GetTickCount(Cpu*c){
    W22(tick);
    uint32_t v=(uint32_t)ac4_k32_tick_ms();
    { static int mt=-1; static unsigned n; if(mt<0) mt=getenv("AC4_TRACE_MOVIE")?1:0;
      if(mt){ n++; if(n<=3||n%1000==0) fprintf(stderr,
        "[mv16] GetTickCount #%u -> %u ret=%x\n",n,v,mem_r32(c,c->esp)); } }
    ret_stdcall(c,v,0); }
void ac4_k32_QueryPerformanceCounter(Cpu*c){
    uint32_t outp=arg(c,0);
    if(!guest_ok(c,outp,8)){ set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,1); return; }
    W22(qpc);
    uint64_t v=ac4_k32_qpc_us(); mem_w64(c,outp,v);
    { static int mt=-1; static unsigned n; if(mt<0) mt=getenv("AC4_TRACE_MOVIE")?1:0;
      if(mt){ n++; if(n<=3||n%1000==0) fprintf(stderr,
        "[mv16] QPC #%u -> %llu ret=%x\n",n,(unsigned long long)v,mem_r32(c,c->esp)); } }
    ret_stdcall(c,1,1); }
void ac4_k32_QueryPerformanceFrequency(Cpu*c){
    uint32_t outp=arg(c,0);
    if(!guest_ok(c,outp,8)){ set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,1); return; }
    W22(qpf); mem_w64(c,outp,1000000ull); ret_stdcall(c,1,1); }
void ac4_k32_GetSystemTimeAsFileTime(Cpu*c){
    uint32_t outp=arg(c,0); if(!guest_ok(c,outp,8)){ ret_stdcall(c,0,1); return; }
    struct timespec ts; clock_gettime(AC4_CLOCK_REALTIME,&ts);
    uint64_t ft=((uint64_t)ts.tv_sec+11644473600ull)*10000000ull
              + (uint64_t)(ts.tv_nsec/100);
    mem_w64(c,outp,ft); ret_stdcall(c,0,1); }

/* ---- modules / proc address ---- */
static uint32_t module_by_name(const char*name){
    if(!name || !name[0]) return AC4_IMAGE_MODULE;
    const char*base=strrchr(name,'\\'); if(!base) base=strrchr(name,'/');
    base=base?base+1:name;
    if(ci_eq(base,"AC4BFSP.exe")||ci_eq(base,"AC4BFSP")) return AC4_IMAGE_MODULE;
    for(int i=0;i<G.nmodules;i++){
        char stem[64]; snprintf(stem,sizeof stem,"%s",G.modules[i].name);
        char*dot=strrchr(stem,'.'); if(dot) *dot=0;
        if(ci_eq(base,G.modules[i].name)||ci_eq(base,stem))
            return G.modules[i].base; }
    return 0;
}
static const char*module_name(uint32_t base){
    if(base==AC4_IMAGE_MODULE || base==0) return "AC4BFSP.exe";
    for(int i=0;i<G.nmodules;i++)
        if(G.modules[i].base==base) return G.modules[i].name;
    return NULL;
}
void ac4_k32_GetModuleHandleA(Cpu*c){
    uint32_t a=arg(c,0); char name[256]; uint32_t r;
    if(!a) r=AC4_IMAGE_MODULE;
    else if(guest_str(c,a,name,sizeof name)<0) r=0;
    else r=module_by_name(name);
    if(!r) set_err(c,ERR_MOD_NOT_FOUND);
    ret_stdcall(c,r,1);
}
void ac4_k32_GetModuleHandleW(Cpu*c){
    uint32_t a=arg(c,0); char name[256]; uint32_t r;
    if(!a) r=AC4_IMAGE_MODULE;
    else if(guest_wstr(c,a,name,sizeof name)<0) r=0;
    else r=module_by_name(name);
    if(!r) set_err(c,ERR_MOD_NOT_FOUND);
    ret_stdcall(c,r,1);
}
void ac4_k32_LoadLibraryA(Cpu*c){ /* no guest DLLs load; known imports only */
    char name[256]; name[0]=0;
    uint32_t r=guest_str(c,arg(c,0),name,sizeof name)<0?0:module_by_name(name);
    /* Round24: name the module + census PhysX/Apex/CUDA attempts
     * (guest DLLs like PhysX3_x86/ApexFramework_x86 are not
     * statically imported, so they land here; the verdict now
     * proves whether the guest even tries, and failure stays
     * honest so the guest disables Apex instead of calling into
     * a fake C++ interface). */
    loadlib_classify(name,r!=0);
    if(!r){ set_err(c,ERR_MOD_NOT_FOUND);
        if(log_sample(3,4,50)) fprintf(stderr,"AC4 LoadLibraryA %s unknown module (no guest DLL loading)\n",name[0]?name:"?"); }
    ret_stdcall(c,r,1);
}
void ac4_k32_LoadLibraryW(Cpu*c){
    char name[256]; name[0]=0;
    uint32_t r=guest_wstr(c,arg(c,0),name,sizeof name)<0?0:module_by_name(name);
    loadlib_classify(name,r!=0);
    if(!r){ set_err(c,ERR_MOD_NOT_FOUND);
        if(log_sample(3,4,50)) fprintf(stderr,"AC4 LoadLibraryW %s unknown module (no guest DLL loading)\n",name[0]?name:"?"); }
    ret_stdcall(c,r,1);
}
void ac4_k32_FreeLibrary(Cpu*c){
    /* phase241: ac4_metal_free_library_ok inlined; was
     * TRUE for NULL via module_name(0) exe alias (that
     * alias is GetModuleHandle semantics only).
     * phase261: ac4_metal_free_library_error inlined;
     * was FALSE with stale last-error for a non-NULL
     * unknown module. NULL stays FALSE/6, known module
     * stays TRUE with no error written, exact prior;
     * unknown module now FALSE/126. */
    if(!arg(c,0)){ set_err(c,ERR_INVALID_HANDLE);
        ret_stdcall(c,0,1); return; }
    if(!module_name(arg(c,0))){ set_err(c,ERR_MOD_NOT_FOUND);
        ret_stdcall(c,0,1); return; }
    ret_stdcall(c,1,1); }
void ac4_k32_GetProcAddress(Cpu*c){
    uint32_t mod=arg(c,0), namep=arg(c,1); uint32_t r=0;
    const char*dll=module_name(mod);
    /* Round24: module strictness. Old any-DLL fallback returned
     * an unrelated shim for GetProcAddress(wrong/NULL module,
     * name) -- e.g. a PhysX proc lookup could land on a WS2
     * shim. Real Windows fails; census the blocked fallback.
     * module_name(0) is the exe for GetModuleHandle semantics,
     * but GetProcAddress(NULL,...) is invalid. */
    if(!mod||!dll){ N24K(proc_wrong_module);
        set_err(c,ERR_MOD_NOT_FOUND); ret_stdcall(c,0,2); return; }
    if(namep<0x10000){ /* ordinal */
        char want[32]; snprintf(want,sizeof want,"Ordinal%u",namep);
        for(int i=0;i<AC4_IMPORT_COUNT;i++)
            if(ci_eq(ac4_imports[i].dll,dll)
               && !strcmp(ac4_imports[i].name,want)){ r=ac4_imports[i].iat_va; break; }
    } else {
        char name[256];
        if(guest_str(c,namep,name,sizeof name)>=0){
            for(int i=0;i<AC4_IMPORT_COUNT && !r;i++)
                if(ci_eq(ac4_imports[i].dll,dll)
                   && !strcmp(ac4_imports[i].name,name)) r=ac4_imports[i].iat_va;
            if(!r) for(int i=0;i<AC4_IMPORT_COUNT;i++)
                if(!strcmp(ac4_imports[i].name,name)){
                    N24K(proc_wrong_module); break; }
        }
    }
    /* r is the IAT slot VA: call_indirect on it dispatches to the shim. */
    if(r) N24K(proc_ok); else { N24K(proc_miss);
        set_err(c,ERR_PROC_NOT_FOUND); }
    ret_stdcall(c,r,2);
}
static uint32_t module_filename(Cpu*c,uint32_t mod,uint32_t buf,uint32_t cap,int wide){
    const char*name=module_name(mod);
    if(!name){ set_err(c,ERR_MOD_NOT_FOUND); return 0; }
    char path[320]; snprintf(path,sizeof path,"C:\\AC4\\%s",name);
    uint32_t len=(uint32_t)strlen(path);
    if(!buf || !cap){ set_err(c,ERR_INSUFFICIENT_BUFFER); return 0; }
    { uint32_t copied=cap<=len?cap:len+1; /* phase167 */
      if(!guest_ok(c,buf,(uint64_t)copied*(wide?2:1))){
        set_err(c,ERR_INVALID_PARAMETER); return 0; } }
    if(cap<=len){ /* truncated copy, return cap, as Win32 */
        if(wide) guest_put_wstr(c,buf,path,cap);
        else guest_put_str(c,buf,path,cap);
        set_err(c,ERR_INSUFFICIENT_BUFFER); return cap; }
    if(wide) guest_put_wstr(c,buf,path,cap);
    else guest_put_str(c,buf,path,cap);
    return len;
}
void ac4_k32_GetModuleFileNameA(Cpu*c){
    ret_stdcall(c,module_filename(c,arg(c,0),arg(c,1),arg(c,2),0),3); }
void ac4_k32_GetModuleFileNameW(Cpu*c){
    ret_stdcall(c,module_filename(c,arg(c,0),arg(c,1),arg(c,2),1),3); }

/* ---- misc ---- */
void ac4_k32_IsDebuggerPresent(Cpu*c){ ret_stdcall(c,0,0); }
void ac4_k32_GetLastError(Cpu*c){ ret_stdcall(c,get_err(c),0); }
void ac4_k32_SetLastError(Cpu*c){ set_err(c,arg(c,0)); ret_stdcall(c,0,1); }
void ac4_k32_OutputDebugStringA(Cpu*c){
    char s[1024];
    if(guest_str(c,arg(c,0),s,sizeof s)>=0) fprintf(stderr,"[guest] %s\n",s);
    ret_stdcall(c,0,1);
}
void ac4_k32_GetVersion(Cpu*c){ /* Windows 10.0 build 26100 */
    ret_stdcall(c,(26100u<<16)|(0u<<8)|10u,0); }
void ac4_k32_GetVersionExA(Cpu*c){
    uint32_t buf=arg(c,0);
    if(!guest_ok(c,buf,148) || mem_r32(c,buf)<148){
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,1); return; }
    uint32_t sz=mem_r32(c,buf);
    memset(c->mem+buf,0,sz<148?sz:148); mem_w32(c,buf,sz);
    mem_w32(c,buf+4,10); mem_w32(c,buf+8,0); mem_w32(c,buf+12,26100);
    mem_w32(c,buf+16,2); /* VER_PLATFORM_WIN32_NT, CSD string empty */
    ret_stdcall(c,1,1);
}
void ac4_k32_GetSystemInfo(Cpu*c){
    uint32_t buf=arg(c,0);
    if(!guest_ok(c,buf,36)){ ret_stdcall(c,0,1); return; }
    memset(c->mem+buf,0,36);
    mem_w16(c,buf+0,0);            /* PROCESSOR_ARCHITECTURE_INTEL (guest) */
    mem_w32(c,buf+4,4096);         /* page size */
    mem_w32(c,buf+8,0x00010000);   /* min app address */
    mem_w32(c,buf+12,0x7ffeffff);  /* max app address */
    mem_w32(c,buf+16,0x3f);        /* active processor mask (6 cores, A13) */
    mem_w32(c,buf+20,6);           /* number of processors */
    mem_w32(c,buf+24,586);         /* processor type */
    mem_w32(c,buf+28,65536);       /* allocation granularity */
    mem_w16(c,buf+32,6);           /* processor level */
    mem_w16(c,buf+34,0);           /* revision */
    ret_stdcall(c,0,1);
}
void ac4_k32_GetStdHandle(Cpu*c){
    int32_t which=(int32_t)arg(c,0);
    uint32_t r=which==-10?STD_IN_HANDLE:which==-11?STD_OUT_HANDLE
              :which==-12?STD_ERR_HANDLE:INVALID_HANDLE_VALUE;
    if(r==INVALID_HANDLE_VALUE) set_err(c,ERR_INVALID_HANDLE);
    ret_stdcall(c,r,1);
}
void ac4_k32_ExitProcess(Cpu*c){
    fprintf(stderr,"AC4 guest ExitProcess(%u)\n",arg(c,0));
    exit((int)arg(c,0));
}
void ac4_k32_GetCommandLineA(Cpu*c){ ret_stdcall(c,G.cmdline_a,0); }
void ac4_k32_GetCommandLineW(Cpu*c){ ret_stdcall(c,G.cmdline_w,0); }
void ac4_k32_GetStartupInfoW(Cpu*c){
    uint32_t buf=arg(c,0);
    if(guest_ok(c,buf,68)){ uint32_t sz=mem_r32(c,buf);
        /* phase256: ac4_metal_startup_info_write_len
         * inlined; was always writing 68 bytes even
         * for a declared cb of 1..67, past the struct.
         * cb==0 and cb>=68 exact prior. */
        uint32_t len=(sz==0||sz>=68)?68:sz;
        memset(c->mem+buf,0,len);
        if(len>=4) mem_w32(c,buf,sz?sz:68);
        if(len>=64) mem_w32(c,buf+60,1); }
    ret_stdcall(c,0,1);
}
static uint32_t env_var_common(Cpu*c,const char*name,uint32_t buf,uint32_t cap,int wide){
    /* Only a couple of variables the CRT/game plausibly probe; the rest
     * honestly report not-found. */
    const char*val=NULL;
    if(ci_eq(name,"PATH")) val="C:\\AC4";
    else if(ci_eq(name,"TEMP")||ci_eq(name,"TMP")) val="C:\\AC4\\save";
    else if(ci_eq(name,"USERNAME")) val="player";
    else if(ci_eq(name,"COMPUTERNAME")) val="IPHONE";
    else if(ci_eq(name,"NUMBER_OF_PROCESSORS")) val="6";
    if(!val){ set_err(c,ERR_ENVVAR_NOT_FOUND); return 0; }
    uint32_t need=(uint32_t)strlen(val)+1;
    if(!buf || cap<need) return need;
    if(!guest_ok(c,buf,(uint64_t)need*(wide?2:1))){ /* phase168 */
        set_err(c,ERR_INVALID_PARAMETER); return 0; }
    if(wide) guest_put_wstr(c,buf,val,cap); else guest_put_str(c,buf,val,cap);
    return need-1;
}
void ac4_k32_GetEnvironmentVariableA(Cpu*c){ char name[128];
    if(guest_str(c,arg(c,0),name,sizeof name)<0){
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,3); return; }
    ret_stdcall(c,env_var_common(c,name,arg(c,1),arg(c,2),0),3); }
void ac4_k32_GetEnvironmentVariableW(Cpu*c){ char name[128];
    if(guest_wstr(c,arg(c,0),name,sizeof name)<0){
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,3); return; }
    ret_stdcall(c,env_var_common(c,name,arg(c,1),arg(c,2),1),3); }
void ac4_k32_EncodePointer(Cpu*c){ ret_stdcall(c,arg(c,0),1); } /* identity */
void ac4_k32_DecodePointer(Cpu*c){ ret_stdcall(c,arg(c,0),1); }
void ac4_k32_GetACP(Cpu*c){ ret_stdcall(c,65001,0); }   /* UTF-8 */
void ac4_k32_GetOEMCP(Cpu*c){ ret_stdcall(c,437,0); }
void ac4_k32_IsValidCodePage(Cpu*c){
    uint32_t cp=arg(c,0);
    ret_stdcall(c,(cp==0||cp==1||cp==437||cp==1252||cp==65001)?1:0,1); }
void ac4_k32_SetUnhandledExceptionFilter(Cpu*c){
    uint32_t prev=G.unhandled_filter; G.unhandled_filter=arg(c,0);
    ret_stdcall(c,prev,1); }
/* ---- string conversion (UTF-8/ASCII subset; other code pages are
 * treated as Latin-1, which covers the game's English data) ---- */
/* Round22 codepage-aware conversion: old code ignored cp and
 * always UTF-8, so cp1252 byte 0xE9 decoded via Latin-1 fallback
 * by luck but 0x93/0x94 quotes and WC encode (2 bytes for é
 * instead of 1) were wrong; MB/WC_ERR_INVALID_CHARS ignored. */
static const uint16_t cp1252_hi[32]={
 0x20ac,0x0081,0x201a,0x0192,0x201e,0x2026,0x2020,0x2021,
 0x02c6,0x2030,0x0160,0x2039,0x0152,0x008d,0x017d,0x008f,
 0x0090,0x2018,0x2019,0x201c,0x201d,0x2022,0x2013,0x2014,
 0x02dc,0x2122,0x0161,0x203a,0x0153,0x009d,0x017e,0x0178};
static int cp_is_utf8(uint32_t cp){ return cp==65001||cp==0; }
void ac4_k32_MultiByteToWideChar(Cpu*c){
    uint32_t cp=arg(c,0), flags=arg(c,1), src=arg(c,2);
    int32_t srclen=(int32_t)arg(c,3);
    uint32_t dst=arg(c,4); int32_t dstcap=(int32_t)arg(c,5);
    W22(cp_conv);
    if(!src||src>=c->mem_size||srclen==0||dstcap<0){
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,6); return; }
    int32_t inlen=srclen;
    if(inlen<0){ inlen=0; while(src+(uint32_t)inlen<c->mem_size
                              &&c->mem[src+inlen]) inlen++; inlen++; }
    if(!guest_ok(c,src,(uint32_t)inlen)){
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,6); return; }
    int utf8=cp_is_utf8(cp);
    uint32_t need=0; int32_t i=0;
    while(i<inlen){ uint8_t b=c->mem[src+i]; uint32_t cpv; int adv=1,valid=1;
        if(!utf8){ cpv=(cp==1252&&b>=0x80&&b<0xa0)?cp1252_hi[b-0x80]:b; }
        else if(b<0x80) cpv=b;
        else if((b&0xe0)==0xc0&&i+1<inlen
                &&(c->mem[src+i+1]&0xc0)==0x80){
            cpv=((b&0x1f)<<6)|(c->mem[src+i+1]&0x3f); adv=2;
            if(cpv<0x80) valid=0; }
        else if((b&0xf0)==0xe0&&i+2<inlen
                &&(c->mem[src+i+1]&0xc0)==0x80
                &&(c->mem[src+i+2]&0xc0)==0x80){
            cpv=((b&0x0f)<<12)|((c->mem[src+i+1]&0x3f)<<6)
               |(c->mem[src+i+2]&0x3f); adv=3;
            if(cpv<0x800||(cpv>=0xd800&&cpv<0xe000)) valid=0; }
        else if((b&0xf8)==0xf0&&i+3<inlen
                &&(c->mem[src+i+1]&0xc0)==0x80
                &&(c->mem[src+i+2]&0xc0)==0x80
                &&(c->mem[src+i+3]&0xc0)==0x80){
            cpv=((b&0x07)<<18)|((c->mem[src+i+1]&0x3f)<<12)
               |((c->mem[src+i+2]&0x3f)<<6)|(c->mem[src+i+3]&0x3f);
            adv=4; if(cpv<0x10000||cpv>0x10ffff) valid=0; }
        else { cpv=0xfffd; valid=0; }
        if(!valid){ W22(cp_invalid);
            if(flags&8){ /* MB_ERR_INVALID_CHARS */
                set_err(c,1113); ret_stdcall(c,0,6); return; }
            if(utf8&&b>=0x80&&!(flags&8)) cpv=b; /* legacy Latin-1 */
        }
        i+=adv;
        uint32_t units=cpv>=0x10000?2:1;
        if(dst&&dstcap>0){
            if(need+units>(uint32_t)dstcap){
                set_err(c,ERR_INSUFFICIENT_BUFFER);
                ret_stdcall(c,0,6); return; }
            if(!guest_ok(c,dst,2ull*need+2ull*units)){ /* phase151 */
                set_err(c,ERR_INVALID_PARAMETER);
                ret_stdcall(c,0,6); return; }
            if(units==2){ uint32_t v=cpv-0x10000;
                mem_w16(c,dst+2*need,(uint16_t)(0xd800+(v>>10)));
                mem_w16(c,dst+2*need+2,(uint16_t)(0xdc00+(v&0x3ff))); }
            else mem_w16(c,dst+2*need,(uint16_t)cpv);
        }
        need+=units; }
    ret_stdcall(c,need,6);
}
void ac4_k32_WideCharToMultiByte(Cpu*c){
    uint32_t cp=arg(c,0), flags=arg(c,1), src=arg(c,2);
    int32_t srclen=(int32_t)arg(c,3);
    uint32_t dst=arg(c,4); int32_t dstcap=(int32_t)arg(c,5);
    uint32_t defch=arg(c,6), useddef=arg(c,7);
    W22(cp_conv);
    if(!src||src+1>=c->mem_size||srclen==0||dstcap<0){
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,8); return; }
    int32_t inlen=srclen;
    if(inlen<0){ inlen=0; while(src+2*(uint32_t)inlen+1<c->mem_size
                              &&mem_r16(c,src+2*inlen)) inlen++; inlen++; }
    if(!guest_ok(c,src,2*(uint32_t)inlen)){
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,8); return; }
    /* phase267: ac4_metal_used_default_char_ok inlined;
     * was silently skipping a non-NULL unreadable
     * lpUsedDefaultChar, then returning the converted
     * byte count as success. NULL and readable outs
     * exact prior; non-NULL unreadable now 0/87 before
     * any conversion, nothing written. Checked after
     * the bad-src/srclen/dstcap errors so those stay
     * exact. */
    if(useddef&&!guest_ok(c,useddef,4)){
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,8); return; }
    int utf8=cp_is_utf8(cp), any_default=0;
    uint32_t need=0; int32_t i=0;
    while(i<inlen){ uint16_t w=mem_r16(c,src+2*i); i++; uint32_t cpv=w;
        int lone=0;
        if(w>=0xd800&&w<0xdc00){
            if(i<inlen){ uint16_t w2=mem_r16(c,src+2*i);
                if(w2>=0xdc00&&w2<0xe000){ i++;
                    cpv=0x10000+(((uint32_t)w-0xd800)<<10)+(w2-0xdc00); }
                else lone=1; }
            else lone=1; }
        else if(w>=0xdc00&&w<0xe000) lone=1;
        if(lone){ W22(cp_invalid);
            if(flags&0x80){ /* WC_ERR_INVALID_CHARS */
                set_err(c,1113); ret_stdcall(c,0,8); return; }
            cpv=0xfffd; }
        char enc[4]; int elen;
        if(!utf8){
            int mapped=-1;
            if(cpv<0x80) mapped=(int)cpv;
            else if(cp==1252){ for(int k=0;k<32;k++)
                    if(cp1252_hi[k]==cpv){ mapped=0x80+k; break; }
                if(mapped<0&&cpv>=0xa0&&cpv<0x100) mapped=(int)cpv; }
            else if(cpv<0x100) mapped=(int)cpv;
            if(mapped<0){ any_default=1;
                enc[0]=defch&&guest_ok(c,defch,1)?(char)c->mem[defch]:'?';
            } else enc[0]=(char)mapped;
            elen=1;
        }
        else if(cpv<0x80){ enc[0]=(char)cpv; elen=1; }
        else if(cpv<0x800){ enc[0]=(char)(0xc0|(cpv>>6));
            enc[1]=(char)(0x80|(cpv&0x3f)); elen=2; }
        else if(cpv<0x10000){ enc[0]=(char)(0xe0|(cpv>>12));
            enc[1]=(char)(0x80|((cpv>>6)&0x3f));
            enc[2]=(char)(0x80|(cpv&0x3f)); elen=3; }
        else { enc[0]=(char)(0xf0|(cpv>>18));
            enc[1]=(char)(0x80|((cpv>>12)&0x3f));
            enc[2]=(char)(0x80|((cpv>>6)&0x3f));
            enc[3]=(char)(0x80|(cpv&0x3f)); elen=4; }
        if(dst&&dstcap>0){
            if(need+(uint32_t)elen>(uint32_t)dstcap){
                set_err(c,ERR_INSUFFICIENT_BUFFER);
                ret_stdcall(c,0,8); return; }
            if(!guest_ok(c,dst,(uint64_t)need+(uint32_t)elen)){ /* phase151 */
                set_err(c,ERR_INVALID_PARAMETER);
                ret_stdcall(c,0,8); return; }
            memcpy(c->mem+dst+need,enc,(size_t)elen); }
        need+=(uint32_t)elen; }
    if(guest_ok(c,useddef,4)) mem_w32(c,useddef,any_default?1:0);
    ret_stdcall(c,need,8);
}
void ac4_k32_lstrlenA(Cpu*c){
    uint32_t a=arg(c,0); uint32_t n=0;
    if(a) while(a+n<c->mem_size && c->mem[a+n]) n++;
    ret_stdcall(c,n,1);
}
void ac4_k32_lstrlenW(Cpu*c){
    uint32_t a=arg(c,0); uint32_t n=0;
    if(a) while(a+2*n+1<c->mem_size && mem_r16(c,a+2*n)) n++;
    ret_stdcall(c,n,1);
}

/* ---- interlocked (atomic on guest memory; unaligned falls back to a
 * locked plain update instead of faulting) ---- */
static uint32_t interlocked_op(Cpu*c,uint32_t addr,int op,uint32_t val){
    if(!guest_ok(c,addr,4)){ set_err(c,ERR_INVALID_PARAMETER); return 0; }
    uint32_t *p=(uint32_t*)(c->mem+addr);
    if(addr&3u){ glock(); uint32_t old=*p;
        uint32_t nv=op==0?old+1:op==1?old-1:op==2?val:old+val;
        memcpy(c->mem+addr,&nv,4); gunlock();
        return (op==0||op==1)?nv:old; }
    switch(op){
    case 0: return __atomic_add_fetch(p,1,__ATOMIC_SEQ_CST);
    case 1: return __atomic_sub_fetch(p,1,__ATOMIC_SEQ_CST);
    case 2: return __atomic_exchange_n(p,val,__ATOMIC_SEQ_CST);
    default: return __atomic_fetch_add(p,val,__ATOMIC_SEQ_CST);
    }
}
void ac4_k32_InterlockedIncrement(Cpu*c){
    ret_stdcall(c,interlocked_op(c,arg(c,0),0,0),1); }
void ac4_k32_InterlockedDecrement(Cpu*c){
    ret_stdcall(c,interlocked_op(c,arg(c,0),1,0),1); }
void ac4_k32_InterlockedExchange(Cpu*c){
    ret_stdcall(c,interlocked_op(c,arg(c,0),2,arg(c,1)),2); }
void ac4_k32_InterlockedExchangeAdd(Cpu*c){
    ret_stdcall(c,interlocked_op(c,arg(c,0),3,arg(c,1)),2); }

/* ---- phase 5 boot batch: heap info, console, locale, time, misc ---- */
void ac4_k32_HeapSetInformation(Cpu*c){
    /* phase174: ac4_metal_heap_set_ok inlined via
     * guest_ok; was TRUE for bad class/buffer/value.
     * LFH request still accepted, arena unchanged. */
    uint32_t cls=arg(c,1),buf=arg(c,2),len=arg(c,3);
    /* phase243: ac4_metal_heap_handle_ok inlined; was
     * heap handle ignored. Issued heaps exact prior. */
    int heap_ok=arg(c,0)>=AC4_PROCESS_HEAP &&
        ((arg(c,0)-AC4_PROCESS_HEAP)%0x100u)==0 &&
        ((arg(c,0)-AC4_PROCESS_HEAP)/0x100u)<G.next_heap;
    int ok=heap_ok && ((cls==1 && !buf && !len) ||
           (cls==0 && len>=4 && guest_ok(c,buf,4) &&
            mem_r32(c,buf)<=2));
    if(!ok){ set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,4); return; }
    ret_stdcall(c,1,4);
}
void ac4_k32_HeapQueryInformation(Cpu*c){
    /* phase173: ac4_metal_heap_query_ok inlined via
     * guest_ok; was TRUE for bad class/buffer. */
    uint32_t cls=arg(c,1),buf=arg(c,2),len=arg(c,3),ret=arg(c,4);
    /* phase243: heap handle bound, see HeapSet above. */
    int heap_ok=arg(c,0)>=AC4_PROCESS_HEAP &&
        ((arg(c,0)-AC4_PROCESS_HEAP)%0x100u)==0 &&
        ((arg(c,0)-AC4_PROCESS_HEAP)/0x100u)<G.next_heap;
    if(heap_ok && cls==0 && guest_ok(c,buf,4) && len>=4 &&
       (!ret || guest_ok(c,ret,4))){
        mem_w32(c,buf,0);
        if(ret) mem_w32(c,ret,4);
        ret_stdcall(c,1,5); return; }
    if(heap_ok && cls==0 && guest_ok(c,ret,4) && (!buf || len<4)){
        mem_w32(c,ret,4);
        set_err(c,ERR_INSUFFICIENT_BUFFER);
        ret_stdcall(c,0,5); return; }
    set_err(c,ERR_INVALID_PARAMETER);
    ret_stdcall(c,0,5);
}
void ac4_k32_ExitThread(Cpu*c){ ac4_thread_exit_current(arg(c,0)); }
void ac4_k32_ResumeThread(Cpu*c){ Handle*hd=handle_get(arg(c,0));
    if(!hd||hd->type!=H_THREAD||!hd->thread){ set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0xffffffffu,1); return; }
    ret_stdcall(c,(uint32_t)ac4_thread_resume(hd->thread),1); }
void ac4_k32_SuspendThread(Cpu*c){ Handle*hd=handle_get(arg(c,0));
    if(!hd||hd->type!=H_THREAD||!hd->thread){ set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0xffffffffu,1); return; }
    ret_stdcall(c,(uint32_t)ac4_thread_suspend(hd->thread),1); }
void ac4_k32_OpenThread(Cpu*c){ uint32_t tid=arg(c,2); uint32_t r=0;
    glock(); for(int i=0;i<MAX_HANDLES;i++)
        if(G.handles[i].type==H_THREAD && G.handles[i].tid==tid){ r=0x100u+4u*(uint32_t)i; break; }
    gunlock(); if(!r) set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,r,3); }
void ac4_k32_TerminateProcess(Cpu*c){
    /* phase239: ac4_metal_terminate_process_ok inlined;
     * was any handle (incl NULL/garbage) exiting this
     * process. Pseudo current-process exact prior. */
    if(arg(c,0)!=0xffffffffu){
        set_err(c,ERR_INVALID_HANDLE);
        ret_stdcall(c,0,2); return; }
    fprintf(stderr,"AC4 TerminateProcess code=%u\n",arg(c,1)); exit((int)arg(c,1)); }
void ac4_k32_SetErrorMode(Cpu*c){ static uint32_t mode; uint32_t p=mode; mode=arg(c,0); ret_stdcall(c,p,1); }
void ac4_k32_IsProcessorFeaturePresent(Cpu*c){
    uint32_t f=arg(c,0);
    /* phase193: ac4_metal_processor_feature_ok inlined;
     * was TRUE for every feature except 0/1/21, incl.
     * AVX/3DNow/ARM/unknown, contradicting CPUID here
     * (plain SSE2/SSE3/SSSE3/SSE4.1/SSE4.2, no VEX).
     * Implemented set exact prior TRUE. */
    ret_stdcall(c,(f==2||f==3||f==6||f==8||f==9||f==10||
                   f==11||f==12||f==13||f==14||
                   f==36||f==37||f==38)?1:0,1); }
void ac4_k32_GetCPInfo(Cpu*c){ uint32_t cp=arg(c,0), buf=arg(c,1);
    if(!guest_ok(c,buf,20)){ set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,2); return; }
    uint32_t eff=cp==0?65001:cp==1?437:cp==2?1252:cp;
    if(eff!=65001&&eff!=437&&eff!=1252){ W22(cp_invalid);
        set_err(c,87); ret_stdcall(c,0,2); return; }
    memset(c->mem+buf,0,20);
    mem_w32(c,buf,eff==65001?4:1); /* MaxCharSize: UTF-8 is 4 */
    c->mem[buf+4]='?';
    ret_stdcall(c,1,2); }
/* Round22 locale table (en-US, winnls.h values verified): old
 * table had SCURRENCY="1", S1159 at wrong ids, SDAYNAME1=Sunday
 * (it is Monday), SISO639="en-US", and every unknown type
 * silently returned "en-US". Unknown types now fail. */
static const char*locale_str(uint32_t type){
    static const char*days[7]={"Monday","Tuesday","Wednesday",
        "Thursday","Friday","Saturday","Sunday"};
    static const char*adays[7]={"Mon","Tue","Wed","Thu","Fri","Sat","Sun"};
    static const char*mons[12]={"January","February","March","April",
        "May","June","July","August","September","October",
        "November","December"};
    static const char*amons[12]={"Jan","Feb","Mar","Apr","May","Jun",
        "Jul","Aug","Sep","Oct","Nov","Dec"};
    uint32_t t=type&0x1fffffffu; /* strip NOUSEROVERRIDE etc */
    if(t>=0x2a&&t<=0x30) return days[t-0x2a];
    if(t>=0x31&&t<=0x37) return adays[t-0x31];
    if(t>=0x38&&t<=0x43) return mons[t-0x38];
    if(t>=0x44&&t<=0x4f) return amons[t-0x44];
    switch(t){
    case 0x01: case 0x09: return "0409";      /* ILANGUAGE/IDEFAULT */
    case 0x02: case 0x04: case 0x1001: return "English";
    case 0x03: return "ENU";
    case 0x05: case 0x0a: return "1";         /* ICOUNTRY */
    case 0x06: case 0x08: case 0x1002: return "United States";
    case 0x07: return "USA";
    case 0x0b: return "437";                  /* IDEFAULTCODEPAGE OEM */
    case 0x0c: return ",";                    /* SLIST */
    case 0x0d: return "1";                    /* IMEASURE US */
    case 0x0e: return "."; case 0x0f: return ",";
    case 0x10: return "3;0";                  /* SGROUPING */
    case 0x11: return "2";                    /* IDIGITS */
    case 0x12: return "1";                    /* ILZERO */
    case 0x13: return "0123456789";           /* SNATIVEDIGITS */
    case 0x14: return "$";                    /* SCURRENCY */
    case 0x15: return "USD";                  /* SINTLSYMBOL */
    case 0x16: return "."; case 0x17: return ",";
    case 0x18: return "3;0";                  /* SMONGROUPING */
    case 0x19: case 0x1a: return "2";         /* ICURRDIGITS */
    case 0x1b: return "0"; case 0x1c: return "0";
    case 0x1d: return "/";                    /* SDATE sep */
    case 0x1e: return ":";                    /* STIME sep */
    case 0x1f: return "M/d/yyyy";             /* SSHORTDATE */
    case 0x20: return "dddd, MMMM d, yyyy";   /* SLONGDATE */
    case 0x21: return "0";                    /* ITIME 12h */
    case 0x22: return "0";                    /* ITLZERO */
    case 0x23: return "0";                    /* IDATE MDY */
    case 0x25: return "0";                    /* ILDATE */
    case 0x28: return "AM"; case 0x29: return "PM";
    case 0x51: return "0";                    /* IFIRSTDAYOFWEEK Sun */
    case 0x52: return "0";                    /* IFIRSTWEEKOFYEAR */
    case 0x59: return "en";                   /* SISO639LANGNAME */
    case 0x5a: return "US";                   /* SISO3166CTRYNAME */
    case 0x5c: return "en-US";                /* SNAME */
    case 0x1003: return "h:mm:ss tt";         /* STIMEFORMAT */
    case 0x1004: return "1252";               /* IDEFAULTANSICODEPAGE */
    case 0x1005: return "437";                /* IDEFAULTMACCODEPAGE */
    case 0x1009: return "1";                  /* ICALENDARTYPE */
    case 0x1010: return "1";                  /* INEGNUMBER */
    case 0x1011: return "M/d/yyyy";           /* SSHORTDATE alt */
    default: return NULL; }
}
static int locale_lcid_ok(uint32_t lcid){
    lcid&=0xffffu;
    return lcid==0x0409||lcid==0x0400||lcid==0x0800||lcid==0x0009
        ||lcid==0x7f||lcid==0; /* en-US/user/system/neutral/invariant */ }
static uint32_t locale_common(Cpu*c,uint32_t lcid,uint32_t type,
                              uint32_t buf,uint32_t cap,int wide){
    W22(locale_info);
    if(!locale_lcid_ok(lcid)){ W22(locale_bad_lcid);
        set_err(c,ERR_INVALID_PARAMETER); return 0; }
    const char*s=locale_str(type);
    if(!s){ W22(locale_unknown);
        set_err(c,ERR_INVALID_PARAMETER); return 0; }
    if(type&0x20000000u){ /* LOCALE_RETURN_NUMBER: DWORD out */
        if(!buf||!cap) return wide?2:4;
        if(cap<(wide?2u:4u)||!guest_ok(c,buf,4)){
            set_err(c,ERR_INSUFFICIENT_BUFFER); return 0; }
        mem_w32(c,buf,(uint32_t)strtol(s,NULL,10));
        return wide?2:4; }
    uint32_t need=(uint32_t)strlen(s)+1;
    if(!buf||!cap) return need;
    if(cap<need){ set_err(c,ERR_INSUFFICIENT_BUFFER); return 0; }
    if(!guest_ok(c,buf,(uint64_t)need*(wide?2:1))){ /* phase168 */
        set_err(c,ERR_INVALID_PARAMETER); return 0; }
    if(wide) guest_put_wstr(c,buf,s,cap); else guest_put_str(c,buf,s,cap);
    return need;
}
void ac4_k32_GetLocaleInfoA(Cpu*c){
    ret_stdcall(c,locale_common(c,arg(c,0),arg(c,1),arg(c,2),arg(c,3),0),4); }
void ac4_k32_GetLocaleInfoW(Cpu*c){
    ret_stdcall(c,locale_common(c,arg(c,0),arg(c,1),arg(c,2),arg(c,3),1),4); }
void ac4_k32_LCMapStringW(Cpu*c){ W22(lcmap_compare);
    uint32_t flags=arg(c,1),src=arg(c,2); int32_t slen=(int32_t)arg(c,3);
    uint32_t dst=arg(c,4); int32_t dcap=(int32_t)arg(c,5);
    if(!src){ set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,6); return; }
    if(slen<0){ slen=0; while(guest_ok(c,src,2ull*(uint32_t)slen+2)&&mem_r16(c,src+2*(uint32_t)slen)) slen++; slen++; } /* phase151 */
    if(!guest_ok(c,src,2*(uint32_t)slen)){ set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,6); return; }
    if(!dst||!dcap){ ret_stdcall(c,(uint32_t)slen,6); return; }
    if(dcap<slen){ set_err(c,ERR_INSUFFICIENT_BUFFER); ret_stdcall(c,0,6); return; }
    if(!guest_ok(c,dst,2ull*(uint32_t)slen)){ /* phase172 ac4_metal_wide_span_ok */
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,6); return; }
    for(int32_t i=0;i<slen;i++){ uint16_t w=mem_r16(c,src+2*(uint32_t)i);
        if((flags&0x100)&&w>='A'&&w<='Z') w+=32;
        if((flags&0x200)&&w>='a'&&w<='z') w-=32;
        mem_w16(c,dst+2*(uint32_t)i,w); }
    ret_stdcall(c,(uint32_t)slen,6); }
void ac4_k32_CompareStringW(Cpu*c){ W22(lcmap_compare);
    uint32_t flags=arg(c,1),a=arg(c,2); int32_t alen=(int32_t)arg(c,3);
    uint32_t b=arg(c,4); int32_t blen=(int32_t)arg(c,5);
    if(!a||!b){ set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,6); return; }
    if(alen<0){ alen=0; while(guest_ok(c,a,2ull*(uint32_t)alen+2)&&mem_r16(c,a+2*(uint32_t)alen)) alen++; } /* phase151 */
    if(blen<0){ blen=0; while(guest_ok(c,b,2ull*(uint32_t)blen+2)&&mem_r16(c,b+2*(uint32_t)blen)) blen++; } /* phase151 */
    if(!guest_ok(c,a,2*(uint32_t)alen)||!guest_ok(c,b,2*(uint32_t)blen)){
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,6); return; }
    int32_t n=alen<blen?alen:blen; uint32_t r=2;
    for(int32_t i=0;i<n;i++){ uint16_t x=mem_r16(c,a+2*(uint32_t)i),y=mem_r16(c,b+2*(uint32_t)i);
        if(flags&1){ if(x>='A'&&x<='Z')x+=32; if(y>='A'&&y<='Z')y+=32; }
        if(x<y){ r=1; break; } if(x>y){ r=3; break; } }
    if(r==2) r=alen<blen?1:alen>blen?3:2;
    ret_stdcall(c,r,6); }
void ac4_k32_GetStringTypeW(Cpu*c){
    /* phase242: ac4_metal_string_type_info_ok inlined;
     * was dwInfoType ignored, so 0/4/garbage returned
     * TRUE and wrote results. CT_CTYPE1/2/3 exact prior,
     * reject before any scan or write. */
    if(arg(c,0)<1u||arg(c,0)>3u){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,4); return; }
    uint32_t src=arg(c,1); int32_t len=(int32_t)arg(c,2); uint32_t out=arg(c,3);
    if(len<0){ len=0; /* phase172 bounded scan, ac4_metal_wide_span_ok */
        while(guest_ok(c,src,2ull*(uint32_t)len+2)&&mem_r16(c,src+2*(uint32_t)len)) len++;
        if(!guest_ok(c,src,2ull*(uint32_t)len+2)){
            set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,4); return; } }
    if(len>0&&(!guest_ok(c,src,2ull*(uint32_t)len)||
               !guest_ok(c,out,2ull*(uint32_t)len))){
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,4); return; }
    for(int32_t i=0;i<len;i++){ uint16_t w=mem_r16(c,src+2*(uint32_t)i); uint16_t t=0;
        if(w>='A'&&w<='Z') t=0x1|0x10; else if(w>='a'&&w<='z') t=0x2|0x10;
        else if(w>='0'&&w<='9') t=0x4; else if(w==' '||w=='\t'||w=='\n'||w=='\r') t=0x8;
        else if(w<128) t=0x10;
        if(guest_ok(c,out,2ull*(uint32_t)i+2)) mem_w16(c,out+2*(uint32_t)i,t); } /* phase151 */
    ret_stdcall(c,1,4); }
void ac4_k32_GetEnvironmentStringsW(Cpu*c){
    static const char*vars[]={"PATH=C:\\AC4","TEMP=C:\\AC4\\save","TMP=C:\\AC4\\save",
        "USERNAME=player","COMPUTERNAME=IPHONE","NUMBER_OF_PROCESSORS=6",NULL};
    uint32_t total=1; for(int i=0;vars[i];i++) total+=(uint32_t)strlen(vars[i])+1;
    uint32_t block=heap_alloc_raw(c,total*2,1);
    if(block){ uint32_t p=block;
        for(int i=0;vars[i];i++){ guest_put_wstr(c,p,vars[i],total);
            p+=2*((uint32_t)strlen(vars[i])+1); } }
    ret_stdcall(c,block,0); }
void ac4_k32_FreeEnvironmentStringsW(Cpu*c){
    /* phase191: ac4_metal_free_env_strings_ok inlined;
     * was TRUE for any pointer, block never freed. */
    int ok=ac4_heap_free(c,arg(c,0));
    if(!ok) set_err(c,ERR_INVALID_PARAMETER);
    ret_stdcall(c,ok?1:0,1); }
void ac4_k32_ExpandEnvironmentStringsA(Cpu*c){
    char src[1024],out[1024]; int oi=0;
    /* phase254: ac4_metal_expand_env_error inlined; was
     * 0 with stale last-error on unreadable source.
     * Readable source exact prior. */
    if(guest_str(c,arg(c,0),src,sizeof src)<0){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,3); return; }
    for(int i=0;src[i]&&oi<1000;i++){
        if(src[i]=='%'){ char name[64]; int ni=0; i++;
            while(src[i]&&src[i]!='%'&&ni<63) name[ni++]=src[i++];
            name[ni]=0;
            const char*v=ci_eq(name,"PATH")?"C:\\AC4":ci_eq(name,"TEMP")?"C:\\AC4\\save":"";
            while(*v&&oi<1000) out[oi++]=*v++;
        } else out[oi++]=src[i]; }
    out[oi]=0; uint32_t need=(uint32_t)oi+1;
    if(arg(c,1)&&arg(c,2)>=need&&!guest_ok(c,arg(c,1),need)){ /* phase168 */
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,3); return; }
    if(arg(c,1)&&arg(c,2)>=need) guest_put_str(c,arg(c,1),out,arg(c,2));
    ret_stdcall(c,need,3); }
void ac4_k32_SetHandleCount(Cpu*c){
    /* phase258: ac4_metal_set_handle_count inlined;
     * was echoing any count, documented max is 255. */
    uint32_t n=arg(c,0); ret_stdcall(c,n>255u?255u:n,1); }
void ac4_k32_GetConsoleMode(Cpu*c){ set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0,2); }
void ac4_k32_SetConsoleMode(Cpu*c){ set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0,2); }
void ac4_k32_GetConsoleCP(Cpu*c){ ret_stdcall(c,65001,0); }
void ac4_k32_WriteConsoleW(Cpu*c){
    uint32_t buf=arg(c,1),len=arg(c,2);
    /* phase188: ac4_metal_write_console_ok inlined;
     * was TRUE for any handle, full length reported
     * even for a guest-truncated buffer. Only std-out
     * and std-err are console output handles here. */
    if(!((arg(c,0)==STD_OUT_HANDLE
          ||arg(c,0)==STD_ERR_HANDLE)
         &&(!len||guest_ok(c,buf,2ull*len))
         &&!arg(c,4))){
        set_err(c,arg(c,0)==STD_OUT_HANDLE
                ||arg(c,0)==STD_ERR_HANDLE
                ?ERR_INVALID_PARAMETER
                :ERR_INVALID_HANDLE);
        ret_stdcall(c,0,5); return; }
    /* phase269: ac4_metal_chars_written_ok inlined; was
     * silently skipping a non-NULL unreadable
     * lpNumberOfCharsWritten, then writing the characters
     * and returning TRUE. NULL and readable outs exact
     * prior; non-NULL unreadable now FALSE/87 before any
     * character is written. Checked after the phase188
     * handle/buffer/reserved errors so those stay exact. */
    if(arg(c,3)&&!guest_ok(c,arg(c,3),4)){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,5); return; }
    for(uint32_t i=0;i<len;i++){
        uint16_t w=mem_r16(c,buf+2*i); fputc(w<128?(char)w:'?',stderr); }
    if(guest_ok(c,arg(c,3),4)) mem_w32(c,arg(c,3),len);
    ret_stdcall(c,1,5); }
void ac4_k32_SetConsoleCtrlHandler(Cpu*c){ ret_stdcall(c,1,2); }
void ac4_k32_GetTimeZoneInformation(Cpu*c){ uint32_t buf=arg(c,0);
    /* phase251: ac4_metal_timezone_info_error inlined;
     * was TIME_ZONE_ID_INVALID with stale last-error.
     * Readable buffer exact prior, unreadable now also
     * ERROR_INVALID_PARAMETER(87), nothing written. */
    if(!guest_ok(c,buf,172)){ set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0xffffffffu,1); return; }
    memset(c->mem+buf,0,172);
    guest_put_wstr(c,buf+4,"UTC",32); guest_put_wstr(c,buf+84,"UTC",32);
    ret_stdcall(c,1,1); /* TIME_ZONE_ID_STANDARD, bias 0 */ }
static void fill_systemtime(Cpu*c,uint32_t buf,int local){
    struct timespec ts; clock_gettime(AC4_CLOCK_REALTIME,&ts);
    time_t t=(time_t)ts.tv_sec; struct tm tmv;
    if(local) localtime_r(&t,&tmv); else gmtime_r(&t,&tmv);
    uint16_t v[8]={(uint16_t)(tmv.tm_year+1900),(uint16_t)(tmv.tm_mon+1),
        (uint16_t)tmv.tm_wday,(uint16_t)tmv.tm_mday,(uint16_t)tmv.tm_hour,
        (uint16_t)tmv.tm_min,(uint16_t)tmv.tm_sec,(uint16_t)(ts.tv_nsec/1000000)};
    for(int i=0;i<8;i++) mem_w16(c,buf+2*(uint32_t)i,v[i]);
}
void ac4_k32_GetLocalTime(Cpu*c){ if(guest_ok(c,arg(c,0),16)) fill_systemtime(c,arg(c,0),1); ret_stdcall(c,0,1); }
void ac4_k32_GetSystemTime(Cpu*c){ if(guest_ok(c,arg(c,0),16)) fill_systemtime(c,arg(c,0),0); ret_stdcall(c,0,1); }
void ac4_k32_FileTimeToLocalFileTime(Cpu*c){
    /* bias 0 (UTC zone reported): identity, but bad pointers fail
     * (old code returned success writing nothing). */
    if(!guest_ok(c,arg(c,0),8)||!guest_ok(c,arg(c,1),8)){
        W22(timeconv_bad); set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,2); return; }
    mem_w64(c,arg(c,1),mem_r64(c,arg(c,0))); W22(timeconv_ok);
    ret_stdcall(c,1,2); }
void ac4_k32_LocalFileTimeToFileTime(Cpu*c){ ac4_k32_FileTimeToLocalFileTime(c); }
void ac4_k32_FileTimeToSystemTime(Cpu*c){
    if(!guest_ok(c,arg(c,0),8)||!guest_ok(c,arg(c,1),16)){
        W22(timeconv_bad); set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,2); return; }
    uint64_t ft=mem_r64(c,arg(c,0));
    /* ft is 100ns since 1601; reject values gmtime cannot hold
     * (old code underflowed to a huge time_t and returned 1). */
    if(ft/10000000ull>253402300799ull+11644473600ull){
        W22(timeconv_bad); set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,2); return; }
    time_t t=(time_t)((int64_t)(ft/10000000ull)-11644473600ll);
    struct tm tmv;
    if(!gmtime_r(&t,&tmv)){ W22(timeconv_bad);
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,2); return; }
    W22(timeconv_ok);
    uint32_t buf=arg(c,1);
    if(guest_ok(c,buf,16)){ uint16_t v[8]={(uint16_t)(tmv.tm_year+1900),(uint16_t)(tmv.tm_mon+1),
        (uint16_t)tmv.tm_wday,(uint16_t)tmv.tm_mday,(uint16_t)tmv.tm_hour,
        (uint16_t)tmv.tm_min,(uint16_t)tmv.tm_sec,(uint16_t)((ft%10000000ull)/10000ull)};
        for(int i=0;i<8;i++) mem_w16(c,buf+2*(uint32_t)i,v[i]); }
    ret_stdcall(c,1,2); }
void ac4_k32_SystemTimeToFileTime(Cpu*c){
    uint32_t buf=arg(c,0);
    if(!guest_ok(c,buf,16)||!guest_ok(c,arg(c,1),8)){
        W22(timeconv_bad); set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,2); return; }
    uint32_t yr=mem_r16(c,buf),mo=mem_r16(c,buf+2),dy=mem_r16(c,buf+6),
             hh=mem_r16(c,buf+8),mi=mem_r16(c,buf+10),ss=mem_r16(c,buf+12),
             ms=mem_r16(c,buf+14); /* old code dropped milliseconds */
    /* phase255: ac4_metal_system_time_ok inlined; was
     * fixed Feb=29 table + ss<=60, so impossible dates
     * (non-leap Feb 29, Apr 31, second 60) converted
     * via timegm normalisation. Valid dates exact. */
    { static const uint8_t mdays[12]={31,28,31,30,31,30,31,31,30,31,30,31};
      uint32_t dim=(mo>=1&&mo<=12)?mdays[mo-1]:0;
      if(mo==2&&(yr%4)==0&&((yr%100)!=0||(yr%400)==0)) dim=29;
      if(yr<1601||yr>30827||mo<1||mo>12||dy<1||dy>dim
         ||hh>23||mi>59||ss>59||ms>999){
        W22(timeconv_bad); set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,2); return; } }
    struct tm tmv; memset(&tmv,0,sizeof tmv);
    tmv.tm_year=(int)yr-1900; tmv.tm_mon=(int)mo-1; tmv.tm_mday=(int)dy;
    tmv.tm_hour=(int)hh; tmv.tm_min=(int)mi; tmv.tm_sec=(int)ss;
    int64_t t=(int64_t)timegm(&tmv);
    uint64_t ft=(uint64_t)(t+11644473600ll)*10000000ull+(uint64_t)ms*10000ull;
    mem_w64(c,arg(c,1),ft); W22(timeconv_ok);
    ret_stdcall(c,1,2); }
void ac4_k32_GlobalMemoryStatus(Cpu*c){ uint32_t buf=arg(c,0);
    W22(memstatus);
    /* phase189: ac4_metal_memory_status_ok inlined;
     * was FALSE even after filling a valid struct. */
    if(!guest_ok(c,buf,32)||mem_r32(c,buf)<32){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,1); return; }
    memset(c->mem+buf,0,32);
    mem_w32(c,buf,32); mem_w32(c,buf+4,50);
    mem_w32(c,buf+8,0x80000000u); mem_w32(c,buf+12,0x60000000u);
    mem_w32(c,buf+16,0x80000000u); mem_w32(c,buf+20,0x60000000u);
    mem_w32(c,buf+24,0x80000000u); mem_w32(c,buf+28,0x60000000u);
    ret_stdcall(c,1,1); }
void ac4_k32_GlobalMemoryStatusEx(Cpu*c){ uint32_t buf=arg(c,0);
    W22(memstatus);
    /* dwLength must be set by caller (64); old code wrote 64B and
     * returned success even for a short/uninitialised struct. */
    if(!guest_ok(c,buf,64)||mem_r32(c,buf)<64){
        W22(va_bad); set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,1); return; }
    if(1){ memset(c->mem+buf,0,64);
        mem_w32(c,buf,64); mem_w32(c,buf+4,50);
        mem_w64(c,buf+8,0x80000000ull);   /* 2GB total: default preset */
        mem_w64(c,buf+16,0x60000000ull);
        mem_w64(c,buf+24,0x80000000ull); mem_w64(c,buf+32,0x60000000ull);
        mem_w64(c,buf+40,0x80000000ull); mem_w64(c,buf+48,0x60000000ull); }
    ret_stdcall(c,1,1); }
void ac4_k32_IsWow64Process(Cpu*c){
    /* phase183: ac4_metal_wow64_process_ok inlined;
     * was TRUE for any handle. Only the
     * GetCurrentProcess pseudo handle is a process
     * handle here, else FALSE/ERROR_INVALID_HANDLE. */
    if(arg(c,0)!=0xffffffffu){
        set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0,2); return; }
    if(!guest_ok(c,arg(c,1),4)){ /* phase167 required out */
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,2); return; }
    mem_w32(c,arg(c,1),0); ret_stdcall(c,1,2); }
void ac4_k32_IsValidLocale(Cpu*c){
    /* phase240: ac4_metal_valid_locale_flags_ok inlined;
     * was dwFlags ignored, so 0/unknown bits returned
     * TRUE for a known LCID. Valid flags exact prior. */
    uint32_t flags=arg(c,1);
    uint32_t ok=(locale_lcid_ok(arg(c,0))
        &&flags!=0u&&(flags&~3u)==0u)?1:0;
    if(!ok) W22(locale_bad_lcid);
    ret_stdcall(c,ok,2); }
void ac4_k32_GetUserDefaultLCID(Cpu*c){ ret_stdcall(c,0x409,0); }
static uint32_t fullpath_common(Cpu*c,const char*name,uint32_t cap,uint32_t buf,uint32_t filepart,int wide){
    char out[1024], rel[1024];
    /* Round22: resolve . / .. and guest cwd (old code prefixed
     * C:\\AC4 blindly, keeping dot components verbatim). */
    normalize_rel(name,rel,sizeof rel);
    if(rel[0]) snprintf(out,sizeof out,"C:\\AC4\\%s",rel);
    else snprintf(out,sizeof out,"C:\\AC4");
    for(char*p=out;*p;p++) if(*p=='/') *p='\\';
    uint32_t len=(uint32_t)strlen(out);
    if(!buf||cap<=len) return len+1;
    if(!guest_ok(c,buf,(uint64_t)(len+1)*(wide?2:1)) /* phase167 */
       ||(filepart&&!guest_ok(c,filepart,4))){
        set_err(c,ERR_INVALID_PARAMETER); return 0; }
    if(wide) guest_put_wstr(c,buf,out,cap); else guest_put_str(c,buf,out,cap);
    if(filepart&&guest_ok(c,filepart,4)){
        const char*base=strrchr(out,'\\');
        int trail=out[0]&&out[strlen(out)-1]=='\\';
        mem_w32(c,filepart,trail?0:
            buf+(uint32_t)(base?base-out+1:0)*(wide?2:1)); }
    return len;
}
void ac4_k32_GetFullPathNameA(Cpu*c){ char name[512];
    /* phase253: ac4_metal_full_path_error inlined; was
     * 0 with stale last-error on unreadable name.
     * Readable names exact prior. */
    if(guest_str(c,arg(c,0),name,sizeof name)<0){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,4); return; }
    ret_stdcall(c,fullpath_common(c,name,arg(c,1),arg(c,2),arg(c,3),0),4); }
void ac4_k32_GetFullPathNameW(Cpu*c){ char name[512];
    /* phase253: same unreadable-name error bound. */
    if(guest_wstr(c,arg(c,0),name,sizeof name)<0){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,4); return; }
    ret_stdcall(c,fullpath_common(c,name,arg(c,1),arg(c,2),arg(c,3),1),4); }
void ac4_k32_GetTempPathA(Cpu*c){ const char*s="C:\\AC4\\save\\";
    /* too-small buffer: return required incl. NUL (was strlen) */
    if(!arg(c,1)||arg(c,0)<=strlen(s)){
        ret_stdcall(c,(uint32_t)strlen(s)+1,2); return; }
    if(!guest_ok(c,arg(c,1),strlen(s)+1)){ /* phase167 */
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,2); return; }
    guest_put_str(c,arg(c,1),s,arg(c,0));
    ret_stdcall(c,(uint32_t)strlen(s),2); }
void ac4_k32_GetTempPathW(Cpu*c){ const char*s="C:\\AC4\\save\\";
    if(!arg(c,1)||arg(c,0)<=strlen(s)){
        ret_stdcall(c,(uint32_t)strlen(s)+1,2); return; }
    if(!guest_ok(c,arg(c,1),2ull*(strlen(s)+1))){ /* phase167 */
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,2); return; }
    guest_put_wstr(c,arg(c,1),s,arg(c,0));
    ret_stdcall(c,(uint32_t)strlen(s),2); }
static int diskfree_common(Cpu*c,int base){
    /* phase166: ac4_metal_required_outs4_ok, inlined
     * via guest_ok; all four outs are required, so a
     * null/truncated out fails instead of TRUE+garbage. */
    int a=guest_ok(c,arg(c,base),4),b=guest_ok(c,arg(c,base+1),4),
        d=guest_ok(c,arg(c,base+2),4),e=guest_ok(c,arg(c,base+3),4);
    if(a) mem_w32(c,arg(c,base),8);
    if(b) mem_w32(c,arg(c,base+1),512);
    if(d) mem_w32(c,arg(c,base+2),0x400000);
    if(e) mem_w32(c,arg(c,base+3),0x800000);
    return a&&b&&d&&e; }
void ac4_k32_GetDiskFreeSpaceA(Cpu*c){ int ok=diskfree_common(c,1);
    if(!ok) set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,ok?1:0,5); }
void ac4_k32_GetDiskFreeSpaceW(Cpu*c){ int ok=diskfree_common(c,1);
    if(!ok) set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,ok?1:0,5); }
void ac4_k32_GetDriveTypeA(Cpu*c){ char root[512];
    /* phase186: ac4_metal_drive_type inlined; was
     * DRIVE_FIXED for an unreadable non-NULL root,
     * Windows returns DRIVE_UNKNOWN. NULL (current
     * directory root) and readable roots exact prior. */
    int ok=!arg(c,0)||
        guest_str(c,arg(c,0),root,sizeof root)>=0;
    ret_stdcall(c,ok?3:0,1); }
void ac4_k32_GetDriveTypeW(Cpu*c){ char root[512];
    int ok=!arg(c,0)||
        guest_wstr(c,arg(c,0),root,sizeof root)>=0;
    ret_stdcall(c,ok?3:0,1); }
void ac4_k32_GetLogicalDriveStringsA(Cpu*c){
    if(arg(c,0)<5){ ret_stdcall(c,5,2); return; } /* phase167 required */
    if(!guest_ok(c,arg(c,1),5)){ /* phase154 +4 nul span */
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,2); return; }
    guest_put_str(c,arg(c,1),"C:\\",arg(c,0));
    c->mem[arg(c,1)+4]=0;
    ret_stdcall(c,4,2); }
void ac4_k32_FormatMessageA(Cpu*c){
    uint32_t flags=arg(c,0),buf=arg(c,4),size=arg(c,5);
    char msg[128]; snprintf(msg,sizeof msg,"AC4 error %u",arg(c,2));
    uint32_t len=(uint32_t)strlen(msg);
    if(flags&0x100){ /* phase166: buf out + alloc gate */
        if(!guest_ok(c,buf,4)){ set_err(c,ERR_INVALID_PARAMETER);
            ret_stdcall(c,0,7); return; }
        uint32_t p=heap_alloc_raw(c,len+1,0);
        if(!p){ set_err(c,ERR_NOT_ENOUGH_MEMORY);
            ret_stdcall(c,0,7); return; }
        guest_put_str(c,p,msg,len+1); mem_w32(c,buf,p);
        ret_stdcall(c,len,7); return; }
    if(buf&&size>len&&!guest_ok(c,buf,(uint64_t)len+1)){ /* phase168 */
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,7); return; }
    if(buf&&size>len) guest_put_str(c,buf,msg,size);
    ret_stdcall(c,len,7); }
void ac4_k32_AreFileApisANSI(Cpu*c){ ret_stdcall(c,1,0); }
void ac4_k32_DebugBreak(Cpu*c){ fprintf(stderr,"AC4 DebugBreak (ignored)\n"); ret_stdcall(c,0,0); }
void ac4_k32_GetProcessAffinityMask(Cpu*c){
    /* phase185: ac4_metal_process_handle_ok inlined;
     * was success for any handle. Only the
     * GetCurrentProcess pseudo handle counts. */
    if(arg(c,0)!=0xffffffffu){
        set_err(c,ERR_INVALID_HANDLE);
        ret_stdcall(c,0,3); return; }
    /* phase166: both mask outs required (see above). */
    int a=guest_ok(c,arg(c,1),4),b=guest_ok(c,arg(c,2),4);
    if(a) mem_w32(c,arg(c,1),0x3f);
    if(b) mem_w32(c,arg(c,2),0x3f);
    if(!(a&&b)) set_err(c,ERR_INVALID_PARAMETER);
    ret_stdcall(c,(a&&b)?1:0,3); }
void ac4_k32_SetProcessAffinityMask(Cpu*c){
    /* phase185: process handle bound, see above. */
    if(arg(c,0)!=0xffffffffu){
        set_err(c,ERR_INVALID_HANDLE);
        ret_stdcall(c,0,2); return; }
    /* phase175: ac4_metal_affinity_mask_ok inlined;
     * was TRUE for mask 0 / outside system 0x3f. */
    if(!arg(c,1) || (arg(c,1)&~0x3fu)){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,2); return; }
    ret_stdcall(c,1,2); }
void ac4_k32_SetThreadAffinityMask(Cpu*c){
    if(log_sample(1,7,70))
        fprintf(stderr,"AC4 SetThreadAffinityMask h=0x%x mask=0x%x tid=%u ret=0x%x\n",
        arg(c,0),arg(c,1),ac4_teb_r32(c,0x24),mem_r32(c,c->esp));
    /* phase184: ac4_metal_thread_setter_ok inlined;
     * was previous-mask success for any handle. */
    { Handle*hd=handle_get(arg(c,0));
      if(!(arg(c,0)==0xfffffffeu ||
           (hd&&hd->type==H_THREAD))){
        set_err(c,ERR_INVALID_HANDLE);
        ret_stdcall(c,0,2); return; } }
    /* phase175: failure returns 0, not previous mask. */
    if(!arg(c,1) || (arg(c,1)&~0x3fu)){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,2); return; }
    ret_stdcall(c,0x3f,2); }
void ac4_k32_SetThreadPriority(Cpu*c){
    Handle*hd=handle_get(arg(c,0));
    if(log_sample(2,10,50))
        fprintf(stderr,"AC4 SetThreadPriority h=0x%x prio=%d tid=%u ret=0x%x\n",
        arg(c,0),(int32_t)arg(c,1),ac4_teb_r32(c,0x24),mem_r32(c,c->esp));
    /* phase184: ac4_metal_thread_setter_ok inlined;
     * was TRUE for any handle. */
    if(!(arg(c,0)==0xfffffffeu ||
         (hd&&hd->type==H_THREAD))){
        set_err(c,ERR_INVALID_HANDLE);
        ret_stdcall(c,0,2); return; }
    /* phase176: ac4_metal_thread_priority_ok inlined;
     * was TRUE + host apply for any priority value. */
    { int32_t p=(int32_t)arg(c,1);
      if(!(p==-15 || (p>=-2 && p<=2) || p==15)){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,2); return; } }
    if((int32_t)arg(c,1)>0) io_add(&io_stats.thr_prio_hi,1);
    else if((int32_t)arg(c,1)<0) io_add(&io_stats.thr_prio_lo,1);
    if(hd&&hd->type==H_THREAD&&hd->thread)
        ac4_thread_set_priority(hd->thread,(int32_t)arg(c,1));
    ret_stdcall(c,1,2); }
void ac4_k32_SetThreadPriorityBoost(Cpu*c){
    /* phase182: ac4_metal_thread_boost_ok inlined;
     * was TRUE for any handle. Windows needs a
     * thread handle (pseudo current counts), else
     * FALSE/ERROR_INVALID_HANDLE. */
    Handle*hd=handle_get(arg(c,0));
    if(!(arg(c,0)==0xfffffffeu ||
         (hd&&hd->type==H_THREAD))){
        set_err(c,ERR_INVALID_HANDLE);
        ret_stdcall(c,0,2); return; }
    ret_stdcall(c,1,2); }
void ac4_k32_SetPriorityClass(Cpu*c){
    /* phase185: process handle bound, see above. */
    if(arg(c,0)!=0xffffffffu){
        set_err(c,ERR_INVALID_HANDLE);
        ret_stdcall(c,0,2); return; }
    /* phase177: ac4_metal_priority_class_ok inlined;
     * was TRUE for any class value. */
    uint32_t cls=arg(c,1),bg=cls&0x300000u,
             base=cls&~0x300000u;
    if(bg==0x300000u || (!base && !bg) ||
       (base && base!=0x40u && base!=0x4000u &&
        base!=0x20u && base!=0x8000u &&
        base!=0x80u && base!=0x100u)){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,2); return; }
    ret_stdcall(c,1,2); }
void ac4_k32_WaitForMultipleObjectsEx(Cpu*c){
    /* Phase 17: alertable => deliver queued APCs, return 0xc0.
     * Consume semantics match WaitForMultipleObjects: peek all,
     * consume only winner (wait-any) / all (wait-all), WAIT_FAILED
     * on invalid handle (old Ex version consumed every scanned
     * auto-reset/semaphore and hung on invalid handles). */
    uint32_t count=arg(c,0),arr=arg(c,1),wait_all=arg(c,2),timeout=arg(c,3),
             alertable=arg(c,4);
    if(!count||count>64||!guest_ok(c,arr,4*count)){
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,WAIT_FAILED,5); return; }
    int w25=cs25_wait_begin(c,alertable?"wfmoex-alert":"wfmoex",arr,timeout);
    cs25_wait_handles(w25,c,count,arr);
    uint64_t deadline=mono_us()+(uint64_t)timeout*1000ull;
    /* APCs queue only on the issuing thread (file_ex_common,
     * same thread), so a pending APC is visible before the
     * wait and none can arrive during it: check once, then
     * condvar-sleep like WFMO (was 1ms poll). */
    if(alertable&&apc_pending()){ cs25_wait_end(w25);
        apc_deliver_current(c);
        ret_stdcall(c,WAIT_IO_COMPLETION,5); return; }
    glock();
    for(;;){
        uint32_t first=WAIT_TIMEOUT;
        int r=wfmo_try_consume_locked(c,count,arr,wait_all,&first);
        if(r<0){ gunlock(); cs25_wait_end(w25);
            set_err(c,ERR_INVALID_HANDLE);
            ret_stdcall(c,WAIT_FAILED,5); return; }
        if(r){ gunlock(); cs25_wait_end(w25);
            ret_stdcall(c,WAIT_OBJECT_0+(wait_all?0:first),5); return; }
        if(timeout==0||(timeout!=0xffffffffu&&mono_us()>=deadline)){
            gunlock(); cs25_wait_end(w25);
            ret_stdcall(c,WAIT_TIMEOUT,5); return; }
        wait_cond_sleep(timeout,deadline);
    } }
void ac4_k32_MoveFileA(Cpu*c){ char a[512],b[512],ra[1024],rb[1024],src[1024],dst[1024];
    /* phase252: ac4_metal_file_path_error inlined; was
     * FALSE with stale last-error on unreadable path.
     * Readable paths exact prior. */
    if(guest_str(c,arg(c,0),a,sizeof a)<0||guest_str(c,arg(c,1),b,sizeof b)<0){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,2); return; }
    normalize_rel(a,ra,sizeof ra); normalize_rel(b,rb,sizeof rb);
    w36_event("move",ra,rb); W22(copy_move);
    if(!resolve_read(ra,src,sizeof src)){ set_err(c,ERR_FILE_NOT_FOUND); ret_stdcall(c,0,2); return; }
    /* MoveFileA has no replace flag: existing dest fails (old
     * code overwrote) and source was never deleted. */
    char ex[1024];
    if(resolve_read(rb,ex,sizeof ex)){ W22(copy_exists);
        set_err(c,ERR_ALREADY_EXISTS); ret_stdcall(c,0,2); return; }
    save_path_for(rb,dst,sizeof dst);
    int ok=copy_file(src,dst);
    if(ok){ char sv[1024];
        if(resolve_ci(G.save_root,ra,sv,sizeof sv)&&!is_dir_path(sv))
            remove(sv); /* bundle source stays (never modified) */ }
    if(!ok) set_err(c,ERR_ACCESS_DENIED);
    ret_stdcall(c,ok?1:0,2); }
void ac4_k32_CopyFileA(Cpu*c){ char a[512],b[512],ra[1024],rb[1024],src[1024],dst[1024];
    /* phase252: same unreadable-path error bound. */
    if(guest_str(c,arg(c,0),a,sizeof a)<0||guest_str(c,arg(c,1),b,sizeof b)<0){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,3); return; }
    normalize_rel(a,ra,sizeof ra); normalize_rel(b,rb,sizeof rb);
    w36_event("copy",ra,rb); W22(copy_move);
    if(!resolve_read(ra,src,sizeof src)){ set_err(c,ERR_FILE_NOT_FOUND); ret_stdcall(c,0,3); return; }
    /* bFailIfExists (arg2) was ignored: always overwrote. */
    char ex[1024];
    if(arg(c,2)&&resolve_read(rb,ex,sizeof ex)){ W22(copy_exists);
        set_err(c,ERR_FILE_EXISTS); ret_stdcall(c,0,3); return; }
    save_path_for(rb,dst,sizeof dst);
    int ok=copy_file(src,dst);
    if(!ok) set_err(c,ERR_ACCESS_DENIED);
    ret_stdcall(c,ok?1:0,3); }
void ac4_k32_RemoveDirectoryA(Cpu*c){ char a[512],ra[1024],p[1024];
    /* phase252: same unreadable-path error bound. */
    if(guest_str(c,arg(c,0),a,sizeof a)<0){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,1); return; }
    normalize_rel(a,ra,sizeof ra);
    if(resolve_ci(G.save_root,ra,p,sizeof p)&&rmdir(p)==0){ ret_stdcall(c,1,1); return; }
    set_err(c,ERR_PATH_NOT_FOUND); ret_stdcall(c,0,1); }
void ac4_k32_SetFileAttributesA(Cpu*c){ char p[1024];
    /* phase179: ac4_metal_file_attrs_ok inlined; was
     * TRUE even for nonexistent paths. Error already
     * set by file_attrs_common (FILE/PATH_NOT_FOUND),
     * same as GetFileAttributesA. */
    if(guest_str(c,arg(c,0),p,sizeof p)<0){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,2); return; }
    if(file_attrs_common(c,p)==0xffffffffu){
        ret_stdcall(c,0,2); return; }
    ret_stdcall(c,1,2); }
void ac4_k32_GetFileTime(Cpu*c){
    Handle*hd=file_pin(arg(c,0),NULL,0);
    if(!hd){ set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0,4); return; }
    /* phase180: ac4_metal_filetime_ptrs_ok inlined;
     * NULL FILETIME outs are legal, a non-NULL out
     * truncated at guest end was skipped with TRUE
     * returned (guest reads garbage times). */
    if((arg(c,1)&&!guest_ok(c,arg(c,1),8))||
       (arg(c,2)&&!guest_ok(c,arg(c,2),8))||
       (arg(c,3)&&!guest_ok(c,arg(c,3),8))){
        file_unpin(hd);
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,4); return; }
    if(hd->f&&acc_can_write(hd->access)) fflush(hd->f);
    struct stat st;
    int ok=hd->is_dir?stat(hd->hostpath,&st)==0
                     :fstat(fileno(hd->f),&st)==0;
    file_unpin(hd);
    if(!ok){ set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0,4); return; }
    W22(filetime_fill);
    if(guest_ok(c,arg(c,1),8)) mem_w64(c,arg(c,1),filetime_of(st.st_ctime));
    if(guest_ok(c,arg(c,2),8)) mem_w64(c,arg(c,2),filetime_of(st.st_atime));
    if(guest_ok(c,arg(c,3),8)) mem_w64(c,arg(c,3),filetime_of(st.st_mtime));
    ret_stdcall(c,1,4); }
void ac4_k32_SetFileTime(Cpu*c){
    /* Round28: was unconditional TRUE (save timestamps never
     * applied, bad handles succeeded). Apply access/write
     * FILETIMEs via utime on the save-side host path; creation
     * time has no POSIX equivalent and is ignored. Bundle
     * files are never touched. */
    Handle*hd=file_pin(arg(c,0),NULL,0);
    if(!hd){ set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0,4); return; }
    /* phase180: same optional-pointer bound as
     * GetFileTime; a truncated non-NULL FILETIME
     * was ignored with TRUE returned. */
    if((arg(c,1)&&!guest_ok(c,arg(c,1),8))||
       (arg(c,2)&&!guest_ok(c,arg(c,2),8))||
       (arg(c,3)&&!guest_ok(c,arg(c,3),8))){
        file_unpin(hd);
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,4); return; }
    char hostpath[1024];
    snprintf(hostpath,sizeof hostpath,"%s",hd->hostpath);
    if(hd->f&&acc_can_write(hd->access)) fflush(hd->f);
    file_unpin(hd);
    if(strncmp(hostpath,G.save_root,strlen(G.save_root))){
        set_err(c,ERR_ACCESS_DENIED); ret_stdcall(c,0,4); return; }
    struct stat st; if(stat(hostpath,&st)!=0){
        set_err(c,ERR_FILE_NOT_FOUND); ret_stdcall(c,0,4); return; }
    struct utimbuf ub; ub.actime=st.st_atime; ub.modtime=st.st_mtime;
    int any=0;
    if(guest_ok(c,arg(c,2),8)){ uint64_t ft=mem_r64(c,arg(c,2));
        if(ft){ ub.actime=(long)(ft/10000000ull-11644473600ull); any=1; } }
    if(guest_ok(c,arg(c,3),8)){ uint64_t ft=mem_r64(c,arg(c,3));
        if(ft){ ub.modtime=(long)(ft/10000000ull-11644473600ull); any=1; } }
    if(any&&utime(hostpath,&ub)!=0){
        set_err(c,ERR_ACCESS_DENIED); ret_stdcall(c,0,4); return; }
    ret_stdcall(c,1,4); }
void ac4_k32_GetFileInformationByHandle(Cpu*c){
    uint32_t buf=arg(c,1);
    Handle*hd=file_pin(arg(c,0),NULL,0);
    /* phase260: ac4_metal_file_info_error inlined; was
     * ERROR_INVALID_HANDLE for a valid handle with an
     * unreadable out struct too. Bad handle exact prior
     * (6, first), bad out alone now 87, nothing written
     * either way; valid calls exact prior. */
    if(!hd||!guest_ok(c,buf,52)){ if(hd) file_unpin(hd);
        set_err(c,hd?ERR_INVALID_PARAMETER:ERR_INVALID_HANDLE);
        ret_stdcall(c,0,2); return; }
    if(!file_lock_handle(hd)){ file_unpin(hd);
        set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0,2); return; }
    if(hd->f&&acc_can_write(hd->access)) fflush(hd->f);
    memset(c->mem+buf,0,52);
    mem_w32(c,buf,hd->is_dir?0x10u:0x80u); /* DIRECTORY / NORMAL */
    { struct stat st;
      int have=hd->is_dir?stat(hd->hostpath,&st)==0
                         :fstat(fileno(hd->f),&st)==0;
      if(have){ W22(filetime_fill);
        /* size from the same stat (round28: was seek-to-END,
         * discarding the streaming stdio buffer) */
        uint64_t sz=hd->is_dir?0:(uint64_t)st.st_size;
        mem_w32(c,buf+28,(uint32_t)(sz>>32));
        mem_w32(c,buf+32,(uint32_t)sz);
        mem_w64(c,buf+4,filetime_of(st.st_ctime));
        mem_w64(c,buf+12,filetime_of(st.st_atime));
        mem_w64(c,buf+20,filetime_of(st.st_mtime));
        mem_w32(c,buf+40,st.st_nlink?(uint32_t)st.st_nlink:1);
        mem_w32(c,buf+44,(uint32_t)st.st_ino);
        mem_w32(c,buf+48,(uint32_t)((uint64_t)st.st_ino>>32)); }
      else mem_w32(c,buf+40,1); }
    pthread_mutex_unlock(hd->flock); file_unpin(hd);
    ret_stdcall(c,1,2); }
void ac4_k32_FindFirstFileExA(Cpu*c){
    uint32_t saved_esp=c->esp;
    mem_w32(c,c->esp+8,arg(c,2));
    ac4_k32_FindFirstFileA(c);
    uint32_t r=c->eax; c->esp=saved_esp;
    ret_stdcall(c,r,6); }
static int lock_common(Cpu*c,uint64_t off,uint64_t len,int exclusive,
                       int fail_immediately){
    Handle*hd=file_pin(arg(c,0),NULL,0);
    if(!hd||hd->is_dir){ if(hd) file_unpin(hd);
        set_err(c,ERR_INVALID_HANDLE); return 0; }
    char hostpath[1024];
    snprintf(hostpath,sizeof hostpath,"%s",hd->hostpath);
    file_unpin(hd);
    if(!len){ set_err(c,ERR_INVALID_PARAMETER); return 0; }
    for(;;){
        if(file_lock_acquire(arg(c,0),hostpath,off,len,exclusive)){
            IO28(lock_ok); return 1; }
        if(fail_immediately){ IO28(lock_conflict);
            set_err(c,33); /* ERROR_LOCK_VIOLATION */ return 0; }
        sleep_ms(1); /* Win32 blocks; holder is a guest thread */
    }
}
void ac4_k32_LockFile(Cpu*c){
    uint64_t off=((uint64_t)arg(c,2)<<32)|arg(c,1);
    uint64_t len=((uint64_t)arg(c,4)<<32)|arg(c,3);
    ret_stdcall(c,lock_common(c,off,len,1,1)?1:0,5); }
void ac4_k32_UnlockFile(Cpu*c){
    uint64_t off=((uint64_t)arg(c,2)<<32)|arg(c,1);
    uint64_t len=((uint64_t)arg(c,4)<<32)|arg(c,3);
    Handle*hd=file_pin(arg(c,0),NULL,0);
    if(!hd){ set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0,5); return; }
    file_unpin(hd);
    if(file_lock_release(arg(c,0),off,len)){ IO28(unlock_ok);
        ret_stdcall(c,1,5); return; }
    IO28(unlock_bad); set_err(c,158); /* ERROR_NOT_LOCKED */
    ret_stdcall(c,0,5); }
void ac4_k32_LockFileEx(Cpu*c){
    uint32_t flags=arg(c,1),ov=arg(c,5);
    /* phase238: ac4_metal_lockfileex_args_ok inlined;
     * was unknown flag bits dropped and any dwReserved
     * accepted. Valid flags/reserved exact prior; rejects
     * take no lock. */
    if(!(arg(c,2)==0u&&(flags&~3u)==0u)){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,6); return; }
    uint64_t len=((uint64_t)arg(c,4)<<32)|arg(c,3);
    int bad=0; int64_t off=overlapped_offset_checked(c,ov,&bad);
    if(bad||off<0){ set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,6); return; }
    int ok=lock_common(c,(uint64_t)off,len,!!(flags&2),!!(flags&1));
    if(ok&&ov&&guest_ok(c,ov,20)){
        mem_w32(c,ov,0); mem_w32(c,ov+4,0); }
    ret_stdcall(c,ok?1:0,6); }
void ac4_k32_GetOverlappedResult(Cpu*c){
    uint32_t ov=arg(c,1), outp=arg(c,2);
    /* Round28: validate handle + OVERLAPPED + out-pointer, and
     * report STATUS_PENDING as ERROR_IO_INCOMPLETE (996) when
     * wait=FALSE instead of fake success with stale bytes. Our
     * transfers complete synchronously, so pending here is a
     * guest-initialized/stale struct -- truthful incomplete is
     * the only non-invented answer. */
    Handle*hd=file_pin(arg(c,0),NULL,0);
    if(!hd||!ov||!guest_ok(c,ov,20)||!guest_ok(c,outp,4)){
        if(hd) file_unpin(hd);
        IO28(getov_bad); set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,4); return; }
    file_unpin(hd);
    uint32_t bytes=mem_r32(c,ov+4);
    uint32_t internal=mem_r32(c,ov);
    if(guest_ok(c,outp,4)) mem_w32(c,outp,bytes);
    { long seq=overlapped_log_sample(internal==0xc0000011u);
      if(seq>=0)
        fprintf(stderr,"AC4 GetOverlappedResult seq=%ld ov=0x%x internal=0x%x bytes=%u wait=%u h=0x%x tid=%u ret=0x%x\n",
            seq,ov,internal,bytes,arg(c,3),arg(c,0),
            ac4_teb_r32(c,0x24),mem_r32(c,c->esp)); }
    if(internal==0x103u){ IO28(getov_incomplete);
        set_err(c,996); /* ERROR_IO_INCOMPLETE */
        ret_stdcall(c,0,4); return; }
    if(internal==0xc0000011u){ IO28(getov_eof);
        set_err(c,38); ret_stdcall(c,0,4); return; }
    if(internal){ set_err(c,ERR_ACCESS_DENIED);
        ret_stdcall(c,0,4); return; }
    IO28(getov_ok); set_err(c,ERR_SUCCESS);
    ret_stdcall(c,1,4); }
void ac4_k32_CancelIo(Cpu*c){
    /* Synchronous transfers: nothing to cancel on a real file
     * handle (success); invalid handles fail (was always TRUE). */
    Handle*hd=file_pin(arg(c,0),NULL,0);
    if(!hd){ IO28(cancel_bad); set_err(c,ERR_INVALID_HANDLE);
        ret_stdcall(c,0,1); return; }
    file_unpin(hd); IO28(cancel_ok); ret_stdcall(c,1,1); }
void ac4_k32_PeekNamedPipe(Cpu*c){ set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0,6); }
void ac4_k32_ReadConsoleInputA(Cpu*c){
    if(guest_ok(c,arg(c,2),4)) mem_w32(c,arg(c,2),0);
    set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0,4); }
void ac4_k32_FlushConsoleInputBuffer(Cpu*c){
    /* phase187: ac4_metal_console_flush_ok inlined;
     * was TRUE for any handle. Only the std-in
     * handle is a console input handle here. */
    if(arg(c,0)!=STD_IN_HANDLE){
        set_err(c,ERR_INVALID_HANDLE);
        ret_stdcall(c,0,1); return; }
    ret_stdcall(c,1,1); }
void ac4_k32_SetStdHandle(Cpu*c){
    /* phase178: ac4_metal_std_handle_ok inlined;
     * was TRUE for any selector. */
    int32_t which=(int32_t)arg(c,0);
    if(!(which==-10 || which==-11 || which==-12)){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,2); return; }
    ret_stdcall(c,1,2); }
static uint32_t call_guest_stdcall(Cpu*c,uint32_t va,const uint32_t*args,int nargs){
    Ac4Fn fn=ac4_lookup_fn(va);
    if(!fn) ac4_unknown_va(c,va,"call_guest");
    uint32_t saved_esp=c->esp, saved_eip=c->eip;
    for(int i=nargs-1;i>=0;i--) ac4_push32(c,args[i]);
    ac4_push32(c,0xdead0002u);
    fn(c);
    uint32_t r=c->eax; c->esp=saved_esp; c->eip=saved_eip;
    return r;
}
void ac4_k32_EnumSystemLocalesA(Cpu*c){
    uint32_t cb=arg(c,0); W22(locale_info);
    /* phase190: ac4_metal_enum_locales_ok inlined;
     * was TRUE for dwFlags 0/unknown bits and when
     * the string alloc failed (no callback ran). */
    if(!cb||!arg(c,1)||(arg(c,1)&~7u)){
        set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,2); return; }
    /* callback receives LCID as 8-digit hex string (old code
     * passed "en_US", which no LCID parser accepts) */
    uint32_t s=heap_alloc_raw(c,16,0);
    if(!s){ set_err(c,ERR_NOT_ENOUGH_MEMORY);
        ret_stdcall(c,0,2); return; }
    guest_put_str(c,s,"00000409",16);
    { uint32_t a[1]={s}; call_guest_stdcall(c,cb,a,1); }
    ret_stdcall(c,1,2); }
void ac4_k32_SetEnvironmentVariableA(Cpu*c){
    /* phase181: ac4_metal_env_name_ok inlined; was
     * unconditional TRUE, even for an unreadable or
     * empty name or a name containing '=' (Windows
     * fails ERROR_INVALID_PARAMETER). NULL value
     * (delete) stays legal, valid names exact prior. */
    char name[512];
    int n=guest_str(c,arg(c,0),name,sizeof name);
    if(n<=0 || strchr(name,'=')){
        set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,2); return; }
    ret_stdcall(c,1,2); }
/* ---- phase 37 private-profile (ini) persistence ----
 * Phase 36 census: 34 WritePrivateProfileStringW/run (17 Graphics_DX11
 * keys x2) to C:\AC4\save\Assassin's Creed IV Black Flag\Assassin4.ini,
 * all stubbed away, so every boot read back guest defaults. This is the
 * real Win32 profile API over the same guest path mapping as CreateFile:
 * reads resolve save-shadow then bundle (case-insensitive), writes land
 * under save_root only (bundle never modified; an existing bundle ini is
 * the copy-on-write starting content), parents created, flush is
 * tmp-file + fsync + rename so a crash cannot leave a torn ini.
 * Parse/serialize preserves unrelated lines, comments and order;
 * section/key match is case-insensitive, values are trimmed and one
 * pair of surrounding quotes is stripped on read (Win32 semantics).
 * UTF-16LE-BOM and UTF-8-BOM files are read; writes keep the loaded
 * text form (new files are plain text with CRLF, as Windows writes).
 * Env gate AC4_INI_PERSIST: unset = AC4_INI_PERSIST_DEFAULT below,
 * "0" = OFF (exact pre-37 stub answers, nothing written), other = ON.
 * Phase-37 A/B justified default ON: OFF guard cap6000 exit42 tex419;
 * ON boot1 (fresh save) exit42, 34 writes (zero batch then real
 * 1920x1080/4203/1...), ON boot2 (same save) exit42 tex419 buffer461
 * identical to OFF guard, Graphics reads 17/17 found, only 17 writes
 * (real values, no zero clobber), ini file stable. AC4_INI_PERSIST=0
 * remains the kill switch. Read/write value logging only under
 * AC4_TRACE_WATCH36 ([ini37] lines). */
#define AC4_INI_PERSIST_DEFAULT 1
static int ini_persist_on(void){ static int v=-1;
    if(v<0){ const char*e=getenv("AC4_INI_PERSIST");
        v=(e&&e[0]) ? (e[0]!='0') : AC4_INI_PERSIST_DEFAULT;
        if(v&&ac4_watch36_on()) fprintf(stderr,
            "[ini37] AC4_INI_PERSIST on (default=%d)\n",
            AC4_INI_PERSIST_DEFAULT); }
    return v; }
#ifdef AC4_IOS_SHIM
static pthread_mutex_t ini_lock = {{0}};
#else
static pthread_mutex_t ini_lock = PTHREAD_MUTEX_INITIALIZER;
#endif
#define INI_MAX_BYTES (4u<<20)
typedef struct { char**lines; int n, cap; } IniDoc;
static char*ini_strdup_n(const char*s,int n){
    char*p=malloc((size_t)n+1); if(!p) return NULL;
    memcpy(p,s,(size_t)n); p[n]=0; return p; }
static int ini_doc_add(IniDoc*d,const char*s,int n){
    if(d->n==d->cap){ int nc=d->cap?d->cap*2:64;
        char**nl=realloc(d->lines,(size_t)nc*sizeof(char*));
        if(!nl) return 0; d->lines=nl; d->cap=nc; }
    d->lines[d->n]=ini_strdup_n(s,n);
    return d->lines[d->n++]!=NULL; }
static void ini_doc_free(IniDoc*d){
    for(int i=0;i<d->n;i++) free(d->lines[i]);
    free(d->lines); d->lines=NULL; d->n=d->cap=0; }
static void ini_doc_del(IniDoc*d,int i){
    free(d->lines[i]);
    memmove(&d->lines[i],&d->lines[i+1],
            (size_t)(d->n-i-1)*sizeof(char*)); d->n--; }
/* Load + split into lines (no terminators kept). Missing file is an
 * empty doc, not an error: first boot reads defaults, first write
 * creates it. Returns 0 only on alloc/oversize failure. */
static int ini_load(const char*host,IniDoc*d){
    d->lines=NULL; d->n=d->cap=0;
    if(!host) return 1;
    FILE*f=fopen(host,"rb"); if(!f) return 1;
    fseek(f,0,SEEK_END); long sz=ftell(f); fseek(f,0,SEEK_SET);
    if(sz<0||(unsigned long)sz>INI_MAX_BYTES){ fclose(f); return 0; }
    unsigned char*raw=malloc((size_t)sz+2);
    if(!raw){ fclose(f); return 0; }
    size_t got=sz?fread(raw,1,(size_t)sz,f):0; fclose(f);
    char*text=NULL;
    if(got>=2&&raw[0]==0xff&&raw[1]==0xfe){ /* UTF-16LE -> UTF-8 BMP */
        text=malloc(got*2+1); if(!text){ free(raw); return 0; }
        int ti=0;
        for(size_t i=2;i+1<got;i+=2){ unsigned w=raw[i]|(raw[i+1]<<8);
            if(w<0x80) text[ti++]=(char)w;
            else if(w<0x800){ text[ti++]=(char)(0xc0|(w>>6));
                text[ti++]=(char)(0x80|(w&0x3f)); }
            else { text[ti++]=(char)(0xe0|(w>>12));
                text[ti++]=(char)(0x80|((w>>6)&0x3f));
                text[ti++]=(char)(0x80|(w&0x3f)); } }
        text[ti]=0;
    } else {
        size_t off=(got>=3&&raw[0]==0xef&&raw[1]==0xbb&&raw[2]==0xbf)?3:0;
        text=ini_strdup_n((char*)raw+off,(int)(got-off));
        if(!text){ free(raw); return 0; }
    }
    free(raw);
    int ok=1; char*s=text;
    while(ok&&*s){ char*e=s; while(*e&&*e!='\n') e++;
        int len=(int)(e-s); if(len>0&&s[len-1]=='\r') len--;
        ok=ini_doc_add(d,s,len);
        s=*e?e+1:e; }
    free(text);
    if(!ok) ini_doc_free(d);
    return ok; }
static const char*ini_trim_l(const char*s){
    while(*s==' '||*s=='\t') s++; return s; }
static int ini_trim_len(const char*s,int n){
    while(n>0&&(s[n-1]==' '||s[n-1]=='\t'||s[n-1]=='\r')) n--; return n; }
/* 1 + name span if line is [section] (leading space ok, ;/# comment no) */
static int ini_section_span(const char*line,const char**name,int*len){
    const char*s=ini_trim_l(line);
    if(*s!='[') return 0;
    const char*e=strchr(s,']'); if(!e) return 0;
    const char*n=ini_trim_l(s+1);
    *name=n; *len=ini_trim_len(n,(int)(e-n)); return 1; }
static int ini_span_eq_ci(const char*s,int n,const char*word){
    int i=0; for(;i<n&&word[i];i++){ char x=s[i],y=word[i];
        if(x>='A'&&x<='Z')x+=32; if(y>='A'&&y<='Z')y+=32;
        if(x!=y) return 0; }
    return i==n&&!word[i]; }
/* 1 + key/value spans if line is key=value (not comment/section) */
static int ini_kv_span(const char*line,const char**k,int*klen,
                       const char**v,int*vlen){
    const char*s=ini_trim_l(line);
    if(!*s||*s==';'||*s=='#'||*s=='[') return 0;
    const char*eq=strchr(s,'='); if(!eq) return 0;
    *k=s; *klen=ini_trim_len(s,(int)(eq-s));
    const char*val=ini_trim_l(eq+1);
    int vl=ini_trim_len(val,(int)strlen(val));
    if(vl>=2&&val[0]=='"'&&val[vl-1]=='"'){ val++; vl-=2; }
    *v=val; *vlen=vl; return *klen>0; }
/* Find value; 1 + malloc'd copy if present. */
static int ini_find(const IniDoc*d,const char*sec,const char*key,char**out){
    int in_sec=0;
    for(int i=0;i<d->n;i++){ const char*nm; int nl;
        if(ini_section_span(d->lines[i],&nm,&nl)){
            in_sec=ini_span_eq_ci(nm,nl,sec); continue; }
        if(!in_sec) continue;
        const char*k,*v; int kl,vl;
        if(ini_kv_span(d->lines[i],&k,&kl,&v,&vl)
           &&ini_span_eq_ci(k,kl,key)){
            *out=ini_strdup_n(v,vl); return *out!=NULL; } }
    return 0; }
/* Collect section names (sec==NULL) or key names in sec, each malloc'd.
 * Caller frees entries + array. Returns count or -1 on alloc failure. */
static int ini_names(const IniDoc*d,const char*sec,char***out){
    char**arr=NULL; int n=0,cap=0,in_sec=sec==NULL;
    for(int i=0;i<d->n;i++){ const char*nm; int nl; const char*name=NULL;
        int len=0;
        if(ini_section_span(d->lines[i],&nm,&nl)){
            if(sec){ in_sec=ini_span_eq_ci(nm,nl,sec); continue; }
            name=nm; len=nl;
        } else if(sec&&in_sec){ const char*k,*v; int kl,vl;
            if(!ini_kv_span(d->lines[i],&k,&kl,&v,&vl)) continue;
            name=k; len=kl;
        } else continue;
        int dup=0;
        for(int j=0;j<n;j++) if(ini_span_eq_ci(name,len,arr[j])) dup=1;
        if(dup) continue;
        if(n==cap){ int nc=cap?cap*2:16;
            char**na=realloc(arr,(size_t)nc*sizeof(char*));
            if(!na){ for(int j=0;j<n;j++)free(arr[j]); free(arr); return -1; }
            arr=na; cap=nc; }
        arr[n]=ini_strdup_n(name,len);
        if(!arr[n]){ for(int j=0;j<n;j++)free(arr[j]); free(arr); return -1; }
        n++; }
    *out=arr; return n; }
/* Resolve guest ini path: rel + read host (save shadow, then bundle;
 * NULL if neither exists) + write host (always under save_root). */
static void ini_paths(const char*guest,char*rel,int relcap,
                      char*read_host,int rhcap,char*write_host,int whcap){
    normalize_rel(guest,rel,relcap);
    if(!resolve_read(rel,read_host,rhcap)) read_host[0]=0;
    save_path_for(rel,write_host,whcap); }
static int ini_flush(const IniDoc*d,const char*write_host){
    char tmp[1100]; snprintf(tmp,sizeof tmp,"%s.tmp37",write_host);
    char dir[1100]; snprintf(dir,sizeof dir,"%s",tmp); make_parents(dir);
    FILE*f=fopen(tmp,"wb"); if(!f) return 0;
    int ok=1;
    for(int i=0;i<d->n&&ok;i++){
        size_t l=strlen(d->lines[i]);
        ok=fwrite(d->lines[i],1,l,f)==l&&fwrite("\r\n",1,2,f)==2; }
    if(ok&&fflush(f)!=0) ok=0;
    if(ok&&fsync(fileno(f))!=0) ok=0;
    if(fclose(f)!=0) ok=0;
    if(ok&&rename(tmp,write_host)!=0) ok=0;
    if(!ok) remove(tmp);
    return ok; }
/* Copy a double-null name list into guest buf (wide). Win32: returns
 * chars copied excluding the final null; buffer too small -> size-2. */
static uint32_t ini_put_names(Cpu*c,uint32_t buf,uint32_t cap,
                              char**names,int n){
    /* phase156: cap was trusted with no guest check, so a
     * buf near/past guest end wrote the name list past
     * guest memory. Clamp cap (WCHARs) to what fits. */
    if(!buf||buf>=c->mem_size) return 0;
    { uint64_t fit=(c->mem_size-buf)/2;
      if((uint64_t)cap>fit) cap=(uint32_t)fit; }
    if(cap<2) return 0;
    uint32_t pos=0; int truncated=0;
    for(int i=0;i<n;i++){ uint32_t l=(uint32_t)strlen(names[i]);
        if(pos+l+2>cap){ truncated=1; break; }
        for(uint32_t j=0;j<l;j++) mem_w16(c,buf+2*(pos+j),(uint8_t)names[i][j]);
        pos+=l; mem_w16(c,buf+2*pos,0); pos++; }
    mem_w16(c,buf+2*pos,0);
    return truncated?cap-2:pos; }
static int guest_low_on(void);
static int guest_low_key(const char*sec,const char*key);
static void guest_low_note_read(int lk,uint32_t was);
/* phase169: ac4_metal_profile_str_chars/_ok inlined
 * via guest_ok; no-buffer/cap-0 return exact prior. */
static uint32_t profile_put_wstr(Cpu*c,uint32_t buf,
                                 uint32_t cap,const char*s,
                                 int trunc_always){
    uint32_t l=(uint32_t)strlen(s);
    if(!cap||(!buf&&!trunc_always)) return l;
    if(!buf) return l<cap?l:cap-1;
    uint32_t chars=l<cap?l:cap-1;
    if(!guest_ok(c,buf,2ull*((uint64_t)chars+1))) return 0;
    guest_put_wstr(c,buf,s,cap); return chars; }
void ac4_k32_GetPrivateProfileStringW(Cpu*c){
    char def[512]; uint32_t buf=arg(c,3),cap=arg(c,4);
    if(guest_wstr(c,arg(c,2),def,sizeof def)<0) def[0]=0;
    if(!ini_persist_on()){ /* exact pre-37 stub, except
         * round5 guest-Low quality keys read "0" as IntW */
        char sec[256],key[256];
        { int lk=(guest_low_on()&&arg(c,0)&&arg(c,1)
           &&guest_wstr(c,arg(c,0),sec,sizeof sec)>=0
           &&guest_wstr(c,arg(c,1),key,sizeof key)>=0)
           ?guest_low_key(sec,key):-1;
          if(lk>=0){ guest_low_note_read(lk,0);
            /* phase169: "0"+NUL must fit guest */
            if(buf&&cap>1&&!guest_ok(c,buf,4)){
                ret_stdcall(c,0,6); return; }
            if(buf&&cap) guest_put_wstr(c,buf,"0",cap);
            ret_stdcall(c,cap>1?1:0,6); return; } }
        ret_stdcall(c,profile_put_wstr(c,buf,cap,def,0),6);
        return; }
    char sec[256],key[256],file[512];
    int have_sec=arg(c,0)&&guest_wstr(c,arg(c,0),sec,sizeof sec)>=0;
    int have_key=arg(c,1)&&guest_wstr(c,arg(c,1),key,sizeof key)>=0;
    if(guest_wstr(c,arg(c,5),file,sizeof file)<0) file[0]=0;
    /* Round5: string read of a quality key must agree with
     * the IntW guest-Low override (guest proven IntW-only
     * for Graphics_DX11, harness census; consistency only,
     * section/key-name lists untouched). */
    { int lk=(have_sec&&have_key&&guest_low_on())
       ?guest_low_key(sec,key):-1;
      if(lk>=0){ guest_low_note_read(lk,0);
        if(buf&&cap>1&&!guest_ok(c,buf,4)){ /* phase169 */
            ret_stdcall(c,0,6); return; }
        if(buf&&cap) guest_put_wstr(c,buf,"0",cap);
        ret_stdcall(c,cap>1?1:0,6); return; } }
    char rel[1024],rh[1024],wh[1024];
    ini_paths(file,rel,sizeof rel,rh,sizeof rh,wh,sizeof wh);
    pthread_mutex_lock(&ini_lock);
    IniDoc d; int loaded=ini_load(rh[0]?rh:NULL,&d);
    uint32_t ret;
    if(!loaded){ ret=profile_put_wstr(c,buf,cap,def,0); }
    else if(!have_sec||!have_key){ /* section names / key names */
        char**names=NULL;
        int n=ini_names(&d,have_sec?sec:NULL,&names);
        ret=n<0?0:ini_put_names(c,buf,cap,names,n);
        for(int i=0;i<n;i++) free(names[i]); free(names);
        if(ac4_watch36_on()) fprintf(stderr,
            "[ini37] read-names sec=%s file=%s count=%d\n",
            have_sec?sec:"(all)",file,n);
    } else {
        char*val=NULL; int found=ini_find(&d,sec,key,&val);
        const char*use=found?val:def;
        /* phase169: Win32 truncation return, guest-fit */
        ret=profile_put_wstr(c,buf,cap,use,1);
        if(ac4_watch36_on()) fprintf(stderr,
            "[ini37] read sec=%s key=%s default=%s -> %s (%s) file=%s\n",
            sec,key,def,use,found?"found":"default",file);
        free(val);
    }
    ini_doc_free(&d);
    pthread_mutex_unlock(&ini_lock);
    ret_stdcall(c,ret,6); }
/* Phase93 round4 guest Low preset: guest defaults are HIGH
 * (Env3 Tex2 Shadow2 Refl2, GodRays/MotionBlur/SSAO/VolFog=1,
 * AA=1) and persist in Assassin4.ini, so host fx0 alone left
 * the guest issuing high-quality work. Host harness cap3000
 * A/B: all-low Draw6992->5309 Dispatch2178->0 CopyRegion
 * 1821->6 OMSet9533->5309 DSV15->9, ini written back low
 * unclamped (0 = valid low/off every knob); GodRays+
 * MotionBlur+SSAO=0 alone killed dispatch+copy class.
 * At fx0 (AC4_FX_QUALITY=0, exported by AC4Settings) return
 * 0 for quality keys only. Display/refresh/adapter/VSync
 * untouched (phase86 display-size crash guard; present
 * pacing guarded). Round5: quality-key writes suppressed
 * while on (writeback pollution, see WritePrivateProfile).
 * AC4_GUEST_LOW=0 kill switch; env
 * unset (host harness) = exact prior behaviour. */
static int guest_low_on(void){ static int v=-1;
    if(v<0){ const char*fx=getenv("AC4_FX_QUALITY");
        const char*g=getenv("AC4_GUEST_LOW");
        v=(fx&&fx[0]=='0'&&!fx[1]&&!(g&&g[0]=='0'))?1:0; }
    return v; }
static const char*guest_low_keys[]={"AntiAliasingMode",
    "EnvironmentQuality","TextureQuality","ShadowQuality",
    "ReflectionQuality","GodRays","MotionBlur","SSAO",
    "UseVolumetricFog","ApexParticles",NULL};
static int guest_low_key(const char*sec,const char*key){
    const char**keys=guest_low_keys;
    if(!sec||!key) return -1;
    const char*s1="Graphics_DX11"; int i=0;
    while(s1[i]&&sec[i]&&
        (s1[i]|32)==(sec[i]|32)) i++;
    if(s1[i]||sec[i]) return -1;
    for(int k=0;keys[k];k++){ const char*a=keys[k]; i=0;
        while(a[i]&&key[i]&&(a[i]|32)==(key[i]|32)) i++;
        if(!a[i]&&!key[i]) return k; }
    return -1; }
/* Round16: one counting/logging path for every guest-Low
 * override (IntW/StringW, ini persist on/off). Before, only
 * IntW+persist-on counted, so the verdict total undercounted
 * and per-knob proof was stderr-only. */
static void guest_low_note_read(int lk,uint32_t was){
    static unsigned seen[10];
    if(lk<0||lk>=10) return;
    io_add(&io_stats.guest_low_reads,1);
    io_add(&io_stats.guest_low_key_reads[lk],1);
    if(!seen[lk]++) fprintf(stderr,
        "[guest-low] %s %u->0 (fx0 Low preset)\n",
        guest_low_keys[lk],was); }
void ac4_k32_GetPrivateProfileIntW(Cpu*c){
    uint32_t def=arg(c,2);
    char sec[256],key[256],file[512];
    if(!ini_persist_on()){
        { int lk=(guest_low_on()
           &&guest_wstr(c,arg(c,0),sec,sizeof sec)>=0
           &&guest_wstr(c,arg(c,1),key,sizeof key)>=0)
           ?guest_low_key(sec,key):-1;
          if(lk>=0){ guest_low_note_read(lk,def); def=0; } }
        ret_stdcall(c,def,4); return; }
    if(guest_wstr(c,arg(c,0),sec,sizeof sec)<0) sec[0]=0;
    if(guest_wstr(c,arg(c,1),key,sizeof key)<0) key[0]=0;
    if(guest_wstr(c,arg(c,3),file,sizeof file)<0) file[0]=0;
    char rel[1024],rh[1024],wh[1024];
    ini_paths(file,rel,sizeof rel,rh,sizeof rh,wh,sizeof wh);
    pthread_mutex_lock(&ini_lock);
    IniDoc d; char*val=NULL; int found=0;
    if(ini_load(rh[0]?rh:NULL,&d)){ found=ini_find(&d,sec,key,&val);
        ini_doc_free(&d); }
    pthread_mutex_unlock(&ini_lock);
    uint32_t ret=def; int parsed=0;
    if(found&&val){ const char*s=ini_trim_l(val); int neg=0;
        if(*s=='+'||*s=='-'){ neg=*s=='-'; s++; }
        int hex=s[0]=='0'&&(s[1]=='x'||s[1]=='X'); if(hex)s+=2;
        long long acc=0; int digits=0, bad=0;
        for(;*s;s++){ int dig;
            if(*s>='0'&&*s<='9') dig=*s-'0';
            else if(hex&&*s>='a'&&*s<='f') dig=*s-'a'+10;
            else if(hex&&*s>='A'&&*s<='F') dig=*s-'A'+10;
            else if(*s==' '||*s=='\t'){ /* trailing space ok if rest blank */
                const char*t=ini_trim_l(s); if(*t)bad=1; break; }
            else { bad=1; break; }
            if(!hex&&dig>9){ bad=1; break; }
            acc=acc*(hex?16:10)+dig; digits++;
            if(acc>0x7fffffffLL+1){ bad=1; break; } }
        if(digits&&!bad){ long long v=neg?-acc:acc;
            if(v>=-(long long)0x80000000LL&&v<=0x7fffffffLL){
                ret=(uint32_t)(int32_t)v; parsed=1; } } }
    if(ac4_watch36_on()) fprintf(stderr,
        "[ini37] read-int sec=%s key=%s default=%u -> %u (%s) file=%s\n",
        sec,key,def,ret,parsed?"found":(found?"unparsable":"default"),file);
    { int lk=guest_low_on()?guest_low_key(sec,key):-1;
      if(lk>=0){ guest_low_note_read(lk,ret); ret=0; } }
    free(val);
    ret_stdcall(c,ret,4); }
void ac4_k32_WritePrivateProfileStringW(Cpu*c){
    char sec[256],key[256],val[1024],file[512];
    int have_sec=arg(c,0)&&guest_wstr(c,arg(c,0),sec,sizeof sec)>=0;
    int have_key=arg(c,1)&&guest_wstr(c,arg(c,1),key,sizeof key)>=0;
    int have_val=arg(c,2)&&guest_wstr(c,arg(c,2),val,sizeof val)>=0;
    if(guest_wstr(c,arg(c,3),file,sizeof file)<0) file[0]=0;
    /* Round5 writeback pollution: round4 harness proved the
     * guest writes back the low values it read, unclamped.
     * Persisting them would keep the guest Low forever even
     * after the fx preset is raised (ini wins on relaunch,
     * override only fires at fx0). Suppress quality-key
     * writes while guest-Low is on (return success): the
     * ini keeps its pre-Low values, fx0 reads still return
     * 0, raising the preset + relaunch restores them.
     * In-game quality changes at fx0 likewise do not
     * persist -- the host preset governs at fx0.
     * AC4_GUEST_LOW=0: reads+writes exact prior. */
    if(have_sec&&guest_low_on()&&!have_key){
        /* Round6 save guard: deleting the whole Graphics_DX11
         * section at fx0 would also drop Display/VSync values
         * guest-Low must never touch; suppress like quality
         * key writes (success, ini preserved). */
        if(guest_low_key(sec,"SSAO")>=0){
            static unsigned sseen;
            if(!sseen++) fprintf(stderr,
                "[guest-low] section delete %s suppressed "
                "(ini keeps display+quality values)\n",sec);
            io_add(&io_stats.guest_low_writes_suppressed,1);
            ret_stdcall(c,1,4); return; } }
    if(have_sec&&have_key&&guest_low_on()){
        int lk=guest_low_key(sec,key);
        if(lk>=0){ static unsigned wseen[16];
            io_add(&io_stats.guest_low_writes_suppressed,1);
            if(lk<16&&!wseen[lk]++) fprintf(stderr,
                "[guest-low] write %s suppressed (ini keeps "
                "pre-Low value)\n",key);
            ret_stdcall(c,1,4); return; } }
    if(!ini_persist_on()){ /* exact pre-37 stub */
        if(ac4_watch36_on()) fprintf(stderr,
            "[watch36] WRITE-EVENT WritePrivateProfileStringW sec=%s key=%s file=%s (stub, nothing written)\n",
            have_sec?sec:"",have_key?key:"",file);
        w36_event("profile-write-counted",file,have_key?key:"");
        ret_stdcall(c,1,4); return; }
    w36_event("profile-write-counted",file,have_key?key:"");
    if(!have_sec&&!have_key&&!have_val){ ret_stdcall(c,1,4); return; }
    if(!have_sec||!file[0]){ set_err(c,ERR_INVALID_PARAMETER);
        ret_stdcall(c,0,4); return; }
    char rel[1024],rh[1024],wh[1024];
    ini_paths(file,rel,sizeof rel,rh,sizeof rh,wh,sizeof wh);
    pthread_mutex_lock(&ini_lock);
    IniDoc d; int ok=ini_load(rh[0]?rh:NULL,&d);
    if(ok&&!have_key){ /* delete whole section */
        int in_sec=0;
        for(int i=0;i<d.n;){ const char*nm; int nl;
            if(ini_section_span(d.lines[i],&nm,&nl)){
                in_sec=ini_span_eq_ci(nm,nl,sec);
                if(in_sec){ ini_doc_del(&d,i); continue; } }
            else if(in_sec){ ini_doc_del(&d,i); continue; }
            i++; }
    } else if(ok){ /* set or delete one key */
        int in_sec=0,sec_line=-1,sec_end=-1,key_line=-1;
        for(int i=0;i<d.n;i++){ const char*nm; int nl;
            if(ini_section_span(d.lines[i],&nm,&nl)){
                if(in_sec&&sec_end<0) sec_end=i;
                in_sec=ini_span_eq_ci(nm,nl,sec);
                if(in_sec&&sec_line<0) sec_line=i;
                continue; }
            if(in_sec){ const char*k,*v; int kl,vl;
                if(ini_kv_span(d.lines[i],&k,&kl,&v,&vl)
                   &&ini_span_eq_ci(k,kl,key)) key_line=i; } }
        if(in_sec&&sec_end<0) sec_end=d.n;
        if(!have_val){ if(key_line>=0) ini_doc_del(&d,key_line); }
        else { char line[1400];
            snprintf(line,sizeof line,"%s=%s",key,val);
            if(key_line>=0){ char*nl=ini_strdup_n(line,(int)strlen(line));
                if(nl){ free(d.lines[key_line]); d.lines[key_line]=nl; }
                else ok=0; }
            else if(sec_line>=0){ /* insert at end of section */
                ok=ini_doc_add(&d,line,(int)strlen(line));
                if(ok){ char*nl=d.lines[d.n-1];
                    memmove(&d.lines[sec_end+1],&d.lines[sec_end],
                            (size_t)(d.n-1-sec_end)*sizeof(char*));
                    d.lines[sec_end]=nl; } }
            else { char sh[300];
                snprintf(sh,sizeof sh,"[%s]",sec);
                ok=ini_doc_add(&d,sh,(int)strlen(sh))
                   &&ini_doc_add(&d,line,(int)strlen(line)); } }
    }
    if(ok) ok=ini_flush(&d,wh);
    ini_doc_free(&d);
    pthread_mutex_unlock(&ini_lock);
    if(ac4_watch36_on()) fprintf(stderr,
        "[ini37] write sec=%s key=%s value=%s file=%s -> %s ok=%d\n",
        sec,have_key?key:"(delete-section)",
        have_val?val:"(delete-key)",file,wh,ok);
    if(!ok){ fprintf(stderr,"AC4 ini37 write FAIL sec=%s key=%s file=%s\n",
                     sec,have_key?key:"",file);
        set_err(c,ERR_ACCESS_DENIED); }
    ret_stdcall(c,ok?1:0,4); }
void ac4_k32_GetPrivateProfileSectionNamesW(Cpu*c){
    if(!ini_persist_on()){ /* exact pre-37 stub */
        if(guest_ok(c,arg(c,0),4)){ mem_w16(c,arg(c,0),0);
            mem_w16(c,arg(c,0)+2,0); }
        ret_stdcall(c,0,3); return; }
    char file[512];
    if(guest_wstr(c,arg(c,2),file,sizeof file)<0) file[0]=0;
    char rel[1024],rh[1024],wh[1024];
    ini_paths(file,rel,sizeof rel,rh,sizeof rh,wh,sizeof wh);
    pthread_mutex_lock(&ini_lock);
    IniDoc d; char**names=NULL; int n=-1;
    if(ini_load(rh[0]?rh:NULL,&d)){ n=ini_names(&d,NULL,&names);
        ini_doc_free(&d); }
    pthread_mutex_unlock(&ini_lock);
    uint32_t ret=n<0?0:ini_put_names(c,arg(c,0),arg(c,1),names,n);
    for(int i=0;i<n;i++) free(names[i]); free(names);
    if(ac4_watch36_on()) fprintf(stderr,
        "[ini37] section-names file=%s count=%d ret=%u\n",file,n,ret);
    ret_stdcall(c,ret,3); }

/* ---- SEH dispatch (phase 5, minimal) ----
 * RaiseException walks the fs:[0] chain calling each handler with
 * (EXCEPTION_RECORD*, EstablisherFrame, CONTEXT*, DispatcherContext*)
 * stdcall. MSVC __except_handler3 in guest code evaluates scope-table
 * filters itself and, for a handled exception, calls RtlUnwind then
 * transfers to the __except block - it never returns here, and guest
 * execution continues in the protected function (host frames for this
 * shim stay parked; documented limitation). Handlers returning
 * ExceptionContinueExecution (0) resume after RaiseException;
 * ExceptionContinueSearch (1) moves to the next frame. Unhandled:
 * registered filter, else log + abort (never silently swallow). */
#define EXC_CONTINUE_EXECUTION 0u
#define EXC_CONTINUE_SEARCH 1u
#define EXC_FLAG_UNWINDING 0x2u
static void fill_context(Cpu*c,uint32_t ctx){
    /* Round23: x86 CONTEXT offsets were shifted -0x10 (edi landed in
     * SegGs, ebp in Ebx...): FloatSave occupies 0x1c..0x8b, then
     * SegGs 8c SegFs 90 SegEs 94 SegDs 98 Edi 9c Esi a0 Ebx a4
     * Edx a8 Ecx ac Eax b0 Ebp b4 Eip b8 SegCs bc EFlags c0 Esp c4
     * SegSs c8, ExtendedRegisters cc..2cb (FXSAVE area). CRT
     * __except_handler3/_EH3 reads Ebp/Esp from here. */
    memset(c->mem+ctx,0,0x2cc);
    mem_w32(c,ctx+0x00,0x1003f); /* ContextFlags full */
    mem_w32(c,ctx+0x1c,c->x87_cw); /* FloatSave.ControlWord */
    mem_w32(c,ctx+0x20,ac4_x87_sw_full(c));
    mem_w32(c,ctx+0x24,ac4_x87_tag(c));
    for(int i=0;i<8;i++)
        ac4_double_to_f80(c,ctx+0x2c+10*(uint32_t)i,ac4_st(c,i));
    mem_w32(c,ctx+0x8c,c->seg_gs); mem_w32(c,ctx+0x90,c->seg_fs);
    mem_w32(c,ctx+0x94,c->seg_es); mem_w32(c,ctx+0x98,c->seg_ds);
    mem_w32(c,ctx+0x9c,c->edi); mem_w32(c,ctx+0xa0,c->esi);
    mem_w32(c,ctx+0xa4,c->ebx); mem_w32(c,ctx+0xa8,c->edx);
    mem_w32(c,ctx+0xac,c->ecx); mem_w32(c,ctx+0xb0,c->eax);
    mem_w32(c,ctx+0xb4,c->ebp); mem_w32(c,ctx+0xb8,c->eip);
    mem_w32(c,ctx+0xbc,c->seg_cs);
    mem_w32(c,ctx+0xc0,c->eflags); mem_w32(c,ctx+0xc4,c->esp);
    mem_w32(c,ctx+0xc8,c->seg_ss);
    ac4_fxsave(c,ctx+0xcc); /* ExtendedRegisters */
}
static uint32_t seh_dispatch(Cpu*c,uint32_t rec,uint32_t ctx,uint32_t stop_frame){
    uint32_t frame=ac4_teb_r32(c,0x00);
    int depth=0;
    while(frame!=0xffffffffu && frame && guest_ok(c,frame,8) && depth++<256){
        uint32_t next=mem_r32(c,frame), handler=mem_r32(c,frame+4);
        fprintf(stderr,"AC4 SEH frame 0x%x handler 0x%x next 0x%x\n",frame,handler,next);
        if(handler){
            uint32_t args[4]={rec,frame,ctx,0};
            AC23(seh_handler);
            uint32_t disp=call_guest_stdcall(c,handler,args,4);
            if(disp==EXC_CONTINUE_EXECUTION){
                AC23(seh_continue_exec); return 0; }
            if(disp==EXC_CONTINUE_SEARCH) AC23(seh_continue_search);
            else AC23(seh_nested_collided); /* Nested/Collided/unknown */
            /* keep walking (nested/collided need a second dispatch
             * pass over the collided frame; counted, not faked) */
        }
        if(frame==stop_frame) break;
        frame=next;
    }
    return 1; /* unhandled */
}
void ac4_k32_RaiseException(Cpu*c){
    uint32_t code=arg(c,0),flags=arg(c,1),nargs=arg(c,2),argp=arg(c,3);
    AC23(seh_raise);
    if(nargs>15) nargs=15;
    uint32_t rec=heap_alloc_raw(c,0x50,1), ctx=heap_alloc_raw(c,0x2cc,1);
    if(!rec||!ctx){ /* phase154: alloc fail wrote low guest */
        fprintf(stderr,"AC4 RaiseException alloc fail rec=0x%x ctx=0x%x"
                " code=0x%08x - aborting\n",rec,ctx,code);
        abort(); }
    mem_w32(c,rec+0x00,code); mem_w32(c,rec+0x04,flags);
    mem_w32(c,rec+0x08,0); mem_w32(c,rec+0x0c,mem_r32(c,c->esp)); /* return VA */
    mem_w32(c,rec+0x10,nargs);
    for(uint32_t i=0;i<nargs;i++)
        if(guest_ok(c,argp,4ull*i+4)) mem_w32(c,rec+0x14+4*i,mem_r32(c,argp+4*i)); /* phase151 */
    fill_context(c,ctx);
    if(code!=0x406d1388u||log_sample(4,4,50))
        fprintf(stderr,"AC4 RaiseException code=0x%08x flags=0x%x nargs=%u\n",code,flags,nargs);
    if(seh_dispatch(c,rec,ctx,0)==0){
        if(flags&1u){ /* EXCEPTION_NONCONTINUABLE + ContinueExecution
                       * raises STATUS_NONCONTINUABLE_EXCEPTION on
                       * Windows; abort loudly instead of resuming */
            AC23(seh_noncontinuable);
            fprintf(stderr,"AC4 RaiseException noncontinuable code=0x%08x "
                    "handler returned ContinueExecution - aborting\n",code);
            abort(); }
        ret_stdcall(c,0,4); return; }
    AC23(seh_unhandled);
    if(G.unhandled_filter){
        uint32_t ptrs=heap_alloc_raw(c,8,1);
        if(ptrs){ /* phase154: alloc fail wrote guest 0/4 */
        mem_w32(c,ptrs,rec); mem_w32(c,ptrs+4,ctx);
        uint32_t a[1]={ptrs};
        uint32_t r=call_guest_stdcall(c,G.unhandled_filter,a,1);
        if(code!=0x406d1388u) fprintf(stderr,"AC4 unhandled filter returned %u\n",r);
        if(r==0xffffffffu){ ret_stdcall(c,0,4); return; } } /* CONTINUE_EXECUTION */
    }
    if(code==0x406d1388u){
        /* MSVC thread-naming exception: debugger-only, swallow when
         * unhandled (same as Wine/no-debugger Windows). */
        /* sampled with the code line above (slot 4 count parity) */
        ret_stdcall(c,0,4); return;
    }
    fprintf(stderr,"AC4 RaiseException UNHANDLED code=0x%08x - aborting\n",code);
    abort();
}
void ac4_k32_RtlUnwind(Cpu*c){
    uint32_t target=arg(c,0), target_ip=arg(c,1), rec=arg(c,2);
    AC23(rtl_unwind);
    fprintf(stderr,"AC4 RtlUnwind target_frame=0x%x target_ip=0x%x rec=0x%x\n",
            target,target_ip,rec);
    /* Pop SEH chain to target, notifying handlers with UNWINDING.
     * __except_handler3 calls this with target_ip=0 then transfers to
     * the handler block itself. A nonzero target_ip would need a jump
     * into a lifted mid-function label, which the lifter cannot do. */
    uint32_t frame=ac4_teb_r32(c,0x00); int depth=0;
    if(!rec){ /* Windows synthesizes STATUS_UNWIND record; __finally
               * handlers dereference ExceptionFlags unconditionally */
        AC23(rtl_unwind_synth_rec);
        rec=heap_alloc_raw(c,0x50,1);
        if(!rec){ fprintf(stderr,"AC4 RtlUnwind rec alloc fail"
                " - aborting\n"); abort(); } /* phase154 */
        mem_w32(c,rec+0x00,0xc0000027u); /* STATUS_UNWIND */
        mem_w32(c,rec+0x0c,mem_r32(c,c->esp));
    }
    if(guest_ok(c,rec,8)) mem_w32(c,rec+4,mem_r32(c,rec+4)|EXC_FLAG_UNWINDING);
    uint32_t ctx=heap_alloc_raw(c,0x2cc,1);
    if(!ctx){ fprintf(stderr,"AC4 RtlUnwind ctx alloc fail"
            " - aborting\n"); abort(); } /* phase154 */
    fill_context(c,ctx);
    while(frame!=0xffffffffu && frame && frame!=target && guest_ok(c,frame,8) && depth++<256){
        uint32_t next=mem_r32(c,frame), handler=mem_r32(c,frame+4);
        if(handler){ uint32_t a[4]={rec,frame,ctx,0};
            AC23(rtl_unwind_frames); AC23(seh_handler);
            call_guest_stdcall(c,handler,a,4); }
        frame=next;
    }
    ac4_teb_w32(c,0x00,target?target:0xffffffffu);
    if(target_ip){
        fprintf(stderr,"AC4 RtlUnwind target_ip transfer unsupported - aborting\n");
        abort();
    }
    ret_stdcall(c,0,4);
}
void ac4_k32_UnhandledExceptionFilter(Cpu*c){
    uint32_t ptrs=arg(c,0);
    if(G.unhandled_filter){
        uint32_t a[1]={ptrs};
        ret_stdcall(c,call_guest_stdcall(c,G.unhandled_filter,a,1),1); return;
    }
    fprintf(stderr,"AC4 UnhandledExceptionFilter ptrs=0x%x (no filter) -> EXECUTE_HANDLER\n",ptrs);
    ret_stdcall(c,1,1); /* EXCEPTION_EXECUTE_HANDLER */
}
void ac4_k32_CreateProcessA(Cpu*c){
    char app[256],cmd[512]; guest_str(c,arg(c,0),app,sizeof app); guest_str(c,arg(c,1),cmd,sizeof cmd);
    fprintf(stderr,"AC4 CreateProcessA app=%s cmd=%s (not supported, FALSE)\n",app,cmd);
    set_err(c,50); /* ERROR_NOT_SUPPORTED */ ret_stdcall(c,0,10); }
void ac4_k32_CreateProcessW(Cpu*c){
    char app[256],cmd[512]; guest_wstr(c,arg(c,0),app,sizeof app); guest_wstr(c,arg(c,1),cmd,sizeof cmd);
    fprintf(stderr,"AC4 CreateProcessW app=%s cmd=%s (not supported, FALSE)\n",app,cmd);
    set_err(c,50); ret_stdcall(c,0,10); }
static void file_ex_common(Cpu*c,int is_write){
    uint32_t buf=arg(c,1),n=arg(c,2);
    uint32_t ov=arg(c,3),cb=arg(c,4); uint32_t done=0; uint32_t err=0;
    if(n&&!guest_ok(c,buf,n)){ set_err(c,ERR_INVALID_PARAMETER); ret_stdcall(c,0,5); return; }
    char dirpath[1024];
    Handle*hd=file_pin(arg(c,0),dirpath,sizeof dirpath);
    if(!hd){ set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0,5); return; }
    if(!file_lock_handle(hd)){ file_unpin(hd);
        set_err(c,ERR_INVALID_HANDLE); ret_stdcall(c,0,5); return; }
    /* Round28: same access/dir/bad-ov/append/position/EOF
     * semantics as ReadFile/WriteFile (Ex was a second,
     * divergent implementation of the same transfer). */
    int ov_bad=0;
    int64_t off=overlapped_offset_checked(c,ov,&ov_bad);
    if(hd->is_dir||ov_bad||
       (is_write?!acc_can_write(hd->access):!acc_can_read(hd->access))){
        if(ov_bad) IO28(ov_bad);
        else if(is_write) IO28(write_denied); else IO28(read_denied);
        pthread_mutex_unlock(hd->flock); file_unpin(hd);
        set_err(c,ov_bad?ERR_INVALID_PARAMETER:ERR_ACCESS_DENIED);
        ret_stdcall(c,0,5); return; }
    uint64_t t0=mono_us();
    int seek_ok=1;
    int64_t saved_pos=ov?(int64_t)ftello(hd->f):-1;
    if(is_write&&hd->append_only){
        if(fseeko(hd->f,0,SEEK_END)!=0) seek_ok=0;
        IO28(append_write);
    } else if(off>=0&&overlapped_seek(hd->f,off)<0) seek_ok=0;
    int64_t pos_before=(is_write&&hd->append_only)?(int64_t)ftello(hd->f)
                       :off>=0?off:(int64_t)ftello(hd->f);
    if(!seek_ok) done=0;
    else if(is_write) done=(uint32_t)fwrite(c->mem+buf,1,n,hd->f);
    else { done=(uint32_t)fread(c->mem+buf,1,n,hd->f); hd->bytes_read+=done;
        w36_io(dirpath,0,pos_before,done);
        texcorr_log_read(c,arg(c,0),dirpath,pos_before,n,done,buf); }
    int read_err=(!is_write&&done<n&&n&&ferror(hd->f))?1:0;
    if(is_write&&done==n&&(hd->flags&FLG_WRITE_THROUGH)){
        fflush(hd->f); fsync(fileno(hd->f)); IO28(write_through); }
    if(ov&&saved_pos>=0&&fseeko(hd->f,(off_t)saved_pos,SEEK_SET)==0)
        IO28(ov_pos_restored);
    uint64_t dt=mono_us()-t0;
    pthread_mutex_unlock(hd->flock); file_unpin(hd);
    if(is_write){ io_add(&io_stats.write_calls,1);
        io_add(&io_stats.write_bytes,done);
        io_add(&io_stats.write_us,dt); io_max(&io_stats.write_max_us,dt);
        if(io_is_save_path(dirpath))
            io_add(&io_stats.save_write_bytes,done); }
    else { io_add(&io_stats.read_calls,1);
        io_add(&io_stats.read_bytes,done);
        io_add(&io_stats.read_us,dt); io_max(&io_stats.read_max_us,dt);
        if(texcorr_is_forge(dirpath)){
            io_add(&io_stats.forge_read_calls,1);
            io_add(&io_stats.forge_read_bytes,done);
            io_add(&io_stats.forge_read_us,dt); }
        io_read_hist(dirpath,n,done); }
    if(is_write) w36_io(dirpath,1,pos_before,done);
    /* Partial-EOF read succeeds (round28, as ReadFile); EOF
     * error only when no bytes transferred. */
    if(is_write){ if(done<n) err=5u; }
    else if(read_err) err=5u;
    else if(n&&done==0){ err=38u; IO28(ov_eof); }
    else if(done<n) IO28(ov_partial_eof);
    if(ov){ if(is_write) IO28(ov_write); else IO28(ov_read); }
    /* Publish completion, then QUEUE routine as APC (phase 17);
     * it must not run before this call returns. */
    if(ov&&guest_ok(c,ov,20)){
        mem_w32(c,ov+0,!err?0u:err==38?0xc0000011u:0xc0000022u);
        mem_w32(c,ov+4,done);
    }
    if(cb) apc_queue_current(cb,err,done,ov);
    else if(ov&&guest_ok(c,ov,20)){ uint32_t hev=mem_r32(c,ov+16);
        if(hev){ Handle*eh=handle_get(hev);
            if(eh&&eh->type==H_EVENT){ glock(); eh->signaled=1;
                wait_broadcast_locked(); gunlock(); } } }
    ret_stdcall(c,1,5);
}
void ac4_k32_ReadFileEx(Cpu*c){ file_ex_common(c,0); }
void ac4_k32_WriteFileEx(Cpu*c){ file_ex_common(c,1); }
