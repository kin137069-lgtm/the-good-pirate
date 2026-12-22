/* AC4 iOS native port - guest CPU state for AOT-lifted x86 code.
 * Lifted functions take Cpu* and run 100% native ARM64; there is no
 * emulator/JIT/interpreter. Guest memory is a flat 4GB-virtual window
 * backed by a host allocation; accessors below are the only memory path. */
#ifndef AC4_CPU_H
#define AC4_CPU_H
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#define AC4_IMAGE_BASE 0x400000u

/* 128-bit XMM register with typed lanes (phase 2 SSE lifter) */
typedef union Ac4Xmm {
    float    f[4];
    double   d[2];
    uint32_t u[4];
    int32_t  i[4];
    uint64_t q[2];
    uint8_t  b[16];
    uint16_t u16[8];
    int16_t  i16[8];
} Ac4Xmm;

typedef struct Cpu {
    uint32_t eax, ebx, ecx, edx, esi, edi, ebp, esp, eip;
    uint32_t eflags;
    Ac4Xmm xmm[8];
    uint64_t mm[8];      /* MMX registers (phase 4 tail) */
    /* x87 stack: st[] is the physical register file, x87_top is TOP.
     * Logical st(i) is st[(x87_top + i) & 7]. Values held as double;
     * 80-bit extended precision is approximated (documented phase 2). */
    double st[8];
    int x87_top;
    uint16_t x87_cw, x87_sw;
    uint32_t mxcsr;
    uint8_t *mem;        /* guest memory base (host pointer) */
    uint32_t mem_size;   /* bytes mapped */
    void *thread_ctx;    /* runtime per-thread context (TLS, SEH chain) */
    uint32_t teb_va;     /* this thread's TEB VA (0 = AC4_TEB_VA main) */
    uint32_t tls_array_va;
    uint16_t seg_cs, seg_ds, seg_es, seg_ss, seg_fs, seg_gs; /* selectors */
} Cpu;

/* Round23 CRT/math/x87/SSE/SEH/TLS census: cumulative counters only,
 * defined in runtime.c, verdict crt23= in AC4Perf. Incremented from
 * header helpers (lifted chunks) and kernel32 SEH/TLS shims. */
typedef struct {
    uint64_t f80_load,f80_subnorm,f80_unnorm,f80_nan,f80_inf,
             f80_overflow,f80_underflow,f80_store,f80_store_nan;
    uint64_t cvt_indef,fist_indef,f32_rc_round;
    uint64_t str_movs,str_stos,str_scas_cmps,str_bytes,
             str_overlap,str_df;
    uint64_t mxcsr_load,mxcsr_rc_nondefault,mxcsr_ftz_daz;
    uint64_t seh_raise,seh_handler,seh_continue_exec,
             seh_continue_search,seh_unhandled,seh_nested_collided,
             seh_noncontinuable,rtl_unwind,rtl_unwind_frames,
             rtl_unwind_synth_rec;
    uint64_t tls_alloc,tls_free,tls_get,tls_set,tls_bad,
             tls_clear_threads,tls_free_template_blocked;
} Ac4Crt23Stats;
extern Ac4Crt23Stats ac4_crt23;
#define AC23(f) __atomic_fetch_add(&ac4_crt23.f,1,__ATOMIC_RELAXED)
void ac4_crt23_stats(Ac4Crt23Stats*out);
/* TLS array registry (runtime.c): every thread array registered at
 * teb_init so TlsAlloc/TlsFree can NULL the slot in ALL threads. */
int ac4_tls_array_list(uint32_t*out,int max);

/* Guest TEB lives in guest memory at a fixed VA so fs:[disp] reads, lea
 * fs:[disp] and fs:[0x18] self-pointer identity all behave like Win32.
 * Fields the game reads (phase 3 census): fs:[0] SEH chain head,
 * fs:[0x2c] TLS array pointer. Standard fields below are filled by
 * ac4_teb_init() in runtime.c; unknown offsets abort via ac4_todo. */
#define AC4_TEB_VA 0x7ffde000u
#define AC4_TEB_SIZE 0x1000u
#define AC4_TLS_ARRAY_VA 0x7ffdf000u /* 64 TLS slots + expansion pointer area */
typedef struct Ac4Teb {
    uint32_t seh_chain;        /* 0x00 ExceptionList */
    uint32_t stack_base;       /* 0x04 */
    uint32_t stack_limit;      /* 0x08 */
    uint32_t sub_system_tib;   /* 0x0c */
    uint32_t fiber_data;       /* 0x10 */
    uint32_t arbitrary;        /* 0x14 */
    uint32_t self;             /* 0x18 */
    uint32_t env_ptr;          /* 0x1c */
    uint32_t client_id_pid;    /* 0x20 */
    uint32_t client_id_tid;    /* 0x24 */
    uint32_t active_rpc;       /* 0x28 */
    uint32_t tls_array;        /* 0x2c ThreadLocalStoragePointer */
    uint32_t peb;              /* 0x30 ProcessEnvironmentBlock */
    uint32_t last_error;       /* 0x34 */
    uint32_t reserved[0x3c/4]; /* 0x38..0x73 */
    uint32_t tls_slots[64];    /* 0xe10 in real TEB; mirrored access via fs:[0x2c] array */
} Ac4Teb;

/* EFLAGS bits */
#define FL_CF 0x0001u
#define FL_PF 0x0004u
#define FL_AF 0x0010u
#define FL_ZF 0x0040u
#define FL_SF 0x0080u
#define FL_DF 0x0400u
#define FL_OF 0x0800u

static inline uint32_t ac4_mask(int size){ return size==1?0xffu:size==2?0xffffu:0xffffffffu; }
static inline uint32_t ac4_signbit(int size){ return size==1?0x80u:size==2?0x8000u:0x80000000u; }
static inline int ac4_parity(uint32_t v){ v&=0xff; v^=v>>4; v^=v>>2; v^=v>>1; return !(v&1); }

