/* Runtime stubs: every path logs loudly; nothing silently pretends to work. */
#include "runtime.h"
#include "imports.h"
#include "kernel32.h"
#include "d3d11trace.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include <string.h>
#include <signal.h>
#include <pthread.h>
#ifdef AC4_IOS_SHIM
unsigned int alarm(unsigned int); void _exit(int);
#endif

__thread Cpu*ac4_tls_cpu;

/* Round23 CRT census + TLS array registry. */
Ac4Crt23Stats ac4_crt23;
void ac4_crt23_stats(Ac4Crt23Stats*out){
    if(!out) return;
    uint64_t*dst=(uint64_t*)out; const uint64_t*src=(const uint64_t*)&ac4_crt23;
    for(unsigned i=0;i<sizeof(Ac4Crt23Stats)/sizeof(uint64_t);i++)
        dst[i]=__atomic_load_n(&src[i],__ATOMIC_RELAXED);
}
static uint32_t tls_arrays[256]; static int tls_arrays_n;
static volatile int tls_arrays_lock;
static void tls_array_register(uint32_t va){
    while(__atomic_exchange_n(&tls_arrays_lock,1,__ATOMIC_ACQUIRE)) { }
    for(int i=0;i<tls_arrays_n;i++) if(tls_arrays[i]==va){
        __atomic_store_n(&tls_arrays_lock,0,__ATOMIC_RELEASE); return; }
    if(tls_arrays_n<256) tls_arrays[tls_arrays_n++]=va;
    __atomic_store_n(&tls_arrays_lock,0,__ATOMIC_RELEASE);
}
int ac4_tls_array_list(uint32_t*out,int max){
    while(__atomic_exchange_n(&tls_arrays_lock,1,__ATOMIC_ACQUIRE)) { }
    int n=tls_arrays_n<max?tls_arrays_n:max;
    for(int i=0;i<n;i++) out[i]=tls_arrays[i];
    __atomic_store_n(&tls_arrays_lock,0,__ATOMIC_RELEASE);
    return n;
}
void ac4_todo(Cpu*c, uint32_t insn_va, const char*mnemonic){
    fprintf(stderr,"AC4 TODO unlifted insn %s at VA 0x%08x (eip 0x%08x)\n",mnemonic,insn_va,c->eip);
    abort();
}
/* Lifted-function registry: boot set now, full lift later. Tables must
 * be sorted by VA for binary search (boot_lift.py emits them sorted). */
static const Ac4FnEntry*reg_tables[16]; static int reg_counts[16], reg_n;
/* Phase 22 dispatch hash. Proven hotspot by construction: ac4_call
 * linear-scanned all 402 imports twice per guest call (pre-trace +
 * lookup), and D3D COM stub calls then linear-scanned the dynamic
 * registry (thousands of entries) after a binary-search miss.
 * Open-addressing va->fn hash over imports + lifted tables + dynamic
 * stubs; entries are never removed, dynamic re-register replaces fn.
 * Insertions serialized by spinlock; lookup is lock-free (fn stored
 * before va with release ordering on first insert). Hash miss falls
 * back to the exact old import/binary/dynamic search, so unknown-VA
 * semantics are unchanged. */
#define AC4_HASH_BITS 19
#define AC4_HASH_SIZE (1u<<AC4_HASH_BITS)
static Ac4FnEntry fn_hash[AC4_HASH_SIZE];
static volatile int fn_hash_lock;
static unsigned long long prof22_calls;
static void fn_hash_insert(uint32_t va,Ac4Fn fn){
    if(!va||!fn) return;
    while(__atomic_exchange_n(&fn_hash_lock,1,__ATOMIC_ACQUIRE)) usleep(10);
    unsigned h=(va*2654435761u)>>(32-AC4_HASH_BITS);
    for(unsigned k=0;k<AC4_HASH_SIZE;k++){ unsigned i=(h+k)&(AC4_HASH_SIZE-1);
        if(!fn_hash[i].va){ fn_hash[i].fn=fn;
            __atomic_store_n(&fn_hash[i].va,va,__ATOMIC_RELEASE); break; }
        if(fn_hash[i].va==va){ fn_hash[i].fn=fn; break; } }
    __atomic_store_n(&fn_hash_lock,0,__ATOMIC_RELEASE);
}
static Ac4Fn fn_hash_lookup(uint32_t va){
    unsigned h=(va*2654435761u)>>(32-AC4_HASH_BITS);
    for(unsigned k=0;k<AC4_HASH_SIZE;k++){ unsigned i=(h+k)&(AC4_HASH_SIZE-1);
        uint32_t v=__atomic_load_n(&fn_hash[i].va,__ATOMIC_ACQUIRE);
        if(v==va) return fn_hash[i].fn;
        if(!v) return NULL; }
    return NULL;
}
/* Phase 22 spin-site proof (AC4_TRACE_PROFILE22=1): per-target call
 * histogram + per-thread guest call stack top, dumped on SIGTERM/
 * census. Off by default; zero behaviour change when unset. */
static unsigned prof22_hist[AC4_HASH_SIZE];
static struct{uint32_t tid,stk[16];int sp;} prof22_thr[32];
static __thread int prof22_slot=-1;
static int prof22_on=-1;
static int prof22_enabled(void){
    if(prof22_on<0){ const char*e=getenv("AC4_TRACE_PROFILE22");
        prof22_on=(e&&e[0]&&e[0]!='0')?1:0; }
    return prof22_on;
}
static void prof22_enter(Cpu*c,uint32_t va){
    unsigned h=(va*2654435761u)>>(32-AC4_HASH_BITS);
    for(unsigned k=0;k<AC4_HASH_SIZE;k++){ unsigned i=(h+k)&(AC4_HASH_SIZE-1);
        if(fn_hash[i].va==va){ __atomic_add_fetch(&prof22_hist[i],1,__ATOMIC_RELAXED); break; }
        if(!fn_hash[i].va) break; }
    if(prof22_slot<0){
        uint32_t tid=ac4_teb_r32(c,0x24);
        for(int i=0;i<32;i++) if(!prof22_thr[i].tid||prof22_thr[i].tid==tid){
            prof22_thr[i].tid=tid; prof22_slot=i; break; }
        if(prof22_slot<0) prof22_slot=0;
    }
    int sp=prof22_thr[prof22_slot].sp;
    if(sp<16){ prof22_thr[prof22_slot].stk[sp]=va; prof22_thr[prof22_slot].sp=sp+1; }
    else prof22_thr[prof22_slot].stk[15]=va;
}
static void prof22_exit(void){
    if(prof22_slot>=0&&prof22_thr[prof22_slot].sp>0) prof22_thr[prof22_slot].sp--;
}
void ac4_prof22_dump(void){
    fprintf(stderr,"[prof22] ac4_call calls=%llu (old dispatch: 2x402 import scan/call)\n",
        __atomic_load_n(&prof22_calls,__ATOMIC_RELAXED));
    if(!prof22_enabled()) return;
    for(int t=0;t<32;t++) if(prof22_thr[t].tid){
        fprintf(stderr,"[prof22] thr tid=%u sp=%d stack:",prof22_thr[t].tid,prof22_thr[t].sp);
        for(int i=0;i<prof22_thr[t].sp;i++) fprintf(stderr," %x",prof22_thr[t].stk[i]);
        fprintf(stderr,"\n"); }
    for(int rank=0;rank<30;rank++){
        unsigned best=0; int bi=-1;
        for(unsigned i=0;i<AC4_HASH_SIZE;i++)
            if(prof22_hist[i]>best){ best=prof22_hist[i]; bi=(int)i; }
        if(bi<0||!best) break;
        fprintf(stderr,"[prof22] hot #%d va=%x calls=%u\n",rank,fn_hash[bi].va,best);
        prof22_hist[bi]=0;
    }
}
void ac4_register_fns(const Ac4FnEntry*table,int count){
    if(reg_n<16){ reg_tables[reg_n]=table; reg_counts[reg_n]=count; reg_n++; }
    for(int i=0;i<count;i++) fn_hash_insert(table[i].va,table[i].fn);
    static int imp_done;
    if(!imp_done){ imp_done=1;
        for(int i=0;i<AC4_IMPORT_COUNT;i++)
            fn_hash_insert(ac4_imports[i].iat_va,ac4_imports[i].fn); }
}
static Ac4FnEntry dyn_fns[8192]; static int dyn_n;
void ac4_register_fn_dynamic(uint32_t va,Ac4Fn fn){
    fn_hash_insert(va,fn);
    for(int i=0;i<dyn_n;i++) if(dyn_fns[i].va==va){ dyn_fns[i].fn=fn; return; }
    if(dyn_n<8192){ dyn_fns[dyn_n].va=va; dyn_fns[dyn_n].fn=fn; dyn_n++; }
}
int ac4_trace_on=-1;
static unsigned long trace_seq;
void ac4_trace_import(Cpu*c,const char*dll,const char*name){
    if(ac4_trace_on<0){ const char*e=getenv("AC4_TRACE_IMPORTS");
        ac4_trace_on=(e&&e[0]&&e[0]!='0')?1:0; }
    if(!ac4_trace_on) return;
    { static long max=-1; if(max<0){ const char*e=getenv("AC4_TRACE_IMPORTS_MAX");
        max=e?atol(e):0; }
      if(max>0&&trace_seq>=(unsigned long)max) return; }
    { const char*f=getenv("AC4_TRACE_IMPORTS_FILTER");
      if(f&&f[0]&&!strstr(name,f)&&!strstr(dll,f)) return; }
    fprintf(stderr,"[imp %lu] %s!%s esp=0x%x args=%08x %08x %08x %08x %08x %08x ret=0x%x\n",
        ++trace_seq,dll,name,c->esp,
        mem_r32(c,c->esp+4),mem_r32(c,c->esp+8),mem_r32(c,c->esp+12),
        mem_r32(c,c->esp+16),mem_r32(c,c->esp+20),mem_r32(c,c->esp+24),
        mem_r32(c,c->esp));
}
Ac4Fn ac4_lookup_fn(uint32_t target_va){
    Ac4Fn hf=fn_hash_lookup(target_va);
    if(hf) return hf;
    const Ac4Import*imp = ac4_import_by_iat(target_va);
    if(imp) return imp->fn;
    for(int t=0;t<reg_n;t++){
        const Ac4FnEntry*tab=reg_tables[t]; int lo=0,hi=reg_counts[t]-1;
        while(lo<=hi){ int mid=(lo+hi)/2;
            if(tab[mid].va==target_va) return tab[mid].fn;
            if(tab[mid].va<target_va) lo=mid+1; else hi=mid-1; }
    }
    for(int i=0;i<dyn_n;i++) if(dyn_fns[i].va==target_va) return dyn_fns[i].fn;
    return NULL;
}
void ac4_call_import(Cpu*c, uint32_t iat_va){
    const Ac4Import*imp = ac4_import_by_iat(iat_va);
    if(!imp){ fprintf(stderr,"AC4 call through unknown IAT slot 0x%08x (returning 0)\n",iat_va); fflush(stderr); c->eax=0; return; }
    ac4_trace_import(c,imp->dll,imp->name);
    imp->fn(c);
}
/* Fill guest TEB at AC4_TEB_VA + TLS array; selectors match Win32 WOW64-ish
 * values the CRT may compare against. SEH chain starts empty (0xffffffff). */
void ac4_teb_init_at(Cpu*c, uint32_t teb_va, uint32_t tls_array_va,
                     uint32_t stack_base, uint32_t stack_limit, uint32_t peb_va, uint32_t tid){
    c->teb_va=teb_va; c->tls_array_va=tls_array_va;
    tls_array_register(tls_array_va); /* round23 TlsAlloc clear-all */
    memset(c->mem+teb_va,0,AC4_TEB_SIZE);
    memset(c->mem+tls_array_va,0,0x400);
    ac4_teb_w32(c,0x00,0xffffffffu);       /* SEH chain end */
    ac4_teb_w32(c,0x04,stack_base);
    ac4_teb_w32(c,0x08,stack_limit);
    ac4_teb_w32(c,0x18,teb_va);            /* self */
    ac4_teb_w32(c,0x20,(uint32_t)getpid());
    ac4_teb_w32(c,0x24,tid);
    ac4_teb_w32(c,0x2c,tls_array_va);      /* TLS array pointer */
    ac4_teb_w32(c,0x30,peb_va);
    ac4_teb_w32(c,0x34,0);                 /* last error */
    c->seg_cs=0x1b; c->seg_ds=0x23; c->seg_es=0x23;
    c->seg_ss=0x23; c->seg_fs=0x3b; c->seg_gs=0;
}
void ac4_teb_init(Cpu*c, uint32_t stack_base, uint32_t stack_limit, uint32_t peb_va){
    ac4_teb_init_at(c,AC4_TEB_VA,AC4_TLS_ARRAY_VA,stack_base,stack_limit,peb_va,0x1000);
}

