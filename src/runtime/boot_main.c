/* Host boot harness (phase 5): load AC4BFSP.exe into guest memory,
 * register the lifted boot closure, run the entry point, trace imports.
 * Usage: boot_harness [game_root] [save_root]
 * Stops at first abort stub / unknown VA / TODO - that VA goes into
 * build/boot/extra_seeds.txt or the trace names the missing shim. */
#include "cpu.h"
#include "runtime.h"
#include "kernel32.h"
#include "loader.h"
#include "threads.h"
#include "d3d11trace.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <signal.h>
#include <execinfo.h>
extern const Ac4FnEntry ac4_boot_fns[];
void ac4_audio_census_dump(void); /* phase31 bootshims */
extern const int ac4_boot_fns_count;
static Cpu cpu;
static void on_segv(int sig,siginfo_t*si,void*uc){
    (void)sig;(void)uc;
    Cpu*cp=ac4_tls_cpu?ac4_tls_cpu:&cpu;
    fprintf(stderr,"AC4 SIGSEGV fault=%p eip=0x%x esp=0x%x ebp=0x%x eax=0x%x ebx=0x%x ecx=0x%x edx=0x%x esi=0x%x edi=0x%x\n",
        si->si_addr,cp->eip,cp->esp,cp->ebp,cp->eax,cp->ebx,cp->ecx,cp->edx,cp->esi,cp->edi);
    if(cp->mem && cp->esp<cp->mem_size-256){
        for(int i=0;i<48;i+=4) fprintf(stderr,"stack+%02x: %08x %08x %08x %08x\n",i*4,
            *(uint32_t*)(cp->mem+cp->esp+i*4),*(uint32_t*)(cp->mem+cp->esp+i*4+4),
            *(uint32_t*)(cp->mem+cp->esp+i*4+8),*(uint32_t*)(cp->mem+cp->esp+i*4+12));
        uint32_t obj=*(uint32_t*)(cp->mem+0x4dd9268);
        fprintf(stderr,"global[4dd9268]=0x%x vtable=0x%x slot58=0x%x\n",obj,
            obj<cp->mem_size-4?*(uint32_t*)(cp->mem+obj):0,
            obj<cp->mem_size-4&&*(uint32_t*)(cp->mem+obj)<cp->mem_size-0x5c?*(uint32_t*)(cp->mem+*(uint32_t*)(cp->mem+obj)+0x58):0);
        if(cp->edi>=0x400000&&cp->edi<cp->mem_size-128) fprintf(stderr,"edi str: %.120s\n",cp->mem+cp->edi);
        if(cp->ecx>=0x400000&&cp->ecx<cp->mem_size-64){ uint32_t* q=(uint32_t*)(cp->mem+cp->ecx);
            fprintf(stderr,"ecx dwords: %08x %08x %08x %08x %08x %08x\n",q[0],q[1],q[2],q[3],q[4],q[5]); }
    }
    ac4_arena_stats_dump();
    ac4_r21_dump_ring();
    ac4_r20_dump_ring();
    ac4_d3d_census_dump(); ac4_audio_census_dump();
    void*bt[24]; int n=backtrace(bt,24);
    backtrace_symbols_fd(bt,n,2);
    _exit(139);
}
static void on_term(int sig){ (void)sig;
    fprintf(stderr,"AC4 SIGTERM census dump\n");
    ac4_arena_stats_dump(); ac4_prof22_dump(); ac4_cs25_dump(); ac4_d3d_census_dump(); ac4_audio_census_dump();
    fflush(stderr); _exit(124); }
int main(int argc,char**argv){
    const char*root=argc>1?argv[1]:"game/Assassin's Creed IV Black Flag";
    const char*save=argc>2?argv[2]:"build/boot-save";
    char exe[1024]; snprintf(exe,sizeof exe,"%s/AC4BFSP.exe",root);
    struct sigaction sa; memset(&sa,0,sizeof sa);
    sa.sa_sigaction=on_segv; sa.sa_flags=SA_SIGINFO;
    sigaction(SIGSEGV,&sa,NULL); sigaction(SIGBUS,&sa,NULL);
    /* Phase 22: timeout SIGTERM dumps census/profile instead of losing
     * counters (bounded long runs end by timeout in title loading). */
    struct sigaction ta; memset(&ta,0,sizeof ta);
    ta.sa_handler=on_term; sigaction(SIGTERM,&ta,NULL);
    if(ac4_guest_mem_init(&cpu)!=0){ fprintf(stderr,"guest mem init failed\n"); return 1; }
    ac4_kernel32_init(&cpu,root,save);
    Ac4LoadedImage img;
    if(ac4_load_pe(&cpu,exe,&img)!=0){ fprintf(stderr,"PE load failed\n"); return 1; }
    ac4_register_fns(ac4_boot_fns,ac4_boot_fns_count);
    fprintf(stderr,"AC4 boot: %d lifted functions registered, entry 0x%x\n",
            ac4_boot_fns_count,img.entry_va);
    if(img.tls_template_va&&img.tls_template_size)
        ac4_threads_set_tls_template(img.tls_template_va,img.tls_template_size,0);
    ac4_setup_process(&cpu,&img,"AC4BFSP.exe");
    Ac4Fn entry=ac4_lookup_fn(img.entry_va);
    if(!entry){ fprintf(stderr,"entry 0x%x not in boot closure\n",img.entry_va); return 1; }
    ac4_tls_cpu=&cpu; entry(&cpu);
    fprintf(stderr,"AC4 boot: entry returned eax=0x%x eip=0x%x esp=0x%x\n",
            cpu.eax,cpu.eip,cpu.esp);
    return 0;
}