static inline uint32_t ac4_flags_logic(uint32_t fl, uint32_t r, int size){
    r &= ac4_mask(size);
    fl &= ~(FL_CF|FL_OF|FL_SF|FL_ZF|FL_PF|FL_AF);
    if(r & ac4_signbit(size)) fl |= FL_SF;
    if(!r) fl |= FL_ZF;
    if(ac4_parity(r)) fl |= FL_PF;
    return fl;
}
static inline uint32_t ac4_flags_add(uint32_t fl, uint32_t a, uint32_t b, uint32_t r, int size){
    uint32_t m=ac4_mask(size), s=ac4_signbit(size);
    a&=m; b&=m; r&=m;
    fl &= ~(FL_CF|FL_OF|FL_SF|FL_ZF|FL_PF|FL_AF);
    if(((uint64_t)a + b) > m) fl |= FL_CF;
    if(((a^r)&(b^r)&s)) fl |= FL_OF;
    if((a^b^r)&0x10) fl |= FL_AF;
    if(r & s) fl |= FL_SF;
    if(!r) fl |= FL_ZF;
    if(ac4_parity(r)) fl |= FL_PF;
    return fl;
}
static inline uint32_t ac4_flags_sub(uint32_t fl, uint32_t a, uint32_t b, uint32_t r, int size){
    uint32_t m=ac4_mask(size), s=ac4_signbit(size);
    a&=m; b&=m; r&=m;
    fl &= ~(FL_CF|FL_OF|FL_SF|FL_ZF|FL_PF|FL_AF);
    if(a < b) fl |= FL_CF;
    if(((a^b)&(a^r)&s)) fl |= FL_OF;
    if((a^b^r)&0x10) fl |= FL_AF;
    if(r & s) fl |= FL_SF;
    if(!r) fl |= FL_ZF;
    if(ac4_parity(r)) fl |= FL_PF;
    return fl;
}
/* inc/dec preserve CF */
static inline uint32_t ac4_flags_incdec(uint32_t fl, uint32_t a, uint32_t r, int size, int is_inc){
    uint32_t cf = fl & FL_CF;
    fl = is_inc ? ac4_flags_add(fl,a,1,r,size) : ac4_flags_sub(fl,a,1,r,size);
    return (fl & ~FL_CF) | cf;
}

/* Guest memory accessors. addr is a guest virtual address (image-base based). */
static inline uint8_t  mem_r8 (Cpu*c,uint32_t a){ return c->mem[a]; }
static inline uint16_t mem_r16(Cpu*c,uint32_t a){ uint16_t v; memcpy(&v,c->mem+a,2); return v; }
static inline uint32_t mem_r32(Cpu*c,uint32_t a){ uint32_t v; memcpy(&v,c->mem+a,4); return v; }
static inline void mem_w8 (Cpu*c,uint32_t a,uint8_t v){ c->mem[a]=v; }
static inline void mem_w16(Cpu*c,uint32_t a,uint16_t v){ memcpy(c->mem+a,&v,2); }
static inline void mem_w32(Cpu*c,uint32_t a,uint32_t v){ memcpy(c->mem+a,&v,4); }
static inline uint64_t mem_r64(Cpu*c,uint32_t a){ uint64_t v; memcpy(&v,c->mem+a,8); return v; }
static inline void mem_w64(Cpu*c,uint32_t a,uint64_t v){ memcpy(c->mem+a,&v,8); }
static inline float mem_rf32(Cpu*c,uint32_t a){ float v; memcpy(&v,c->mem+a,4); return v; }
static inline void mem_wf32(Cpu*c,uint32_t a,float v){ memcpy(c->mem+a,&v,4); }
static inline double mem_rf64(Cpu*c,uint32_t a){ double v; memcpy(&v,c->mem+a,8); return v; }
static inline void mem_wf64(Cpu*c,uint32_t a,double v){ memcpy(c->mem+a,&v,8); }
static inline Ac4Xmm mem_r128(Cpu*c,uint32_t a){ Ac4Xmm v; memcpy(&v,c->mem+a,16); return v; }
static inline void mem_w128(Cpu*c,uint32_t a,Ac4Xmm v){ memcpy(c->mem+a,&v,16); }

/* fs:[disp] accessors: only census-known/standard TEB offsets are lifted;
 * anything else is a counted TODO at lift time, never silently wrong. */
static inline int ac4_teb_known(uint32_t disp){
    return disp==0x00||disp==0x04||disp==0x08||disp==0x0c||disp==0x10||disp==0x14||
           disp==0x18||disp==0x1c||disp==0x20||disp==0x24||disp==0x28||disp==0x2c||
           disp==0x30||disp==0x34||(disp>=0xe10 && disp<0xf10);
}
static inline uint32_t ac4_teb_base(Cpu*c){ return c->teb_va?c->teb_va:AC4_TEB_VA; }
static inline uint32_t ac4_teb_r32(Cpu*c,uint32_t disp){ return mem_r32(c,ac4_teb_base(c)+disp); }
static inline void ac4_teb_w32(Cpu*c,uint32_t disp,uint32_t v){ mem_w32(c,ac4_teb_base(c)+disp,v); }
static inline uint16_t ac4_teb_r16(Cpu*c,uint32_t disp){ return mem_r16(c,ac4_teb_base(c)+disp); }
static inline void ac4_teb_w16(Cpu*c,uint32_t disp,uint16_t v){ mem_w16(c,ac4_teb_base(c)+disp,v); }
static inline uint8_t ac4_teb_r8(Cpu*c,uint32_t disp){ return mem_r8(c,ac4_teb_base(c)+disp); }
static inline void ac4_teb_w8(Cpu*c,uint32_t disp,uint8_t v){ mem_w8(c,ac4_teb_base(c)+disp,v); }

/* comiss/ucomiss EFLAGS: ZF/PF/CF set from unordered/greater/less/equal,
 * OF/SF/AF cleared. NaN (unordered) sets ZF=PF=CF=1. */
static inline uint32_t ac4_flags_comiss(uint32_t fl, float a, float b){
    fl &= ~(FL_CF|FL_PF|FL_AF|FL_ZF|FL_SF|FL_OF);
    if(a!=a || b!=b) fl |= FL_ZF|FL_PF|FL_CF;
    else if(a>b)     { /* all clear */ }
    else if(a<b)     fl |= FL_CF;
    else             fl |= FL_ZF;
    return fl;
}
static inline uint32_t ac4_flags_comisd(uint32_t fl, double a, double b){
    fl &= ~(FL_CF|FL_PF|FL_AF|FL_ZF|FL_SF|FL_OF);
    if(a!=a || b!=b) fl |= FL_ZF|FL_PF|FL_CF;
    else if(a>b)     { }
    else if(a<b)     fl |= FL_CF;
    else             fl |= FL_ZF;
    return fl;
}
/* cvttss2si/cvttsd2si: truncate; NaN/overflow yields the x86 indefinite
 * value 0x80000000 instead of C undefined behaviour. */
