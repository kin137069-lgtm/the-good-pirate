/* Real guest threads. See threads.h. */
#include "threads.h"
#include "loader.h"
#include "runtime.h"
#include "kernel32.h" /* round11 wait notify */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef AC4_IOS_SHIM
typedef struct { long _opaque[8]; } pthread_mutex_t;
typedef struct { long _opaque[8]; } pthread_cond_t;
typedef struct { long _opaque[8]; } pthread_attr_t;
typedef unsigned long pthread_t;
int pthread_create(pthread_t*,const void*,void*(*)(void*),void*);
int pthread_attr_init(pthread_attr_t*);
int pthread_attr_destroy(pthread_attr_t*);
int pthread_attr_setstacksize(pthread_attr_t*,unsigned long);
int pthread_mutex_init(pthread_mutex_t*,const void*);
int pthread_mutex_lock(pthread_mutex_t*); int pthread_mutex_unlock(pthread_mutex_t*);
int pthread_cond_init(pthread_cond_t*,const void*);
int pthread_cond_wait(pthread_cond_t*,pthread_mutex_t*);
int pthread_cond_signal(pthread_cond_t*); int pthread_cond_broadcast(pthread_cond_t*);
void pthread_exit(void*);
#else
#include <pthread.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

#define MAX_THREADS 128
#define THREAD_STACK_SIZE 0x400000u /* 4MB each, sparse commit */
struct Ac4Thread {
    Cpu cpu;
    pthread_t host;
    uint32_t tid, start_va, param, stack_base, stack_limit;
    uint32_t exit_code;
    int suspend_count, done, started, win_prio, host_tid;
    pthread_mutex_t mtx; pthread_cond_t cond;
};
static Ac4Thread threads[MAX_THREADS];
static int nthreads;
#ifdef AC4_IOS_SHIM
static pthread_mutex_t reg_mtx;
#else
static pthread_mutex_t reg_mtx = PTHREAD_MUTEX_INITIALIZER;
#endif
static uint32_t next_tid = 0x1004;
static uint32_t tls_tpl_va, tls_tpl_size, tls_tpl_zero;
static __thread Ac4Thread* current_thread;

void ac4_threads_set_tls_template(uint32_t va,uint32_t size,uint32_t zero){
    tls_tpl_va=va; tls_tpl_size=size; tls_tpl_zero=zero;
}
uint32_t ac4_thread_tid(Ac4Thread*t){ return t?t->tid:0; }
int ac4_thread_done(Ac4Thread*t){
    pthread_mutex_lock(&t->mtx); int d=t->done; pthread_mutex_unlock(&t->mtx); return d;
}
uint32_t ac4_thread_exit_code(Ac4Thread*t){
    pthread_mutex_lock(&t->mtx);
    uint32_t c=t->done?t->exit_code:259; /* STILL_ACTIVE */
    pthread_mutex_unlock(&t->mtx); return c;
}
int ac4_thread_resume(Ac4Thread*t){
    pthread_mutex_lock(&t->mtx);
    int prev=t->suspend_count;
    if(t->suspend_count>0) t->suspend_count--;
    pthread_cond_broadcast(&t->cond);
    pthread_mutex_unlock(&t->mtx); return prev;
}
int ac4_thread_suspend(Ac4Thread*t){
    /* Cooperative only: takes effect at thread start / ExitThread check.
     * Mid-run preemption of lifted code is not modeled (documented). */
    pthread_mutex_lock(&t->mtx);
    int prev=t->suspend_count++;
    pthread_mutex_unlock(&t->mtx); return prev;
}
void ac4_thread_exit_current(uint32_t code){
    Ac4Thread*t=current_thread;
    if(!t){ fprintf(stderr,"AC4 ExitThread on main thread code=%u\n",code); exit((int)code); }
    pthread_mutex_lock(&t->mtx);
    t->exit_code=code; t->done=1; pthread_cond_broadcast(&t->cond);
    pthread_mutex_unlock(&t->mtx);
    ac4_k32_notify_waiters(); /* round11: wake condvar waiters */
    pthread_exit(NULL);
}
static int win_prio_to_nice(int p){
    if(p>=15) return -5; if(p>=1) return 0; if(p==0) return 3;
    if(p==-1) return 6; if(p==-2) return 10; return 19;
}
/* Round11: on iOS apply_priority was a NO-OP (AC4_IOS_SHIM
 * build, host_tid only set on Linux), so guest priorities --
 * render/frame +1, job/streaming workers -1 -- were stored and
 * ignored: every guest thread ran at default QoS and workers
 * competed equally with the frame thread on 2P+4E. Map to
 * Darwin QoS classes (values from sys/qos.h). */
