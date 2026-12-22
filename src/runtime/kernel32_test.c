/* Host unit test for the KERNEL32 shims (phase 4B).
 * Build: clang -O1 -w -Isrc/runtime -Isrc/metal src/runtime/kernel32_test.c \
 *          src/runtime/{kernel32,imports,runtime,threads,bootshims, \
 *          d3d11trace,loader,input_state,audio_backend}.c \
 *          src/metal/{metal_backend,metal_format,astc_sidecar}.c \
 *          -o build/kernel32_test -pthread -lm
 * Phase 37 ini checks are gate-dependent: run with AC4_INI_PERSIST=1
 * and again with =0 (gate is cached per process).
 * Calls shims exactly as lifted code does: push args right-to-left, push
 * return VA, dispatch; stdcall callee-cleanup must restore esp. */
#include "kernel32.h"
#include "bootshims.h"
#include "imports.h"
#include "runtime.h"
#include "loader.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <time.h>

static Cpu cpu; static int checks, failures;
void ac4_test_thread_fn(Cpu*c){ /* stdcall param at [esp+4] */
    c->eax=mem_r32(c,c->esp+4); c->eip=mem_r32(c,c->esp); c->esp+=8; }
#define CHECK(cond,msg) do{ checks++; if(!(cond)){ failures++; \
    printf("FAIL %s:%d %s\n",__FILE__,__LINE__,msg); } }while(0)
#define RETVA 0x00c0ffeeu
static uint32_t calln(Ac4Fn fn,int nargs,const uint32_t*args){
    uint32_t esp0=cpu.esp;
    for(int i=nargs-1;i>=0;i--) ac4_push32(&cpu,args[i]);
    ac4_push32(&cpu,RETVA);
    fn(&cpu);
    CHECK(cpu.esp==esp0,"stdcall esp restored");
    CHECK(cpu.eip==RETVA,"eip = return VA");
    return cpu.eax;
}
#define CALL1(fn,a) calln(fn,1,(uint32_t[]){(uint32_t)(a)})
#define CALL2(fn,a,b) calln(fn,2,(uint32_t[]){(uint32_t)(a),(uint32_t)(b)})
#define CALL3(fn,a,b,c_) calln(fn,3,(uint32_t[]){(uint32_t)(a),(uint32_t)(b),(uint32_t)(c_)})
#define CALL4(fn,a,b,c_,d) calln(fn,4,(uint32_t[]){(uint32_t)(a),(uint32_t)(b),(uint32_t)(c_),(uint32_t)(d)})
#define CALL5(fn,a,b,c_,d,e) calln(fn,5,(uint32_t[]){(uint32_t)(a),(uint32_t)(b),(uint32_t)(c_),(uint32_t)(d),(uint32_t)(e)})
#define CALL6(fn,a,b,c_,d,e,f) calln(fn,6,(uint32_t[]){(uint32_t)(a),(uint32_t)(b),(uint32_t)(c_),(uint32_t)(d),(uint32_t)(e),(uint32_t)(f)})
#define CALL7(fn,a,b,c_,d,e,f,g) calln(fn,7,(uint32_t[]){(uint32_t)(a),(uint32_t)(b),(uint32_t)(c_),(uint32_t)(d),(uint32_t)(e),(uint32_t)(f),(uint32_t)(g)})
#define CALL0(fn) calln(fn,0,NULL)
#define CALL8(fn,a,b,c_,d,e,f,g,h) calln(fn,8,(uint32_t[]){(uint32_t)(a),(uint32_t)(b),(uint32_t)(c_),(uint32_t)(d),(uint32_t)(e),(uint32_t)(f),(uint32_t)(g),(uint32_t)(h)})
#define CALL9(fn,a,b,c_,d,e,f,g,h,i) calln(fn,9,(uint32_t[]){(uint32_t)(a),(uint32_t)(b),(uint32_t)(c_),(uint32_t)(d),(uint32_t)(e),(uint32_t)(f),(uint32_t)(g),(uint32_t)(h),(uint32_t)(i)})
#define CALL12(fn,a,b,c_,d,e,f,g,h,i,j,k,l) calln(fn,12,(uint32_t[]){(uint32_t)(a),(uint32_t)(b),(uint32_t)(c_),(uint32_t)(d),(uint32_t)(e),(uint32_t)(f),(uint32_t)(g),(uint32_t)(h),(uint32_t)(i),(uint32_t)(j),(uint32_t)(k),(uint32_t)(l)})
static int wndproc_calls; static uint32_t wndproc_last_msg;
void ac4_test_wndproc(Cpu*c){ wndproc_calls++;
    wndproc_last_msg=mem_r32(c,c->esp+8);
    c->eax=0x1234; c->eip=mem_r32(c,c->esp); c->esp+=20; }
static char enum_seen[32];
void ac4_test_enum_cb(Cpu*c){ uint32_t a=mem_r32(c,c->esp+4);
    snprintf(enum_seen,sizeof enum_seen,"%s",(char*)c->mem+a);
    c->eax=1; c->eip=mem_r32(c,c->esp); c->esp+=8; }
/* guest scratch string in the heap arena via HeapAlloc itself */
static uint32_t gstr(const char*s){
    uint32_t p=CALL3(ac4_k32_HeapAlloc,AC4_PROCESS_HEAP,0,strlen(s)+1);
    memcpy(cpu.mem+p,s,strlen(s)+1); return p;
}
static uint32_t gwstr(const char*s){
    uint32_t p=CALL3(ac4_k32_HeapAlloc,AC4_PROCESS_HEAP,0,2*(strlen(s)+1));
    for(size_t i=0;i<=strlen(s);i++) mem_w16(&cpu,p+2*(uint32_t)i,(uint8_t)s[i]);
    return p;
}
static uint32_t gbuf(uint32_t n){ return CALL3(ac4_k32_HeapAlloc,AC4_PROCESS_HEAP,8,n); }
static void rdw(uint32_t p,char*out,int cap){ int i=0;
    while(i<cap-1&&mem_r16(&cpu,p+2*(uint32_t)i)){
        out[i]=(char)mem_r16(&cpu,p+2*(uint32_t)i); i++; }
    out[i]=0; }