static inline int32_t ac4_cvttss2si(float v){
    if(v!=v || v>=2147483648.0f || v<-2147483648.0f){ AC23(cvt_indef); return (int32_t)0x80000000; }
    return (int32_t)v;
}
static inline int32_t ac4_cvttsd2si(double v){
    if(v!=v || v>=2147483648.0 || v<-2147483648.0){ AC23(cvt_indef); return (int32_t)0x80000000; }
    return (int32_t)v;
}
/* x87 stack helpers */
static inline double ac4_st(Cpu*c,int i){ return c->st[(c->x87_top+i)&7]; }
static inline void ac4_st_set(Cpu*c,int i,double v){ c->st[(c->x87_top+i)&7]=v; }
static inline void ac4_fpush(Cpu*c,double v){ c->x87_top=(c->x87_top-1)&7; c->st[c->x87_top]=v; }
static inline double ac4_fpop(Cpu*c){ double v=c->st[c->x87_top]; c->x87_top=(c->x87_top+1)&7; return v; }
/* Phase 24: FPREM/FPREM1. Hardware sets C2=1 only when reduction is
 * incomplete (exponent diff > 63); fmod/remainder complete in one
 * step here, so C2 must CLEAR or CRT loops (fprem; fnstsw; sahf; jp)
 * spin forever when a prior FXAM/FCOM left C2 set. ieee=1 is FPREM1
 * (round-to-nearest quotient).
 * Phase 25 audit (Unicorn-proven): quotient-bit mapping is
 * C0=Q2, C3=Q1, C1=Q0 (phase 24 had C1/C3 swapped), bits are of
 * |Q| for negative quotients, and low bits must be exact even when
 * |Q| > 2^53 (a double quotient loses them). Q mod 8 is therefore
 * computed by exact integer long division of the 53-bit mantissas:
 * |a/b| = (ma/mb) * 2^(ea-eb), ma/mb in (0.5,2). */
static inline void ac4_fprem(Cpu*c,int ieee){
    double a=ac4_st(c,0), b=ac4_st(c,1);
    double r = ieee ? __builtin_remainder(a,b) : __builtin_fmod(a,b);
    ac4_st_set(c,0,r);
    c->x87_sw &= ~0x4700;              /* clear C0,C1,C2,C3 */
    if(!(a==a) || !(b==b) || b==0.0 || a==0.0) return;
    if(__builtin_fabs(a)==1.0/0.0 || __builtin_fabs(b)==1.0/0.0) return;
    int ea, eb;
    double fa=__builtin_frexp(__builtin_fabs(a),&ea);
    double fb=__builtin_frexp(__builtin_fabs(b),&eb);
    uint64_t ma=(uint64_t)(fa*9007199254740992.0); /* 2^53, exact */
    uint64_t mb=(uint64_t)(fb*9007199254740992.0);
    int s=ea-eb;
    unsigned qmod=0;
    if(s<0){ /* |a/b| < 1: trunc quotient 0; FPREM1 rounds up only
              * when fraction > 1/2 (s==-1 and ma>mb; tie ma==mb
              * rounds to even 0, s<-1 fraction < 1/2) */
        if(ieee && s==-1 && ma>mb) qmod=1;
    }else{
        uint64_t rem=0;
        for(int p=52+s;p>=0;p--){
            int bit = (p>=s) ? (int)((ma>>(p-s))&1u) : 0;
            rem=(rem<<1)|(uint64_t)bit;
            int qb=0;
            if(rem>=mb){ rem-=mb; qb=1; }
            qmod=((qmod<<1)|(unsigned)qb)&7u;
        }
        if(ieee){ /* fraction rem/mb vs 1/2, ties to even */
            uint64_t twice=rem<<1;
            if(twice>mb || (twice==mb && (qmod&1u))) qmod=(qmod+1u)&7u;
        }
    }
    if(qmod&4u) c->x87_sw |= 0x0100; /* C0 = quotient bit 2 */
    if(qmod&2u) c->x87_sw |= 0x4000; /* C3 = quotient bit 1 */
    if(qmod&1u) c->x87_sw |= 0x0200; /* C1 = quotient bit 0 */
}
/* Phase 25: FXAM. C3/C2/C0 classify ST(0): NaN=001, normal=010,
 * infinity=011, zero=100; C1 is the sign bit (incl. -0/-NaN, which
 * a v<0 test misses). A double subnormal is a normal 80-bit value,
 * so no denormal class (110) is reachable in this representation;
 * empty (101) is unreachable too (no tag-word state is modeled). */
static inline void ac4_fxam(Cpu*c){
    double v=ac4_st(c,0);
    uint64_t bits; memcpy(&bits,&v,8);
    c->x87_sw &= ~0x4700;
    if(v!=v)                        c->x87_sw |= 0x0100;
    else if(v==0.0)                 c->x87_sw |= 0x4000;
    else if(__builtin_fabs(v)==1.0/0.0) c->x87_sw |= 0x0500;
    else                            c->x87_sw |= 0x0400;
    if(bits>>63)                    c->x87_sw |= 0x0200; /* C1 = sign */
}
/* Phase 25: FSIN/FCOS/FPTAN/FSINCOS (kind 0/1/2/3). C2 is defined:
 * cleared when the argument is reduced, set with ST(0) left
 * unchanged (and no push for FPTAN/FSINCOS) when |ST(0)| > 2^63,
 * infinity included; NaN is reduced (result NaN, C2 clear). The
 * old lifter never touched C2, so a stale C2 from FXAM/FCOM sent
 * CRT trig wrappers down the reduction path, and huge arguments
 * silently returned libm results hardware would not produce.
 * C0/C1/C3 are undefined here and preserved (Unicorn-verified). */
static inline void ac4_ftrig(Cpu*c,int kind){
    double v=ac4_st(c,0);
    if(__builtin_fabs(v) > 9223372036854775808.0){ /* 2^63 */
        c->x87_sw |= 0x0400;                       /* C2 = incomplete */
        return;
    }
    c->x87_sw &= ~0x0400;
    if(kind==0)      ac4_st_set(c,0,__builtin_sin(v));
    else if(kind==1) ac4_st_set(c,0,__builtin_cos(v));
    else if(kind==2){ ac4_st_set(c,0,__builtin_tan(v)); ac4_fpush(c,1.0); }
    else { ac4_st_set(c,0,__builtin_sin(v)); ac4_fpush(c,__builtin_cos(v)); }
}
/* Phase 25: FSCALE. ST(0) *= 2^trunc(ST(1)). The old
 * st0*pow(2,(int)st1) gave NaN for 0*2^2000 and inf*2^-2000,
 * and (int)NaN/inf is UB. scalbn with the exponent clamped to
 * +-10000 saturates exactly like hardware (0 and inf keep their
 * value at either extreme); NaN exponent yields NaN. */