/* ---- discovery collect mode for unknown indirect VAs (phase 12) ---- */
static volatile int collect_lock;
static void collect_grace_exit(int sig){ (void)sig;
    fprintf(stderr,"AC4 collect: grace elapsed, census dump + exit(43)\n");
    ac4_d3d_census_dump(); fflush(stderr); _exit(43); }
static uint32_t collect_seen[8192]; static int collect_n;
void ac4_unknown_va(Cpu*c,uint32_t va,const char*kind){
    const char*path=getenv("AC4_COLLECT_UNKNOWN");
    fprintf(stderr,"AC4 unknown VA 0x%08x kind=%s (eip 0x%x esp 0x%x ret 0x%x)\n",
            va,kind,c->eip,c->esp,
            (c->esp&&c->esp<c->mem_size-4)?mem_r32(c,c->esp):0);
    { const char*e34=getenv("AC4_TRACE_INTRO34");
      if(e34&&e34[0]&&e34[0]!='0'){
        fprintf(stderr,"[intro34] unknown regs eax=%x ebx=%x ecx=%x edx=%x esi=%x edi=%x ebp=%x tid=%u\n",
            c->eax,c->ebx,c->ecx,c->edx,c->esi,c->edi,c->ebp,ac4_teb_r32(c,0x24));
        if(c->esp&&c->esp<c->mem_size-64)
            for(int i=0;i<16;i++) fprintf(stderr,"[intro34] stack+%02x %08x\n",
                i*4,mem_r32(c,c->esp+i*4));
        uint32_t self=c->esi;
        if(self>=0x400000u&&self<c->mem_size-0x24)
            fprintf(stderr,"[intro34] esi-obj %08x %08x %08x %08x %08x %08x %08x %08x %08x\n",
                mem_r32(c,self),mem_r32(c,self+4),mem_r32(c,self+8),mem_r32(c,self+0xc),
                mem_r32(c,self+0x10),mem_r32(c,self+0x14),mem_r32(c,self+0x18),
                mem_r32(c,self+0x1c),mem_r32(c,self+0x20)); } }
    if(!path||!path[0]){ ac4_d3d_census_dump(); abort(); }
    while(__atomic_exchange_n(&collect_lock,1,__ATOMIC_ACQUIRE)) usleep(100);
    int seen=0; for(int i=0;i<collect_n;i++) if(collect_seen[i]==va) seen=1;
    if(!seen&&collect_n<8192){
        collect_seen[collect_n++]=va;
        FILE*f=fopen(path,"a");
        if(f){ fprintf(f,"0x%08x %s ret=0x%x\n",va,kind,
                       (c->esp&&c->esp<c->mem_size-4)?mem_r32(c,c->esp):0);
               fclose(f); }
        else fprintf(stderr,"AC4 collect: cannot open %s\n",path);
        fprintf(stderr,"AC4 collect: recorded 0x%08x (%d distinct), parking thread\n",
                va,collect_n);
    } else fprintf(stderr,"AC4 collect: 0x%08x already recorded, parking thread\n",va);
    int first=(collect_n==1);
    __atomic_store_n(&collect_lock,0,__ATOMIC_RELEASE);
    if(first){
        /* Grace period: let other threads surface their unknown VAs,
         * then dump census and exit 43 instead of burning the whole
         * outer timeout parked. AC4_COLLECT_GRACE seconds, default 15;
         * 0 disables (park until outer timeout). */
        const char*g=getenv("AC4_COLLECT_GRACE");
        int grace=g?atoi(g):15;
        if(grace>0){ signal(SIGALRM,collect_grace_exit); alarm((unsigned)grace);
            fprintf(stderr,"AC4 collect: grace %ds then census+exit(43)\n",grace); }
    }
    for(;;) sleep(3600); /* parked: never fake-execute unlifted code */
}
/* Phase 19 deserialize trace state (AC4_TRACE_DESER19), shared
 * entry/exit; thread-local because the loop runs on LoadingThread. */
static __thread unsigned d19_depth;
static __thread struct{uint32_t ctx,root,pkg;unsigned iter,distinct,
  repeats,demand,deser,subobj,gen;} d19_fr[16];
static uint64_t d19_seen[1<<16]; static unsigned d19_seen_gen[1<<16];
static __thread uint32_t d19_it_mgr,d19_it_pkg,d19_it_idp,d19_it_parp,
  d19_it_epp,d19_a50_ctx,d19_a50_id,d19_ref_stream,d19_ref_rem;
static unsigned d19_job,d19_refill,d19_obj,d19_dep;
static __thread struct{uint32_t va,ret;struct timespec ts;} d19_dur[128];
static __thread int d19_dur_n;
/* Phase 20 track A: UI cursor entry churn race (AC4_TRACE_RACE20).
 * Logs the 7fc310 wrapper/entry lifecycle with guest tid + global seq so
 * the thread that frees/reuses/touches the wrapper or entry between
 * ac0fa0 (construct) and ac10f0/ac1050/ac1fa0 (use/release) is named in
 * the log, not guessed. Diagnostic only; no behaviour change. */
static int r20_on=-1;
static unsigned long r20_seq;
static uint32_t r20_wrap[4], r20_entry[4], r20_owner, r20_cont, r20_page;
static int r20_wrap_i, r20_entry_i;
static volatile int r20_inside310, r20_inside4e0;
static volatile uint32_t r20_inside_tid;
static int r20_is_wrap(uint32_t a){ if(!a) return 0;
    for(int i=0;i<4;i++) if(r20_wrap[i]==a) return 1; return 0; }
static int r20_is_entry(uint32_t a){ if(!a) return 0;
    for(int i=0;i<4;i++) if(r20_entry[i]==a) return 1; return 0; }
static uint32_t r20_rd(Cpu*c,uint32_t a){
    return (a>=0x400000u&&a<c->mem_size-4)?mem_r32(c,a):0xdeadbeefu; }
/* Ring of last events, dumped on anomaly/SIGSEGV: verbose fprintf every
 * cycle serializes threads and can suppress the race it is hunting. */
static struct{unsigned long seq;uint32_t tid,va,ecx,a0,eax,wrap,x,ref;
  const char*what;} r20_ring[512];
void ac4_r20_dump_ring(void){
    unsigned long cur=__atomic_load_n(&r20_seq,__ATOMIC_RELAXED);
    fprintf(stderr,"[r20] ring dump cur=%lu owner=%x cont=%x page=%x\n",
        cur,r20_owner,r20_cont,r20_page);
    for(unsigned long s=cur>512?cur-511:1;s<=cur;s++){
        typeof(r20_ring[0])*e=&r20_ring[s&511];
        if(e->seq!=s) continue;
        fprintf(stderr,"[r20 %lu] tid=%u %s %x ecx=%x arg0=%x eax=%x wrap=%x X=%x ref=%u\n",
            e->seq,e->tid,e->what,e->va,e->ecx,e->a0,e->eax,e->wrap,e->x,e->ref);
    }
}
static void r20_log(Cpu*c,const char*what,uint32_t va){
    unsigned long s=__atomic_add_fetch(&r20_seq,1,__ATOMIC_RELAXED);
    uint32_t a0=mem_r32(c,c->esp+4),a1=mem_r32(c,c->esp+8),
             a2=mem_r32(c,c->esp+12);
    uint32_t wrap=r20_wrap[r20_wrap_i&3];
    uint32_t x=wrap?r20_rd(c,wrap+4):0;
    r20_ring[s&511]=(typeof(r20_ring[0])){s,ac4_teb_r32(c,0x24),va,c->ecx,
        a0,c->eax,wrap,x,(x>=0x400000u&&x<c->mem_size-4)?r20_rd(c,x):0,what};
    if(r20_on>=2) fprintf(stderr,"[r20 %lu] tid=%u %s %x ecx=%x arg0=%x arg1=%x arg2=%x ret=%x eax=%x wrap=%x entry=%x owner=%x cont=%x\n",
        s,ac4_teb_r32(c,0x24),what,va,c->ecx,a0,a1,a2,mem_r32(c,c->esp),
        c->eax,wrap,r20_entry[r20_entry_i&3],r20_owner,r20_cont);
}
static void r20_dump(Cpu*c,const char*tag,uint32_t wrap){
    uint32_t x=r20_rd(c,wrap+4);
    fprintf(stderr,"[r20] %s tid=%u wrap=%x w[0]=%x w[4]=%x w[8]=%x w[c]=%x w[10]=%x w[14]=%x w[18]=%x w[1c]=%x X=%x",
        tag,ac4_teb_r32(c,0x24),wrap,r20_rd(c,wrap),x,r20_rd(c,wrap+8),
        r20_rd(c,wrap+0xc),r20_rd(c,wrap+0x10),r20_rd(c,wrap+0x14),
        r20_rd(c,wrap+0x18),r20_rd(c,wrap+0x1c),x);
    if(x>=0x400000u&&x<c->mem_size-0x20)
        fprintf(stderr," Xref=%u X+4own=%x X+8=%x X+c=%x X+10=%x X+14res=%x X+18cb=%x X+1ccb=%x",
            r20_rd(c,x),r20_rd(c,x+4),r20_rd(c,x+8),r20_rd(c,x+0xc),
            r20_rd(c,x+0x10),r20_rd(c,x+0x14),r20_rd(c,x+0x18),
            r20_rd(c,x+0x1c));
    fprintf(stderr,"\n");
}
static __thread uint32_t r20_ret;
static __thread struct{uint32_t va,ecx;} r20_stk[64]; static __thread int r20_sp;
static void r20_pre(Cpu*c,uint32_t va){
    if(r20_on<0){ const char*e=getenv("AC4_TRACE_RACE20"); r20_on=e?atoi(e):0; }
    if(!r20_on) return;
    r20_ret=mem_r32(c,c->esp);
    if(r20_sp<64){ r20_stk[r20_sp].va=va; r20_stk[r20_sp].ecx=c->ecx; r20_sp++; }
    uint32_t a0=mem_r32(c,c->esp+4),a1=mem_r32(c,c->esp+8);
    switch(va){
    case 0x7fc310u: case 0x7fc4e0u: { r20_page=c->ecx;
        volatile int*ctr=va==0x7fc310u?&r20_inside310:&r20_inside4e0;
        int n=__atomic_add_fetch(ctr,1,__ATOMIC_RELAXED);
        if(n>1) fprintf(stderr,"[r20] OVERLAP %x tid=%u inside=%d other_tid=%u page=%x\n",
            va,ac4_teb_r32(c,0x24),n,r20_inside_tid,c->ecx);
        r20_inside_tid=ac4_teb_r32(c,0x24);
        r20_log(c,"enter",va); } break;
    case 0xac0fa0u: { uint32_t w=c->ecx-4;
        r20_wrap_i=(r20_wrap_i+1)&3; r20_wrap[r20_wrap_i]=w;
        if(a0>=0x400000u&&a0<c->mem_size-8){ r20_cont=r20_rd(c,a0+4);
            if(r20_cont>=0x400000u&&r20_cont<c->mem_size-0x30)
                r20_owner=r20_rd(c,r20_cont+0x28); }
        r20_log(c,"enter-wrapctor",va); if(r20_on>=2) r20_dump(c,"wrapctor-in",w); } break;
    case 0xad2850u: case 0xad2680u: case 0xad2580u:
    case 0xad2400u: case 0xad23a0u: case 0xad2730u: case 0xad2770u:
        r20_log(c,"enter",va); break;
    case 0xad2390u: case 0xad2710u:
        if(r20_is_entry(c->ecx)||!r20_entry[r20_entry_i&3]){
            r20_log(c,va==0xad2390u?"addref":"release",va);
            if(r20_on>=2) fprintf(stderr,"[r20] ref-before=%u entry=%x\n",
                r20_rd(c,c->ecx),c->ecx); } break;
    case 0xac10f0u: case 0xac1050u: case 0xac10a0u: case 0xac1fa0u: {
        uint32_t w=c->ecx-4, x=r20_rd(c,c->ecx);
        r20_log(c,"enter-use",va); if(r20_on>=2) r20_dump(c,"use-in",w);
        if(x==c->ecx||x==0||(x>=0x400000u&&x<c->mem_size-0x20&&
           (r20_rd(c,x)>16||(r20_owner&&r20_rd(c,x+4)!=r20_owner)||
            (r20_rd(c,x+0x14)!=0&&r20_rd(c,x+0x10)!=r20_rd(c,r20_cont+0x140))))){
            fprintf(stderr,"[r20] ANOMALY tid=%u va=%x wrap=%x X=%x owner=%x\n",
                ac4_teb_r32(c,0x24),va,w,x,r20_owner);
            r20_dump(c,"anomaly",w); ac4_r20_dump_ring(); fflush(stderr);
            abort(); }
        } break;
    case 0xd587f0u: case 0xac6580u:
        if(r20_owner&&c->ecx==r20_owner+8){
            r20_log(c,va==0xd587f0u?"ownerCS-enter":"ownerCS-leave",va);
            if(r20_on>=2) fprintf(stderr,"[r20] CS=%x lockcnt=%x recur=%u owning=%u\n",
                r20_rd(c,c->ecx),r20_rd(c,r20_rd(c,c->ecx)+4),
                r20_rd(c,r20_rd(c,c->ecx)+8),r20_rd(c,r20_rd(c,c->ecx)+12)); }
        break;
    case 0xac45b0u:
        if(r20_is_wrap(a0)||r20_is_entry(a0)) r20_log(c,"pool-free-tracked",va);
        break;
    case 0x80ac30u:
        if(r20_is_wrap(a0)||r20_is_entry(a0)) r20_log(c,"80ac30-tracked",va);
        break;
    default: break;
    }
    (void)a1;
}
static void r20_post(Cpu*c,uint32_t va){
    if(r20_on<=0) return;
    uint32_t ecx_in=c->ecx;
    if(r20_sp>0&&r20_stk[r20_sp-1].va==va) ecx_in=r20_stk[--r20_sp].ecx;
    else { for(int i=r20_sp-1;i>=0;i--) if(r20_stk[i].va==va){
        ecx_in=r20_stk[i].ecx; r20_sp=i; break; } }
    uint32_t a0=mem_r32(c,c->esp+4);
    switch(va){
    case 0x7fc310u: case 0x7fc4e0u:
        __atomic_add_fetch(va==0x7fc310u?&r20_inside310:&r20_inside4e0,-1,
            __ATOMIC_RELAXED);
        r20_log(c,"exit",va); break;
    case 0xac0fa0u: { uint32_t w=ecx_in-4, x=r20_rd(c,ecx_in);
        if(x&&!r20_is_entry(x)){ r20_entry_i=(r20_entry_i+1)&3;
            r20_entry[r20_entry_i]=x; }
        r20_log(c,"exit-wrapctor",va); if(r20_on>=2) r20_dump(c,"wrapctor-out",w); } break;
    case 0xad2850u: case 0xad2680u:
        r20_log(c,"exit",va);
        if(r20_on>=2) fprintf(stderr,"[r20] created/found entry=%x ref=%u +4own=%x +14res=%x cnt10c=%u\n",
            c->eax,r20_rd(c,c->eax),r20_rd(c,c->eax+4),r20_rd(c,c->eax+0x14),
            r20_cont?r20_rd(c,r20_cont+0x10c):0); break;
    case 0xad2710u:
        if(r20_is_entry(ecx_in)&&r20_on>=2) fprintf(stderr,
            "[r20] release-out tid=%u entry=%x ref-after=%u +14res=%x\n",
            ac4_teb_r32(c,0x24),ecx_in,r20_rd(c,ecx_in),r20_rd(c,ecx_in+0x14));
        break;
    case 0xac1fa0u: r20_log(c,"exit-releasewrap",va);
        if(r20_on>=2) r20_dump(c,"releasewrap-out",ecx_in-4); break;
    case 0x4061f0u: /* operator new(size,align,pool) */
        if(r20_is_wrap(c->eax)||r20_ret==0x7fc33bu)
            r20_log(c,"alloc-wrap",va); break;
    case 0xac4690u: /* pool alloc for entry (0x20) */
        if(r20_is_entry(c->eax)||r20_ret==0xad291du)
            r20_log(c,"alloc-entry",va); break;
    default: break;
    }
    (void)a0;
}