#ifdef __APPLE__
typedef unsigned int ac4_qos_t;
int pthread_set_qos_class_np(pthread_t,ac4_qos_t,int);
int pthread_set_qos_class_self_np(ac4_qos_t,int);
static ac4_qos_t win_prio_to_qos(int p){
    if(p>=2) return 0x21; /* USER_INTERACTIVE */
    if(p==1) return 0x19; /* USER_INITIATED */
    if(p==0) return 0x15; /* DEFAULT */
    if(p==-1) return 0x11; /* UTILITY */
    return 0x09; /* BACKGROUND */
}
#endif
static void apply_priority(Ac4Thread*t){
#ifdef __APPLE__
    if(t->started) pthread_set_qos_class_np(t->host,
                                             win_prio_to_qos(t->win_prio),0);
#elif !defined(AC4_IOS_SHIM)
    if(t->host_tid) setpriority(PRIO_PROCESS,t->host_tid,
                                 win_prio_to_nice(t->win_prio));
#endif
}
static void apply_priority_self(Ac4Thread*t){
#ifdef __APPLE__
    pthread_set_qos_class_self_np(win_prio_to_qos(t->win_prio),0);
#else
    apply_priority(t);
#endif
}
void ac4_thread_set_priority(Ac4Thread*t,int win_prio){
    if(!t) return;
    pthread_mutex_lock(&t->mtx); t->win_prio=win_prio;
    int started=t->started;
    pthread_mutex_unlock(&t->mtx);
    /* Suspended/not-yet-started: thread_main self-applies the
     * stored priority at start; started: apply to the pthread. */
    if(started) apply_priority(t);
}
static void* thread_main(void*arg){
    Ac4Thread*t=(Ac4Thread*)arg;
    current_thread=t;
#ifndef AC4_IOS_SHIM
    t->host_tid=(int)syscall(SYS_gettid);
#endif
    apply_priority_self(t);
    pthread_mutex_lock(&t->mtx);
    while(t->suspend_count>0 && !t->done) pthread_cond_wait(&t->cond,&t->mtx);
    t->started=1;
    pthread_mutex_unlock(&t->mtx);
    apply_priority_self(t); /* priority may have been set while
     * suspended (set_priority skips unstarted threads) */
    Cpu*c=&t->cpu; ac4_tls_cpu=c;
    Ac4Fn fn=ac4_lookup_fn(t->start_va);
    if(!fn) ac4_unknown_va(c,t->start_va,"thread_start");
    fprintf(stderr,"AC4 guest thread tid=%u start=0x%08x param=0x%x esp=0x%x\n",
            t->tid,t->start_va,t->param,c->esp);
    fn(c);
    pthread_mutex_lock(&t->mtx);
    t->exit_code=c->eax; t->done=1; pthread_cond_broadcast(&t->cond);
    pthread_mutex_unlock(&t->mtx);
    ac4_k32_notify_waiters(); /* round11: wake condvar waiters */
    fprintf(stderr,"AC4 guest thread tid=%u exited code=%u\n",t->tid,t->exit_code);
    return NULL;
}
Ac4Thread* ac4_thread_create(Cpu*main_cpu,uint32_t start_va,uint32_t param,
                             uint32_t stack_size,int suspended,uint32_t*tid_out){
    pthread_mutex_lock(&reg_mtx);
    if(nthreads>=MAX_THREADS){ pthread_mutex_unlock(&reg_mtx); return NULL; }
    int idx=nthreads++;
    Ac4Thread*t=&threads[idx];
    memset(t,0,sizeof *t);
    t->tid=next_tid; next_tid+=4;
    pthread_mutex_unlock(&reg_mtx);
    uint32_t slot=(uint32_t)idx;
    t->start_va=start_va; t->param=param;
    t->suspend_count=suspended?1:0;
    pthread_mutex_init(&t->mtx,NULL); pthread_cond_init(&t->cond,NULL);
    /* guest stack + TEB/TLS blocks (sparse commit) */
    uint32_t ssize=stack_size?((stack_size+0xffffu)&~0xffffu):THREAD_STACK_SIZE;
    if(ssize>THREAD_STACK_SIZE) ssize=THREAD_STACK_SIZE;
    t->stack_limit=AC4_THREAD_STACK_BASE+slot*THREAD_STACK_SIZE;
    t->stack_base=t->stack_limit+ssize;
    uint32_t teb_va=0x7f000000u+slot*0x4000u;
    uint32_t tls_va=teb_va+0x1000u;
    if(ac4_guest_commit(main_cpu,t->stack_limit,ssize) ||
       ac4_guest_commit(main_cpu,teb_va,0x4000u)){
        fprintf(stderr,"AC4 thread: guest commit failed\n"); return NULL;
    }
    Cpu*c=&t->cpu;
    memset(c,0,sizeof *c);
    c->mem=main_cpu->mem; c->mem_size=main_cpu->mem_size;
    c->thread_ctx=t;
    ac4_teb_init_at(c,teb_va,tls_va,t->stack_base,t->stack_limit,AC4_PEB_VA,t->tid);
    if(tls_tpl_size){
        uint32_t block=tls_va+0x400u;
        memcpy(c->mem+block,c->mem+tls_tpl_va,tls_tpl_size);
        memset(c->mem+block+tls_tpl_size,0,tls_tpl_zero);
        mem_w32(c,tls_va,block);
    }
    c->esp=t->stack_base-0x100;
    mem_w32(c,c->esp,0xdead0001u);      /* sentinel return */
    mem_w32(c,c->esp+4,param);          /* stdcall arg0 */
    c->eip=start_va; c->eflags=0x202; c->x87_cw=0x027f; c->mxcsr=0x1f80;
    if(tid_out) *tid_out=t->tid;
    /* Phase 68: guest threads run lifted code with deep deserialize
     * recursion on the streaming worker; the boot thread already
     * gets 64MB (AC4Game) but guest pthreads took the platform
     * default (small on iOS, 8MB on Linux host, which masks stack
     * overflow in host traces). Match the boot thread; virtual
     * reservation only, committed on use. Exact prior behaviour
     * (default attr) is the fallback if attr/create fails. */
    { pthread_attr_t attr; int have_attr=0;
      if(pthread_attr_init(&attr)==0){
          have_attr=1;
          if(pthread_attr_setstacksize(&attr,64u*1024u*1024u)!=0)
              have_attr=0; }
      int rc=pthread_create(&t->host,have_attr?&attr:NULL,thread_main,t);
      if(have_attr) pthread_attr_destroy(&attr);
      if(rc!=0 && have_attr)
          rc=pthread_create(&t->host,NULL,thread_main,t);
      if(rc!=0){
          fprintf(stderr,"AC4 thread: pthread_create failed\n");
          return NULL; } }
    return t;
}