int main(void){
    char root[]="/tmp/ac4k32testXXXXXX";
    if(!mkdtemp(root)){ perror("mkdtemp"); return 1; }
    char game[512],save[512],path[1024];
    snprintf(game,sizeof game,"%s/game",root);
    snprintf(save,sizeof save,"%s/save",root);
    mkdir(game,0755); mkdir(save,0755);
    snprintf(path,sizeof path,"%s/DataPC_Test.forge",game);
    FILE*f=fopen(path,"wb"); fwrite("FORGEDATA-0123456789",1,20,f); fclose(f);
    snprintf(path,sizeof path,"%s/subdir",game); mkdir(path,0755);
    snprintf(path,sizeof path,"%s/subdir/inner.txt",game);
    f=fopen(path,"wb"); fwrite("inner",1,5,f); fclose(f);

    memset(&cpu,0,sizeof cpu);
    cpu.mem_size=0x80000000u;
    cpu.mem=mmap(NULL,cpu.mem_size,PROT_READ|PROT_WRITE,
                 MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    if(cpu.mem==MAP_FAILED){ perror("mmap"); return 1; }
    cpu.esp=0x7f000000u;
    ac4_teb_init(&cpu,0x7f100000u,0x7e000000u,0x7ffdf800u);
    CHECK(ac4_kernel32_init(&cpu,game,save)==0,"kernel32 init");

    /* heap */
    CHECK(CALL0(ac4_k32_GetProcessHeap)!=0,"GetProcessHeap");
    uint32_t p=CALL3(ac4_k32_HeapAlloc,AC4_PROCESS_HEAP,8,64);
    CHECK(p>=AC4_HEAP_BASE && p<AC4_HEAP_END,"HeapAlloc in arena");
    CHECK(mem_r32(&cpu,p)==0 && mem_r8(&cpu,p+63)==0,"HEAP_ZERO_MEMORY");
    memcpy(cpu.mem+p,"hello heap",11);
    CHECK(CALL3(ac4_k32_HeapSize,AC4_PROCESS_HEAP,0,p)==64,"HeapSize");
    uint32_t p2=CALL4(ac4_k32_HeapReAlloc,AC4_PROCESS_HEAP,0,p,256);
    CHECK(p2 && !memcmp(cpu.mem+p2,"hello heap",11),"HeapReAlloc copies");
    CHECK(CALL3(ac4_k32_HeapFree,AC4_PROCESS_HEAP,0,p2)==1,"HeapFree");
    CHECK(CALL3(ac4_k32_HeapFree,AC4_PROCESS_HEAP,0,p2)==0,"double free fails");
    uint32_t lp=CALL2(ac4_k32_LocalAlloc,0x40,32);
    CHECK(lp && mem_r32(&cpu,lp)==0,"LocalAlloc zero");
    CHECK(CALL1(ac4_k32_LocalFree,lp)==0,"LocalFree NULL on success");
    /* dispatch through the IAT like lifted code */
    const Ac4Import*imp=ac4_import_by_name("KERNEL32.dll","HeapAlloc");
    CHECK(imp!=NULL,"import lookup");
    uint32_t esp0=cpu.esp;
    ac4_push32(&cpu,128); ac4_push32(&cpu,8); ac4_push32(&cpu,AC4_PROCESS_HEAP);
    ac4_push32(&cpu,RETVA); ac4_call_import(&cpu,imp->iat_va);
    CHECK(cpu.eax>=AC4_HEAP_BASE && cpu.esp==esp0,"ac4_call_import HeapAlloc");
    CHECK(mem_r32(&cpu,imp->iat_va)==imp->iat_va,"IAT slot self-pointer");

    /* VirtualAlloc */
    uint32_t va=CALL4(ac4_k32_VirtualAlloc,0,0x30000,0x3000,0x04);
    CHECK(va>=AC4_VA_BASE && !(va&0xffff),"VirtualAlloc 64K aligned");
    cpu.mem[va]=0xab; cpu.mem[va+0x2ffff]=0xcd;
    uint32_t mbi=gbuf(28);
    CHECK(CALL3(ac4_k32_VirtualQuery,va+0x1234,mbi,28)==28,"VirtualQuery ret");
    CHECK(mem_r32(&cpu,mbi)==va && mem_r32(&cpu,mbi+4)==va && mem_r32(&cpu,mbi+12)==0x30000 && mem_r32(&cpu,mbi+16)==0x1000,"VirtualQuery region+alloc base");
    uint32_t oldp=gbuf(4);
    CHECK(CALL4(ac4_k32_VirtualProtect,va,0x1000,0x02,oldp)==1
          && mem_r32(&cpu,oldp)==0x04,"VirtualProtect old");
    CHECK(CALL3(ac4_k32_VirtualFree,va,0,0x8000)==1,"VirtualFree release");
    CHECK(CALL3(ac4_k32_VirtualFree,va,0,0x8000)==0,"VirtualFree double fails");
    /* round11: reserve-only then first commit reads zero;
     * recommit preserves live contents */
    uint32_t rv=CALL4(ac4_k32_VirtualAlloc,0,0x20000,0x2000,0x04);
    CHECK(rv>=AC4_VA_BASE,"VirtualAlloc reserve-only");
    cpu.mem[rv+0x1000]=0x5a; /* stale bytes in reservation */
    CHECK(CALL4(ac4_k32_VirtualAlloc,rv,0x10000,0x1000,0x04)==rv,
          "VirtualAlloc commit in reservation");
    CHECK(cpu.mem[rv+0x1000]==0,"first commit zeroed");
    cpu.mem[rv+0x1000]=0x5a;
    CHECK(CALL4(ac4_k32_VirtualAlloc,rv,0x10000,0x1000,0x04)==rv
          && cpu.mem[rv+0x1000]==0x5a,"recommit preserves");
    CHECK(CALL3(ac4_k32_VirtualFree,rv,0,0x8000)==1,"VirtualFree reserve");
    /* round11: adjacent heap frees coalesce; shrink realloc
     * stays in place; in-place-only growth fails */
    uint32_t ca=CALL3(ac4_k32_HeapAlloc,AC4_PROCESS_HEAP,0,0x10000);
    uint32_t cb=CALL3(ac4_k32_HeapAlloc,AC4_PROCESS_HEAP,0,0x10000);
    CHECK(ca&&cb&&cb>ca,"coalesce alloc pair");
    CALL3(ac4_k32_HeapFree,AC4_PROCESS_HEAP,0,ca);
    CALL3(ac4_k32_HeapFree,AC4_PROCESS_HEAP,0,cb);
    uint32_t cc=CALL3(ac4_k32_HeapAlloc,AC4_PROCESS_HEAP,0,0x1f000);
    CHECK(cc&&cc<=ca&&cc+0x1f000>cb,"coalesced block reused for large alloc");
    uint32_t cd=CALL4(ac4_k32_HeapReAlloc,AC4_PROCESS_HEAP,0,cc,0x1000);
    CHECK(cd==cc&&CALL3(ac4_k32_HeapSize,AC4_PROCESS_HEAP,0,cc)==0x1000,
          "shrink realloc in place");
    CHECK(CALL4(ac4_k32_HeapReAlloc,AC4_PROCESS_HEAP,0x10,cc,0x200000)==0,
          "in-place-only growth fails");
    CALL3(ac4_k32_HeapFree,AC4_PROCESS_HEAP,0,cc);

    /* file create/write/read/seek under save root */
    uint32_t h=CALL7(ac4_k32_CreateFileA,gstr("C:\\savegame\\slot1.sav"),
                     0xc0000000u,0,0,2,0x80,0);
    CHECK(h!=0xffffffffu,"CreateFileA create in save");
    uint32_t data=gstr("0123456789ABCDEF"), nw=gbuf(4), nr=gbuf(4);
    CHECK(CALL5(ac4_k32_WriteFile,h,data,16,nw,0)==1 && mem_r32(&cpu,nw)==16,"WriteFile");
    CHECK(CALL4(ac4_k32_SetFilePointer,h,4,0,0)==4,"SetFilePointer");
    uint32_t rbuf=gbuf(64);
    CHECK(CALL5(ac4_k32_ReadFile,h,rbuf,8,nr,0)==1 && mem_r32(&cpu,nr)==8
          && !memcmp(cpu.mem+rbuf,"456789AB",8),"ReadFile after seek");
    uint32_t high=gbuf(4);
    CHECK(CALL2(ac4_k32_GetFileSize,h,high)==16 && mem_r32(&cpu,high)==0,"GetFileSize");
    uint32_t sz64=gbuf(8);
    CHECK(CALL2(ac4_k32_GetFileSizeEx,h,sz64)==1 && mem_r64(&cpu,sz64)==16,"GetFileSizeEx");
    CHECK(CALL1(ac4_k32_GetFileType,h)==1,"GetFileType disk");
    CHECK(CALL1(ac4_k32_FlushFileBuffers,h)==1,"FlushFileBuffers");
    CHECK(CALL1(ac4_k32_CloseHandle,h)==1,"CloseHandle file");
    snprintf(path,sizeof path,"%s/savegame/slot1.sav",save);
    CHECK(access(path,F_OK)==0,"written file landed in save root");

    /* open bundle file: drive + backslashes + wrong case */
    h=CALL7(ac4_k32_CreateFileA,gstr("C:\\DATAPC_TEST.FORGE"),0x80000000u,1,0,3,0x80,0);
    CHECK(h!=0xffffffffu,"CreateFileA case-insensitive bundle open");
    CHECK(CALL5(ac4_k32_ReadFile,h,rbuf,9,nr,0)==1
          && !memcmp(cpu.mem+rbuf,"FORGEDATA",9),"bundle read");
    CALL1(ac4_k32_CloseHandle,h);
    h=CALL7(ac4_k32_CreateFileW,gwstr("subdir\\INNER.txt"),0x80000000u,1,0,3,0,0);
    CHECK(h!=0xffffffffu,"CreateFileW subdir");
    CALL1(ac4_k32_CloseHandle,h);
    h=CALL7(ac4_k32_CreateFileA,gstr("nope_missing.forge"),0x80000000u,1,0,3,0,0);
    CHECK(h==0xffffffffu && CALL0(ac4_k32_GetLastError)==2,"missing file error 2");
    CHECK(CALL1(ac4_k32_GetFileAttributesA,gstr("DataPC_Test.forge"))==0x80,"attrs file");
    CHECK(CALL1(ac4_k32_GetFileAttributesA,gstr("subdir"))==0x10,"attrs dir");
    CHECK(CALL1(ac4_k32_GetFileAttributesA,gstr("ghost"))==0xffffffffu,"attrs missing");
    /* phase 11: guest install root C:\\AC4 maps to bundle root */
    CHECK(CALL1(ac4_k32_GetFileAttributesA,gstr("C:\\AC4\\subdir"))==0x10,"attrs C:\\AC4 dir");
    CHECK(CALL1(ac4_k32_GetFileAttributesA,gstr("C:\\AC4"))==0x10,"attrs C:\\AC4 root");
    CHECK(CALL1(ac4_k32_GetFileAttributesA,gstr("C:\\AC4\\DataPC_Test.forge"))==0x80,"attrs C:\\AC4 file");

    /* find files */
    uint32_t fd=gbuf(318);
    uint32_t fh=CALL2(ac4_k32_FindFirstFileA,gstr("*.forge"),fd);
    CHECK(fh!=0xffffffffu && !strcmp((char*)cpu.mem+fd+44,"DataPC_Test.forge")
          && mem_r32(&cpu,fd+32)==20,"FindFirstFileA *.forge");
    CHECK(CALL2(ac4_k32_FindNextFileA,fh,fd)==0
          && CALL0(ac4_k32_GetLastError)==18,"FindNextFileA no more");
    CHECK(CALL1(ac4_k32_FindClose,fh)==1,"FindClose");

    /* directories + cwd + delete */
    CHECK(CALL2(ac4_k32_CreateDirectoryA,gstr("newdir"),0)==1,"CreateDirectoryA");
    CHECK(CALL1(ac4_k32_SetCurrentDirectoryA,gstr("newdir"))==1,"SetCurrentDirectoryA");
    uint32_t cwd=gbuf(260);
    uint32_t clen=CALL2(ac4_k32_GetCurrentDirectoryA,260,cwd);
    CHECK(clen==9 && !strcmp((char*)cpu.mem+cwd,"C:\\newdir"),"GetCurrentDirectoryA");
    CHECK(CALL1(ac4_k32_SetCurrentDirectoryA,gstr("C:\\"))==1,"cwd back to root");
    CHECK(CALL1(ac4_k32_DeleteFileA,gstr("savegame\\slot1.sav"))==1,"DeleteFileA save");
    CHECK(CALL1(ac4_k32_DeleteFileA,gstr("DataPC_Test.forge"))==0,"DeleteFileA bundle refused");

    /* TLS */
    uint32_t tls=CALL0(ac4_k32_TlsAlloc);
    CHECK(tls<64,"TlsAlloc");
    CHECK(CALL2(ac4_k32_TlsSetValue,tls,0xdeadbeef)==1,"TlsSetValue");
    CHECK(CALL1(ac4_k32_TlsGetValue,tls)==0xdeadbeef,"TlsGetValue");
    CHECK(mem_r32(&cpu,AC4_TLS_ARRAY_VA+4*tls)==0xdeadbeef,"TLS array slot");
    CHECK(CALL1(ac4_k32_TlsFree,tls)==1,"TlsFree");

    /* critical section recursion */
    uint32_t cs=gbuf(24);
    calln(ac4_k32_InitializeCriticalSection,1,(uint32_t[]){cs});
    calln(ac4_k32_EnterCriticalSection,1,(uint32_t[]){cs});
    calln(ac4_k32_EnterCriticalSection,1,(uint32_t[]){cs});
    CHECK(mem_r32(&cpu,cs+8)==2,"CS recursion count 2");
    CHECK(CALL1(ac4_k32_TryEnterCriticalSection,cs)==1,"TryEnter recursive");
    calln(ac4_k32_LeaveCriticalSection,1,(uint32_t[]){cs});
    calln(ac4_k32_LeaveCriticalSection,1,(uint32_t[]){cs});
    calln(ac4_k32_LeaveCriticalSection,1,(uint32_t[]){cs});
    CHECK(mem_r32(&cpu,cs+8)==0,"CS recursion back to 0");
    calln(ac4_k32_DeleteCriticalSection,1,(uint32_t[]){cs});

    /* timing monotonic */
    uint32_t q1=gbuf(8),q2=gbuf(8),qf=gbuf(8);
    CHECK(CALL1(ac4_k32_QueryPerformanceFrequency,qf)==1
          && mem_r64(&cpu,qf)==1000000,"QPF");
    uint32_t t1=CALL0(ac4_k32_GetTickCount);
    CALL1(ac4_k32_QueryPerformanceCounter,q1);
    calln(ac4_k32_Sleep,1,(uint32_t[]){5});
    CALL1(ac4_k32_QueryPerformanceCounter,q2);
    uint32_t t2=CALL0(ac4_k32_GetTickCount);
    CHECK(mem_r64(&cpu,q2)>mem_r64(&cpu,q1),"QPC monotonic");
    CHECK(t2>=t1,"GetTickCount monotonic");
    uint32_t ft=gbuf(8); calln(ac4_k32_GetSystemTimeAsFileTime,1,(uint32_t[]){ft});
    CHECK(mem_r64(&cpu,ft)>130000000000000000ull,"FILETIME sane");

    /* module / proc address */
    uint32_t k32=CALL1(ac4_k32_GetModuleHandleA,gstr("KERNEL32.dll"));
    CHECK(k32!=0,"GetModuleHandleA kernel32");
    CHECK(CALL1(ac4_k32_GetModuleHandleA,0)==0x400000,"GetModuleHandleA NULL=image");
    uint32_t proc=CALL2(ac4_k32_GetProcAddress,k32,gstr("HeapAlloc"));
    CHECK(proc==imp->iat_va,"GetProcAddress returns IAT VA");
    /* call through it indirectly, as guest code would */
    esp0=cpu.esp;
    ac4_push32(&cpu,32); ac4_push32(&cpu,8); ac4_push32(&cpu,AC4_PROCESS_HEAP);
    ac4_push32(&cpu,RETVA); ac4_call_indirect(&cpu,proc);
    CHECK(cpu.eax>=AC4_HEAP_BASE && cpu.esp==esp0,"indirect call via GetProcAddress");
    CHECK(CALL2(ac4_k32_GetProcAddress,k32,gstr("NoSuchFn"))==0
          && CALL0(ac4_k32_GetLastError)==127,"GetProcAddress missing 127");
    uint32_t mfn=gbuf(260);
    CHECK(CALL3(ac4_k32_GetModuleFileNameA,0,mfn,260)==18
          && !strcmp((char*)cpu.mem+mfn,"C:\\AC4\\AC4BFSP.exe"),"GetModuleFileNameA");

    /* string conversion + lstrlen */
    uint32_t u8=gstr("AC4 \xc3\xa9"), wbuf=gbuf(64), abuf=gbuf(64);
    uint32_t wn=calln(ac4_k32_MultiByteToWideChar,6,
                      (uint32_t[]){65001,0,u8,0xffffffffu,wbuf,32});
    CHECK(wn==6 && mem_r16(&cpu,wbuf+8)==0xe9,"MultiByteToWideChar utf8");
    uint32_t an=calln(ac4_k32_WideCharToMultiByte,8,
                      (uint32_t[]){65001,0,wbuf,0xffffffffu,abuf,64,0,0});
    CHECK(an==7 && !memcmp(cpu.mem+abuf,"AC4 \xc3\xa9",7),"WideCharToMultiByte utf8");
    CHECK(CALL1(ac4_k32_lstrlenA,gstr("hello"))==5,"lstrlenA");
    CHECK(CALL1(ac4_k32_lstrlenW,gwstr("hello"))==5,"lstrlenW");

    /* interlocked + misc */
    uint32_t ctr=gbuf(4);
    CHECK(CALL1(ac4_k32_InterlockedIncrement,ctr)==1,"InterlockedIncrement");
    CHECK(CALL1(ac4_k32_InterlockedIncrement,ctr)==2,"InterlockedIncrement 2");
    CHECK(CALL2(ac4_k32_InterlockedExchangeAdd,ctr,10)==2
          && mem_r32(&cpu,ctr)==12,"InterlockedExchangeAdd");
    CHECK(CALL2(ac4_k32_InterlockedExchange,ctr,7)==12,"InterlockedExchange");
    CHECK(CALL1(ac4_k32_InterlockedDecrement,ctr)==6,"InterlockedDecrement");
    CHECK(CALL0(ac4_k32_IsDebuggerPresent)==0,"IsDebuggerPresent");
    CHECK((CALL0(ac4_k32_GetVersion)&0xff)==10,"GetVersion major 10");
    uint32_t ver=gbuf(148); mem_w32(&cpu,ver,148);
    CHECK(CALL1(ac4_k32_GetVersionExA,ver)==1 && mem_r32(&cpu,ver+4)==10,"GetVersionExA");
    uint32_t si=gbuf(36); calln(ac4_k32_GetSystemInfo,1,(uint32_t[]){si});
    CHECK(mem_r32(&cpu,si+4)==4096 && mem_r32(&cpu,si+20)==6,"GetSystemInfo");
    calln(ac4_k32_SetLastError,1,(uint32_t[]){1234});
    CHECK(CALL0(ac4_k32_GetLastError)==1234,"Set/GetLastError via TEB");
    calln(ac4_k32_OutputDebugStringA,1,(uint32_t[]){gstr("test debug line")});
    CHECK(CALL0(ac4_k32_GetCurrentThreadId)!=0,"GetCurrentThreadId");
    CHECK(CALL0(ac4_k32_GetCurrentProcessId)!=0,"GetCurrentProcessId");
    CHECK(CALL0(ac4_k32_GetCurrentProcess)==0xffffffffu,"GetCurrentProcess pseudo");

    /* real guest thread (phase 5) + event */
    extern void ac4_test_thread_fn(Cpu*);
    static const Ac4FnEntry tf[]={{0x401000u,ac4_test_thread_fn}};
    ac4_register_fns(tf,1);
    uint32_t tidp=gbuf(4);
    uint32_t th=CALL6(ac4_k32_CreateThread,0,0,0x401000,0x1234,0,tidp);
    CHECK(th!=0 && mem_r32(&cpu,tidp)!=0,"CreateThread handle+tid");
    CHECK(CALL2(ac4_k32_WaitForSingleObject,th,0xffffffffu)==0,"Wait real thread");
    uint32_t codep=gbuf(4);
    CALL2(ac4_k32_GetExitCodeThread,th,codep);
    CHECK(mem_r32(&cpu,codep)==0x1234,"thread exit code = param");
    CHECK(CALL1(ac4_k32_CloseHandle,th)==1,"CloseHandle thread");
    uint32_t ev=CALL4(ac4_k32_CreateEventA,0,0,0,0);
    CHECK(CALL2(ac4_k32_WaitForSingleObject,ev,0)==0x102,"event unsignaled timeout");
    CHECK(CALL1(ac4_k32_SetEvent,ev)==1,"SetEvent");
    CHECK(CALL2(ac4_k32_WaitForSingleObject,ev,0)==0,"event signaled");
    CHECK(CALL2(ac4_k32_WaitForSingleObject,ev,0)==0x102,"auto-reset consumed");
    CALL1(ac4_k32_CloseHandle,ev);
    /* round11 condvar waits: finite timeout honoured (not a
     * 1ms-poll busy return, not a hang), WFMO any/all */
    { uint32_t ev2=CALL4(ac4_k32_CreateEventA,0,1,0,0);
      struct timespec ts0,ts1; clock_gettime(CLOCK_MONOTONIC,&ts0);
      CHECK(CALL2(ac4_k32_WaitForSingleObject,ev2,60)==0x102,
            "condvar wait timeout");
      clock_gettime(CLOCK_MONOTONIC,&ts1);
      long ms=(ts1.tv_sec-ts0.tv_sec)*1000
             +(ts1.tv_nsec-ts0.tv_nsec)/1000000;
      CHECK(ms>=40&&ms<5000,"condvar timeout duration sane");
      uint32_t arr=gbuf(8); mem_w32(&cpu,arr,ev2); mem_w32(&cpu,arr+4,ev2);
      CHECK(CALL4(ac4_k32_WaitForMultipleObjects,2,arr,0,0)==0x102,
            "WFMO any timeout");
      CALL1(ac4_k32_SetEvent,ev2);
      CHECK(CALL4(ac4_k32_WaitForMultipleObjects,2,arr,1,0)==0,
            "WFMO all signaled");
      CALL1(ac4_k32_CloseHandle,ev2); }

    /* phase 37 ini persistence (AC4_INI_PERSIST gate, cached per
     * process: run this binary once with =1 and once with =0/unset).
     * Unset expectation mirrors AC4_INI_PERSIST_DEFAULT in kernel32.c. */
    { const char*ie=getenv("AC4_INI_PERSIST");
      int ini_on=ie?(ie[0]&&ie[0]!='0'):1; /* = AC4_INI_PERSIST_DEFAULT */
      /* bundle seed at the guest path's rel location (copy-on-write) */
      snprintf(path,sizeof path,"%s/save",game); mkdir(path,0755);
      snprintf(path,sizeof path,"%s/save/Assassin's Creed IV Black Flag",game);
      mkdir(path,0755);
      snprintf(path,sizeof path,
          "%s/save/Assassin's Creed IV Black Flag/Assassin4.ini",game);
      f=fopen(path,"wb");
      fputs("; keepme\r\n[Graphics_DX11]\r\nDisplayWidth=800\r\n"
            "CustomKey = \"quoted val\"\r\n[Other]\r\nFoo=bar\r\n",f);
      fclose(f);
      uint32_t ini=gwstr("C:\\AC4\\save\\Assassin's Creed IV Black Flag\\Assassin4.ini");
      uint32_t sec=gwstr("Graphics_DX11"), dbuf=gbuf(512); char got[512];
      uint32_t r=CALL6(ac4_k32_GetPrivateProfileStringW,sec,
                       gwstr("DisplayWidth"),gwstr("1920"),dbuf,256,ini);
      rdw(dbuf,got,sizeof got);
      CHECK(!strcmp(got,ini_on?"800":"1920")&&r==strlen(got),
            "ini GetString bundle-seed vs stub default");
      CHECK(CALL4(ac4_k32_GetPrivateProfileIntW,sec,gwstr("DisplayWidth"),
                  1920,ini)==(ini_on?800u:1920u),"ini GetInt");
      /* round4 guest Low: AC4_FX_QUALITY=0 (cached per process,
       * run binary with it set and unset) forces quality keys
       * to 0, display keys exact prior. */
      const char*fx=getenv("AC4_FX_QUALITY");
      const char*gl=getenv("AC4_GUEST_LOW");
      int low=fx&&fx[0]=='0'&&!fx[1]&&!(gl&&gl[0]=='0');
      {
        CHECK(CALL4(ac4_k32_GetPrivateProfileIntW,sec,
                    gwstr("ShadowQuality"),2,ini)==(low?0u:2u),
              "guest-low ShadowQuality");
        CHECK(CALL4(ac4_k32_GetPrivateProfileIntW,sec,
                    gwstr("SSAO"),1,ini)==(low?0u:1u),
              "guest-low SSAO");
        CHECK(CALL4(ac4_k32_GetPrivateProfileIntW,sec,
                    gwstr("VSync"),1,ini)==1u,
              "guest-low VSync untouched");
        /* round5: string read agrees; quality write while
         * guest-Low suppressed (ini keeps pre-Low value, so
         * raising fx preset + relaunch restores it). */
        CALL6(ac4_k32_GetPrivateProfileStringW,sec,
              gwstr("ShadowQuality"),gwstr("2"),dbuf,256,ini);
        rdw(dbuf,got,sizeof got);
        CHECK(!strcmp(got,low?"0":"2"),
              "guest-low GetString ShadowQuality");
        CHECK(CALL4(ac4_k32_WritePrivateProfileStringW,sec,
                    gwstr("ShadowQuality"),gwstr("7"),ini)==1,
              "guest-low write returns success");
        CHECK(CALL4(ac4_k32_GetPrivateProfileIntW,sec,
                    gwstr("ShadowQuality"),2,ini)
              ==(low?0u:(ini_on?7u:2u)),
              "guest-low write suppressed vs persisted");
        /* round16 per-knob counters: ShadowQuality idx3 read
         * via IntW+StringW+IntW, SSAO idx7 once, Env idx1
         * never in this test; total = sum of per-key. */
        { Ac4IoStats gio; ac4_k32_io_stats(&gio);
          uint64_t sum=0; for(int k=0;k<10;k++)
              sum+=gio.guest_low_key_reads[k];
          CHECK(!low||(gio.guest_low_key_reads[3]>=3&&
              gio.guest_low_key_reads[7]>=1&&
              gio.guest_low_key_reads[1]==0&&
              sum==gio.guest_low_reads),
              "guest-low per-key counters sum to total"); } }
      CALL6(ac4_k32_GetPrivateProfileStringW,sec,gwstr("CustomKey"),
            gwstr("none"),dbuf,256,ini);
      rdw(dbuf,got,sizeof got);
      CHECK(!strcmp(got,ini_on?"quoted val":"none"),
            "ini quoted value stripped");
      CHECK(CALL4(ac4_k32_WritePrivateProfileStringW,sec,
                  gwstr("DisplayWidth"),gwstr("2560"),ini)==1,"ini Write");
      snprintf(path,sizeof path,
          "%s/save/Assassin's Creed IV Black Flag/Assassin4.ini",save);
      CHECK((access(path,F_OK)==0)==ini_on,
            "ini file in save root only when gate on");
      CALL6(ac4_k32_GetPrivateProfileStringW,gwstr("graphics_dx11"),
            gwstr("displaywidth"),gwstr("1920"),dbuf,256,ini);
      rdw(dbuf,got,sizeof got);
      CHECK(!strcmp(got,ini_on?"2560":"1920"),
            "ini write read back case-insensitive");
      if(ini_on){
        CHECK(CALL4(ac4_k32_WritePrivateProfileStringW,sec,gwstr("VSync"),
                    gwstr("1"),ini)==1,"ini Write new key in section");
        CHECK(CALL4(ac4_k32_WritePrivateProfileStringW,gwstr("Audio"),
                    gwstr("Volume"),gwstr("7"),ini)==1,"ini Write new section");
        CHECK(CALL4(ac4_k32_WritePrivateProfileStringW,sec,gwstr("Offset"),
                    gwstr("-5"),ini)==1,"ini Write negative");
        CHECK(CALL4(ac4_k32_GetPrivateProfileIntW,sec,gwstr("Offset"),0,ini)
              ==0xfffffffbu,"ini GetInt negative");
        CHECK(CALL4(ac4_k32_GetPrivateProfileIntW,sec,gwstr("Missing"),42,ini)
              ==42,"ini GetInt missing default");
        CHECK(CALL4(ac4_k32_GetPrivateProfileIntW,gwstr("Other"),
                    gwstr("Foo"),42,ini)==42,"ini GetInt unparsable default");
        /* preserved seed lines + new content, replaced value gone */
        f=fopen(path,"rb"); char content[4096];
        size_t cn=fread(content,1,sizeof content-1,f); fclose(f);
        content[cn]=0;
        CHECK(strstr(content,"; keepme")&&strstr(content,"Foo=bar")
              &&strstr(content,"DisplayWidth=2560")
              &&!strstr(content,"DisplayWidth=800")
              &&strstr(content,"VSync=1")&&strstr(content,"[Audio]")
              &&strstr(content,"Volume=7"),"ini file content preserved+updated");
        /* section names + key names (double-null lists) */
        r=CALL3(ac4_k32_GetPrivateProfileSectionNamesW,dbuf,256,ini);
        rdw(dbuf,got,sizeof got);
        CHECK(r>0&&!strcmp(got,"Graphics_DX11"),"ini SectionNames first");
        int saw_audio=0; uint32_t p=dbuf;
        while(mem_r16(&cpu,p)){ rdw(p,got,sizeof got);
            if(!strcmp(got,"Audio")) saw_audio=1;
            p+=2*((uint32_t)strlen(got)+1); }
        CHECK(saw_audio,"ini SectionNames contains Audio");
        r=CALL6(ac4_k32_GetPrivateProfileStringW,sec,0,gwstr(""),dbuf,256,ini);
        rdw(dbuf,got,sizeof got);
        CHECK(r>0&&!strcmp(got,"DisplayWidth"),"ini key-names list");
        /* truncation: cap 4 for "2560" -> ret 3, "256" */
        r=CALL6(ac4_k32_GetPrivateProfileStringW,sec,gwstr("DisplayWidth"),
                gwstr("1920"),dbuf,4,ini);
        rdw(dbuf,got,sizeof got);
        CHECK(r==3&&!strcmp(got,"256"),"ini GetString truncation");
        /* delete key, then delete section */
        CHECK(CALL4(ac4_k32_WritePrivateProfileStringW,sec,gwstr("VSync"),
                    0,ini)==1,"ini delete key");
        CALL6(ac4_k32_GetPrivateProfileStringW,sec,gwstr("VSync"),
              gwstr("gone"),dbuf,256,ini);
        rdw(dbuf,got,sizeof got);
        CHECK(!strcmp(got,"gone"),"ini deleted key reads default");
        CHECK(CALL4(ac4_k32_WritePrivateProfileStringW,gwstr("Other"),0,0,ini)
              ==1,"ini delete section");
        CALL6(ac4_k32_GetPrivateProfileStringW,gwstr("Other"),gwstr("Foo"),
              gwstr("gone"),dbuf,256,ini);
        rdw(dbuf,got,sizeof got);
        CHECK(!strcmp(got,"gone"),"ini deleted section reads default");
        /* Round6: Graphics_DX11 section delete at fx0 must be
         * suppressed (display values preserved); otherwise the
         * exact prior delete semantics apply. */
        CHECK(CALL4(ac4_k32_WritePrivateProfileStringW,sec,0,0,ini)
              ==1,"ini delete Graphics_DX11 section returns success");
        CALL6(ac4_k32_GetPrivateProfileStringW,sec,
              gwstr("DisplayWidth"),gwstr("1920"),dbuf,256,ini);
        rdw(dbuf,got,sizeof got);
        CHECK(!strcmp(got,low?"2560":"1920"),
              "guest-low section delete suppressed vs deleted");
      } else {
        r=CALL3(ac4_k32_GetPrivateProfileSectionNamesW,dbuf,256,ini);
        CHECK(r==0&&mem_r16(&cpu,dbuf)==0,"ini SectionNames stub empty");
      }
    }

    /* Round15 merged FindFirst + DLC/audio census + save helper. */
    { /* save-side forge + game forge both listed; save shadow dedup */
      snprintf(path,sizeof path,"%s/SaveOnly.forge",save);
      f=fopen(path,"wb"); fwrite("SAVE",1,4,f); fclose(f);
      snprintf(path,sizeof path,"%s/DataPC_Test.forge",save);
      f=fopen(path,"wb"); fwrite("SHADOW12345",1,11,f); fclose(f);
      snprintf(path,sizeof path,"%s/dlc_1",game); mkdir(path,0755);
      snprintf(path,sizeof path,"%s/dlc_1/DataPC_1_dlc.forge",game);
      f=fopen(path,"wb"); fwrite("DLC",1,3,f); fclose(f);
      snprintf(path,sizeof path,"%s/sounddata",game); mkdir(path,0755);
      snprintf(path,sizeof path,"%s/sounddata/sounds_sfx.pck",game);
      f=fopen(path,"wb"); fwrite("PCKDATA",1,7,f); fclose(f);
      int seen_game=0,seen_save=0,seen_shadow=0;
      fh=CALL2(ac4_k32_FindFirstFileA,gstr("*.forge"),fd);
      CHECK(fh!=0xffffffffu,"round15 merged find first");
      for(int guard=0;guard<16;guard++){
          const char*nm=(char*)cpu.mem+fd+44;
          if(!strcmp(nm,"SaveOnly.forge")) seen_save=1;
          if(!strcmp(nm,"DataPC_Test.forge")){
              seen_game++; if(mem_r32(&cpu,fd+32)==11) seen_shadow=1; }
          if(CALL2(ac4_k32_FindNextFileA,fh,fd)!=1) break; }
      CHECK(seen_save&&seen_game==1&&seen_shadow,
            "round15 merged save+game, dedup shadow wins");
      CALL1(ac4_k32_FindClose,fh);
      /* dlc_* dirs enumerable; dlc_1\\*.forge works;
       * wildcard directory rejected like Win32 */
      fh=CALL2(ac4_k32_FindFirstFileA,gstr("dlc_*"),fd);
      CHECK(fh!=0xffffffffu&&!strcmp((char*)cpu.mem+fd+44,"dlc_1")
            &&mem_r32(&cpu,fd)==0x10,"round15 find dlc_* dir");
      CALL1(ac4_k32_FindClose,fh);
      fh=CALL2(ac4_k32_FindFirstFileA,gstr("dlc_1\\*.forge"),fd);
      CHECK(fh!=0xffffffffu
            &&!strcmp((char*)cpu.mem+fd+44,"DataPC_1_dlc.forge"),
            "round15 find dlc_1 forge");
      CALL1(ac4_k32_FindClose,fh);
      fh=CALL2(ac4_k32_FindFirstFileA,gstr("dlc_*\\*.forge"),fd);
      CHECK(fh==0xffffffffu&&CALL0(ac4_k32_GetLastError)==3,
            "round15 wildcard dir PATH_NOT_FOUND");
      /* pck + dlc open/read census */
      h=CALL7(ac4_k32_CreateFileA,gstr("sounddata\\sounds_sfx.pck"),
              0x80000000u,1,0,3,0x80,0);
      CHECK(h!=0xffffffffu,"round15 pck open");
      CHECK(CALL5(ac4_k32_ReadFile,h,rbuf,7,nr,0)==1,"round15 pck read");
      CALL1(ac4_k32_CloseHandle,h);
      h=CALL7(ac4_k32_CreateFileA,gstr("dlc_1\\DataPC_1_dlc.forge"),
              0x80000000u,1,0,3,0x80,0);
      CHECK(h!=0xffffffffu,"round15 dlc forge open");
      CHECK(CALL5(ac4_k32_ReadFile,h,rbuf,3,nr,0)==1,"round15 dlc read");
      CALL1(ac4_k32_CloseHandle,h);
      h=CALL7(ac4_k32_CreateFileA,gstr("sounddata\\missing.pck"),
              0x80000000u,1,0,3,0x80,0);
      CHECK(h==0xffffffffu,"round15 missing pck fails");
      Ac4IoStats io15; ac4_k32_io_stats(&io15);
      CHECK(io15.pck_opens>=1&&io15.pck_open_fails>=1
            &&io15.pck_read_bytes>=7,"round15 pck census");
      CHECK(io15.dlc_opens>=1&&io15.dlc_read_bytes>=3,
            "round15 dlc census");
      CHECK(io15.sound_opens>=1&&io15.find_wild_dir_rejected>=1
            &&io15.find_save_entries>=1&&io15.find_deduped>=1,
            "round15 find/sound census");
      /* offline profile append/read, traversal rejected */
      CHECK(ac4_k32_save_append("uplay_offline.txt","ACH_EARN x\n")==1,
            "round15 save append");
      CHECK(ac4_k32_save_append("uplay_offline.txt","SAVE_WRITE y\n")==1,
            "round15 save append 2");
      char prof[256]; int pn=ac4_k32_save_read("uplay_offline.txt",prof,sizeof prof);
      CHECK(pn>0&&strstr(prof,"ACH_EARN")&&strstr(prof,"SAVE_WRITE"),
            "round15 save read back");
      CHECK(ac4_k32_save_append("../escape.txt","x")==0,
            "round15 save traversal rejected");
      CHECK(ac4_k32_save_read("nope.txt",prof,sizeof prof)==-1,
            "round15 save read missing"); }

    /* Round6 load_ms split counters moved. */
    { Ac4IoStats io; ac4_k32_io_stats(&io);
      CHECK(io.open_calls>0&&io.read_bytes>=9&&io.write_bytes>=16,
            "io stats open/read/write counted");
      CHECK(io.forge_read_bytes>=9,"io stats forge reads split");
      CHECK(io.save_write_bytes>=16,"io stats save writes split");
      CHECK(io.flush_calls>=1,"io stats flush counted"); }
    /* ---- Round22 Win32 deep ---- */
    { /* VirtualAlloc per-page commit */
      uint32_t rv2=CALL4(ac4_k32_VirtualAlloc,0,0x30000,0x2000,0x04);
      CHECK(rv2>=AC4_VA_BASE,"r22 reserve");
      cpu.mem[rv2+0x1000]=0x5a; cpu.mem[rv2+0x2000]=0x6b;
      CHECK(CALL4(ac4_k32_VirtualAlloc,rv2,0x1000,0x1000,0x04)==rv2,
            "r22 commit page0");
      CHECK(CALL3(ac4_k32_VirtualQuery,rv2+0x1000,mbi,28)==28
            &&mem_r32(&cpu,mbi+16)==0x2000
            &&mem_r32(&cpu,mbi+20)==0x01,"r22 query reserved page");
      CHECK(CALL4(ac4_k32_VirtualAlloc,rv2+0x1000,0x1000,0x1000,0x04)
            ==rv2+0x1000&&cpu.mem[rv2+0x1000]==0,
            "r22 second-range first commit zeroed");
      cpu.mem[rv2+0x1000]=0x77;
      CHECK(CALL4(ac4_k32_VirtualAlloc,rv2+0x1000,0x1000,0x1000,0x04)
            &&cpu.mem[rv2+0x1000]==0x77,"r22 recommit preserves");
      CHECK(CALL4(ac4_k32_VirtualAlloc,rv2+0x20000,0x20000,0x1000,0x04)==0,
            "r22 commit escaping reservation fails");
      CHECK(CALL4(ac4_k32_VirtualAlloc,0,0x1000,0,0x04)==0,
            "r22 invalid type fails");
      CHECK(CALL4(ac4_k32_VirtualAlloc,0,0x1000,0x3000,0x03)==0,
            "r22 invalid protect fails");
      CHECK(CALL3(ac4_k32_VirtualFree,rv2+0x1000,0x1000,0x4000)==1
            &&cpu.mem[rv2+0x1000]==0,"r22 decommit zeroes range");
      CHECK(CALL3(ac4_k32_VirtualQuery,rv2,mbi,28)==28
            &&mem_r32(&cpu,mbi)==rv2&&mem_r32(&cpu,mbi+12)==0x1000,
            "r22 query commit region size");
      CHECK(CALL4(ac4_k32_VirtualProtect,rv2,0x1000,0x03,oldp)==0,
            "r22 VirtualProtect invalid prot");
      CALL3(ac4_k32_VirtualFree,rv2,0,0x8000);
      /* QPC/tick/timeGetTime one epoch */
      uint32_t qq=gbuf(8); CALL1(ac4_k32_QueryPerformanceCounter,qq);
      uint32_t tk=CALL0(ac4_k32_GetTickCount);
      uint32_t tt=CALL0(ac4_boot_timeGetTime);
      CHECK(mem_r64(&cpu,qq)/1000+2000>=tk
            &&tk+2000>=mem_r64(&cpu,qq)/1000,"r22 QPC/tick epoch");
      CHECK(tt+2000>=tk&&tk+2000>=tt,"r22 timeGetTime epoch");
      /* FILETIME ms roundtrip + validation */
      uint32_t st=gbuf(16),ft2=gbuf(8);
      uint16_t sv[8]={2026,12,2,22,1,2,3,456};
      for(int i=0;i<8;i++) mem_w16(&cpu,st+2*i,sv[i]);
      CHECK(CALL2(ac4_k32_SystemTimeToFileTime,st,ft2)==1
            &&mem_r64(&cpu,ft2)%10000000==4560000,"r22 systime ms kept");
      uint32_t st2=gbuf(16);
      CHECK(CALL2(ac4_k32_FileTimeToSystemTime,ft2,st2)==1
            &&mem_r16(&cpu,st2+14)==456,"r22 filetime ms roundtrip");
      mem_w16(&cpu,st+2,13);
      CHECK(CALL2(ac4_k32_SystemTimeToFileTime,st,ft2)==0,
            "r22 invalid month fails");
      /* locale */
      uint32_t lb=gbuf(128);
      CHECK(CALL4(ac4_k32_GetLocaleInfoA,0x409,0x14,lb,128)==2
            &&!strcmp((char*)cpu.mem+lb,"$"),"r22 SCURRENCY");
      CALL4(ac4_k32_GetLocaleInfoA,0x409,0x2a,lb,128);
      CHECK(!strcmp((char*)cpu.mem+lb,"Monday"),"r22 SDAYNAME1 Monday");
      CALL4(ac4_k32_GetLocaleInfoA,0x409,0x59,lb,128);
      CHECK(!strcmp((char*)cpu.mem+lb,"en"),"r22 SISO639");
      CHECK(CALL4(ac4_k32_GetLocaleInfoA,0x409,0x7777,lb,128)==0,
            "r22 locale unknown type fails");
      CHECK(CALL4(ac4_k32_GetLocaleInfoA,0x40c,0x14,lb,128)==0,
            "r22 locale bad lcid fails");
      CHECK(CALL4(ac4_k32_GetLocaleInfoW,0x409,
                  0x20000000u|0x11,lb,64)==2&&mem_r32(&cpu,lb)==2,
            "r22 RETURN_NUMBER");
      CHECK(CALL2(ac4_k32_IsValidLocale,0x409,1)==1
            &&CALL2(ac4_k32_IsValidLocale,0x9999,1)==0,
            "r22 IsValidLocale");
      static const Ac4FnEntry ef[]={{0x402000u,ac4_test_enum_cb}};
      ac4_register_fns(ef,1);
      CHECK(CALL2(ac4_k32_EnumSystemLocalesA,0x402000,1)==1
            &&!strcmp(enum_seen,"00000409"),"r22 EnumLocales LCID string");
      /* codepages */
      uint32_t cpinfo=gbuf(20);
      CHECK(CALL2(ac4_k32_GetCPInfo,65001,cpinfo)==1
            &&mem_r32(&cpu,cpinfo)==4,"r22 GetCPInfo UTF8 max 4");
      uint32_t b93=gbuf(4); cpu.mem[b93]=0x93; cpu.mem[b93+1]=0;
      CHECK(calln(ac4_k32_MultiByteToWideChar,6,
            (uint32_t[]){1252,0,b93,1,wbuf,32})==1
            &&mem_r16(&cpu,wbuf)==0x201c,"r22 cp1252 quote decode");
      mem_w16(&cpu,wbuf,0xe9); mem_w16(&cpu,wbuf+2,0);
      CHECK(calln(ac4_k32_WideCharToMultiByte,8,
            (uint32_t[]){1252,0,wbuf,1,abuf,64,0,0})==1
            &&cpu.mem[abuf]==0xe9,"r22 cp1252 encode 1 byte");
      cpu.mem[b93]=0xff; cpu.mem[b93+1]=0;
      CHECK(calln(ac4_k32_MultiByteToWideChar,6,
            (uint32_t[]){65001,8,b93,1,wbuf,32})==0,
            "r22 MB_ERR_INVALID_CHARS");
      mem_w16(&cpu,wbuf,0xd800);
      CHECK(calln(ac4_k32_WideCharToMultiByte,8,
            (uint32_t[]){65001,0x80,wbuf,1,abuf,64,0,0})==0,
            "r22 WC_ERR_INVALID_CHARS");
      /* file paths */
      CHECK(CALL1(ac4_k32_GetFileAttributesA,gstr("ghostdir\\x.forge"))
            ==0xffffffffu&&CALL0(ac4_k32_GetLastError)==3,
            "r22 attrs PATH_NOT_FOUND");
      CHECK(CALL1(ac4_k32_GetFileAttributesA,gstr("ghost.forge"))
            ==0xffffffffu&&CALL0(ac4_k32_GetLastError)==2,
            "r22 attrs FILE_NOT_FOUND");
      h=CALL7(ac4_k32_CreateFileA,gstr("DataPC_Test.forge."),
              0x80000000u,1,0,3,0x80,0);
      CHECK(h!=0xffffffffu,"r22 trailing dot path");
      if(h!=0xffffffffu) CALL1(ac4_k32_CloseHandle,h);
      h=CALL7(ac4_k32_CreateFileA,gstr("NUL"),0xc0000000u,1,0,3,0x80,0);
      CHECK(h!=0xffffffffu,"r22 NUL device");
      if(h!=0xffffffffu){ CHECK(CALL5(ac4_k32_WriteFile,h,data,4,nw,0)==1,
              "r22 NUL write"); CALL1(ac4_k32_CloseHandle,h); }
      CHECK(CALL3(ac4_k32_CopyFileA,gstr("DataPC_Test.forge"),
                  gstr("DataPC_Test.forge"),1)==0,
            "r22 CopyFile failIfExists");
      h=CALL7(ac4_k32_CreateFileA,gstr("move_src.txt"),
              0xc0000000u,0,0,2,0x80,0);
      CALL5(ac4_k32_WriteFile,h,data,4,nw,0); CALL1(ac4_k32_CloseHandle,h);
      CHECK(CALL2(ac4_k32_MoveFileA,gstr("move_src.txt"),
                  gstr("move_dst.txt"))==1,"r22 MoveFile");
      CHECK(CALL1(ac4_k32_GetFileAttributesA,gstr("move_src.txt"))
            ==0xffffffffu,"r22 MoveFile source gone");
      CHECK(CALL2(ac4_k32_MoveFileA,gstr("move_dst.txt"),
                  gstr("move_dst.txt"))==0,"r22 MoveFile dest exists");
      h=CALL7(ac4_k32_CreateFileA,gstr("noextfile"),
              0xc0000000u,0,0,2,0x80,0);
      CALL1(ac4_k32_CloseHandle,h);
      int saw_noext=0;
      fh=CALL2(ac4_k32_FindFirstFileA,gstr("*.*"),fd);
      CHECK(fh!=0xffffffffu&&mem_r64(&cpu,fd+20)>130000000000000000ull,
            "r22 find timestamps real");
      for(int guard=0;guard<32;guard++){
          if(!strcmp((char*)cpu.mem+fd+44,"noextfile")) saw_noext=1;
          if(CALL2(ac4_k32_FindNextFileA,fh,fd)!=1) break; }
      CHECK(saw_noext,"r22 DOS *.* matches extensionless");
      CALL1(ac4_k32_FindClose,fh);
      uint32_t fp=gbuf(260),fpart=gbuf(4);
      uint32_t fl=CALL4(ac4_k32_GetFullPathNameA,
                        gstr("subdir\\..\\DataPC_Test.forge"),260,fp,fpart);
      CHECK(fl>0&&strstr((char*)cpu.mem+fp,"DataPC_Test.forge")
            &&!strstr((char*)cpu.mem+fp,".."),"r22 fullpath dotdot");
      uint32_t tp=gbuf(64);
      CHECK(CALL2(ac4_k32_GetTempPathA,4,tp)==13,
            "r22 temp path required size");
      /* USER32 */
      static const Ac4FnEntry wf[]={{0x403000u,ac4_test_wndproc}};
      ac4_register_fns(wf,1);
      uint32_t wc=gbuf(48); memset(cpu.mem+wc,0,48);
      mem_w32(&cpu,wc,48); mem_w32(&cpu,wc+8,0x403000);
      mem_w32(&cpu,wc+40,gstr("AC4Main22"));
      CHECK(CALL1(ac4_boot_RegisterClassExA,wc)!=0,"r22 RegisterClassEx");
      CHECK(CALL1(ac4_boot_RegisterClassExA,wc)==0,
            "r22 duplicate class fails");
      uint32_t hwnd=CALL12(ac4_boot_CreateWindowExA,0,gstr("AC4Main22"),
          gstr("t"),0x10cf0000u,0,0,1280,720,0,0,0x400000,0);
      CHECK(hwnd==0x10001u,"r22 main hwnd");
      uint32_t hwnd2=CALL12(ac4_boot_CreateWindowExA,0,gstr("STATIC"),
          gstr("s"),0x50000000u,0,0,10,10,hwnd,0,0,0);
      CHECK(hwnd2&&hwnd2!=hwnd,"r22 second window distinct");
      CHECK(CALL1(ac4_boot_IsWindow,0x10002)==1,"r22 desktop IsWindow");
      CHECK(CALL3(ac4_boot_SetWindowLongW,hwnd,-21,0xbeef)==0
            &&CALL2(ac4_boot_GetWindowLongW,hwnd,-21)==0xbeef,
            "r22 userdata roundtrip");
      CHECK(CALL2(ac4_boot_GetWindowLongW,hwnd,-16)==0x10cf0000u,
            "r22 style stored");
      uint32_t msgb=gbuf(28);
      CHECK(CALL4(ac4_boot_PostMessageA,hwnd,0x400,11,22)==1,
            "r22 PostMessage");
      CHECK(CALL4(ac4_boot_PostMessageA,0x99999,0x400,0,0)==0,
            "r22 PostMessage bad hwnd");
      CHECK(CALL5(ac4_boot_PeekMessageA,msgb,0,0x400,0x400,1)==1
            &&mem_r32(&cpu,msgb+8)==11,
            "r22 Peek filtered finds later msg");
      int before=wndproc_calls;
      mem_w32(&cpu,msgb,0); mem_w32(&cpu,msgb+4,0x12);
      CHECK(CALL1(ac4_boot_DispatchMessageA,msgb)==0
            &&wndproc_calls==before,"r22 WM_QUIT not dispatched");
      mem_w32(&cpu,msgb,hwnd); mem_w32(&cpu,msgb+4,0x100);
      mem_w32(&cpu,msgb+8,'A'); mem_w32(&cpu,msgb+12,0);
      CHECK(CALL1(ac4_boot_TranslateMessage,msgb)==1,"r22 Translate");
      CHECK(CALL5(ac4_boot_PeekMessageA,msgb,0,0x102,0x102,1)==1
            &&mem_r32(&cpu,msgb+8)=='a',"r22 WM_CHAR queued");
      mem_w32(&cpu,msgb,hwnd); mem_w32(&cpu,msgb+4,0x400);
      CHECK(CALL1(ac4_boot_DispatchMessageA,msgb)==0x1234
            &&wndproc_last_msg==0x400,"r22 Dispatch to class proc");
      uint32_t rect=gbuf(16);
      mem_w32(&cpu,rect,0); mem_w32(&cpu,rect+4,0);
      mem_w32(&cpu,rect+8,1280); mem_w32(&cpu,rect+12,720);
      CHECK(CALL3(ac4_boot_AdjustWindowRect,rect,0x00cf0000u,0)==1
            &&(int32_t)mem_r32(&cpu,rect)==-8
            &&(int32_t)mem_r32(&cpu,rect+4)==-31,
            "r22 AdjustWindowRect frame+caption");
      uint32_t wa=gbuf(16);
      CHECK(CALL4(ac4_boot_SystemParametersInfoA,0x30,0,wa,0)==1
            &&mem_r32(&cpu,wa+8)>0,"r22 SPI workarea");
      CHECK(CALL4(ac4_boot_SystemParametersInfoA,0x7776,0,wa,0)==0,
            "r22 SPI unknown fails");
      CHECK(CALL1(ac4_boot_GetSystemMetrics,4)==23
            &&CALL1(ac4_boot_GetSystemMetrics,32)==8,
            "r22 metrics caption/frame");
      CHECK(CALL4(ac4_boot_MessageBoxA,0,gstr("q"),gstr("c"),4)==6,
            "r22 MessageBox YESNO IDYES");
      uint32_t dc=CALL1(ac4_boot_GetDC,hwnd);
      CHECK(dc&&CALL1(ac4_boot_DeleteDC,dc)==0,"r22 DeleteDC GetDC fails");
      CHECK(CALL2(ac4_boot_ReleaseDC,hwnd,dc)==1,"r22 ReleaseDC");
      uint32_t dc2=CALL4(ac4_boot_CreateDCA,gstr("DISPLAY"),0,0,0);
      uint32_t pfd=gbuf(40); memset(cpu.mem+pfd,0,40);
      mem_w16(&cpu,pfd,40); mem_w16(&cpu,pfd+2,1);
      CHECK(dc2&&CALL2(ac4_boot_ChoosePixelFormat,dc2,pfd)==1
            &&CALL3(ac4_boot_SetPixelFormat,dc2,1,pfd)==1
            &&CALL3(ac4_boot_SetPixelFormat,dc2,1,pfd)==0,
            "r22 pixel format once");
      CHECK(CALL1(ac4_boot_DeleteDC,dc2)==1,"r22 DeleteDC created");
      CHECK(CALL1(ac4_boot_DestroyWindow,hwnd2)==1
            &&CALL1(ac4_boot_IsWindow,hwnd2)==0,"r22 Destroy invalidates");
      /* registry */
      uint32_t hk=gbuf(4),disp=gbuf(4),rtype=gbuf(4),rlen=gbuf(4);
      uint32_t rbuf2=gbuf(64);
      CHECK(CALL5(ac4_boot_RegOpenKeyExA,0x80000002u,
                  gstr("Software\\AC4Test22"),0,0x20019,hk)==0
            &&mem_r32(&cpu,hk)!=0,"r22 RegOpen");
      mem_w32(&cpu,rlen,64);
      CHECK(CALL6(ac4_boot_RegQueryValueExA,mem_r32(&cpu,hk),
                  gstr("Missing"),0,rtype,rbuf2,rlen)==2
            &&mem_r32(&cpu,rlen)==0,"r22 RegQuery missing");
      uint32_t hk2=gbuf(4);
      CHECK(CALL9(ac4_boot_RegCreateKeyExA,0x80000001u,
                  gstr("Software\\AC4Test22"),0,0,0,0x20006,0,hk2,disp)==0
            &&mem_r32(&cpu,disp)==1,"r22 RegCreate new");
      uint32_t hk3=gbuf(4);
      CHECK(CALL9(ac4_boot_RegCreateKeyExA,0x80000001u,
                  gstr("software\\ac4test22"),0,0,0,0x20006,0,hk3,disp)==0
            &&mem_r32(&cpu,disp)==2,"r22 RegCreate existing ci");
      uint32_t sval=gstr("hello22");
      CHECK(CALL6(ac4_boot_RegSetValueExA,mem_r32(&cpu,hk2),
                  gstr("Greeting"),0,1,sval,8)==0,"r22 RegSet");
      mem_w32(&cpu,rlen,64);
      CHECK(CALL6(ac4_boot_RegQueryValueExA,mem_r32(&cpu,hk3),
                  gstr("greeting"),0,rtype,rbuf2,rlen)==0
            &&mem_r32(&cpu,rtype)==1&&mem_r32(&cpu,rlen)==8
            &&!strcmp((char*)cpu.mem+rbuf2,"hello22"),
            "r22 RegQuery roundtrip ci");
      mem_w32(&cpu,rlen,4);
      CHECK(CALL6(ac4_boot_RegQueryValueExA,mem_r32(&cpu,hk2),
                  gstr("Greeting"),0,rtype,rbuf2,rlen)==234
            &&mem_r32(&cpu,rlen)==8,"r22 RegQuery MORE_DATA");
      CHECK(CALL1(ac4_boot_RegCloseKey,mem_r32(&cpu,hk2))==0
            &&CALL1(ac4_boot_RegCloseKey,mem_r32(&cpu,hk2))==6,
            "r22 RegClose double fails");
      Ac4Win22Stats w22; ac4_win22_stats(&w22);
      CHECK(w22.peek>0&&w22.reg_query_hit>=1&&w22.va_new_pages>0
            &&w22.locale_info>0&&w22.class_dup>=1,
            "r22 census populated");
    }
    /* ---- Round28 forge/overlapped/save-slot deep ---- */
    { uint32_t ov=gbuf(20), ob=gbuf(64);
      h=CALL7(ac4_k32_CreateFileA,gstr("slot28.sav"),
              0xc0000000u,3,0,2,0x80,0);
      CHECK(h!=0xffffffffu,"r28 create slot");
      CALL5(ac4_k32_WriteFile,h,data,16,nw,0); /* 0123456789ABCDEF */
      CHECK(CALL4(ac4_k32_SetFilePointer,h,4,0,0)==4,"r28 seek 4");
      /* partial-EOF overlapped read succeeds, position restored */
      memset(cpu.mem+ov,0,20); mem_w32(&cpu,ov+8,12);
      mem_w32(&cpu,ov+16,0);
      CHECK(CALL5(ac4_k32_ReadFile,h,ob,8,nr,ov)==1
            &&mem_r32(&cpu,nr)==4&&!memcmp(cpu.mem+ob,"CDEF",4)
            &&mem_r32(&cpu,ov)==0&&mem_r32(&cpu,ov+4)==4,
            "r28 ov partial EOF success");
      CHECK(CALL4(ac4_k32_GetOverlappedResult,h,ov,nr,0)==1
            &&mem_r32(&cpu,nr)==4,"r28 GetOverlapped partial ok");
      CHECK(CALL5(ac4_k32_ReadFile,h,ob,4,nr,0)==1
            &&!memcmp(cpu.mem+ob,"4567",4),
            "r28 ov position restored");
      /* EOF overlapped read: Internal EOF, result fails 38 */
      memset(cpu.mem+ov,0,20); mem_w32(&cpu,ov+8,16);
      CHECK(CALL5(ac4_k32_ReadFile,h,ob,8,nr,ov)==1
            &&mem_r32(&cpu,nr)==0&&mem_r32(&cpu,ov)==0xc0000011u,
            "r28 ov EOF internal");
      CHECK(CALL4(ac4_k32_GetOverlappedResult,h,ov,nr,0)==0
            &&CALL0(ac4_k32_GetLastError)==38,"r28 GetOverlapped EOF 38");
      /* pending + bad overlapped/handle */
      memset(cpu.mem+ov,0,20); mem_w32(&cpu,ov,0x103);
      CHECK(CALL4(ac4_k32_GetOverlappedResult,h,ov,nr,0)==0
            &&CALL0(ac4_k32_GetLastError)==996,"r28 GetOverlapped pending");
      CHECK(CALL4(ac4_k32_GetOverlappedResult,0x9999,ov,nr,0)==0,
            "r28 GetOverlapped bad handle");
      memset(cpu.mem+ov,0,20); mem_w32(&cpu,ov+12,0x80000000u);
      CHECK(CALL5(ac4_k32_ReadFile,h,ob,4,nr,ov)==0
            &&CALL0(ac4_k32_GetLastError)==87,"r28 ov sign offset fails");
      CHECK(CALL5(ac4_k32_ReadFile,h,ob,4,nr,0xf0000000u)==0,
            "r28 ov bad pointer fails");
      /* ReadFileEx partial EOF: Internal success */
      memset(cpu.mem+ov,0,20); mem_w32(&cpu,ov+8,14);
      CHECK(CALL5(ac4_k32_ReadFileEx,h,ob,8,ov,0)==1
            &&mem_r32(&cpu,ov)==0&&mem_r32(&cpu,ov+4)==2
            &&!memcmp(cpu.mem+ob,"EF",2),"r28 ReadFileEx partial EOF");
      /* negative seek + locks + cancel */
      CHECK(CALL4(ac4_k32_SetFilePointer,h,0xffffffffu,0,0)
            ==0xffffffffu&&CALL0(ac4_k32_GetLastError)==131,
            "r28 negative seek 131");
      CHECK(CALL5(ac4_k32_LockFile,h,0,0,8,0)==1,"r28 LockFile");
      uint32_t h2=CALL7(ac4_k32_CreateFileA,gstr("slot28.sav"),
                        0xc0000000u,3,0,3,0x80,0);
      CHECK(h2!=0xffffffffu,"r28 second open");
      CHECK(CALL5(ac4_k32_LockFile,h2,4,0,8,0)==0
            &&CALL0(ac4_k32_GetLastError)==33,"r28 lock conflict 33");
      CHECK(CALL5(ac4_k32_LockFile,h2,8,0,8,0)==1,"r28 lock disjoint");
      CHECK(CALL5(ac4_k32_UnlockFile,h2,0,0,8,0)==0
            &&CALL0(ac4_k32_GetLastError)==158,"r28 unlock not-locked");
      CHECK(CALL5(ac4_k32_UnlockFile,h2,8,0,8,0)==1,"r28 unlock ok");
      CHECK(CALL1(ac4_k32_CancelIo,h)==1
            &&CALL1(ac4_k32_CancelIo,0x9999)==0,"r28 CancelIo validate");
      CALL1(ac4_k32_CloseHandle,h); /* releases lock 0..8 */
      CHECK(CALL5(ac4_k32_LockFile,h2,0,0,8,0)==1,
            "r28 close releases locks");
      CALL5(ac4_k32_UnlockFile,h2,0,0,8,0);
      /* SetFileTime/GetFileTime roundtrip (second precision) */
      uint32_t ftw=gbuf(8),ftr=gbuf(8);
      mem_w64(&cpu,ftw,133500000000000000ull);
      CHECK(CALL4(ac4_k32_SetFileTime,h2,0,0,ftw)==1,"r28 SetFileTime");
      CHECK(CALL4(ac4_k32_GetFileTime,h2,0,0,ftr)==1
            &&mem_r64(&cpu,ftr)==133500000000000000ull,
            "r28 GetFileTime roundtrip");
      CALL1(ac4_k32_CloseHandle,h2);
      /* append-only access: writes at EOF, reads denied */
      h=CALL7(ac4_k32_CreateFileA,gstr("slot28.sav"),4,3,0,3,0x80,0);
      CHECK(h!=0xffffffffu,"r28 append-only open");
      CHECK(CALL5(ac4_k32_WriteFile,h,gstr("XX"),2,nw,0)==1
            &&mem_r32(&cpu,nw)==2,"r28 append write");
      CHECK(CALL5(ac4_k32_ReadFile,h,ob,2,nr,0)==0
            &&CALL0(ac4_k32_GetLastError)==5,"r28 append read denied");
      CALL1(ac4_k32_CloseHandle,h);
      h=CALL7(ac4_k32_CreateFileA,gstr("slot28.sav"),
              0x80000000u,3,0,3,0x80,0);
      CHECK(CALL2(ac4_k32_GetFileSize,h,high)==18,"r28 append grew file");
      CHECK(CALL5(ac4_k32_WriteFile,h,data,1,nw,0)==0,
            "r28 read-only write denied");
      CALL1(ac4_k32_CloseHandle,h);
      /* TRUNCATE_EXISTING read-only denied, file intact */
      h=CALL7(ac4_k32_CreateFileA,gstr("slot28.sav"),
              0x80000000u,3,0,5,0x80,0);
      CHECK(h==0xffffffffu,"r28 truncate read-only denied");
      CHECK(CALL1(ac4_k32_GetFileAttributesA,gstr("slot28.sav"))==0x80,
            "r28 slot intact after trunc probe");
      /* directory handle via BACKUP_SEMANTICS */
      h=CALL7(ac4_k32_CreateFileA,gstr("subdir"),
              0x80000000u,3,0,3,0x02000000u,0);
      CHECK(h!=0xffffffffu,"r28 dir handle");
      if(h!=0xffffffffu){
          uint32_t info=gbuf(52);
          CHECK(CALL2(ac4_k32_GetFileInformationByHandle,h,info)==1
                &&mem_r32(&cpu,info)==0x10,"r28 dir info attrs");
          CHECK(CALL5(ac4_k32_ReadFile,h,ob,4,nr,0)==0,
                "r28 dir read denied");
          CALL1(ac4_k32_CloseHandle,h); }
      CHECK(CALL7(ac4_k32_CreateFileA,gstr("subdir"),
                  0x80000000u,3,0,3,0x80,0)==0xffffffffu,
            "r28 dir without backup semantics denied");
      /* delete-on-close + write-through */
      h=CALL7(ac4_k32_CreateFileA,gstr("tmp28.txt"),
              0xc0000000u,3,0,2,0x84000000u,0);
      CHECK(h!=0xffffffffu,"r28 delete-on-close create");
      CALL5(ac4_k32_WriteFile,h,data,4,nw,0);
      CALL1(ac4_k32_CloseHandle,h);
      CHECK(CALL1(ac4_k32_GetFileAttributesA,gstr("tmp28.txt"))
            ==0xffffffffu,"r28 delete-on-close removed");
      /* CopyFile onto itself (case variant) preserves content */
      CHECK(CALL3(ac4_k32_CopyFileA,gstr("slot28.sav"),
                  gstr("SLOT28.SAV"),0)==1,"r28 copy same file");
      h=CALL7(ac4_k32_CreateFileA,gstr("slot28.sav"),
              0x80000000u,3,0,3,0x80,0);
      CHECK(h!=0xffffffffu&&CALL2(ac4_k32_GetFileSize,h,high)==18,
            "r28 copy same preserved size");
      CALL1(ac4_k32_CloseHandle,h);
      CHECK(CALL3(ac4_k32_CopyFileA,gstr("slot28.sav"),
                  gstr("slot28_copy.sav"),0)==1,"r28 copy atomic");
      fh=CALL2(ac4_k32_FindFirstFileA,gstr("*.ac4tmp*"),fd);
      CHECK(fh==0xffffffffu,"r28 no copy tmp left");
      /* sparse >4GB forge-scale offsets */
      h=CALL7(ac4_k32_CreateFileA,gstr("sparse28.bin"),
              0xc0000000u,3,0,2,0x80,0);
      CHECK(h!=0xffffffffu,"r28 sparse create");
      mem_w32(&cpu,high,1);
      CHECK(CALL4(ac4_k32_SetFilePointer,h,0,high,0)==0
            &&mem_r32(&cpu,high)==1,"r28 seek 4GB");
      CALL5(ac4_k32_WriteFile,h,gstr("TAIL"),4,nw,0);
      CHECK(CALL2(ac4_k32_GetFileSizeEx,h,sz64)==1
            &&mem_r64(&cpu,sz64)==0x100000004ull,"r28 size 4GB+4");
      memset(cpu.mem+ov,0,20); mem_w32(&cpu,ov+12,1);
      CHECK(CALL5(ac4_k32_ReadFile,h,ob,4,nr,ov)==1
            &&!memcmp(cpu.mem+ob,"TAIL",4),"r28 ov read at 4GB");
      CALL1(ac4_k32_CloseHandle,h);
      CHECK(CALL1(ac4_k32_DeleteFileA,gstr("sparse28.bin"))==1,
            "r28 sparse cleanup");
      /* profile append rotation */
      { char*big=malloc(300001); memset(big,'x',300000);
        big[300000]=0;
        CHECK(ac4_k32_save_append("profile28.txt",big)==1,
              "r28 profile big append");
        free(big);
        CHECK(ac4_k32_save_append("profile28.txt","small\n")==1,
              "r28 profile append after rotate");
        snprintf(path,sizeof path,"%s/profile28.txt.1",save);
        CHECK(access(path,F_OK)==0,"r28 profile rotated file");
        char prof[64];
        int pn=ac4_k32_save_read("profile28.txt",prof,sizeof prof);
        CHECK(pn==6&&!strcmp(prof,"small\n"),"r28 profile fresh read"); }
      Ac4Io28Stats i28; ac4_io28_stats(&i28);
      CHECK(i28.resolve_exact>0&&i28.ov_partial_eof>=2
            &&i28.ov_eof>=1&&i28.ov_pos_restored>=2
            &&i28.append_write>=1&&i28.trunc_denied>=1
            &&i28.dir_handle>=1&&i28.delete_on_close>=1
            &&i28.lock_conflict>=1&&i28.copy_same>=1
            &&i28.copy_atomic>=1&&i28.save_rotate>=1
            &&i28.find_hash_dedup>=1&&i28.neg_seek>=1,
            "r28 census populated");
    }
    ac4_kernel32_shutdown(&cpu);
    printf("kernel32_test: %d checks, %d failures (root %s)\n",checks,failures,root);
    return failures?1:0;
}