/* Phase 21: low-perturbation churn-race ring (AC4_TRACE_RACE21=1).
 * In-memory only, no fprintf on the hot path; dumped on SIGSEGV.
 * Events: page update/deactivate, wrapper create/use/teardown, entry
 * addref/release/teardown, pool free of tracked ptr, allocator free
 * dispatch. Each record snapshots page+0xd4, wrapper, entry, ref,
 * owner so double-teardown / cross-thread touch is named, not guessed. */
static int r21_on=-1;
static unsigned long r21_seq;
static uint32_t r21_page,r21_wrap,r21_entry;
static struct{unsigned long seq;uint32_t tid,va,ecx,a0,ret,d4,wrap,entry,ref,owner;} r21_ring[1024];
static uint32_t r21_rd(Cpu*c,uint32_t a){return (a>=0x400000u&&a<c->mem_size-4)?mem_r32(c,a):0;}
void ac4_r21_dump_ring(void){
    if(r21_on<=0) return;
    unsigned long cur=__atomic_load_n(&r21_seq,__ATOMIC_RELAXED);
    fprintf(stderr,"[r21] ring cur=%lu page=%x wrap=%x entry=%x\n",cur,r21_page,r21_wrap,r21_entry);
    for(unsigned long q=cur>1024?cur-1023:1;q<=cur;q++){
        typeof(r21_ring[0])*e=&r21_ring[q&1023];
        if(e->seq!=q) continue;
        fprintf(stderr,"[r21 %lu] tid=%u va=%x ecx=%x a0=%x ret=%x d4=%x wrap=%x entry=%x ref=%u owner=%x\n",
            e->seq,e->tid,e->va,e->ecx,e->a0,e->ret,e->d4,e->wrap,e->entry,e->ref,e->owner);
    }
}
static void r21_log(Cpu*c,uint32_t va){
    unsigned long q=__atomic_add_fetch(&r21_seq,1,__ATOMIC_RELAXED);
    uint32_t d4=r21_page?r21_rd(c,r21_page+0xd4):0;
    uint32_t wrap=d4?d4:r21_wrap;
    uint32_t entry=wrap?r21_rd(c,wrap+4):r21_entry;
    r21_ring[q&1023]=(typeof(r21_ring[0])){q,ac4_teb_r32(c,0x24),va,c->ecx,
        mem_r32(c,c->esp+4),mem_r32(c,c->esp),d4,wrap,entry,
        entry?r21_rd(c,entry):0,entry?r21_rd(c,entry+4):0};
}
static __thread uint32_t r21_stk[32]; static __thread int r21_sp;
static void r21_pre(Cpu*c,uint32_t va){
    if(r21_on<0){const char*e=getenv("AC4_TRACE_RACE21");r21_on=e?atoi(e):0;}
    if(!r21_on) return;
    switch(va){
    case 0x7fc4e0u: case 0x7fc400u: case 0x7fc310u:
        r21_page=c->ecx; if(r21_sp<32)r21_stk[r21_sp++]=va; r21_log(c,va); break;
    case 0x7fa170u: case 0xac1050u: case 0xac10a0u: case 0xac10f0u:
    case 0xac1fa0u: case 0xad2710u: case 0xad2580u: case 0xad2390u:
    case 0xac0fa0u: case 0xa47ea0u:
        if(r21_sp<32)r21_stk[r21_sp++]=va; r21_log(c,va); break;
    case 0xac45b0u: { uint32_t a0=mem_r32(c,c->esp+4);
        if(a0==r21_entry||a0==r21_wrap){ if(r21_sp<32)r21_stk[r21_sp++]=va; r21_log(c,va);} } break;
    default: break;
    }
}
static void r21_post(Cpu*c,uint32_t va){
    if(r21_on<=0) return;
    int hit=0;
    for(int i=r21_sp-1;i>=0;i--) if(r21_stk[i]==va){r21_sp=i;hit=1;break;}
    if(!hit) return;
    if(va==0xac0fa0u){ r21_wrap=c->ecx-4; r21_entry=r21_rd(c,c->ecx); }
    if(va==0x7fc310u||va==0x7fa170u||va==0xac1fa0u||va==0xad2710u||va==0xac45b0u)
        r21_log(c,va|0x80000000u);
}

/* Phase 34 Intro-end cause logging (AC4_TRACE_INTRO34, default OFF).
 * 516010/515fb0/516070/5160d0 are the same shape: edi=global singleton,
 * eax=[this] vtable, call [eax+0x14], then compare u16 [eax+0x2c/0x2e]
 * against the singleton's. Phase33 run3 null-called from 516010+0x14
 * (ret 516024); run5 SIGSEGV'd inside a0bbf0 (lookup-or-create holder,
 * garbage edi/ecx). Log sampled entries + every anomaly (null/garbage
 * this/vtable/slot14, garbage a0bbf0 manager/return). No behaviour
 * change. */
static int i34_on=-1;
static int i34_enabled(void){ if(i34_on<0){ const char*e=getenv("AC4_TRACE_INTRO34");
    i34_on=(e&&e[0]&&e[0]!='0')?1:0; } return i34_on; }
static uint32_t i34_rd(Cpu*c,uint32_t a){
    return (a>=0x400000u&&(uint64_t)a+4<=c->mem_size)?mem_r32(c,a):0; }
static unsigned i34_cnt[8];
static void i34_pre(Cpu*c,uint32_t va){
    if(!i34_enabled()) return;
    int idx=-1; uint32_t singleton=0;
    switch(va){
    case 0x516010u: idx=0; singleton=mem_r32(c,0x27e46c4u); break;
    case 0x515fb0u: idx=1; singleton=mem_r32(c,0x274aadcu); break;
    case 0x516070u: idx=2; singleton=mem_r32(c,0x27cdc04u); break;
    case 0x5160d0u: idx=3; singleton=mem_r32(c,0x279f960u); break;
    case 0xa0bbf0u: idx=4; break;
    case 0xa0bde0u: idx=5; break;
    default: return;
    }
    unsigned n=__atomic_add_fetch(&i34_cnt[idx],1,__ATOMIC_RELAXED);
    uint32_t ret=(c->esp&&c->esp<c->mem_size-4)?mem_r32(c,c->esp):0;
    if(idx<=3){
        uint32_t self=c->ecx, vt=i34_rd(c,self), slot=i34_rd(c,vt+0x14);
        int anomaly=(!self||self<0x400000u||!vt||vt<0x400000u||!slot);
        if(anomaly||n<=10||n%5000==0)
            fprintf(stderr,"[intro34] %s va=%x #%u tid=%u ret=%x this=%x vt=%x slot14=%x "
                "f4=%x f8=%x fc=%x f10=%x f14=%x f18=%x f1c=%x f20=%x "
                "vt0=%x vt4=%x vt8=%x vtc=%x vt10=%x vt18=%x singleton=%x sing2c=%04x/%04x\n",
                anomaly?"ANOMALY":"enter",va,n,ac4_teb_r32(c,0x24),ret,self,vt,slot,
                i34_rd(c,self+4),i34_rd(c,self+8),i34_rd(c,self+0xc),
                i34_rd(c,self+0x10),i34_rd(c,self+0x14),i34_rd(c,self+0x18),
                i34_rd(c,self+0x1c),i34_rd(c,self+0x20),
                i34_rd(c,vt),i34_rd(c,vt+4),i34_rd(c,vt+8),i34_rd(c,vt+0xc),
                i34_rd(c,vt+0x10),i34_rd(c,vt+0x18),singleton,
                singleton>=0x400000u&&singleton<c->mem_size-0x30?mem_r16(c,singleton+0x2c):0,
                singleton>=0x400000u&&singleton<c->mem_size-0x30?mem_r16(c,singleton+0x2e):0);
    } else {
        uint32_t mgr=c->ecx, buckets=i34_rd(c,mgr+0x98);
        unsigned nbuck=(mgr>=0x400000u&&mgr<c->mem_size-0xa0)?mem_r16(c,mgr+0x9e):0;
        int anomaly=(mgr<0x400000u||(buckets&&buckets<0x400000u)||nbuck>8192);
        if(anomaly||n<=5||n%200000==0)
            fprintf(stderr,"[intro34] %s va=%x #%u tid=%u ret=%x mgr=%x args=%08x %08x %08x "
                "mgr98=%x mgr9e=%u mgr9c=%x mgra0=%x mgra4=%x\n",
                anomaly?"ANOMALY":"enter",va,n,ac4_teb_r32(c,0x24),ret,mgr,
                mem_r32(c,c->esp+4),mem_r32(c,c->esp+8),mem_r32(c,c->esp+12),
                buckets,nbuck,i34_rd(c,mgr+0x9c),i34_rd(c,mgr+0xa0),i34_rd(c,mgr+0xa4));
    }
}
static void i34_post(Cpu*c,uint32_t va){
    if(!i34_enabled()) return;
    if(va==0xa0bbf0u||va==0xa0bde0u){
        int idx=va==0xa0bbf0u?4:5; unsigned n=i34_cnt[idx];
        int anomaly=(c->eax&&c->eax<0x400000u);
        if(anomaly||n<=5||n%200000==0)
            fprintf(stderr,"[intro34] %s exit va=%x #%u tid=%u eax=%x holder_c=%08x holder_10=%08x\n",
                anomaly?"ANOMALY":"",va,n,ac4_teb_r32(c,0x24),c->eax,
                i34_rd(c,c->eax+0xc),i34_rd(c,c->eax+0x10));
    }
}