static inline void ac4_fscale(Cpu*c){
    double a=ac4_st(c,0), b=ac4_st(c,1);
    if(b!=b){ ac4_st_set(c,0,__builtin_nan("")); return; }
    double t=__builtin_trunc(b);
    int e = t>10000.0 ? 10000 : t<-10000.0 ? -10000 : (int)t;
    ac4_st_set(c,0,__builtin_scalbn(a,e));
}
/* Phase 25: FXTRACT (was unlifted/TODO). ST(1)=exponent,
 * ST(0)=significand in [1,2) with sign. Zero: significand +-0,
 * exponent -inf. Inf/NaN: exponent 16384, significand from the
 * mantissa fraction (1.0 for inf, 1.5 for the usual QNaN). */
static inline void ac4_fxtract(Cpu*c){
    double v=ac4_st(c,0);
    if(v!=v || __builtin_fabs(v)==1.0/0.0){
        uint64_t bits; memcpy(&bits,&v,8);
        double sig=1.0+(double)(bits&0x000fffffffffffffull)
                        *2.220446049250313e-16; /* 2^-52 */
        if(bits>>63) sig=-sig;
        ac4_st_set(c,0,16384.0);
        ac4_fpush(c,sig);
    }else if(v==0.0){
        ac4_st_set(c,0,-1.0/0.0);
        ac4_fpush(c,v);
    }else{
        int e; double f=__builtin_frexp(v,&e);
        ac4_st_set(c,0,(double)(e-1));
        ac4_fpush(c,f*2.0);
    }
}
/* fucomip/fcomip EFLAGS (same encoding as comiss) */
static inline uint32_t ac4_flags_fucomip(uint32_t fl, double a, double b){
    return ac4_flags_comisd(fl,a,b);
}

static inline void ac4_push32(Cpu*c,uint32_t v){ c->esp-=4; mem_w32(c,c->esp,v); }
static inline uint32_t ac4_pop32(Cpu*c){ uint32_t v=mem_r32(c,c->esp); c->esp+=4; return v; }

/* Register sub-access helpers (16/8-bit views) */
static inline uint32_t ac4_get_lo16(uint32_t v){ return v & 0xffffu; }
static inline uint32_t ac4_set_lo16(uint32_t v,uint32_t x){ return (v & ~0xffffu) | (x & 0xffffu); }
static inline uint32_t ac4_get_lo8(uint32_t v){ return v & 0xffu; }
static inline uint32_t ac4_set_lo8(uint32_t v,uint32_t x){ return (v & ~0xffu) | (x & 0xffu); }
static inline uint32_t ac4_get_hi8(uint32_t v){ return (v>>8) & 0xffu; }
static inline uint32_t ac4_set_hi8(uint32_t v,uint32_t x){ return (v & ~0xff00u) | ((x & 0xffu)<<8); }

/* Runtime entry points used by lifted code (implemented in runtime.c) */
extern __thread Cpu*ac4_tls_cpu; /* current guest thread, for crash dump */
void ac4_call(Cpu*c, uint32_t target_va);            /* direct call to lifted fn / import thunk */
void ac4_call_indirect(Cpu*c, uint32_t target_va);   /* vtable/function-pointer call */
void ac4_call_import(Cpu*c, uint32_t iat_va);        /* call through import IAT slot */
void ac4_teb_init(Cpu*c, uint32_t stack_base, uint32_t stack_limit, uint32_t peb_va);
void ac4_teb_init_at(Cpu*c, uint32_t teb_va, uint32_t tls_array_va,
                     uint32_t stack_base, uint32_t stack_limit, uint32_t peb_va, uint32_t tid);

static inline void ac4_cpuid(Cpu*c){
    /* Plain SSE2/SSE3/SSE4.1 x86, no AVX (lifter has no VEX): game
     * CPU dispatch then picks SSE paths we can lift. */
    switch(c->eax){
    case 0: c->eax=1; c->ebx=0x756e6547u; c->edx=0x49656e69u; c->ecx=0x6c65746eu; break;
    case 1: c->eax=0x000306a9u; c->ebx=6u<<16;
        c->ecx=(1u<<0)|(1u<<9)|(1u<<19)|(1u<<20)|(1u<<23);
        c->edx=(1u<<0)|(1u<<4)|(1u<<5)|(1u<<8)|(1u<<15)|(1u<<19)|(1u<<23)|(1u<<24)|(1u<<25)|(1u<<26)|(1u<<28);
        break;
    case 0x80000000u: c->eax=0x80000001u; c->ebx=c->ecx=c->edx=0; break;
    case 0x80000001u: c->eax=c->ebx=c->ecx=0; c->edx=(1u<<29); break;
    default: c->eax=c->ebx=c->ecx=c->edx=0; }
}
/* Round23: exact 80-bit <-> double conversion (integer arithmetic,
 * round-to-nearest-even). Old code: subnormal exponent off by one
 * (2^-16382 scale instead of 2^-16382... it used 2^-16383), unnormal
 * and pseudo-inf encodings silently converted as values, NaN sign
 * and payload lost (host 0.0/0.0 is -NaN on ARM), repeated *=2//=2
 * scaling double-rounded subnormal doubles. Hardware FLD tbyte:
 * unnormal (exp!=0, integer bit 0) and pseudo-NaN/inf (exp=0x7fff,
 * integer bit 0) are invalid -> QNaN indefinite; pseudo-denormal
 * (exp=0, integer bit 1) converts as a normal at exponent -16382;
 * SNaN quiets, payload preserved in the top fraction bits. */
