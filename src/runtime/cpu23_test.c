/* Round23 host differential test: f80 exact conversion, cvt/fist
 * indefinite, fst RC rounding, string-op DF/overlap semantics,
 * x87 env/FXSAVE round-trip. Oracle = IEEE/x86 semantics tables
 * (f80 vectors cross-checked against Python fractions.Fraction).
 * Host build: same link line as kernel32_test.c (see its header),
 *   with cpu23_test.c in place of kernel32_test.c.
 * (runtime.c provides ac4_crt23 + ac4_todo). */
#include "cpu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int fails, checks;
#define CHECK(cond,msg) do{ checks++; if(!(cond)){ fails++; \
    printf("FAIL %s (line %d)\n",msg,__LINE__); } }while(0)
static uint64_t dbits(double v){ uint64_t u; memcpy(&u,&v,8); return u; }
static uint32_t fbits(float v){ uint32_t u; memcpy(&u,&v,4); return u; }
static Cpu cpu; static uint8_t mem[1<<20];
static double f80(uint64_t m,uint16_t se){
    mem_w64(&cpu,0x1000,m); mem_w16(&cpu,0x1008,se);
    return ac4_f80_to_double(&cpu,0x1000); }
int main(void){
    memset(&cpu,0,sizeof cpu); cpu.mem=mem; cpu.mem_size=sizeof mem;
    cpu.x87_cw=0x027f; cpu.mxcsr=0x1f80;
    /* --- f80 -> double --- */
    CHECK(dbits(f80(0x8000000000000000ull,0x3fff))==0x3ff0000000000000ull,"f80 1.0");
    CHECK(dbits(f80(0x8000000000000000ull,0xbfff))==0xbff0000000000000ull,"f80 -1.0");
    CHECK(dbits(f80(0,0))==0,"f80 +0");
    CHECK(dbits(f80(0,0x8000))==0x8000000000000000ull,"f80 -0");
    CHECK(dbits(f80(0x8000000000000000ull,0x7fff))==0x7ff0000000000000ull,"f80 +inf");
    CHECK(dbits(f80(0x8000000000000000ull,0xffff))==0xfff0000000000000ull,"f80 -inf");
    /* QNaN sign+payload preserved, SNaN quieted */
    CHECK(dbits(f80(0xc000000000000001ull,0x7fff))==0x7ff8000000000000ull,"f80 QNaN payload below double bits");
    CHECK(dbits(f80(0xc000000000000001ull,0xffff))==0xfff8000000000000ull,"f80 -QNaN sign kept");
    CHECK(dbits(f80(0xe000000000000000ull,0x7fff))==0x7ffc000000000000ull,"f80 QNaN payload top bits");
    CHECK(dbits(f80(0xa000000000000000ull,0x7fff))==0x7ffc000000000000ull,"f80 SNaN quieted, payload kept");
    /* unnormal / pseudo-inf -> QNaN indefinite (sign kept) */
    CHECK(dbits(f80(0x4000000000000000ull,0x3fff))==0x7ff8000000000000ull,"f80 unnormal invalid");
    CHECK(dbits(f80(0,0x7fff))==0x7ff8000000000000ull,"f80 pseudo-inf invalid");
    CHECK(dbits(f80(0x4000000000000000ull,0xbfff))==0xfff8000000000000ull,"f80 unnormal sign");
    /* subnormal / pseudo-denormal: far below double range -> 0 */
    CHECK(dbits(f80(1,0))==0,"f80 min subnormal underflows to 0");
    CHECK(dbits(f80(0x8000000000000000ull,0))==0,"f80 pseudo-denormal 2^-16382 -> 0");
    CHECK(dbits(f80(0xffffffffffffffffull,0x8000))==0x8000000000000000ull,"f80 negative subnormal -> -0");
    /* overflow -> inf */
    CHECK(dbits(f80(0xffffffffffffffffull,0x43fe))==0x7ff0000000000000ull,"f80 2^1024 overflow inf");
    CHECK(dbits(f80(0x8000000000000000ull,0x43fe))==0x7fe0000000000000ull,"f80 2^1023 max pow2");
    /* RNE mantissa rounding: 1+2^-53 tie -> 1 (even), 1+3*2^-54 -> 1+2^-52 */
    CHECK(dbits(f80(0x8000000000000400ull,0x3fff))==0x3ff0000000000000ull,"f80 RNE tie to even down");
    CHECK(dbits(f80(0x8000000000000c00ull,0x3fff))==0x3ff0000000000002ull,"f80 RNE 1+1.5ulp tie to even up");
    CHECK(dbits(f80(0x8000000000000800ull,0x3fff))==0x3ff0000000000001ull,"f80 above tie rounds up");
    /* subnormal double results, exact ties */
    CHECK(dbits(f80(0x8000000000000000ull,0x3c01))==0x0010000000000000ull,"f80 2^-1022 min normal");
    CHECK(dbits(f80(0x8000000000000000ull,0x3c00))==0x0008000000000000ull,"f80 2^-1023 subnormal");
    CHECK(dbits(f80(0x8000000000000000ull,0x3bcd))==0x0000000000000001ull,"f80 2^-1074 min subnormal");
    CHECK(dbits(f80(0x8000000000000000ull,0x3bcc))==0,"f80 2^-1075 tie to even 0");
    CHECK(dbits(f80(0xc000000000000000ull,0x3bcd))==0x0000000000000002ull,"f80 1.5ulp tie to even 2ulp");
    CHECK(dbits(f80(0xa000000000000000ull,0x3bcc))==0x0000000000000001ull,"f80 1.25*2^-1074 rounds 1ulp");
    /* --- double -> f80 --- */
    struct { double v; uint64_t m; uint16_t se; } dv[]={
        {1.0,0x8000000000000000ull,0x3fff},{-2.0,0x8000000000000000ull,0xc000},
        {0.0,0,0},{-0.0,0,0x8000},
        {1.0/0.0,0x8000000000000000ull,0x7fff},
        {-1.0/0.0,0x8000000000000000ull,0xffff},
        {4.9406564584124654e-324,0x8000000000000000ull,0x3bcd}, /* min subnormal */
        {2.2250738585072014e-308,0x8000000000000000ull,0x3c01}, /* min normal */
        {1.7976931348623157e308,0xfffffffffffff800ull,0x43fe},  /* DBL_MAX */
    };
    for(unsigned i=0;i<sizeof dv/sizeof*dv;i++){
        ac4_double_to_f80(&cpu,0x1000,dv[i].v);
        if(mem_r64(&cpu,0x1000)!=dv[i].m||mem_r16(&cpu,0x1008)!=dv[i].se)
            printf("dv[%u] got %016llx %04x want %016llx %04x\n",i,
              (unsigned long long)mem_r64(&cpu,0x1000),mem_r16(&cpu,0x1008),
              (unsigned long long)dv[i].m,dv[i].se);
        CHECK(mem_r64(&cpu,0x1000)==dv[i].m&&mem_r16(&cpu,0x1008)==dv[i].se,
              "double->f80 vector"); }
    { uint64_t nb=0xfff8000000000001ull; double nv; memcpy(&nv,&nb,8);
      ac4_double_to_f80(&cpu,0x1000,nv);
      CHECK(mem_r16(&cpu,0x1008)==0xffff,"double -QNaN sign to f80");
      CHECK(mem_r64(&cpu,0x1000)==(0xc000000000000000ull|(1ull<<11)),
            "double QNaN payload to f80"); }
    /* round-trip random-ish doubles */
    for(int i=0;i<2000;i++){
        uint64_t u=0x3ff0000000000000ull+(uint64_t)i*0x9e3779b97f4a7c15ull;
        u&=0x800fffffffffffffull; u|=((uint64_t)(i%2046))<<52;
        if(((u>>52)&0x7ff)==0x7ff) continue;
        double v; memcpy(&v,&u,8);
        ac4_double_to_f80(&cpu,0x1000,v);
        double w=ac4_f80_to_double(&cpu,0x1000);
        CHECK(dbits(w)==u,"f80 round-trip"); }
    /* --- cvt indefinite --- */
    CHECK(ac4_cvttss2si(0.0f/0.0f)==(int32_t)0x80000000,"cvttss2si NaN indef");
    CHECK(ac4_cvttss2si(3e9f)==(int32_t)0x80000000,"cvttss2si overflow indef");
    CHECK(ac4_cvttss2si(-2147483648.0f)==(int32_t)0x80000000,"cvttss2si INT_MIN exact");
    CHECK(ac4_cvtss2si(2147483520.0f)==2147483520,"cvtss2si largest float below 2^31");
    CHECK(ac4_cvtsd2si(0.0/0.0)==(int32_t)0x80000000,"cvtsd2si NaN indef");
    CHECK(ac4_cvtsd2si(-2147483648.4)==(int32_t)0x80000000,"cvtsd2si rounds into range");
    CHECK(ac4_cvtsd2si(2147483647.6)==(int32_t)0x80000000,"cvtsd2si rounds out indef");
    /* fist RC modes */
    cpu.x87_cw=0x027f; /* nearest */
    CHECK(ac4_fist32(&cpu,2.5)==2&&ac4_fist32(&cpu,3.5)==4,"fist nearest even");
    cpu.x87_cw=0x0c7f; /* truncate */
    CHECK(ac4_fist32(&cpu,-2.9)==-2,"fist truncate");
    cpu.x87_cw=0x047f; /* down */
    CHECK(ac4_fist32(&cpu,-2.1)==-3,"fist floor");
    cpu.x87_cw=0x087f; /* up */
    CHECK(ac4_fist32(&cpu,2.1)==3,"fist ceil");
    CHECK(ac4_fist32(&cpu,1e30)==(int32_t)0x80000000,"fist overflow indef");
    /* fst m32 RC rounding */
    cpu.x87_cw=0x0c7f; /* truncate: 1+2^-24 -> 1.0f */
    CHECK(fbits(ac4_f32_store(&cpu,1.0+0x1p-24))==0x3f800000u,"fst32 trunc down");
    CHECK(fbits(ac4_f32_store(&cpu,-(1.0+0x1p-24)))==0xbf800000u,"fst32 trunc toward zero");
    cpu.x87_cw=0x087f; /* up */
    CHECK(fbits(ac4_f32_store(&cpu,1.0+0x1p-24))==0x3f800001u,"fst32 ceil");
    CHECK(fbits(ac4_f32_store(&cpu,-(1.0+0x1p-24)))==0xbf800000u,"fst32 ceil negative");
    cpu.x87_cw=0x047f; /* down */
    CHECK(fbits(ac4_f32_store(&cpu,1.0+0x1p-24))==0x3f800000u,"fst32 floor");
    CHECK(fbits(ac4_f32_store(&cpu,-(1.0+0x1p-24)))==0xbf800001u,"fst32 floor negative");
    cpu.x87_cw=0x027f;
    CHECK(fbits(ac4_f32_store(&cpu,1.0+0x1p-24))==0x3f800000u,"fst32 nearest tie even");
    /* --- string ops --- */
    memset(mem,0,sizeof mem);
    memcpy(mem+0x2000,"hello world",12);
    cpu.eflags=0; cpu.esi=0x2000; cpu.edi=0x3000; cpu.ecx=12;
    ac4_rep_movs(&cpu,1,1);
    CHECK(!memcmp(mem+0x3000,"hello world",12)&&cpu.ecx==0&&
          cpu.esi==0x200c&&cpu.edi==0x300c,"rep movsb DF0");
    /* pattern replication: esi=edi-1 replicates byte */
    mem[0x4000]='A'; cpu.eflags=0; cpu.esi=0x4000; cpu.edi=0x4001; cpu.ecx=8;
    ac4_rep_movs(&cpu,1,1);
    CHECK(!memcmp(mem+0x4000,"AAAAAAAAA",9),"rep movsb pattern replicate");
    /* overlap dest<src = memmove */
    memcpy(mem+0x5000,"0123456789",10);
    cpu.eflags=0; cpu.esi=0x5002; cpu.edi=0x5000; cpu.ecx=8;
    ac4_rep_movs(&cpu,1,1);
    CHECK(!memcmp(mem+0x5000,"23456789",8),"rep movsb overlap down");
    /* DF=1 backward copy */
    memcpy(mem+0x6000,"abcdef",6);
    cpu.eflags=FL_DF; cpu.esi=0x6005; cpu.edi=0x7005; cpu.ecx=6;
    ac4_rep_movs(&cpu,1,1);
    CHECK(!memcmp(mem+0x7000,"abcdef",6)&&cpu.esi==0x5fff&&cpu.edi==0x6fff,
          "rep movsb DF1");
    /* DF=1 pattern: edi=esi-1 replicates backward */
    mem[0x8005]='B'; cpu.eflags=FL_DF; cpu.esi=0x8005; cpu.edi=0x8004; cpu.ecx=6;
    ac4_rep_movs(&cpu,1,1);
    CHECK(!memcmp(mem+0x8000,"BBBBBB",6),"rep movsb DF1 pattern");
    /* rep stosd + DF stosb */
    cpu.eflags=0; cpu.eax=0xdeadbeef; cpu.edi=0x9000; cpu.ecx=4;
    ac4_rep_stos(&cpu,4,1);
    CHECK(mem_r32(&cpu,0x9000)==0xdeadbeef&&mem_r32(&cpu,0x900c)==0xdeadbeef&&
          cpu.edi==0x9010&&cpu.ecx==0,"rep stosd");
    cpu.eflags=FL_DF; cpu.eax='x'; cpu.edi=0xa005; cpu.ecx=6;
    ac4_rep_stos(&cpu,1,1);
    CHECK(!memcmp(mem+0xa000,"xxxxxx",6)&&cpu.edi==0x9fff,"rep stosb DF1");
    /* repne scasb strlen shape */
    memcpy(mem+0xb000,"abc\0def",8);
    cpu.eflags=0; cpu.eax=0; cpu.edi=0xb000; cpu.ecx=0xffffffffu;
    ac4_rep_scan(&cpu,1,0,2);
    CHECK(cpu.edi==0xb004&&(cpu.eflags&FL_ZF),"repne scasb finds NUL");
    /* repne scasb not found: ecx exhausts, ZF=0 */
    cpu.eflags=0; cpu.eax='z'; cpu.edi=0xb000; cpu.ecx=3;
    ac4_rep_scan(&cpu,1,0,2);
    CHECK(cpu.ecx==0&&cpu.edi==0xb003&&!(cpu.eflags&FL_ZF),"repne scasb exhaust");
    /* repe cmpsb equal / differ */
    memcpy(mem+0xc000,"sameX",5); memcpy(mem+0xc100,"sameY",5);
    cpu.eflags=0; cpu.esi=0xc000; cpu.edi=0xc100; cpu.ecx=5;
    ac4_rep_scan(&cpu,1,1,1);
    CHECK(cpu.ecx==0&&cpu.esi==0xc005&&!(cpu.eflags&FL_ZF),"repe cmpsb differ at end");
    cpu.eflags=0; cpu.esi=0xc000; cpu.edi=0xc000; cpu.ecx=4;
    ac4_rep_scan(&cpu,1,1,1);
    CHECK(cpu.ecx==0&&(cpu.eflags&FL_ZF),"repe cmpsb equal");
    /* ECX=0 scan leaves flags/pointers */
    cpu.eflags=FL_ZF|FL_CF; cpu.edi=0xc000; cpu.ecx=0;
    ac4_rep_scan(&cpu,1,0,2);
    CHECK(cpu.edi==0xc000&&cpu.eflags==(FL_ZF|FL_CF),"scan ecx0 no-op");
    /* --- env / fxsave round-trip --- */
    cpu.x87_cw=0x027f; cpu.x87_top=3; cpu.x87_sw=0x4000;
    for(int i=0;i<8;i++) cpu.st[i]=i+0.5;
    cpu.mxcsr=0x1f80;
    for(int i=0;i<8;i++) cpu.xmm[i].u[0]=0x1000+(uint32_t)i;
    ac4_fxsave(&cpu,0xd000);
    CHECK(mem_r32(&cpu,0xd000+24)==0x1f80,"fxsave mxcsr");
    CHECK(mem_r16(&cpu,0xd000+2)==((3<<11)|0x4000),"fxsave sw+top");
    cpu.x87_top=0; cpu.x87_sw=0; cpu.st[3]=99; cpu.xmm[2].u[0]=0;
    ac4_fxrstor(&cpu,0xd000);
    CHECK(cpu.x87_top==3&&cpu.x87_sw==0x4000,"fxrstor top/sw");
    CHECK(ac4_st(&cpu,0)==3.5,"fxrstor st0 = physical[3]");
    CHECK(cpu.xmm[2].u[0]==0x1002,"fxrstor xmm");
    ac4_fnstenv(&cpu,0xe000);
    CHECK((cpu.x87_cw&0x3f)==0x3f,"fnstenv masks exceptions");
    cpu.x87_cw=0x027f; cpu.x87_top=0;
    ac4_fldenv(&cpu,0xe000);
    CHECK(cpu.x87_top==3,"fldenv top");
    /* census moved */
    Ac4Crt23Stats st; ac4_crt23_stats(&st);
    CHECK(st.f80_load>0&&st.f80_unnorm>=3&&st.cvt_indef>0&&
          st.str_movs>=5&&st.str_overlap>=2&&st.str_df>=3,"crt23 census");
    printf("cpu23_test: %d checks, %d failures\n",checks,fails);
    return fails?1:0;
}