/* Phase117 display-mode table guard (1.15 crash exact):
 * guest chain entry->406d10->82dc50->9467a0, SIGBUS signal10
 * presents=0 ram154MB. 9467a0: ecx=[ecx+1920] tail 946330:
 * table=[[ecx]+248], entry=table+index*28, outs w/h/refresh
 * (index=[esp+4], outs [esp+8/12/16], stdcall ret20 incl ret
 * addr). No bounds check in guest: a stale/invalid mode index
 * or unbuilt table derefs wild guest memory. Validate the
 * whole chain; on any invalid piece write the real display
 * size + 60Hz and return stack-exact, logging the values so
 * the next log names which piece was bad. Valid chain =
 * exact prior guest path, untouched. */
static int ac4_mode_table_guard117(Cpu*c,uint32_t va){
    if(va!=0x009467a0u) return 0;
    uint32_t esp=c->esp;
    if(!esp||esp+20>c->mem_size) return 0;
    uint32_t idx=mem_r32(c,esp+4),o1=mem_r32(c,esp+8),
             o2=mem_r32(c,esp+12),o3=mem_r32(c,esp+16);
    uint32_t ecx=c->ecx,sub=0,table=0,ew=0,eh=0; int ok=0;
    if(ecx>=0x400000u&&ecx+1924<c->mem_size){
        sub=mem_r32(c,ecx+1920);
        if(sub>=0x400000u&&sub+252<c->mem_size){
            table=mem_r32(c,sub+248);
            if(table>=0x400000u&&idx<256u){
                uint64_t ent=(uint64_t)table+(uint64_t)idx*28u;
                if(ent+16<c->mem_size){
                    ew=mem_r32(c,(uint32_t)ent);
                    eh=mem_r32(c,(uint32_t)ent+4);
                    ok=ew>=320&&ew<=7680&&eh>=200&&eh<=4320;
                }
            }
        }
    }
    static unsigned n117;
    unsigned n=__atomic_add_fetch(&n117,1,__ATOMIC_RELAXED);
    if(!ok||n<=4)
        fprintf(stderr,"AC4 mode117 %s idx=%u ecx=%x sub=%x "
            "table=%x entry=%ux%u outs=%x/%x/%x #%u\n",
            ok?"ok":"GUARD",idx,ecx,sub,table,ew,eh,o1,o2,o3,n);
    if(ok) return 0;
    extern uint32_t ac4_display_w(void),ac4_display_h(void);
    if(o1>=0x400000u&&o1+4<=c->mem_size) mem_w32(c,o1,ac4_display_w());
    if(o2>=0x400000u&&o2+4<=c->mem_size) mem_w32(c,o2,ac4_display_h());
    if(o3>=0x400000u&&o3+4<=c->mem_size) mem_w32(c,o3,60);
    c->eax=0; c->esp=esp+20; return 1;
}
void ac4_call(Cpu*c, uint32_t target_va){
    if(ac4_mode_table_guard117(c,target_va)) return;
    { static long first_max=-1; static unsigned long first_seq;
      if(first_max<0){ const char*e=getenv("AC4_TRACE_FIRST_CALLS");
        first_max=e?atol(e):0; }
      if(first_max>0){ unsigned long n=__atomic_add_fetch(&first_seq,1,__ATOMIC_RELAXED);
        if(n<=(unsigned long)first_max) fprintf(stderr,
          "[firstcall %lu] va=0x%08x ret=0x%08x esp=0x%08x ecx=0x%08x eax=0x%08x tid=%u\n",
          n,target_va,(c->esp&&c->esp<c->mem_size-4)?mem_r32(c,c->esp):0,
          c->esp,c->ecx,c->eax,ac4_teb_r32(c,0x24)); } }
    i34_pre(c,target_va);
    r21_pre(c,target_va);
    r20_pre(c,target_va);
    /* Phase 12 guest watchpoint: AC4_WATCH_GUEST=0xGLOBAL:0xOFFSET logs
     * transitions of *(uint32_t*)(mem[GLOBAL]+OFFSET) with the call
     * target/return that first observes each change. */
    { static int winit; static uint32_t wglobal,woff,last; static int have_last;
      if(!winit){ winit=1; const char*e=getenv("AC4_WATCH_GUEST");
        if(e) sscanf(e,"%i:%i",(int*)&wglobal,(int*)&woff); }
      if(wglobal&&c->mem&&wglobal<c->mem_size-4){
        uint32_t obj=mem_r32(c,wglobal);
        if(obj&&obj+woff<c->mem_size-4){ uint32_t v=mem_r32(c,obj+woff);
          if(!have_last||v!=last){ fprintf(stderr,
            "AC4 watch guest [0x%x]+0x%x obj=0x%x %08x -> %08x at call 0x%x ret 0x%x\n",
            wglobal,woff,obj,have_last?last:0,v,target_va,
            (c->esp&&c->esp<c->mem_size-4)?mem_r32(c,c->esp):0);
            last=v; have_last=1; } } } }
    __atomic_add_fetch(&prof22_calls,1,__ATOMIC_RELAXED);
    /* Import trace only: IAT slots live in .rdata, guest fns in .text;
     * range-gate the linear import scan so hot guest calls skip it. */
    if((target_va>=0x1e30000u&&target_va<0x1e40000u)||(target_va>=0x2ab0000u&&target_va<0x2ac0000u)){
        const Ac4Import*imp = ac4_import_by_iat(target_va);
        if(imp) ac4_trace_import(c,imp->dll,imp->name); }
    Ac4Fn fn = ac4_lookup_fn(target_va);
    if(!fn){
        /* Phase 73: Wwise callback-list iteration (d14580/ceb220) can
         * observe a heap pointer if registration reallocates the list
         * concurrently (device 0.71: unknown VA 0x30de0000, ret
         * d145dc, audio thread). Both call sites are cdecl one-arg
         * callbacks whose caller cleans the stack, so skipping an
         * invalid entry is stack-safe and must not abort the app.
         * The host recursive lock below serializes registration vs
         * iteration; this guard is the belt-and-braces path. */
        uint32_t ret=(c->esp&&c->esp<c->mem_size-4)?mem_r32(c,c->esp):0;
        if(ret==0xd145dcu||ret==0xceb277u){
            static unsigned bad_cb;
            unsigned n=__atomic_add_fetch(&bad_cb,1,__ATOMIC_RELAXED);
            if(n<=8||(n&(n-1))==0)
                fprintf(stderr,"AC4 skipping invalid Wwise callback 0x%08x ret=0x%x #%u\n",target_va,ret,n);
            c->eax=0; return;
        }
        ac4_unknown_va(c,target_va,"call");
    }
    /* AC4_TRACE_WATCH=1: entry/exit regs for the input-init chain
     * (phase 7 edi/ebp clobber hunt); off unless requested. */
    static int watch=-1; static uint32_t watch_vas[64]; static int watch_n;
    if(watch<0){ watch=getenv("AC4_TRACE_WATCH")?1:0;
        const char*e=getenv("AC4_TRACE_WATCH_VAS");
        if(e){ watch=1; char buf[1024]; snprintf(buf,sizeof buf,"%s",e);
            for(char*t=strtok(buf,", ");t&&watch_n<64;t=strtok(NULL,", "))
                watch_vas[watch_n++]=(uint32_t)strtoul(t,NULL,0); } }
    int w=0;
    if(watch){ for(int i=0;i<watch_n;i++) if(target_va==watch_vas[i]) w=1;
        if(!watch_n) w=(target_va==0xa1b940u||target_va==0xa0cf40u||
        target_va==0xa0cbd0u||target_va==0xa1b6c0u||target_va==0xa065d0u||
        target_va==0x9edb60u||target_va==0x9efba0u||target_va==0xa2a930u||
        target_va==0x8d7c50u||target_va==0x908cb0u||target_va==0x181ad00u||
        target_va==0x8ce5b0u||target_va==0x908d20u||target_va==0xa062a0u||
        target_va==0x43e0e0u||target_va==0xa2a8d0u||target_va==0x80ac30u||
        target_va==0xcea320u||target_va==0xce9fc0u||target_va==0xd14750u); }
    if(w) fprintf(stderr,"[watch] enter %x esp=%x ebp=%x ebx=%x esi=%x edi=%x ecx=%x ret=%x\n",
        target_va,c->esp,c->ebp,c->ebx,c->esi,c->edi,c->ecx,mem_r32(c,c->esp));
    if(w&&(target_va==0x815260u||target_va==0x815180u||target_va==0x814ef0u)){
        uint32_t a0=mem_r32(c,c->esp+4),a1=mem_r32(c,c->esp+8);
        fprintf(stderr,"[watch-path] %x arg0=%x arg1=%x ecx=%x\n",target_va,a0,a1,c->ecx);
        uint32_t cand[6]={a0,a0+0xc,0,c->ecx+0x1d8,0,0};
        if(a0&&a0<c->mem_size-16){ 
            fprintf(stderr,"[watch-path] obj fields %08x %08x %08x %08x\n",
                mem_r32(c,a0),mem_r32(c,a0+4),mem_r32(c,a0+8),mem_r32(c,a0+12));
            uint32_t dev=mem_r32(c,a0+8);
            if(dev>=0x400000u&&dev<0x40000000u){ uint32_t vt=mem_r32(c,dev);
                fprintf(stderr,"[watch-path] dev=%x vtable=%x slots1c=%x 20=%x 24=%x 4c=%x\n",
                    dev,vt,mem_r32(c,vt+0x1c),mem_r32(c,vt+0x20),mem_r32(c,vt+0x24),mem_r32(c,vt+0x4c)); } }
        for(int i=0;i<6;i++){ uint32_t a=cand[i];
            if(a>=0x400000u&&a<0x40000000u&&a<c->mem_size-1){ char buf[160]; int n=0;
                while(n<159&&a+n<c->mem_size&&c->mem[a+n]>=32&&c->mem[a+n]<127){buf[n]=c->mem[a+n];n++;}
                buf[n]=0; if(n>2) fprintf(stderr,"[watch-path] str@%x: %s\n",a,buf); } }
    }
    if(w&&(target_va==0x8c68d0u||target_va==0x8c6940u)){
        uint32_t o=c->ecx;
        if(o>=0x400000u&&o<c->mem_size-0x450){
            uint32_t o8=mem_r32(c,o+8),oc=mem_r32(c,o+0xc);
            fprintf(stderr,"[watch-obj] %x this=%x vt=%x f4=%x f8=%x fc=%x flag445=%u\n",
                target_va,o,mem_r32(c,o),mem_r32(c,o+4),o8,oc,c->mem[o+0x445]);
            if(o8>=0x400000u&&o8<c->mem_size-4){ uint32_t vt=mem_r32(c,o8);
                fprintf(stderr,"[watch-obj] o8 vt=%x slot1c8=%x slot0=%x slot8=%x\n",vt,
                    (vt>=0x400000u&&vt<c->mem_size-0x1cc)?mem_r32(c,vt+0x1c8):0,
                    (vt>=0x400000u&&vt<c->mem_size-4)?mem_r32(c,vt):0,
                    (vt>=0x400000u&&vt<c->mem_size-12)?mem_r32(c,vt+8):0); }
            if(oc>=0x400000u&&oc<c->mem_size-4){ uint32_t vt=mem_r32(c,oc);
                fprintf(stderr,"[watch-obj] oc vt=%x slote8=%x slot0=%x slot8=%x\n",vt,
                    (vt>=0x400000u&&vt<c->mem_size-0xec)?mem_r32(c,vt+0xe8):0,
                    (vt>=0x400000u&&vt<c->mem_size-4)?mem_r32(c,vt):0,
                    (vt>=0x400000u&&vt<c->mem_size-12)?mem_r32(c,vt+8):0); } }
    }
    /* Phase 15: movie load/tick/AS-registration counters (AC4_TRACE_UI).
     * afea60 AS switch, 1dfce20 registration, ac5060 movie load,
     * 803d70 page activate, 801330 tick, ac5340 advance, ad6120 tweens. */
    { static int uit2=-1; if(uit2<0) uit2=getenv("AC4_TRACE_UI")?1:0;
      if(uit2){ static const uint32_t vas[]={0xafea60u,0x1dfce20u,0xac5060u,
          0x803d70u,0x801330u,0xac5340u,0xad6120u,0xabfda0u,0xacdd00u,
          0x8049e0u,0x803e50u,0xad2850u};
        static unsigned cnt[12];
        for(int i=0;i<12;i++) if(target_va==vas[i]){
          unsigned n=++cnt[i];
          if(n<=3||n%1000==0){
            uint32_t a0=mem_r32(c,c->esp+4),a1=mem_r32(c,c->esp+8),
                     a2=mem_r32(c,c->esp+12);
            fprintf(stderr,"[ui15] %x #%u ecx=%x arg0=%x arg1=%x arg2=%x ret=%x\n",
                target_va,n,c->ecx,a0,a1,a2,mem_r32(c,c->esp));
            if(target_va==0x1dfce20u&&a2>=0x400000u&&a2<c->mem_size-128){
              char buf[96];int m=0;
              while(m<95&&a2+m*2<c->mem_size&&c->mem[a2+m*2]>=32&&
                    c->mem[a2+m*2]<127&&!c->mem[a2+m*2+1])
                {buf[m]=c->mem[a2+m*2];m++;}
              buf[m]=0; fprintf(stderr,"[ui15] register name=%s holder=%x res=%x\n",buf,a0,a1); }
            if((target_va==0x803d70u||target_va==0x8049e0u)&&
               c->ecx>=0x400000u&&c->ecx<c->mem_size-0xd8)
              fprintf(stderr,"[ui15] page=%x vt=%x state8=%u f14=%x f73=%u holder6c=%x d4=%x\n",
                c->ecx,mem_r32(c,c->ecx),mem_r32(c,c->ecx+8),
                mem_r32(c,c->ecx+0x14),c->mem[c->ecx+0x73],
                mem_r32(c,c->ecx+0x6c),mem_r32(c,c->ecx+0xd4));
            if(target_va==0xac5060u&&c->ecx>=0x400000u&&c->ecx<c->mem_size-0x150)
              fprintf(stderr,"[ui15] cont=%x movie48=%x f144=%x ff4=%x fa=%u fb=%u cnt10c=%u\n",
                c->ecx,mem_r32(c,c->ecx+0x48),mem_r32(c,c->ecx+0x144),
                mem_r32(c,c->ecx+0xf4),c->mem[c->ecx+0xfa],c->mem[c->ecx+0xfb],
                mem_r32(c,c->ecx+0x10c));
          } } } }
    /* Phase 16 track A: movie frame/time progression (AC4_TRACE_MOVIE).
     * Sampled tick/advance with delta args + movie/player playhead fields;
     * every afea60 AS-event code counted (first 3 per code logged);
     * EI listener registration (ad39d0/ad6c10/ad74a0) counted. */
    { static int mt=-1; if(mt<0) mt=getenv("AC4_TRACE_MOVIE")?1:0;
      if(mt){
        static unsigned tick_n, adv_n, as_total, as_code[64], ei_n[4];
        uint32_t a0=mem_r32(c,c->esp+4),a1=mem_r32(c,c->esp+8),
                 a2=mem_r32(c,c->esp+12),a3=mem_r32(c,c->esp+16),
                 a4=mem_r32(c,c->esp+20);
        if(target_va==0x801330u){ unsigned n=++tick_n;
          if(n<=5||n%500==0) fprintf(stderr,
            "[mv16] tick801330 #%u page=%x state8=%u arg0=%x arg1=%x ret=%x\n",
            n,c->ecx,mem_r32(c,c->ecx+8),a0,a1,mem_r32(c,c->esp)); }
        if(target_va==0xac5340u||target_va==0xace470u||target_va==0xacdd00u){
          unsigned n=++adv_n;
          if(n<=9||n%1500==0){
            uint32_t cont=(target_va==0xac5340u)?c->ecx:mem_r32(c,c->ecx);
            uint32_t movie=(target_va==0xac5340u)?
              ((cont>=0x400000u&&cont<c->mem_size-0x150)?mem_r32(c,cont+0x48):0)
              :c->ecx;
            uint32_t inner=0,player=0;
            if(movie>=0x400000u&&movie<c->mem_size-0x28){
              inner=mem_r32(c,movie+4);
              if(inner>=0x400000u&&inner<c->mem_size-8) player=mem_r32(c,inner+4);
              fprintf(stderr,"[mv16] adv %x #%u ecx=%x out=%x dlo=%x dhi=%x f=%x steps=%x ret=%x cont=%x movie=%x mtime=%x:%08x mgate14=%x merr20=%x mre24=%u inner=%x player=%x\n",
                target_va,n,c->ecx,a0,a1,a2,a3,a4,mem_r32(c,c->esp),cont,movie,
                mem_r32(c,movie+0xc),mem_r32(c,movie+8),mem_r32(c,movie+0x14),
                mem_r32(c,movie+0x20),mem_r32(c,movie+0x24),inner,player);
            } else fprintf(stderr,"[mv16] adv %x #%u ecx=%x dlo=%x dhi=%x movie(bad)=%x\n",
                target_va,n,c->ecx,a1,a2,movie);
            if(player>=0x400000u&&player<c->mem_size-0x10b0){
              uint32_t root=mem_r32(c,player+0xf78);
              fprintf(stderr,"[mv16] player=%x wa=%u f810=%x w860=%u f98c=%x e24=%x e28=%x f60=%x f78=%x f94=%x fcc=%x fd4=%x fec=%x f103c=%x f10a4=%x wc64=%u fe4=%x wfe8=%u f97c=%x f5c=%x root4f0=%x root52c=%x root53c=%x\n",
                player,(unsigned)mem_r16(c,player+0xa),mem_r32(c,player+0x810),
                (unsigned)mem_r16(c,player+0x860),mem_r32(c,player+0x98c),
                mem_r32(c,player+0xe24),mem_r32(c,player+0xe28),
                mem_r32(c,player+0xf60),root,
                mem_r32(c,player+0xf94),mem_r32(c,player+0xfcc),
                mem_r32(c,player+0xfd4),mem_r32(c,player+0xfec),
                mem_r32(c,player+0x103c),mem_r32(c,player+0x10a4),
                (unsigned)mem_r16(c,player+0xc64),mem_r32(c,player+0xfe4),
                (unsigned)mem_r16(c,player+0xfe8),mem_r32(c,player+0x97c),
                mem_r32(c,player+0x5c),
                (root>=0x400000u&&root<c->mem_size-0x540)?mem_r32(c,root+0x4f0):0,
                (root>=0x400000u&&root<c->mem_size-0x540)?mem_r32(c,root+0x52c):0,
                (root>=0x400000u&&root<c->mem_size-0x540)?mem_r32(c,root+0x53c):0); }
          } }
        if(target_va==0xafea60u){ unsigned code=a1&0x3f; unsigned n=++as_code[code];
          as_total++;
          if(n<=3||as_total%5000==0) fprintf(stderr,
            "[mv16] afea60 #%u code=%x (n_code=%u) this=%x obj=%x arg=%x ret=%x obj64=%x objf4=%x\n",
            as_total,a1,n,c->ecx,a0,a2,mem_r32(c,c->esp),
            (a0>=0x400000u&&a0<c->mem_size-0xf8)?mem_r32(c,a0+0x64):0,
            (a0>=0x400000u&&a0<c->mem_size-0xf8)?mem_r32(c,a0+0xf4):0); }
        if(target_va==0x807920u||target_va==0x803d70u||target_va==0xac5060u){
          static unsigned uin[3]; int i=target_va==0x807920u?0:
            target_va==0x803d70u?1:2; unsigned n=++uin[i];
          if(n<=5||n%500==0){ uint32_t p=(i==0&&c->ecx>=0x400000u&&
              c->ecx<c->mem_size-0x100)?mem_r32(c,c->ecx+0xf8):0;
            uint32_t dtb=(p>=0x400000u&&p<c->mem_size-0x20)?
              mem_r32(c,p+0x18):0; float dtf; memcpy(&dtf,&dtb,4);
            fprintf(stderr,"[mv16] ui %x #%u ecx=%x arg0=%x arg1=%x ret=%x f8=%x dtfloat=%f (%08x)\n",
              target_va,n,c->ecx,a0,a1,mem_r32(c,c->esp),p,(double)dtf,dtb); } }
        { static const uint32_t eivas[]={0xad39d0u,0xad6c10u,0xad74a0u,0x1dfce20u};
          for(int i=0;i<4;i++) if(target_va==eivas[i]){ unsigned n=++ei_n[i];
            if(n<=20||n%1000==0){ char buf[64]; int m=0;
              if(a1>=0x400000u&&a1<c->mem_size-64)
                while(m<63&&c->mem[a1+m]>=32&&c->mem[a1+m]<127)
                  {buf[m]=c->mem[a1+m];m++;}
              buf[m]=0;
              fprintf(stderr,
              "[mv16] ei %x #%u ecx=%x arg0=%x arg1=%x name=%s arg2=%x ret=%x\n",
              target_va,n,c->ecx,a0,a1,buf,a2,mem_r32(c,c->esp)); } } }
      } }

    /* Phase 17: TitleMenu/event/world-load dispatch (AC4_TRACE_TITLE).
     * Counters + sampled gate fields; no behaviour change. */
    { static int tt=-1; if(tt<0) tt=getenv("AC4_TRACE_TITLE")?1:0;
      if(tt){
        static const uint32_t vas[]={0x12b1940u,0x12b2060u,0x12b1e20u,0x12b0090u,
          0x12afb00u,0x1288c80u,0x10312b0u,0x4e3930u,0x4d1480u,0x796470u,
          0x649fe0u,0x455ac0u,0x40d500u,0x6f2e60u,0x801310u,0x7fe9a0u,
          0x5f2930u,0x414fd0u,0x12afad0u,0x803d70u};
        static unsigned cnt[20];
        for(int i=0;i<20;i++) if(target_va==vas[i]){
          unsigned n=++cnt[i];
          uint32_t a0=mem_r32(c,c->esp+4),a1=mem_r32(c,c->esp+8);
          /* event hash filter for dispatch/post: event vt+0x14 -> desc+0x14 */
          int interesting=1;
          if(target_va==0x796470u||target_va==0x649fe0u){
            uint32_t ev=(target_va==0x796470u)?a0:c->ecx;
            /* 649fe0: ecx=target entity, arg0=event; 796470 ecx=registry arg0=event */
            if(target_va==0x649fe0u) ev=a0;
            uint32_t hash=0,parent=0;
            if(ev>=0x400000u&&ev<c->mem_size-4){ uint32_t vt=mem_r32(c,ev);
              if(vt>=0x400000u&&vt<c->mem_size-0x18){
                /* get-descriptor is a function; descriptor ptr often in
                 * event+4 shared or vt slot target returns global; we
                 * cannot call it here, log vt only, filter by known vts */
                hash=vt; } }
            interesting=(hash==0x1e56f4cu||hash==0x1e3fc4cu||n<=2);
            if(interesting) fprintf(stderr,"[tt17] %x #%u ecx=%x ev=%x evvt=%x ret=%x\n",
              target_va,n,c->ecx,ev,hash,mem_r32(c,c->esp));
            break;
          }
          if(n<=5||n%500==0){
            uint32_t tm=mem_r32(c,0x4ded358u);
            uint32_t vm=mem_r32(c,0x2ac0ba8u);
            uint32_t pm=mem_r32(c,0x2ac3fb0u);
            uint32_t wm=mem_r32(c,0x2ac2680u);
            uint32_t so=mem_r32(c,0x2abe4c0u);
            uint32_t prof=mem_r32(c,0x2ac1e7cu);
            fprintf(stderr,"[tt17] %x #%u ecx=%x arg0=%x arg1=%x ret=%x tm=%x",
              target_va,n,c->ecx,a0,a1,mem_r32(c,c->esp),tm);
            if(tm>=0x400000u&&tm<c->mem_size-0x180)
              fprintf(stderr," tmstate=%u tm128=%x tm120=%x tm171=%u attach=%x",
                mem_r32(c,tm+0xdc),mem_r32(c,tm+0x128),mem_r32(c,tm+0x120),
                c->mem[tm+0x171],
                (mem_r32(c,tm+0x18)>=0x400000u&&mem_r32(c,tm+0x18)<c->mem_size-0xc)?
                  mem_r32(c,mem_r32(c,tm+0x18)+8):0);
            fprintf(stderr," cfg e0=%u e1=%u e2=%u e8=%u a4=%u",
              c->mem[0x2ac07e0],c->mem[0x2ac07e1],c->mem[0x2ac07e2],
              c->mem[0x2ac07e8],c->mem[0x2ac07a4]);
            if(vm>=0x400000u&&vm<c->mem_size-0x40)
              fprintf(stderr," vm=%x idx=%x cnt36=%u done23=%u skip24=%u cb3c=%x",
                vm,mem_r32(c,vm+0x1c),(unsigned)mem_r16(c,vm+0x36),
                c->mem[vm+0x23],c->mem[vm+0x24],mem_r32(c,vm+0x3c));
            else fprintf(stderr," vm=%x",vm);
            if(pm>=0x400000u&&pm<c->mem_size-0x28)
              fprintf(stderr," pm27=%u",c->mem[pm+0x27]);
            if(wm>=0x400000u&&wm<c->mem_size-0x20)
              fprintf(stderr," wm=%x wmc=%x wm1c=%x",wm,mem_r32(c,wm+0xc),mem_r32(c,wm+0x1c));
            if(so>=0x400000u&&so<c->mem_size-0xc)
              fprintf(stderr," stream8=%x stream4=%u",mem_r32(c,so+8),c->mem[so+4]);
            if(prof>=0x400000u&&prof<c->mem_size-0x140)
              fprintf(stderr," prof=%x prof136=%u prof18=%x",prof,
                c->mem[prof+0x136],mem_r32(c,prof+0x18));
            else fprintf(stderr," prof=%x",prof);
            fprintf(stderr,"\n");
          }
          break;
        }
      } }
    /* Phase 14 UI container trace: AC4_TRACE_UI=1 logs the cursor-layout
     * resource chain (page -> [page+0x6c] -> container=[[..]+4],
     * container+0x28/+0x140 shared owners) at each entry. */
    { static int uit=-1; if(uit<0) uit=getenv("AC4_TRACE_UI")?1:0;
      if(uit&&(target_va==0x7fc310u||target_va==0x7fc4e0u||target_va==0x7fc400u||
               target_va==0xac0fa0u||target_va==0xad2850u||target_va==0xac10f0u||
               target_va==0xad23a0u||target_va==0xad23e0u)){
        uint32_t a0=mem_r32(c,c->esp+4),a1=mem_r32(c,c->esp+8);
        fprintf(stderr,"[ui] enter %x ecx=%x arg0=%x arg1=%x ret=%x\n",
            target_va,c->ecx,a0,a1,mem_r32(c,c->esp));
        uint32_t page=(target_va==0xac0fa0u||target_va==0xad2850u)?0:c->ecx;
        if(page>=0x400000u&&page<c->mem_size-0xd8){
          uint32_t holder=mem_r32(c,page+0x6c);
          fprintf(stderr,"[ui] page=%x vt=%x state8=%u holder6c=%x d4=%x\n",
              page,mem_r32(c,page),mem_r32(c,page+8),holder,mem_r32(c,page+0xd4));
          if(holder>=0x400000u&&holder<c->mem_size-0x10){
            uint32_t cont=mem_r32(c,holder+4);
            fprintf(stderr,"[ui] holder=%x f0=%x f4cont=%x f8=%x fc=%x\n",
                holder,mem_r32(c,holder),cont,mem_r32(c,holder+8),mem_r32(c,holder+0xc));
            if(cont>=0x400000u&&cont<c->mem_size-0x150)
              fprintf(stderr,"[ui] cont=%x vt=%x +28=%x +140=%x +104=%x cnt10c=%u arr110=%x\n",
                  cont,mem_r32(c,cont),mem_r32(c,cont+0x28),mem_r32(c,cont+0x140),
                  mem_r32(c,cont+0x104),mem_r32(c,cont+0x10c),mem_r32(c,cont+0x110));
          } }
        if(target_va==0xac0fa0u&&a0>=0x400000u&&a0<c->mem_size-0x10){
          uint32_t cont=mem_r32(c,a0+4);
          fprintf(stderr,"[ui] ac0fa0 holder=%x cont=%x nameva=%x\n",a0,cont,a1);
          if(cont>=0x400000u&&cont<c->mem_size-0x150)
            fprintf(stderr,"[ui] cont=%x vt=%x +28=%x +140=%x cnt10c=%u\n",
                cont,mem_r32(c,cont),mem_r32(c,cont+0x28),mem_r32(c,cont+0x140),
                mem_r32(c,cont+0x10c));
          if(a1>=0x400000u&&a1<c->mem_size-128){ char buf[96]; int n=0;
            while(n<95&&a1+n*2<c->mem_size&&c->mem[a1+n*2]>=32&&c->mem[a1+n*2]<127&&!c->mem[a1+n*2+1]){buf[n]=c->mem[a1+n*2];n++;}
            buf[n]=0; fprintf(stderr,"[ui] name=%s\n",buf); } }
        if(target_va==0xac10f0u&&c->ecx>=0x400000u&&c->ecx<c->mem_size-4){
          uint32_t x=mem_r32(c,c->ecx);
          if(x>=0x400000u&&x<c->mem_size-0x20){ uint32_t o10=mem_r32(c,x+0x10);
            fprintf(stderr,"[ui] entry X=%x ref=%u +4own=%x +8name=%x +c=%x +10=%x +14res=%x +18=%x +1c=%x [[X+10]+8]=%x\n",
              x,mem_r32(c,x),mem_r32(c,x+4),mem_r32(c,x+8),mem_r32(c,x+0xc),o10,
              mem_r32(c,x+0x14),mem_r32(c,x+0x18),mem_r32(c,x+0x1c),
              (o10>=0x400000u&&o10<c->mem_size-0xc)?mem_r32(c,o10+8):0);
            uint32_t own=mem_r32(c,x+4);
            if(own>=0x400000u&&own<c->mem_size-0x40)
              fprintf(stderr,"[ui] owner=%x dwords %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x\n",
                own,mem_r32(c,own),mem_r32(c,own+4),mem_r32(c,own+8),mem_r32(c,own+0xc),
                mem_r32(c,own+0x10),mem_r32(c,own+0x14),mem_r32(c,own+0x18),mem_r32(c,own+0x1c),
                mem_r32(c,own+0x20),mem_r32(c,own+0x24),mem_r32(c,own+0x28),mem_r32(c,own+0x2c));
            if(o10>=0x400000u&&o10<c->mem_size-0x40)
              fprintf(stderr,"[ui] o10=%x dwords %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x\n",
                o10,mem_r32(c,o10),mem_r32(c,o10+4),mem_r32(c,o10+8),mem_r32(c,o10+0xc),
                mem_r32(c,o10+0x10),mem_r32(c,o10+0x14),mem_r32(c,o10+0x18),mem_r32(c,o10+0x1c),
                mem_r32(c,o10+0x20),mem_r32(c,o10+0x24),mem_r32(c,o10+0x28),mem_r32(c,o10+0x2c));
          } }
        if(target_va==0xad2850u&&a0>=0x400000u&&a0<c->mem_size-0x150)
          fprintf(stderr,"[ui] ad2850 cont(arg0)=%x +28=%x +140=%x cnt10c=%u\n",
              a0,mem_r32(c,a0+0x28),mem_r32(c,a0+0x140),mem_r32(c,a0+0x10c));
      } }
    /* Phase 18: initial world-load gate (AC4_TRACE_BOOT18). */
    { static int bt=-1; if(bt<0) bt=getenv("AC4_TRACE_BOOT18")?1:0;
      if(bt){
        static const uint32_t vas[]={0x406d10u,0x4076d0u,0x463020u,0x5f8040u,
          0x5f8100u,0x406ae0u,0x407d10u,0x55c570u,0x407a90u,0x45bea0u,
          0x47b900u,0x4074a0u,0x6f2e60u,0x40d500u,0xa421a0u,0xa2a6c0u,
          0x55c170u,0x55c6a0u,0x55c5c0u,0x55f900u,0x5a85c0u,0x5a8b00u,
          0x5a66e0u,0x45bf00u,0x470020u,0x467c30u,0x5a57c0u,0x5646e0u,
          0xa278b0u,0x563970u,0x7188e0u,0x415000u,0xa28560u,0xa29d90u,
          0xa29f50u,0xa27790u,0x8175a0u,0x8175b0u,0x8175c0u,0xa412c0u,
          0xa4e490u,0xa101b0u,0xa54660u,0xa53a50u,0xa1e3c0u,0xa50b70u};
        static unsigned cnt[46];
        for(int i=0;i<46;i++) if(target_va==vas[i]){
          unsigned n=++cnt[i];
          if(n<=10||n%100==0||target_va==0xa412c0u||target_va==0xa29f50u||target_va==0x55f900u){
            uint32_t cfg=0x2abecc0u;
            uint32_t holder=mem_r32(c,0x2ac1e6cu);
            uint32_t boot=(holder>=0x400000u&&holder<c->mem_size-4)?mem_r32(c,holder):0;
            uint32_t bootc=(boot>=0x400000u&&boot<c->mem_size-0x14)?mem_r32(c,boot+0xc):0;
            uint32_t dw0=(bootc>=0x400000u&&bootc<c->mem_size-0x14)?mem_r32(c,bootc+0xc):0;
            uint32_t dw1=(bootc>=0x400000u&&bootc<c->mem_size-0x14)?mem_r32(c,bootc+0x10):0;
            uint32_t eng=mem_r32(c,0x2abec00u);
            fprintf(stderr,"[boot18] enter %x #%u ecx=%x args=%08x %08x %08x %08x ret=%x cfg398=%u cfg382=%u cfg1ac7=%u a4=%u a5=%u e0=%u e1=%u e2=%u e8=%u flag4dd9278=%u holder=%x boot=%x bootc=%x dw=%08x/%08x entry100=%08x/%08x eng=%x eng30=%u/%u/%u tm=%x\n",
              target_va,n,c->ecx,mem_r32(c,c->esp+4),mem_r32(c,c->esp+8),
              mem_r32(c,c->esp+12),mem_r32(c,c->esp+16),mem_r32(c,c->esp),
              mem_r32(c,cfg+0x398),c->mem[cfg+0x382],c->mem[cfg+0x1ac7],
              c->mem[cfg+0x1ae4],c->mem[cfg+0x1ae5],c->mem[cfg+0x1b20],
              c->mem[cfg+0x1b21],c->mem[cfg+0x1b22],c->mem[cfg+0x1b28],
              c->mem[0x4dd9278],holder,boot,bootc,dw0,dw1,
              mem_r32(c,cfg+0x4a0),mem_r32(c,cfg+0x4a4),eng,
              (eng>=0x400000u&&eng<c->mem_size-0x34)?c->mem[eng+0x30]:0,
              (eng>=0x400000u&&eng<c->mem_size-0x34)?c->mem[eng+0x31]:0,
              (eng>=0x400000u&&eng<c->mem_size-0x34)?c->mem[eng+0x32]:0,
              mem_r32(c,0x4ded358u));
            if(target_va==0xa278b0u||target_va==0xa29f50u||target_va==0xa27790u){
              uint32_t jm=mem_r32(c,0x4dd98e0u);
              if(jm>=0x400000u&&jm<c->mem_size-0x220)
                fprintf(stderr,"[boot18] jobmgr=%x ringAcount=%u ringBcount=%u current=%x pending1b0=%u ev1a0=%x ev1a4=%x shutdown=%u cb224=%x cbcount22a=%u cbdone22c=%u cb0=%x cb1=%x cb2=%x\n",
                  jm,mem_r32(c,jm+0x138),mem_r32(c,jm+0x150),mem_r32(c,jm+0x17c),
                  mem_r32(c,jm+0x1b0),mem_r32(c,jm+0x1a0),mem_r32(c,jm+0x1a4),
                  c->mem[jm+0x1e0],mem_r32(c,jm+0x224),
                  mem_r16(c,jm+0x22a),mem_r32(c,jm+0x22c),
                  (mem_r32(c,jm+0x224)>=0x400000u&&mem_r32(c,jm+0x224)<c->mem_size-0x20)?mem_r32(c,mem_r32(c,jm+0x224)):0,
                  (mem_r32(c,jm+0x224)>=0x400000u&&mem_r32(c,jm+0x224)<c->mem_size-0x20)?mem_r32(c,mem_r32(c,jm+0x224)+8):0,
                  (mem_r32(c,jm+0x224)>=0x400000u&&mem_r32(c,jm+0x224)<c->mem_size-0x20)?mem_r32(c,mem_r32(c,jm+0x224)+16):0);
                fprintf(stderr,"[boot18] jobmgr2 delcount1b8=%u delsub1cc=%u delactive1d4=%u currenttype=%u currentfn=%x currentctx=%x\n",
                  mem_r32(c,jm+0x1b8),mem_r32(c,jm+0x1cc),mem_r32(c,jm+0x1d4),
                  (mem_r32(c,jm+0x17c)>=0x400000u&&mem_r32(c,jm+0x17c)<c->mem_size-0x40)?mem_r32(c,mem_r32(c,jm+0x17c)+0x18):0,
                  (mem_r32(c,jm+0x17c)>=0x400000u&&mem_r32(c,jm+0x17c)<c->mem_size-0x40)?mem_r32(c,mem_r32(c,jm+0x17c)+0x14):0,
                  (mem_r32(c,jm+0x17c)>=0x400000u&&mem_r32(c,jm+0x17c)<c->mem_size-0x40)?mem_r32(c,mem_r32(c,jm+0x17c)+0x1c):0);
            }
            if(target_va>=0x55c170u&&target_va<0x800000u){
              uint32_t mgr=mem_r32(c,0x2ac1630u);
              uint32_t dq=mem_r32(c,0x2ac17a0u);
              uint32_t eng2=mem_r32(c,0x2abec00u);
              if(mgr>=0x400000u&&mgr<c->mem_size-0x860)
                fprintf(stderr,"[boot18] mgr=%x count20=%u write24=%u read28=%u cap2c=%u bud34=%u sub38=%u susp850=%u loaded851=%u dq=%x dqcount=%u dqbud34=%u dqsub38=%u eng40=%u eng41=%u eng45=%u ecxobj=%x/%x/%x/%x\n",
                  mgr,mem_r32(c,mgr+0x20),mem_r32(c,mgr+0x24),mem_r32(c,mgr+0x28),
                  mem_r32(c,mgr+0x2c),mem_r32(c,mgr+0x34),mem_r32(c,mgr+0x38),
                  c->mem[mgr+0x850],c->mem[mgr+0x851],dq,
                  (dq>=0x400000u&&dq<c->mem_size-0x40)?mem_r32(c,dq+0x20):0,
                  (dq>=0x400000u&&dq<c->mem_size-0x40)?mem_r32(c,dq+0x34):0,
                  (dq>=0x400000u&&dq<c->mem_size-0x40)?mem_r32(c,dq+0x38):0,
                  (eng2>=0x400000u&&eng2<c->mem_size-0x50)?c->mem[eng2+0x40]:0,
                  (eng2>=0x400000u&&eng2<c->mem_size-0x50)?c->mem[eng2+0x41]:0,
                  (eng2>=0x400000u&&eng2<c->mem_size-0x50)?c->mem[eng2+0x45]:0,
                  (c->ecx>=0x400000u&&c->ecx<c->mem_size-0x20)?mem_r32(c,c->ecx):0,
                  (c->ecx>=0x400000u&&c->ecx<c->mem_size-0x20)?mem_r32(c,c->ecx+4):0,
                  (c->ecx>=0x400000u&&c->ecx<c->mem_size-0x20)?mem_r32(c,c->ecx+8):0,
                  (c->ecx>=0x400000u&&c->ecx<c->mem_size-0x20)?mem_r32(c,c->ecx+0xc):0);
            }
          }
          break;
        }
      } }
    /* Phase 19: deserialize-loop verdict (AC4_TRACE_DESER19). Sampled
     * per-iteration a05770 iterator results (id/parent/entryPkg +
     * distinct/repeat counts), demand-load vs deserialize path counts,
     * 9f0990 refill remaining, 9fbda0 object id/class peek. */
    { static int dt=-1; if(dt<0) dt=getenv("AC4_TRACE_DESER19")?1:0;
      if(dt){
        uint32_t a0=mem_r32(c,c->esp+4),a1=mem_r32(c,c->esp+8),
                 a2=mem_r32(c,c->esp+12),a3=mem_r32(c,c->esp+16),
                 a4=mem_r32(c,c->esp+20),a5=mem_r32(c,c->esp+24),
                 a6=mem_r32(c,c->esp+28);
        if(target_va==0xa412c0u)
          fprintf(stderr,"[d19] job #%u enter id=%08x:%08x pkg=%u a24=%x a28=%x a34=%x flag=%u ret=%x\n",
            ++d19_job,a1,a0,a2,a3,a4,a5,a6,mem_r32(c,c->esp));
        if(target_va==0xa53a50u&&d19_depth<16){
          uint32_t lst=(c->ecx>=0x400000u&&c->ecx<c->mem_size-0x190)?
            mem_r32(c,c->ecx+0x5c):0;
          uint32_t root=(lst>=0x400000u&&lst<c->mem_size-8)?mem_r32(c,lst):0;
          d19_fr[d19_depth]=(typeof(d19_fr[0])){c->ecx,root,
            (c->ecx>=0x400000u&&c->ecx<c->mem_size-0x190)?
              mem_r32(c,c->ecx+0x184):0,0,0,0,0,0,0,++d19_job*2654435761u+d19_depth+1};
          fprintf(stderr,"[d19] a53a50 enter depth=%u ctx=%x root=%x pkg=%u flag188=%u\n",
            d19_depth,c->ecx,root,d19_fr[d19_depth].pkg,
            (c->ecx>=0x400000u&&c->ecx<c->mem_size-0x190)?c->mem[c->ecx+0x188]:0);
          d19_depth++; }
        if(target_va==0xa05770u){ d19_it_mgr=c->ecx; d19_it_pkg=a0;
          d19_it_idp=a1; d19_it_parp=a2; d19_it_epp=a3;
          if(d19_depth) d19_fr[d19_depth-1].iter++; }
        if(target_va==0xa0a5a0u){ unsigned n=d19_depth?++d19_fr[d19_depth-1].demand:0;
          if(n<=20||n%100==0) fprintf(stderr,
            "[d19] demand-load #%u entryPkg=%u id=%08x:%08x ctxPkg=%u root=%08x:%08x ret=%x\n",
            n,a0,a2,a1,a3,a5,a4,mem_r32(c,c->esp)); }
        if(target_va==0xa50b70u){ d19_a50_ctx=c->ecx; d19_a50_id=a0;
          unsigned n=d19_depth?++d19_fr[d19_depth-1].deser:0;
          if(n<=20||n%100==0) fprintf(stderr,
            "[d19] a50b70 #%u ctx=%x id=%08x:%08x ret=%x\n",
            n,c->ecx,a1,a0,mem_r32(c,c->esp)); }
        if(target_va==0xa2a6c0u){ unsigned n=++d19_dep;
          if(n<=20||n%1000==0) fprintf(stderr,
            "[d19] dep-post a2a6c0 #%u args=%08x %08x %08x %08x ret=%x drainflag=%u\n",
            n,a0,a1,a2,a3,mem_r32(c,c->esp),c->mem[0x4dd5fdc]); }
        if(target_va==0x9fbda0u){ unsigned n=++d19_obj;
          if(d19_depth) d19_fr[d19_depth-1].subobj++;
          if(n<=20||n%1000==0){ uint32_t s=c->ecx;
            uint32_t pos=(s>=0x400000u&&s<c->mem_size-0x34)?mem_r32(c,s+0x14):0;
            uint32_t end=(s>=0x400000u&&s<c->mem_size-0x34)?mem_r32(c,s+0x18):0;
            fprintf(stderr,"[d19] 9fbda0 #%u stream=%x pos=%x end=%x rem30=%u",
              n,s,pos,end,(s>=0x400000u&&s<c->mem_size-0x34)?mem_r32(c,s+0x30):0);
            if(pos>=0x400000u&&pos+13<=end&&pos<c->mem_size-16)
              fprintf(stderr," byte=%u id=%08x:%08x class=%08x",
                c->mem[pos],mem_r32(c,pos+5),mem_r32(c,pos+1),mem_r32(c,pos+9));
            fprintf(stderr," ret=%x\n",mem_r32(c,c->esp)); } }
        if(target_va==0xd587f0u||target_va==0xac6580u||target_va==0xa5b4f0u||
           target_va==0xa1f160u||target_va==0xa0be50u||target_va==0xa4e710u||
           target_va==0xa50b70u||target_va==0x9fbda0u||target_va==0xa27840u||
           target_va==0x8175c0u){
          if(d19_dur_n<128){ d19_dur[d19_dur_n].va=target_va;
            d19_dur[d19_dur_n].ret=mem_r32(c,c->esp);
            clock_gettime(CLOCK_MONOTONIC,&d19_dur[d19_dur_n].ts);
            d19_dur_n++; } }
        { static const uint32_t hot[]={0xa0be50u,0xa2d0a0u,0xa4b2a0u,
            0x9ee260u,0xa42140u,0xa2a8d0u,0xa0bb40u,0xa4b7f0u,0xa4e710u,
            0xa53960u,0xa1f160u,0xa1e8d0u,0xa076f0u,0xa1dc00u,0xa5b4f0u,
            0xa094d0u,0x9fdc07u,0xa49820u};
          static unsigned hotn[18]; static unsigned long hottot;
          for(int i=0;i<18;i++) if(target_va==hot[i]){ hotn[i]++;
            if(++hottot%500000==0){ fprintf(stderr,"[d19] hot tot=%lu",hottot);
              for(int j=0;j<18;j++) fprintf(stderr," %x=%u",hot[j],hotn[j]);
              fprintf(stderr,"\n"); } break; } }
        if(target_va==0xa0be50u&&mem_r32(c,c->esp)==0xa53d31u){
          static unsigned d19_sub; unsigned n=++d19_sub;
          if(n<=20||n%1000==0) fprintf(stderr,
            "[d19] subentry #%u id=%08x:%08x\n",n,a1,a0); }
        if(target_va==0x9f0990u){ d19_ref_stream=c->ecx;
          d19_ref_rem=(c->ecx>=0x400000u&&c->ecx<c->mem_size-0x34)?
            mem_r32(c,c->ecx+0x30):0; ++d19_refill; }
      } }
    if(prof22_enabled()) prof22_enter(c,target_va);
    /* Phase 73 root fix: direct registration/removal callers of
     * cead20/cead90 bypass the guest critical section that d14580
     * holds while iterating the same callback vector, so a grow can
     * free/reuse the storage mid-iteration. Serialize those four
     * entry points with a host recursive mutex (recursive because a
     * callback may itself register/unregister on the same thread). */
    {
        static pthread_mutex_t cb_mtx; static volatile int cb_mtx_ready;
        int cb_lock=(target_va==0xd14580u||target_va==0xceb220u||
                     target_va==0xcead20u||target_va==0xcead90u);
        if(cb_lock){
            if(__sync_bool_compare_and_swap(&cb_mtx_ready,0,1)){
                pthread_mutexattr_t at; pthread_mutexattr_init(&at);
                pthread_mutexattr_settype(&at,PTHREAD_MUTEX_RECURSIVE);
                pthread_mutex_init(&cb_mtx,&at); pthread_mutexattr_destroy(&at);
                __atomic_store_n(&cb_mtx_ready,2,__ATOMIC_RELEASE);
            } else while(__atomic_load_n(&cb_mtx_ready,__ATOMIC_ACQUIRE)!=2) usleep(10);
            pthread_mutex_lock(&cb_mtx);
        }
        fn(c);
        if(cb_lock) pthread_mutex_unlock(&cb_mtx);
    }
    if(prof22_enabled()) prof22_exit();
    i34_post(c,target_va);
    r21_post(c,target_va);
    r20_post(c,target_va);
    { static int dt2=-1; if(dt2<0) dt2=getenv("AC4_TRACE_DESER19")?1:0;
      if(dt2){
        if(target_va==0xa05770u&&d19_depth){
          typeof(d19_fr[0])*fr=&d19_fr[d19_depth-1];
          uint32_t id=(d19_it_idp>=0x400000u&&d19_it_idp<c->mem_size-8)?
            mem_r32(c,d19_it_idp):0;
          uint32_t idh=(d19_it_idp>=0x400000u&&d19_it_idp<c->mem_size-8)?
            mem_r32(c,d19_it_idp+4):0;
          uint32_t par=(d19_it_parp>=0x400000u&&d19_it_parp<c->mem_size-8)?
            mem_r32(c,d19_it_parp):0;
          uint32_t parh=(d19_it_parp>=0x400000u&&d19_it_parp<c->mem_size-8)?
            mem_r32(c,d19_it_parp+4):0;
          uint32_t ep=(d19_it_epp>=0x400000u&&d19_it_epp<c->mem_size-4)?
            mem_r32(c,d19_it_epp):0;
          uint64_t key=((uint64_t)idh<<32)|id;
          unsigned h=(unsigned)(key*2654435761u>>16)&0xffff;
          int rep=0;
          for(int k=0;k<64;k++){ unsigned i=(h+k)&0xffff;
            if(d19_seen_gen[i]!=fr->gen){ d19_seen_gen[i]=fr->gen;
              d19_seen[i]=key; fr->distinct++; break; }
            if(d19_seen[i]==key){ rep=1; fr->repeats++; break; } }
          if(fr->iter<=20||fr->iter%100==0){
            uint32_t po=d19_it_mgr+0xc8+d19_it_pkg*0x118;
            int pok=(po>=0x400000u&&po<c->mem_size-0x118);
            fprintf(stderr,"[d19] iter %u depth=%u root=%x id=%08x:%08x parent=%08x:%08x entryPkg=%u rep=%d distinct=%u repeats=%u demand=%u deser=%u subobj=%u cursor=%08x:%08x mode110=%u ringcnt=%u ringcur=%u ringmod=%u arrcnt=%u curf0=%x inflight90=%u pendb4=%08x:%08x\n",
              fr->iter,d19_depth-1,fr->root,idh,id,parh,par,ep,rep,
              fr->distinct,fr->repeats,fr->demand,fr->deser,fr->subobj,
              pok?mem_r32(c,po+0xc4):0,pok?mem_r32(c,po+0xc0):0,
              pok?c->mem[po+0x110]:0,pok?mem_r32(c,po+0x24):0,
              pok?mem_r32(c,po+0x2c):0,pok?mem_r32(c,po+0x30):0,
              pok?mem_r32(c,po+0x10):0,pok?mem_r32(c,po+0xf0):0,
              pok?mem_r32(c,po+0x90):0,
              pok?mem_r32(c,po+0xb8):0,pok?mem_r32(c,po+0xb4):0); } }
        if(target_va==0xa50b70u&&d19_depth){
          unsigned n=d19_fr[d19_depth-1].deser;
          if(n<=20||n%100==0){ uint32_t x=d19_a50_ctx;
            fprintf(stderr,"[d19] a50b70 exit #%u id=%x eax=%x subcnt3c=%u depcnt6e=%u ctx38=%x ctx68=%x\n",
              n,d19_a50_id,c->eax,
              (x>=0x400000u&&x<c->mem_size-0x190)?mem_r32(c,x+0x3c):0,
              (x>=0x400000u&&x<c->mem_size-0x190)?mem_r16(c,x+0x6e):0,
              (x>=0x400000u&&x<c->mem_size-0x190)?mem_r32(c,x+0x38):0,
              (x>=0x400000u&&x<c->mem_size-0x190)?mem_r32(c,x+0x68):0); } }
        if(target_va==0x9f0990u&&(d19_refill<=20||d19_refill%1000==0)){
          uint32_t s=d19_ref_stream;
          uint32_t pos=(s>=0x400000u&&s<c->mem_size-0x34)?mem_r32(c,s+0x14):0;
          uint32_t end=(s>=0x400000u&&s<c->mem_size-0x34)?mem_r32(c,s+0x18):0;
          uint32_t rem=(s>=0x400000u&&s<c->mem_size-0x34)?mem_r32(c,s+0x30):0;
          fprintf(stderr,"[d19] refill #%u stream=%x req=%u remBefore=%u remAfter=%u bufAvail=%u pos=%x end=%x\n",
            d19_refill,s,d19_ref_rem>0x8000?0x8000:d19_ref_rem,
            d19_ref_rem,rem,end-pos,pos,end); }
        if(target_va==0xa53a50u&&d19_depth){ d19_depth--;
          typeof(d19_fr[0])*fr=&d19_fr[d19_depth];
          fprintf(stderr,"[d19] a53a50 exit depth=%u ctx=%x root=%x iter=%u distinct=%u repeats=%u demand=%u deser=%u subobj=%u\n",
            d19_depth,fr->ctx,fr->root,fr->iter,fr->distinct,fr->repeats,
            fr->demand,fr->deser,fr->subobj); }
        if(target_va==0xd587f0u||target_va==0xac6580u||target_va==0xa5b4f0u||
           target_va==0xa1f160u||target_va==0xa0be50u||target_va==0xa4e710u||
           target_va==0xa50b70u||target_va==0x9fbda0u||target_va==0xa27840u||
           target_va==0x8175c0u){
          for(int i=d19_dur_n-1;i>=0;i--) if(d19_dur[i].va==target_va){
            struct timespec now; clock_gettime(CLOCK_MONOTONIC,&now);
            long ms=(now.tv_sec-d19_dur[i].ts.tv_sec)*1000+
              (now.tv_nsec-d19_dur[i].ts.tv_nsec)/1000000;
            if(ms>200) fprintf(stderr,"[d19] slow %x ret=%x ms=%ld\n",
              target_va,d19_dur[i].ret,ms);
            memmove(&d19_dur[i],&d19_dur[i+1],
              (d19_dur_n-i-1)*sizeof d19_dur[0]); d19_dur_n--; break; } }
        if(target_va==0xa412c0u)
          fprintf(stderr,"[d19] job exit eax=%x\n",c->eax);
      } }
    { static int uit3=-1; if(uit3<0) uit3=getenv("AC4_TRACE_UI")?1:0;
      if(uit3&&(target_va==0xac5060u||target_va==0x803d70u||target_va==0xabfda0u||
                target_va==0xacdd00u||target_va==0x1dfce20u))
        fprintf(stderr,"[ui15] exit %x eax=%x ecx=%x\n",target_va,c->eax,c->ecx); }
    { static int bt3=-1; if(bt3<0) bt3=getenv("AC4_TRACE_BOOT18")?1:0;
      if(bt3&&(target_va==0x463020u||target_va==0x5f8040u||
               target_va==0x407d10u||target_va==0x55c570u||target_va==0x407a90u||
               target_va==0x55c170u||target_va==0x55c6a0u||target_va==0x55c5c0u||
               target_va==0xa412c0u||target_va==0xa29f50u||target_va==0xa28560u||
               target_va==0xa29d90u||target_va==0xa4e490u||
               target_va==0xa278b0u||target_va==0xa421a0u)){
        uint32_t cfg=0x2abecc0u; uint32_t holder=mem_r32(c,0x2ac1e6cu);
        uint32_t boot=(holder>=0x400000u&&holder<c->mem_size-4)?mem_r32(c,holder):0;
        uint32_t bootc=(boot>=0x400000u&&boot<c->mem_size-0x14)?mem_r32(c,boot+0xc):0;
        fprintf(stderr,"[boot18] exit %x eax=%x cfg398=%u flag4dd9278=%u holder=%x boot=%x bootc=%x dw=%08x/%08x entry100=%08x/%08x tm=%x\n",
          target_va,c->eax,mem_r32(c,cfg+0x398),c->mem[0x4dd9278],holder,boot,bootc,
          (bootc>=0x400000u&&bootc<c->mem_size-0x14)?mem_r32(c,bootc+0xc):0,
          (bootc>=0x400000u&&bootc<c->mem_size-0x14)?mem_r32(c,bootc+0x10):0,
          mem_r32(c,cfg+0x4a0),mem_r32(c,cfg+0x4a4),mem_r32(c,0x4ded358u)); } }
    { static int tt3=-1; if(tt3<0) tt3=getenv("AC4_TRACE_TITLE")?1:0;
      if(tt3&&(target_va==0x1288c80u||target_va==0x10312b0u||target_va==0x4d1480u||
                target_va==0x12b1e20u||target_va==0x12b0090u))
        fprintf(stderr,"[tt17] exit %x eax=%x ecx=%x tm=%x\n",target_va,c->eax,c->ecx,mem_r32(c,0x4ded358u)); }
    if(w) fprintf(stderr,"[watch] exit  %x esp=%x ebp=%x ebx=%x esi=%x edi=%x eax=%x\n",
        target_va,c->esp,c->ebp,c->ebx,c->esi,c->edi,c->eax);
    if(w&&target_va==0x908cb0u) fprintf(stderr,"[watch] 908cb0 saved slots %08x %08x %08x\n",
        mem_r32(c,c->ebp-0x238-4),mem_r32(c,c->ebp-0x234-4),mem_r32(c,c->ebp-0x230-4));
}
void ac4_call_indirect(Cpu*c, uint32_t target_va){
    if(r20_on>0){ uint32_t a0=mem_r32(c,c->esp+4),a1=mem_r32(c,c->esp+8);
        if(r20_is_wrap(a0)||r20_is_entry(a0)||r20_is_wrap(a1)||
           r20_is_entry(a1)||r20_is_wrap(c->ecx)||r20_is_entry(c->ecx))
            r20_log(c,"indirect-tracked",target_va); }
    static int tr=-1; if(tr<0) tr=getenv("AC4_TRACE_INDIRECT")?1:0;
    if(tr) fprintf(stderr,"[ind] target=0x%x ecx=0x%x ret=0x%x args=%08x %08x %08x %08x %08x %08x\n",
        target_va,c->ecx,mem_r32(c,c->esp),mem_r32(c,c->esp+4),mem_r32(c,c->esp+8),
        mem_r32(c,c->esp+12),mem_r32(c,c->esp+16),mem_r32(c,c->esp+20),mem_r32(c,c->esp+24));
    ac4_call(c,target_va);
}
/* game_dir is the read-only bundle root; saves default to <game_dir>/save.
 * The iOS app should call ac4_kernel32_init directly with a writable
 * save root in the app container before boot. */