static inline double ac4_f80_to_double(Cpu*c,uint32_t va){
    uint64_t mant=mem_r64(c,va); uint16_t se=mem_r16(c,va+8);
    int sign=(se>>15)&1, exp=se&0x7fff;
    uint64_t bits=(uint64_t)sign<<63;
    AC23(f80_load);
    if(exp==0x7fff){
        if(mant==0x8000000000000000ull){ AC23(f80_inf);
            bits|=0x7ff0000000000000ull; }
        else if(mant>>63){ AC23(f80_nan); /* NaN: quiet, keep payload */
            bits|=0x7ff8000000000000ull|((mant>>11)&0x0007ffffffffffffull);
 }
        else { AC23(f80_unnorm); bits|=0x7ff8000000000000ull; }
        double v; memcpy(&v,&bits,8); return v;
    }
    if(mant==0){ double v; memcpy(&v,&bits,8); return v; } /* +-0 */
    if(exp!=0 && !(mant>>63)){ AC23(f80_unnorm); /* unnormal */
        bits|=0x7ff8000000000000ull; double v; memcpy(&v,&bits,8); return v; }
    if(exp==0) AC23(f80_subnorm); /* subnormal or pseudo-denormal */
    /* value = mant * 2^(e-63), e = exp-16383 (exp=0 -> e=-16382) */
    int e=(exp?exp-16383:-16382);
    int lz=__builtin_clzll(mant);
    uint64_t norm=mant<<lz;             /* top bit set */
    int E=e-lz;                         /* value in [2^E,2^(E+1)) */
    if(E>1023){ AC23(f80_overflow); bits|=0x7ff0000000000000ull;
        double v; memcpy(&v,&bits,8); return v; }
    if(E>=-1022){ /* normal double: keep top 53 bits, RNE on rest */
        uint64_t frac=norm>>11;         /* 53 bits incl implicit */
        uint64_t rem=norm&0x7ffull;
        if(rem>0x400ull||(rem==0x400ull&&(frac&1ull))){
            frac++;
            if(frac>>53){ frac>>=1; E++;
                if(E>1023){ AC23(f80_overflow);
                    bits|=0x7ff0000000000000ull;
                    double v; memcpy(&v,&bits,8); return v; } }
        }
        bits|=((uint64_t)(E+1023)<<52)|(frac&0x000fffffffffffffull);
    }else{ /* subnormal double or zero: value = mant*2^(e-63);
            * ulp = 2^-1074, count = round(mant * 2^(e+1011)) */
        int sh=-(e+1011);               /* right shift of mant */
        uint64_t count=0;
        if(sh<64){
            count = sh<=0 ? (mant<<(-sh)) : (mant>>sh);
            if(sh>0){
                uint64_t rem=mant&((sh==64)?~0ull:((1ull<<sh)-1));
                uint64_t half=1ull<<(sh-1);
                if(rem>half||(rem==half&&(count&1ull))) count++;
            }
        }else if(sh==64){ /* mant/2^64 < 0.5 ulp unless mant>2^63:
                           * tie at mant==2^63 rounds to even 0 */
            count=(mant>0x8000000000000000ull)?1:0;
        }
        if(count==0) AC23(f80_underflow);
        bits|=count; /* count==2^52 encodes min normal, correct */
    }
    double v; memcpy(&v,&bits,8); return v;
}
static inline void ac4_double_to_f80(Cpu*c,uint32_t va,double v){
    uint64_t db; memcpy(&db,&v,8);
    int sign=(int)(db>>63);
    int exp=(int)((db>>52)&0x7ff);
    uint64_t frac=db&0x000fffffffffffffull;
    AC23(f80_store);
    if(exp==0x7ff){
        if(frac){ AC23(f80_store_nan); /* preserve sign+payload, quiet */
            mem_w64(c,va,0xc000000000000000ull|(frac<<11));
        }else mem_w64(c,va,0x8000000000000000ull); /* inf */
        mem_w16(c,va+8,(uint16_t)((sign?0x8000:0)|0x7fff)); return;
    }
    if(exp==0&&frac==0){ mem_w64(c,va,0);
        mem_w16(c,va+8,(uint16_t)(sign?0x8000:0)); return; }
    uint64_t mant; int e;
    if(exp==0){ /* subnormal double: normalize fraction */
        int lz=__builtin_clzll(frac);   /* frac<2^52 so lz>=12 */
        mant=frac<<lz;                  /* integer bit at bit63 */
        e=-1011-lz;                     /* value = frac * 2^-1074 */
    }else{ mant=0x8000000000000000ull|(frac<<11); e=exp-1023; }
    mem_w64(c,va,mant);
    mem_w16(c,va+8,(uint16_t)((sign?0x8000:0)|(e+16383)));
}
/* fst m32: round double->float per x87 CW RC field, not always
 * nearest (CRT _control87(_RC_CHOP) + fstp dword pattern). Directed
 * rounding via nearest result + one-ulp step when inexact. */
static inline float ac4_f32_store(Cpu*c,double v){
    int rc=(c->x87_cw>>10)&3;
    float f=(float)v;
    if(rc==0||v!=v) return f;
    if((double)f==v) return f;          /* exact (incl inf) */
    AC23(f32_rc_round);
    /* ceil: result >= v; floor: result <= v; trunc: |result| <= |v|.
     * Nearest f is at most half an ulp off, so one step suffices. */
    int step_up   = (rc==2&&(double)f<v)||(rc==3&&v<0.0&&(double)f<v);
    int step_down = (rc==1&&(double)f>v)||(rc==3&&v>0.0&&(double)f>v);
    if(step_up||step_down){
        uint32_t b; memcpy(&b,&f,4);
        if(step_up) b=(f>=0.0f)?b+1:(b==0x80000000u?0u:b-1);
        else        b=(f<=0.0f)?b+1:(b==0?0x80000000u:b-1);
        memcpy(&f,&b,4);
    }
    return f;
}
/* ldmxcsr: store + apply rounding/FTZ/DAZ to host FPCR on ARM64
 * (guest thread only; default 0x1f80 maps to FPCR defaults, so the
 * guarded boot path is unchanged unless guest asks otherwise). */
static inline void ac4_ldmxcsr(Cpu*c,uint32_t v){
    c->mxcsr=v; AC23(mxcsr_load);
    if(((v>>13)&3)!=0) AC23(mxcsr_rc_nondefault);
    if(v&0x8040u) AC23(mxcsr_ftz_daz); /* FTZ bit15 | DAZ bit6 */
#if defined(__aarch64__)
    uint64_t fpcr;
    __asm__ volatile("mrs %0, fpcr":"=r"(fpcr));
    fpcr&=~((3ull<<22)|(1ull<<24));     /* RMode + FZ */
    static const uint64_t rmode[4]={0,2,1,3}; /* near,down,up,trunc */
    fpcr|=rmode[(v>>13)&3]<<22;
    if(v&0x8040u) fpcr|=1ull<<24;
    __asm__ volatile("msr fpcr, %0"::"r"(fpcr));
#endif
}
void ac4_todo(Cpu*c, uint32_t insn_va, const char*mnemonic);
uint64_t ac4_rdtsc(void); /* monotonic counter for rdtsc (not cycle-exact) */ /* unlifted insn: log+abort, never silent */

typedef void (*Ac4Fn)(Cpu*c);

/* lock xadd / lock cmpxchg on guest memory via __atomic builtins.
 * Guest address must be 4-byte aligned (x86 allows unaligned locked ops,
 * but the game/compiler emits aligned ones; unaligned aborts loudly). */
