/* Phase 5 unit test: real guest threads + SEH dispatch, synthetic
 * hand-written "lifted" functions registered in the VA table.
 * Host build: gcc -O1 -Isrc/runtime thread_seh_test.c runtime.c
 *   kernel32.c imports.c bootshims.c loader.c threads.c -lpthread -lm */
#include "cpu.h"
#include "runtime.h"
#include "kernel32.h"
#include "loader.h"
#include "threads.h"
#include <stdio.h>
#include <string.h>
static int fails, checks;
#define CHECK(cond,msg) do{ checks++; if(!(cond)){ fails++; \
    printf("FAIL %s (line %d)\n",msg,__LINE__); } }while(0)
static uint32_t arg(Cpu*c,int n){ return mem_r32(c,c->esp+4+4*(uint32_t)n); }

/* guest thread entry: param in [esp+4]; writes TLS slot value derived
 * from its own TEB, returns param+1000 via eax (stdcall ret 4). */
static uint32_t worker_teb_seen;
static void guest_worker(Cpu*c){
    uint32_t param=arg(c,0);
    worker_teb_seen=ac4_teb_base(c);
    /* TLS array slot 1 = param*7 */
    mem_w32(c,c->tls_array_va+4,param*7);
    c->eax=param+1000;
    c->eip=mem_r32(c,c->esp); c->esp+=8;
}
/* SEH handlers: stdcall (record, frame, context, dispatcher) -> disposition */
static int handler_calls;
static void seh_first(Cpu*c){ handler_calls++;
    c->eax=1; /* ExceptionContinueSearch */
    c->eip=mem_r32(c,c->esp); c->esp+=20; }
static void seh_second(Cpu*c){ handler_calls+=10;
    c->eax=0; /* ExceptionContinueExecution */
    c->eip=mem_r32(c,c->esp); c->esp+=20; }
static const Ac4FnEntry test_fns[]={
    {0x00aa0000u,guest_worker},
    {0x00aa0010u,seh_first},
    {0x00aa0020u,seh_second},
};
static Cpu cpu;
int main(void){
    if(ac4_guest_mem_init(&cpu)!=0){ printf("guest mem fail\n"); return 1; }
    ac4_kernel32_init(&cpu,"build/boot-save","build/boot-save");
    ac4_register_fns(test_fns,3);
    /* main TEB/stack minimal */
    ac4_teb_init_at(&cpu,AC4_TEB_VA,0x7ffdf000u,AC4_STACK_BASE,AC4_STACK_LIMIT,0x7ffd0000u,1);
    cpu.esp=AC4_STACK_BASE-0x100;
    mem_w32(&cpu,cpu.esp,0xdead0000u);
    /* main TLS slot 1 sentinel */
    mem_w32(&cpu,cpu.tls_array_va+4,0x11111111u);

    /* --- CreateThread suspended, resume, wait, exit code --- */
    uint32_t tid_va=ac4_heap_alloc(&cpu,4,1);
    ac4_push32(&cpu,tid_va);          /* lpThreadId */
    ac4_push32(&cpu,4);               /* CREATE_SUSPENDED */
    ac4_push32(&cpu,42);              /* param */
    ac4_push32(&cpu,0x00aa0000u);     /* start */
    ac4_push32(&cpu,0);               /* stack size */
    ac4_push32(&cpu,0);               /* security */
    ac4_push32(&cpu,0xdead0001u);     /* return */
    ac4_k32_CreateThread(&cpu);
    uint32_t h=cpu.eax;
    CHECK(h!=0,"CreateThread returns handle");
    CHECK(mem_r32(&cpu,tid_va)!=0,"thread id written");
    /* wait with 0 timeout while suspended: must time out (258) */
    ac4_push32(&cpu,0); ac4_push32(&cpu,h); ac4_push32(&cpu,0xdead0002u);
    ac4_k32_WaitForSingleObject(&cpu);
    CHECK(cpu.eax==258,"suspended thread wait times out");
    /* resume */
    ac4_push32(&cpu,h); ac4_push32(&cpu,0xdead0003u);
    ac4_k32_ResumeThread(&cpu);
    CHECK(cpu.eax==1,"ResumeThread returns previous suspend count 1");
    /* wait forever */
    ac4_push32(&cpu,0xffffffffu); ac4_push32(&cpu,h); ac4_push32(&cpu,0xdead0004u);
    ac4_k32_WaitForSingleObject(&cpu);
    CHECK(cpu.eax==0,"WaitForSingleObject signaled after worker done");
    /* exit code */
    uint32_t code_va=ac4_heap_alloc(&cpu,4,1);
    ac4_push32(&cpu,code_va); ac4_push32(&cpu,h); ac4_push32(&cpu,0xdead0005u);
    ac4_k32_GetExitCodeThread(&cpu);
    CHECK(mem_r32(&cpu,code_va)==1042,"exit code = param+1000");
    CHECK(worker_teb_seen!=0&&worker_teb_seen!=AC4_TEB_VA,"worker had its own TEB");
    CHECK(mem_r32(&cpu,cpu.tls_array_va+4)==0x11111111u,"main TLS untouched by worker");

    /* --- SEH: chain first(continue search) -> second(continue exec) --- */
    uint32_t frame2=ac4_heap_alloc(&cpu,16,1);
    uint32_t frame1=ac4_heap_alloc(&cpu,16,1);
    mem_w32(&cpu,frame2,0xffffffffu); mem_w32(&cpu,frame2+4,0x00aa0020u);
    mem_w32(&cpu,frame1,frame2);      mem_w32(&cpu,frame1+4,0x00aa0010u);
    mem_w32(&cpu,ac4_teb_base(&cpu),frame1); /* fs:[0] */
    handler_calls=0;
    ac4_push32(&cpu,0); ac4_push32(&cpu,0); ac4_push32(&cpu,0);
    ac4_push32(&cpu,0xe0000001u); ac4_push32(&cpu,0xdead0006u);
    ac4_k32_RaiseException(&cpu);
    CHECK(handler_calls==11,"both SEH handlers ran in chain order");
    /* RtlUnwind to frame2 pops frame1 */
    ac4_push32(&cpu,0); ac4_push32(&cpu,0); ac4_push32(&cpu,0);
    ac4_push32(&cpu,frame2); ac4_push32(&cpu,0xdead0007u);
    handler_calls=0;
    ac4_k32_RtlUnwind(&cpu);
    CHECK(mem_r32(&cpu,ac4_teb_base(&cpu))==frame2,"RtlUnwind set fs:[0] to target frame");
    CHECK(handler_calls==1,"RtlUnwind called popped frame handler once");

    printf("thread_seh_test: %d checks, %d failures\n",checks,fails);
    return fails?1:0;
}