int ac4_runtime_init(Cpu*c, const char*game_dir){
    return ac4_kernel32_init(c,game_dir,NULL);
}
void ac4_runtime_shutdown(Cpu*c){ ac4_kernel32_shutdown(c); }
void ac4_win32_dispatch(Cpu*c,const char*dll,const char*fn){
    fprintf(stderr,"AC4 Win32 shim not implemented: %s!%s (returning 0)\n",dll,fn);
    fflush(stderr); c->eax=0;
}
void ac4_uplay_dispatch(Cpu*c,const char*fn){
    fprintf(stderr,"AC4 Uplay offline stub not implemented: %s (returning 0)\n",fn);
    fflush(stderr); c->eax=0;
}
Ac4Bink* ac4_bink_open(Cpu*c,const char*path){ (void)c;(void)path; return NULL; }
int ac4_bink_next_frame(Ac4Bink*b,void*t){ (void)b;(void)t; return -1; }
void ac4_bink_close(Ac4Bink*b){ (void)b; }
void ac4_input_poll(Ac4PadState*out){ *out=(Ac4PadState){0}; }
void* ac4_file_open(const char*guest_path,uint32_t*size_out){ (void)guest_path; if(size_out)*size_out=0; return NULL; }

/* rdtsc: monotonic nanosecond counter scaled to ~3 GHz ticks.
 * Games use it for timing/profiling deltas, not cycle-exact behaviour. */
uint64_t ac4_rdtsc(void){
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC,&ts);
    return ((uint64_t)ts.tv_sec*1000000000ull+(uint64_t)ts.tv_nsec)*3ull;
}