static inline uint32_t ac4_atomic_xadd32(Cpu*c,uint32_t a,uint32_t v){
    if(a&3u) ac4_todo(c,a,"lock xadd unaligned");
    return __atomic_fetch_add((uint32_t*)(c->mem+a),v,__ATOMIC_SEQ_CST);
}
static inline int ac4_atomic_cmpxchg32(Cpu*c,uint32_t a,uint32_t *expected,uint32_t desired){
    if(a&3u) ac4_todo(c,a,"lock cmpxchg unaligned");
    return __atomic_compare_exchange_n((uint32_t*)(c->mem+a),expected,desired,0,
                                       __ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST);
}

/* adc/sbb with exact CF/OF/AF (phase 4A difftest: the previous
 * flags_add(a, b+cf) formulation got OF wrong when b+cf crossed a
 * sign boundary, e.g. adc al=0, 0x7f with CF=1). */
static inline uint32_t ac4_adc(Cpu*c,uint32_t a,uint32_t b,int size){
    uint32_t m=ac4_mask(size), s=ac4_signbit(size);
    uint32_t cf=(c->eflags&FL_CF)?1u:0u;
    uint64_t full=(uint64_t)(a&m)+(b&m)+cf;
    uint32_t r=(uint32_t)full&m;
    uint32_t fl=c->eflags&~(FL_CF|FL_OF|FL_SF|FL_ZF|FL_PF|FL_AF);
    if(full>m) fl|=FL_CF;
    if(((a^r)&(b^r)&s)) fl|=FL_OF;
    if((a^b^r)&0x10) fl|=FL_AF;
    if(r&s) fl|=FL_SF;
    if(!r) fl|=FL_ZF;
    if(ac4_parity(r)) fl|=FL_PF;
    c->eflags=fl; return r;
}
static inline uint32_t ac4_sbb(Cpu*c,uint32_t a,uint32_t b,int size){
    uint32_t m=ac4_mask(size), s=ac4_signbit(size);
    uint32_t cf=(c->eflags&FL_CF)?1u:0u;
    uint32_t r=(a-b-cf)&m;
    uint32_t fl=c->eflags&~(FL_CF|FL_OF|FL_SF|FL_ZF|FL_PF|FL_AF);
    if((uint64_t)(a&m) < (uint64_t)(b&m)+cf) fl|=FL_CF;
    if(((a^b)&(a^r)&s)) fl|=FL_OF;
    if((a^b^r)&0x10) fl|=FL_AF;
    if(r&s) fl|=FL_SF;
    if(!r) fl|=FL_ZF;
    if(ac4_parity(r)) fl|=FL_PF;
    c->eflags=fl; return r;
}

/* Shifts/rotates with exact CF (and OF for count==1). kind:
 * 0 shl, 1 shr, 2 sar, 3 rol, 4 ror, 5 rcl, 6 rcr.
 * Count is masked to 5 bits like hardware; count==0 leaves value and
 * flags untouched. AF is undefined after shifts (cleared here);
 * OF is undefined for count!=1 (cleared here). Rotates leave
 * SF/ZF/PF/AF unchanged. (Phase 4A: previous lifter used logic flags,
 * clearing CF - e.g. sar ecx,4 / dec ecx lost the shift CF.) */
static inline uint32_t ac4_shift(Cpu*c,int kind,uint32_t a,uint32_t count,int size){
    int bits=size*8;
    uint32_t m=ac4_mask(size), s=ac4_signbit(size);
    count&=31u; a&=m;
    if(!count) return a;
    uint32_t r=a, cf=0;
    if(kind>=3){ /* rotates */
        int width=(kind>=5)?bits+1:bits;
        uint32_t e=count%(uint32_t)width;
        uint64_t val=a;
        if(kind>=5 && (c->eflags&FL_CF)) val|=(uint64_t)1<<bits;
        uint64_t full=val;
        if(e){
            if(kind==3||kind==5) full=((val<<e)|(val>>(width-e)));
            else                 full=((val>>e)|(val<<(width-e)));
            full&=(width==64)?~0ull:(((uint64_t)1<<width)-1);
        }
        r=(uint32_t)full&m;
        if(kind==3)      cf=r&1u;                          /* rol */
        else if(kind==4) cf=(r&s)?1u:0u;                   /* ror */
        else             cf=(uint32_t)(full>>bits)&1u;     /* rcl/rcr */
        uint32_t fl=c->eflags&~FL_CF;
        if(cf) fl|=FL_CF;
        if(count==1){
            fl&=~FL_OF;
            int of;
            if(kind==3||kind==5) of=(int)cf^((r&s)?1:0);
            else if(kind==4)     of=((r&s)?1:0)^((r&(s>>1))?1:0);
            else                 of=((r&s)?1:0)^(int)cf;
            if(of) fl|=FL_OF;
        }
        c->eflags=fl; return r;
    }
    if(kind==0){ /* shl */
        r=(count>=32)?0:((a<<count)&m);
        cf=(count<=(uint32_t)bits)?((a>>(bits-count))&1u):0u;
    }else if(kind==1){ /* shr */
        r=(count>=32)?0:((a>>count)&m);
        cf=(count<=(uint32_t)bits)?((a>>(count-1))&1u):0u;
    }else{ /* sar */
        int32_t sa=(int32_t)(a<<(32-bits));
        r=(uint32_t)(sa>>((count>31)?31:count))>>(32-bits);
        r&=m;
        cf=(count<=(uint32_t)bits)?((a>>(count-1))&1u):((a&s)?1u:0u);
    }
    uint32_t fl=ac4_flags_logic(c->eflags,r,size);
    if(cf) fl|=FL_CF;
    if(count==1){
        int of=(kind==0)?((int)cf^((r&s)?1:0))
              :(kind==1)?((a&s)?1:0):0;
        if(of) fl|=FL_OF;
    }
    c->eflags=fl; return r;
}
/* shld/shrd (kind 0/1), size 2 or 4. Count masked to 5 bits;
 * count==0 leaves value/flags; count>bits is architecturally
 * undefined, implemented as the natural combined-register shift. */
static inline uint32_t ac4_shld_shrd(Cpu*c,int kind,uint32_t a,uint32_t b,
                                     uint32_t count,int size){
    int bits=size*8;
    uint32_t m=ac4_mask(size), s=ac4_signbit(size);
    count&=31u; a&=m; b&=m;
    if(!count) return a;
    uint32_t r, cf;
    if(kind==0){
        uint64_t combined=((uint64_t)a<<bits)|b;
        uint64_t full=combined<<count;
        r=(uint32_t)(full>>bits)&m;
        cf=(uint32_t)(full>>(2*bits))&1u;
    }else{
        uint64_t combined=((uint64_t)b<<bits)|a;
        r=(uint32_t)(combined>>count)&m;
        cf=(uint32_t)(combined>>(count-1))&1u;
    }
    uint32_t fl=ac4_flags_logic(c->eflags,r,size);
    if(cf) fl|=FL_CF;
    if(count==1){
        int of=(kind==0)?((int)cf^((r&s)?1:0))
                        :(((a&s)?1:0)^((r&s)?1:0));
        if(of) fl|=FL_OF;
    }
    c->eflags=fl; return r;
}

