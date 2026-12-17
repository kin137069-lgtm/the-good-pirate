/* AC4 iOS native port - real guest threads (phase 5).
 * One host pthread per guest thread, each with its own Cpu state, TEB,
 * TLS array and guest stack in shared guest memory. The guest start
 * routine is a lifted function dispatched through ac4_lookup_fn with
 * stdcall shape: [esp]=sentinel return, [esp+4]=param; eax on return
 * is the exit code. CREATE_SUSPENDED is honored via ResumeThread. */
#ifndef AC4_THREADS_H
#define AC4_THREADS_H
#include "cpu.h"

typedef struct Ac4Thread Ac4Thread;
/* main_cpu supplies shared guest memory + TLS template info. stack_size
 * 0 = default 4MB. Returns NULL on failure. */
Ac4Thread* ac4_thread_create(Cpu*main_cpu, uint32_t start_va, uint32_t param,
                             uint32_t stack_size, int suspended, uint32_t*tid_out);
int  ac4_thread_resume(Ac4Thread*t);          /* returns previous suspend count */
int  ac4_thread_suspend(Ac4Thread*t);
int  ac4_thread_done(Ac4Thread*t);
uint32_t ac4_thread_exit_code(Ac4Thread*t);
uint32_t ac4_thread_tid(Ac4Thread*t);
/* Win32 thread priority (-15 idle .. 15 time-critical, normally -2..2)
 * mapped to host nice; guest job workers run at -1, frame/render at +1,
 * and ignoring that lets workers hog equal share on a small host. */
void ac4_thread_set_priority(Ac4Thread*t,int win_prio);
/* Current guest thread exit (ExitThread): never returns. */
void ac4_thread_exit_current(uint32_t code);
/* TLS template applied to each new thread's slot 0 (set by loader). */
void ac4_threads_set_tls_template(uint32_t va, uint32_t size, uint32_t zero_fill);
#endif