/* fist/fistp: round per x87 control-word RC field (bits 10-11:
 * 00 nearest-even, 01 down, 10 up, 11 truncate) with the x86
 * indefinite value on NaN/overflow. (Phase 4A: lifter always used
 * rint, ignoring the fldcw truncate pattern the game uses for
 * float->int conversion.) */
static inline double ac4_x87_round(Cpu*c,double v){
    switch((c->x87_cw>>10)&3){
        case 1:  return __builtin_floor(v);
        case 2:  return __builtin_ceil(v);
        case 3:  return __builtin_trunc(v);
        default: return __builtin_rint(v);
    }
}
static inline int64_t ac4_fist64(Cpu*c,double v){
    double r=ac4_x87_round(c,v);
    if(r!=r || r>=9223372036854775808.0 || r<-9223372036854775808.0){
        AC23(fist_indef); return (int64_t)0x8000000000000000ull; }
    return (int64_t)r;
}
static inline int32_t ac4_fist32(Cpu*c,double v){
    double r=ac4_x87_round(c,v);
    if(r!=r || r>2147483647.0 || r<-2147483648.0){
        AC23(fist_indef); return (int32_t)0x80000000; }
    return (int32_t)r;
}
static inline int32_t ac4_fist16(Cpu*c,double v){
    double r=ac4_x87_round(c,v);
    if(r!=r || r>32767.0 || r<-32768.0){ AC23(fist_indef); return -32768; }
    return (int32_t)r;
}

/* cvtss2si/cvtsd2si + cvtps2pi family: round-to-nearest-even (mxcsr RC
 * not modeled, documented), indefinite on NaN/overflow. Phase 26. */
static inline int32_t ac4_cvtss2si(float v){
    return ac4_cvttss2si(__builtin_rintf(v));
}
static inline int32_t ac4_cvtsd2si(double v){
    return ac4_cvttsd2si(__builtin_rint(v));
}
/* fisttp: truncate toward zero regardless of CW RC, pop; indefinite
 * on NaN/overflow. Phase 26. */
static inline int64_t ac4_fisttp64(double v){
    double r=__builtin_trunc(v);
    if(r!=r || r>=9223372036854775808.0 || r<-9223372036854775808.0)
        return (int64_t)0x8000000000000000ull;
    return (int64_t)r;
}
static inline int32_t ac4_fisttp32(double v){
    double r=__builtin_trunc(v);
    if(r!=r || r>2147483647.0 || r<-2147483648.0) return (int32_t)0x80000000;
    return (int32_t)r;
}
static inline int32_t ac4_fisttp16(double v){
    double r=__builtin_trunc(v);
    if(r!=r || r>32767.0 || r<-32768.0) return -32768;
    return (int32_t)r;
}

/* ---- Round23 x87 environment / FXSAVE (CRT setjmp, _control87,
 * exception context save). Tag word approximated from values
 * (00 valid, 01 zero, 10 special, 11 empty beyond stack depth is
 * not tracked; all 8 physical regs reported by value). ---- */
static inline uint16_t ac4_x87_tag(Cpu*c){
    uint16_t tag=0;
    for(int i=0;i<8;i++){ double v=c->st[i]; uint16_t t;
        if(v!=v||__builtin_fabs(v)==1.0/0.0) t=2;
        else if(v==0.0) t=1; else t=0;
        tag|=(uint16_t)(t<<(2*i)); }
    return tag;
}
static inline uint16_t ac4_x87_sw_full(Cpu*c){
    return (uint16_t)((c->x87_sw&~0x3800)|((c->x87_top&7)<<11)); }
static inline void ac4_fnstenv(Cpu*c,uint32_t va){
    mem_w16(c,va+0,c->x87_cw); mem_w16(c,va+2,ac4_x87_sw_full(c));
    mem_w16(c,va+4,ac4_x87_tag(c));
    mem_w32(c,va+8,c->eip); mem_w32(c,va+16,0); /* ip/cs/op, dp/ds */
    mem_w32(c,va+20,0); mem_w32(c,va+24,0);
    c->x87_cw|=0x3f; /* fnstenv masks all x87 exceptions in CW */
}
static inline void ac4_fldenv(Cpu*c,uint32_t va){
    c->x87_cw=mem_r16(c,va+0);
    uint16_t sw=mem_r16(c,va+2);
    c->x87_sw=(uint16_t)(sw&~0x3800); c->x87_top=(sw>>11)&7;
}
static inline void ac4_fsave(Cpu*c,uint32_t va){ /* 94-byte form */
    ac4_fnstenv(c,va);
    for(int i=0;i<8;i++) ac4_double_to_f80(c,va+28+10*(uint32_t)i,ac4_st(c,i));
    c->x87_top=0; c->x87_cw=0x037f; c->x87_sw=0; /* finit after save */
}
static inline void ac4_frstor(Cpu*c,uint32_t va){
    ac4_fldenv(c,va);
    for(int i=0;i<8;i++) ac4_st_set(c,i,ac4_f80_to_double(c,va+28+10*(uint32_t)i));
}
static inline void ac4_fxsave(Cpu*c,uint32_t va){ /* 512-byte area */
    memset(c->mem+va,0,512);
    mem_w16(c,va+0,c->x87_cw); mem_w16(c,va+2,ac4_x87_sw_full(c));
    mem_w8(c,va+4,(uint8_t)(0xff)); /* abridged tag: all valid */
    mem_w32(c,va+8,c->eip);
    mem_w32(c,va+24,c->mxcsr); mem_w32(c,va+28,0x0000ffffu); /* mxcsr mask */
    for(int i=0;i<8;i++) ac4_double_to_f80(c,va+32+16*(uint32_t)i,ac4_st(c,i));
    for(int i=0;i<8;i++) mem_w128(c,va+160+16*(uint32_t)i,c->xmm[i]);
}
static inline void ac4_fxrstor(Cpu*c,uint32_t va){
    c->x87_cw=mem_r16(c,va+0);
    uint16_t sw=mem_r16(c,va+2);
    c->x87_sw=(uint16_t)(sw&~0x3800); c->x87_top=(sw>>11)&7;
    ac4_ldmxcsr(c,mem_r32(c,va+24)&0x0000ffffu);
    for(int i=0;i<8;i++) ac4_st_set(c,i,ac4_f80_to_double(c,va+32+16*(uint32_t)i));
    for(int i=0;i<8;i++) c->xmm[i]=mem_r128(c,va+160+16*(uint32_t)i);
}

/* ---- Round23 string-op helpers (CRT memcpy/memset/strlen/memcmp
 * intrinsics). Byte-exact DF/overlap semantics incl. pattern
 * replication (rep movsb esi=edi-1), with memmove/memset/memchr
 * fast paths. ECX/ESI/EDI/EFLAGS end state identical to the
 * element loop the lifter emitted before. ---- */
static inline void ac4_rep_movs(Cpu*c,int sz,int rep){
    uint32_t n=rep?c->ecx:1;
    if(!n) return;
    int df=(c->eflags&FL_DF)!=0;
    AC23(str_movs); if(df) AC23(str_df);
    __atomic_fetch_add(&ac4_crt23.str_bytes,(uint64_t)n*(uint32_t)sz,__ATOMIC_RELAXED);
    uint32_t bytes=n*(uint32_t)sz;
    if(!df){
        uint32_t src=c->esi,dst=c->edi;
        if(dst>src&&dst<src+bytes){ /* pattern replication */
            AC23(str_overlap);
            uint32_t period=dst-src,done=0;
            while(done<bytes){ uint32_t chunk=period;
                if(chunk>bytes-done) chunk=bytes-done;
                memmove(c->mem+dst+done,c->mem+src+done,chunk);
                done+=chunk; }
        }else memmove(c->mem+dst,c->mem+src,bytes);
        c->esi+=bytes; c->edi+=bytes;
    }else{
        uint32_t src=c->esi-(bytes-(uint32_t)sz);
        uint32_t dst=c->edi-(bytes-(uint32_t)sz);
        if(dst<src&&src<dst+bytes){ /* backward pattern replication */
            AC23(str_overlap);
            for(uint32_t i=0;i<n;i++){
                uint32_t s=c->esi-(uint32_t)sz*i,d=c->edi-(uint32_t)sz*i;
                if(sz==1) mem_w8(c,d,mem_r8(c,s));
                else if(sz==2) mem_w16(c,d,mem_r16(c,s));
                else mem_w32(c,d,mem_r32(c,s)); }
        }else memmove(c->mem+dst,c->mem+src,bytes);
        c->esi-=bytes; c->edi-=bytes;
    }
    if(rep) c->ecx=0;
}
static inline void ac4_rep_stos(Cpu*c,int sz,int rep){
    uint32_t n=rep?c->ecx:1;
    if(!n) return;
    int df=(c->eflags&FL_DF)!=0;
    AC23(str_stos); if(df) AC23(str_df);
    __atomic_fetch_add(&ac4_crt23.str_bytes,(uint64_t)n*(uint32_t)sz,__ATOMIC_RELAXED);
    uint32_t bytes=n*(uint32_t)sz;
    uint32_t dst=df?c->edi-(bytes-(uint32_t)sz):c->edi;
    if(sz==1) memset(c->mem+dst,ac4_get_lo8(c->eax),bytes);
    else{ uint32_t v=(sz==2)?ac4_get_lo16(c->eax):c->eax;
        for(uint32_t i=0;i<n;i++){
            if(sz==2) mem_w16(c,dst+2*i,(uint16_t)v);
            else mem_w32(c,dst+4*i,v); } }
    c->edi=df?c->edi-bytes:c->edi+bytes;
    if(rep) c->ecx=0;
}
static inline void ac4_rep_lods(Cpu*c,int sz){
    int df=(c->eflags&FL_DF)!=0;
    if(sz==1) c->eax=ac4_set_lo8(c->eax,mem_r8(c,c->esi));
    else if(sz==2) c->eax=ac4_set_lo16(c->eax,mem_r16(c,c->esi));
    else c->eax=mem_r32(c,c->esi);
    c->esi+=df?-(uint32_t)sz:(uint32_t)sz;
}
/* kind: 0 scas, 1 cmps; rep: 0 none, 1 repe, 2 repne */
static inline void ac4_rep_scan(Cpu*c,int sz,int kind,int rep){
    uint32_t n=rep?c->ecx:1;
    if(!n) return; /* flags unchanged when ECX=0, like hardware */
    int df=(c->eflags&FL_DF)!=0;
    AC23(str_scas_cmps); if(df) AC23(str_df);
    uint32_t done=0;
    if(!df&&kind==0&&sz==1&&rep==2){ /* repne scasb = memchr (strlen) */
        const uint8_t*hit=(const uint8_t*)__builtin_memchr(c->mem+c->edi,
            (int)ac4_get_lo8(c->eax),n);
        done=hit?(uint32_t)(hit-(c->mem+c->edi))+1:n;
        uint32_t a=ac4_get_lo8(c->eax),b=mem_r8(c,c->edi+done-1);
        c->eflags=ac4_flags_sub(c->eflags,a,b,a-b,1);
        __atomic_fetch_add(&ac4_crt23.str_bytes,done,__ATOMIC_RELAXED);
        c->edi+=done; c->ecx-=done; return;
    }
    while(done<n){
        uint32_t a,b;
        if(kind==0){ a=(sz==1)?ac4_get_lo8(c->eax):(sz==2)?ac4_get_lo16(c->eax):c->eax;
            b=(sz==1)?mem_r8(c,c->edi):(sz==2)?mem_r16(c,c->edi):mem_r32(c,c->edi);
        }else{
            a=(sz==1)?mem_r8(c,c->esi):(sz==2)?mem_r16(c,c->esi):mem_r32(c,c->esi);
            b=(sz==1)?mem_r8(c,c->edi):(sz==2)?mem_r16(c,c->edi):mem_r32(c,c->edi);
        }
        c->eflags=ac4_flags_sub(c->eflags,a,b,a-b,sz);
        done++;
        if(kind==1) c->esi+=df?-(uint32_t)sz:(uint32_t)sz;
        c->edi+=df?-(uint32_t)sz:(uint32_t)sz;
        if(rep==2&&(c->eflags&FL_ZF)) break;
        if(rep==1&&!(c->eflags&FL_ZF)) break;
    }
    __atomic_fetch_add(&ac4_crt23.str_bytes,(uint64_t)done*(uint32_t)sz,__ATOMIC_RELAXED);
    if(rep) c->ecx-=done;
}
#endif
