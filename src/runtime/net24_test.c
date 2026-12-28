/* Host unit test for round24 network/platform stubs.
 * Build: clang -O1 -w -Isrc/runtime -Isrc/metal src/runtime/net24_test.c \
 *          src/runtime/{kernel32,imports,runtime,threads,bootshims, \
 *          d3d11trace,loader,input_state,audio_backend}.c \
 *          src/metal/{metal_backend,metal_format,astc_sidecar}.c \
 *          -o /tmp/net24_test -pthread -lm
 * Stdcall/cdecl/thiscall esp discipline checked on every call. */
#include "kernel32.h"
#include "bootshims.h"
#include "imports.h"
#include "runtime.h"
#include "input_state.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

static Cpu cpu; static int checks, failures;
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
static uint32_t callc(Ac4Fn fn,int nargs,const uint32_t*args){
    uint32_t esp0=cpu.esp;
    for(int i=nargs-1;i>=0;i--) ac4_push32(&cpu,args[i]);
    ac4_push32(&cpu,RETVA);
    fn(&cpu);
    CHECK(cpu.esp==esp0-4u*(uint32_t)nargs,"cdecl caller cleans");
    cpu.esp=esp0;
    CHECK(cpu.eip==RETVA,"cdecl eip");
    return cpu.eax;
}
#define S0(fn) calln(fn,0,NULL)
#define S1(fn,a) calln(fn,1,(uint32_t[]){(uint32_t)(a)})
#define S2(fn,a,b) calln(fn,2,(uint32_t[]){(uint32_t)(a),(uint32_t)(b)})
#define S3(fn,a,b,c_) calln(fn,3,(uint32_t[]){(uint32_t)(a),(uint32_t)(b),(uint32_t)(c_)})
#define S4(fn,a,b,c_,d) calln(fn,4,(uint32_t[]){(uint32_t)(a),(uint32_t)(b),(uint32_t)(c_),(uint32_t)(d)})
#define S5(fn,a,b,c_,d,e) calln(fn,5,(uint32_t[]){(uint32_t)(a),(uint32_t)(b),(uint32_t)(c_),(uint32_t)(d),(uint32_t)(e)})
#define S7(fn,a,b,c_,d,e,f,g) calln(fn,7,(uint32_t[]){(uint32_t)(a),(uint32_t)(b),(uint32_t)(c_),(uint32_t)(d),(uint32_t)(e),(uint32_t)(f),(uint32_t)(g)})
#define C0(fn) callc(fn,0,NULL)
#define C1(fn,a) callc(fn,1,(uint32_t[]){(uint32_t)(a)})
#define C2(fn,a,b) callc(fn,2,(uint32_t[]){(uint32_t)(a),(uint32_t)(b)})
#define C3(fn,a,b,c_) callc(fn,3,(uint32_t[]){(uint32_t)(a),(uint32_t)(b),(uint32_t)(c_)})
static uint32_t gbuf(uint32_t n){
    return S3(ac4_k32_HeapAlloc,AC4_PROCESS_HEAP,8,n); }
static uint32_t gstr(const char*s){
    uint32_t p=gbuf((uint32_t)strlen(s)+1);
    memcpy(cpu.mem+p,s,strlen(s)+1); return p; }
/* thiscall COM method: ecx=this, args on stack, callee cleans */
static uint32_t call_method(uint32_t obj,int method,int nargs,
                            const uint32_t*args){
    uint32_t vt=mem_r32(&cpu,obj);
    uint32_t fnva=mem_r32(&cpu,vt+4*(uint32_t)method);
    uint32_t esp0=cpu.esp;
    for(int i=nargs-1;i>=0;i--) ac4_push32(&cpu,args[i]);
    ac4_push32(&cpu,RETVA);
    cpu.ecx=obj;
    ac4_call_indirect(&cpu,fnva);
    CHECK(cpu.esp==esp0,"thiscall esp restored");
    return cpu.eax;
}
/* stdcall COM (DInput): this is stack arg0 */
static uint32_t call_method_di(uint32_t obj,int method,int nargs,
                               const uint32_t*args){
    uint32_t all[8]; all[0]=obj;
    for(int i=0;i<nargs;i++) all[i+1]=args[i];
    uint32_t vt=mem_r32(&cpu,obj);
    uint32_t fnva=mem_r32(&cpu,vt+4*(uint32_t)method);
    uint32_t esp0=cpu.esp;
    for(int i=nargs;i>=0;i--) ac4_push32(&cpu,all[i]);
    ac4_push32(&cpu,RETVA);
    ac4_call_indirect(&cpu,fnva);
    CHECK(cpu.esp==esp0,"stdcall COM esp restored");
    return cpu.eax;
}
#define D0(o,m) call_method_di(o,m,0,NULL)
#define D1(o,m,a) call_method_di(o,m,1,(uint32_t[]){(uint32_t)(a)})
#define D2(o,m,a,b) call_method_di(o,m,2,(uint32_t[]){(uint32_t)(a),(uint32_t)(b)})
#define D3(o,m,a,b,c_) call_method_di(o,m,3,(uint32_t[]){(uint32_t)(a),(uint32_t)(b),(uint32_t)(c_)})
#define M0(o,m) call_method(o,m,0,NULL)
#define M1(o,m,a) call_method(o,m,1,(uint32_t[]){(uint32_t)(a)})
#define M2(o,m,a,b) call_method(o,m,2,(uint32_t[]){(uint32_t)(a),(uint32_t)(b)})
#define M3(o,m,a,b,c_) call_method(o,m,3,(uint32_t[]){(uint32_t)(a),(uint32_t)(b),(uint32_t)(c_)})

int main(void){
    char root[]="/tmp/ac4net24XXXXXX";
    if(!mkdtemp(root)){ perror("mkdtemp"); return 1; }
    char game[512],save[512];
    snprintf(game,sizeof game,"%s/game",root);
    snprintf(save,sizeof save,"%s/save",root);
    mkdir(game,0755); mkdir(save,0755);
    memset(&cpu,0,sizeof cpu);
    cpu.mem_size=0x80000000u;
    cpu.mem=mmap(NULL,cpu.mem_size,PROT_READ|PROT_WRITE,
                 MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    if(cpu.mem==MAP_FAILED){ perror("mmap"); return 1; }
    cpu.esp=0x7f000000u;
    ac4_teb_init(&cpu,0x7f100000u,0x7e000000u,0x7ffdf800u);
    CHECK(ac4_kernel32_init(&cpu,game,save)==0,"kernel32 init");

    /* ---- WS2 offline ---- */
    CHECK(S3(ac4_boot_WS2_32_Ordinal23,2,1,6)==0xffffffffu,"socket pre-startup fails");
    CHECK(S0(ac4_boot_WS2_32_Ordinal111)==10093,"WSANOTINITIALISED");
    uint32_t wsadata=gbuf(400);
    CHECK(S2(ac4_boot_WS2_32_Ordinal115,0x0202,wsadata)==0,"WSAStartup");
    CHECK(mem_r16(&cpu,wsadata)==0x0202,"WSADATA version");
    CHECK(S2(ac4_boot_WS2_32_Ordinal115,0x0303,wsadata)==10092,"WSAStartup bad version");
    CHECK(S3(ac4_boot_WS2_32_Ordinal23,2,1,6)==0xffffffffu,"socket offline fails");
    CHECK(S0(ac4_boot_WS2_32_Ordinal111)==10050,"WSAENETDOWN after startup");
    CHECK(S1(ac4_boot_WS2_32_Ordinal3,1234)==0xffffffffu,"closesocket invalid");
    CHECK(S0(ac4_boot_WS2_32_Ordinal111)==10038,"WSAENOTSOCK");
    CHECK(S1(ac4_boot_WS2_32_Ordinal10,gstr("127.0.0.1"))==0x0100007fu,"inet_addr loopback");
    CHECK(S1(ac4_boot_WS2_32_Ordinal10,gstr("999.1.1.1"))==0xffffffffu,"inet_addr range");
    CHECK(S1(ac4_boot_WS2_32_Ordinal10,gstr("127.1"))==0x0100007fu,"inet_addr shorthand");
    CHECK(S1(ac4_boot_WS2_32_Ordinal10,gstr("garbage"))==0xffffffffu,"inet_addr garbage");
    uint32_t ntoa=S1(ac4_boot_WS2_32_Ordinal11,0x0100007fu);
    CHECK(ntoa&&!strcmp((char*)cpu.mem+ntoa,"127.0.0.1"),"ordinal11 inet_ntoa");
    uint32_t ntoa2=S1(ac4_boot_WS2_32_Ordinal12,0x08080808u);
    CHECK(ntoa2==ntoa&&!strcmp((char*)cpu.mem+ntoa2,"8.8.8.8"),"ordinal12 kept inet_ntoa");
    uint32_t hn=gbuf(64);
    CHECK(S2(ac4_boot_WS2_32_Ordinal57,hn,64)==0&&
          !strcmp((char*)cpu.mem+hn,"iphone"),"gethostname");
    CHECK(S2(ac4_boot_WS2_32_Ordinal57,hn,4)==0xffffffffu,"gethostname small buf");
    uint32_t he1=S1(ac4_boot_WS2_32_Ordinal52,gstr("localhost"));
    uint32_t he2=S1(ac4_boot_WS2_32_Ordinal52,gstr("iphone"));
    CHECK(he1&&he1==he2,"gethostbyname localhost singleton");
    CHECK(S1(ac4_boot_WS2_32_Ordinal52,gstr("example.com"))==0,"gethostbyname remote offline");
    CHECK(S0(ac4_boot_WS2_32_Ordinal111)==11001,"WSAHOST_NOT_FOUND");
    uint32_t res=gbuf(4); mem_w32(&cpu,res,0xdeadbeefu);
    CHECK(S4(ac4_boot_getaddrinfo,gstr("example.com"),gstr("80"),0,res)==11001,"getaddrinfo remote");
    CHECK(mem_r32(&cpu,res)==0,"getaddrinfo clears res");
    CHECK(S4(ac4_boot_getaddrinfo,gstr("localhost"),gstr("27015"),0,res)==0,"getaddrinfo localhost");
    uint32_t ai=mem_r32(&cpu,res);
    CHECK(ai&&mem_r32(&cpu,ai+4)==2&&mem_r32(&cpu,ai+16)==16,"addrinfo family/len");
    uint32_t sa=mem_r32(&cpu,ai+24);
    CHECK(sa&&mem_r16(&cpu,sa)==2&&mem_r32(&cpu,sa+4)==0x0100007fu,"sockaddr loopback");
    CHECK(mem_r16(&cpu,sa+2)==(uint16_t)((27015>>8)|((27015&0xff)<<8)),"sockaddr port net order");
    S1(ac4_boot_freeaddrinfo,ai);
    uint32_t host=gbuf(64),serv=gbuf(16);
    CHECK(S7(ac4_boot_getnameinfo,sa,16,host,64,serv,16,0)==0,"getnameinfo");
    CHECK(!strcmp((char*)cpu.mem+host,"127.0.0.1"),"getnameinfo host");
    CHECK(!strcmp((char*)cpu.mem+serv,"27015"),"getnameinfo serv");
    uint32_t tv=gbuf(8); mem_w32(&cpu,tv,0); mem_w32(&cpu,tv+4,1000);
    CHECK(S5(ac4_boot_WS2_32_Ordinal18,0,0,0,0,tv)==0,"select empty timeout");
    uint32_t fdset=gbuf(8); mem_w32(&cpu,fdset,1); mem_w32(&cpu,fdset+4,999);
    CHECK(S5(ac4_boot_WS2_32_Ordinal18,1,fdset,0,0,tv)==0xffffffffu,"select bad fd");
    CHECK(S2(ac4_boot_WS2_32_Ordinal151,999,fdset)==1,"__WSAFDIsSet hit");
    CHECK(S2(ac4_boot_WS2_32_Ordinal151,998,fdset)==0,"__WSAFDIsSet miss");
    uint32_t ev1=S0(ac4_boot_WSACreateEvent),ev2=S0(ac4_boot_WSACreateEvent);
    CHECK(ev1&&ev2&&ev1!=ev2,"WSA events distinct");
    uint32_t evlist=gbuf(8); mem_w32(&cpu,evlist,ev1); mem_w32(&cpu,evlist+4,ev2);
    CHECK(S5(ac4_boot_WSAWaitForMultipleEvents,2,evlist,0,0,0)==258,"WSA wait timeout");
    CHECK(S1(ac4_boot_WSAResetEvent,ev1)==1,"WSA reset event");
    CHECK(S1(ac4_boot_WSACloseEvent,ev1)==1,"WSA close event");
    CHECK(S1(ac4_boot_WSACloseEvent,ev1)==0,"WSA double close fails");
    uint32_t bytes=gbuf(4),flags=gbuf(4);
    mem_w32(&cpu,bytes,77); mem_w32(&cpu,flags,77);
    /* phase277: real order (s,overlapped,bytes,fWait,flags) */
    CHECK(S5(ac4_boot_WSAGetOverlappedResult,1,0,bytes,0,flags)==0,"overlapped incomplete");
    CHECK(mem_r32(&cpu,bytes)==0&&mem_r32(&cpu,flags)==0,"overlapped outs zeroed");
    CHECK(S0(ac4_boot_WS2_32_Ordinal111)==996,"WSA_IO_INCOMPLETE");
    CHECK(S0(ac4_boot_WS2_32_Ordinal116)==0,"WSACleanup");
    CHECK(S0(ac4_boot_WS2_32_Ordinal116)==0xffffffffu,"WSACleanup underflow");
    /* IPHLPAPI */
    uint32_t sz=gbuf(4);
    CHECK(S5(ac4_boot_GetAdaptersAddresses,2,0,0,0,sz)==232,"adapters no-data");
    uint32_t outidx=gbuf(4);
    CHECK(S2(ac4_boot_GetBestInterface,0x0100007fu,outidx)==0&&
          mem_r32(&cpu,outidx)==1,"best interface loopback");
    CHECK(S2(ac4_boot_GetBestInterface,0x08080808u,outidx)==1231,"best interface remote");
    uint32_t row=gbuf(860); mem_w32(&cpu,row+512,1);
    CHECK(S1(ac4_boot_GetIfEntry,row)==0&&mem_r32(&cpu,row+516)==24,"ifentry loopback");
    CHECK(S5(ac4_boot_InternetSetCookieExA,0,gstr("n"),gstr("v"),0,0)==0,"cookie null url");
    CHECK(S5(ac4_boot_InternetSetCookieExA,gstr("http://x"),gstr("n"),gstr("v"),0,0)==1,"cookie ok");

    /* ---- Steam ---- */
    CHECK(C1(ac4_boot_SteamAPI_RestartAppIfNecessary,123)==0,"steam restart no");
    CHECK(C0(ac4_boot_SteamAPI_Init)==1,"steam init");
    uint32_t stats1=C0(ac4_boot_SteamUserStats);
    uint32_t stats2=C0(ac4_boot_SteamUserStats);
    CHECK(stats1&&stats1==stats2,"steam stats singleton");
    uint32_t outv=gbuf(4); mem_w32(&cpu,outv,77);
    CHECK(M2(stats1,1,gstr("stat"),outv)==1&&mem_r32(&cpu,outv)==0,"GetStat out zeroed esp ok");
    uint32_t ach=gbuf(4); mem_w32(&cpu,ach,77);
    CHECK(M2(stats1,6,gstr("ach"),ach)==1&&mem_r32(&cpu,ach)==0,"GetAchievement locked");
    uint32_t nm=M1(stats1,15,0);
    CHECK(nm&&cpu.mem[nm]==0,"GetAchievementName empty string");
    uint32_t utils=C0(ac4_boot_SteamUtils);
    uint32_t w=gbuf(4),h=gbuf(4); mem_w32(&cpu,w,77); mem_w32(&cpu,h,77);
    M3(utils,5,1,w,h);
    CHECK(mem_r32(&cpu,w)==0&&mem_r32(&cpu,h)==0,"GetImageSize outs");
    uint32_t friends=C0(ac4_boot_SteamFriends);
    uint32_t persona=M0(friends,0);
    CHECK(persona&&cpu.mem[persona]==0,"GetPersonaName empty");
    cpu.edx=0xdeadbeefu;
    CHECK(M2(friends,4,0,0)==0&&cpu.edx==0,"GetFriendByIndex id64 zero");
    C2(ac4_boot_SteamAPI_RegisterCallback,0x1234,1);
    C2(ac4_boot_SteamAPI_RegisterCallback,0x1234,1);
    C1(ac4_boot_SteamAPI_UnregisterCallback,0x1234);
    C0(ac4_boot_SteamAPI_Shutdown);

    /* ---- Uplay singletons ---- */
    uint32_t u1=C0(ac4_boot_UPLAY_USER_GetUsernameUtf8);
    uint32_t u2=C0(ac4_boot_UPLAY_USER_GetUsernameUtf8);
    CHECK(u1&&u1==u2&&!strcmp((char*)cpu.mem+u1,"player"),"uplay username singleton");
    uint32_t lst=gbuf(4);
    CHECK(C1(ac4_boot_UPLAY_USER_GetCdKeys,lst)==1,"uplay cdkeys");
    uint32_t lstv=mem_r32(&cpu,lst);
    CHECK(lstv&&mem_r32(&cpu,lstv)==1,"uplay cdkey count");
    uint32_t lst2=gbuf(4);
    C1(ac4_boot_UPLAY_USER_GetCdKeys,lst2);
    CHECK(mem_r32(&cpu,lst2)==lstv,"uplay cdkey singleton");
    uint32_t ev=gbuf(4); mem_w32(&cpu,ev,77);
    CHECK(C1(ac4_boot_UPLAY_GetNextEvent,ev)==0&&mem_r32(&cpu,ev)==0,"uplay no event");
    CHECK(C3(ac4_boot_UPLAY_ACH_GetAchievements,0,0,lst)==1&&mem_r32(&cpu,lst),"uplay achievements list");

    /* ---- GFSDK named ---- */
    uint32_t ver=gbuf(4); mem_w32(&cpu,ver,0xdeadbeefu);
    CHECK(C1(ac4_boot_GFSDK_Godrays_GetVersion,ver)==0,"godrays version");
    float fv; uint32_t uv=mem_r32(&cpu,ver); memcpy(&fv,&uv,4);
    CHECK(fv==1.0f,"godrays version written");
    uint32_t bufout=gbuf(4); mem_w32(&cpu,bufout,0xdeadbeefu);
    CHECK(C3(ac4_boot_GFSDK_Shadow_AddBuffer,1,2,bufout)==0&&
          mem_r32(&cpu,bufout)!=0xdeadbeefu&&mem_r32(&cpu,bufout),"shadow addbuffer out");
    uint32_t srv=gbuf(4); mem_w32(&cpu,srv,0xdeadbeefu);
    CHECK(C3(ac4_boot_GFSDK_Shadow_FinalizeBuffer,1,2,srv)==0&&
          mem_r32(&cpu,srv)==0,"shadow finalize srv null");
    CHECK(C2(ac4_boot_GFSDK_Shadow_RemoveBuffer,1,bufout)==0&&
          mem_r32(&cpu,bufout)==0,"shadow removebuffer nulls");
    CHECK(C0(ac4_boot_GFSDK_SSAO_RenderAO)==0,"ssao render ok");

    /* ---- PhysX load + GetProcAddress strictness ---- */
    CHECK(S1(ac4_k32_LoadLibraryA,gstr("PhysX3_x86.dll"))==0,"physx load fails honest");
    CHECK(S1(ac4_k32_LoadLibraryA,gstr("ApexFramework_x86.dll"))==0,"apex load fails honest");
    uint32_t k32=S1(ac4_k32_GetModuleHandleA,gstr("KERNEL32.dll"));
    CHECK(k32!=0,"kernel32 module");
    CHECK(S2(ac4_k32_GetProcAddress,k32,gstr("HeapAlloc"))!=0,"proc same module");
    CHECK(S2(ac4_k32_GetProcAddress,k32,gstr("WSAIoctl"))==0,"proc wrong module blocked");
    CHECK(S2(ac4_k32_GetProcAddress,0,gstr("HeapAlloc"))==0,"proc null module blocked");
    CHECK(S2(ac4_k32_GetProcAddress,k32,gstr("NoSuchFn"))==0,"proc miss");

    /* ---- DInput ---- */
    uint32_t diout=gbuf(4);
    CHECK(S5(ac4_boot_DirectInput8Create,0x400000,0x800,0,0,0)==0x80004003u,"dinput null out");
    CHECK(S5(ac4_boot_DirectInput8Create,0x400000,0x800,0,diout,0)==0,"dinput create");
    uint32_t di=mem_r32(&cpu,diout);
    CHECK(di!=0,"dinput object");
    uint32_t guid=gbuf(16); mem_w32(&cpu,guid,0x6f1d2b61u);
    uint32_t devout=gbuf(4);
    CHECK(D3(di,3,guid,devout,0)==0,"create keyboard");
    uint32_t kb=mem_r32(&cpu,devout);
    CHECK(kb!=0,"keyboard object");
    mem_w32(&cpu,guid,0x12345678u);
    CHECK(D3(di,3,guid,devout,0)==0x80040154u&&mem_r32(&cpu,devout)==0,"unknown device rejected");
    uint32_t caps=gbuf(44); mem_w32(&cpu,caps,44);
    CHECK(D1(kb,3,caps)==0&&mem_r32(&cpu,caps+16)==256,"keyboard caps buttons");
    uint32_t prop=gbuf(24); mem_w32(&cpu,prop,24); mem_w32(&cpu,prop+4,16);
    CHECK(D2(kb,5,4,prop)==0&&(int32_t)mem_r32(&cpu,prop+16)==-10000&&
          (int32_t)mem_r32(&cpu,prop+20)==10000,"DIPROP_RANGE");
    CHECK(D0(kb,7)==0,"acquire");
    uint32_t state=gbuf(256);
    CHECK(D2(kb,9,256,state)==0,"getdevicestate");
    CHECK(D0(kb,1)==2,"addref count");
    CHECK(D0(kb,2)==1,"release count");
    uint32_t devinfo=gbuf(0x244); mem_w32(&cpu,devinfo,0x244);
    CHECK(D1(kb,15,devinfo)==0&&mem_r32(&cpu,devinfo+36)==0x13,"device info type");

    /* ---- XInput ---- */
    ac4_input_reset();
    uint32_t xs=gbuf(16);
    CHECK(S2(ac4_boot_XINPUT1_3_Ordinal2,4,xs)==1167,"xinput bad user");
    CHECK(S2(ac4_boot_XINPUT1_3_Ordinal2,0,0)==160,"xinput null state");
    CHECK(S2(ac4_boot_XINPUT1_3_Ordinal2,0,xs)==1167,"xinput disconnected");
    ac4_input_set_pad_connected(1);
    ac4_input_set_pad(0x1000,0,0,1000,-1000,0,0);
    CHECK(S2(ac4_boot_XINPUT1_3_Ordinal2,0,xs)==0,"xinput connected");
    CHECK((mem_r16(&cpu,xs+4)&0x1000)!=0,"xinput buttons");
    uint32_t xc=gbuf(20);
    CHECK(S3(ac4_boot_XINPUT1_3_Ordinal4,0,2,xc)==160,"xinput caps bad flags");
    CHECK(S3(ac4_boot_XINPUT1_3_Ordinal4,0,1,xc)==0&&cpu.mem[xc]==1,"xinput caps");
    CHECK(S2(ac4_boot_XINPUT1_3_Ordinal3,0,0)==160,"xinput rumble null");
    uint32_t vib=gbuf(4);
    CHECK(S2(ac4_boot_XINPUT1_3_Ordinal3,0,vib)==0,"xinput rumble ok");
    ac4_input_reset();

    /* ---- Bink ---- */
    CHECK(S2(ac4_boot_BinkOpen,0,0)==0,"bink null path");
    CHECK(S2(ac4_boot_BinkOpen,gstr(""),0)==0,"bink empty path");
    uint32_t bk=S2(ac4_boot_BinkOpen,gstr("video/logo.bk2"),0);
    CHECK(bk!=0&&mem_r32(&cpu,bk+12)==1,"bink open defaults");
    CHECK(S2(ac4_boot_BinkPause,bk,1)==0,"bink pause prev 0");
    CHECK(S2(ac4_boot_BinkPause,bk,1)==1,"bink pause prev 1");
    S3(ac4_boot_BinkGoto,bk,9999,0);
    CHECK(mem_r32(&cpu,bk+12)==mem_r32(&cpu,bk+8),"bink goto clamped");
    S1(ac4_boot_BinkClose,bk);
    S1(ac4_boot_BinkClose,bk); /* double close: census, no crash */
    CHECK(S1(ac4_boot_BinkWait,0x7777)==0,"bink wait bad handle");

    /* ---- census ---- */
    Ac4Net24Stats n24; ac4_net24_stats(&n24);
    CHECK(n24.ws_startup>=2&&n24.ws_notinit>=1&&n24.ws_addr_bad>=2,"net24 ws census");
    CHECK(n24.steam_method>=5&&n24.steam_cb_reg==2,"net24 steam census");
    CHECK(n24.uplay_singleton>=2,"net24 uplay census");
    CHECK(n24.gfsdk_out_write>=3,"net24 gfsdk census");
    CHECK(n24.load_physx==1&&n24.load_apex==1,"net24 physx census");
    CHECK(n24.proc_wrong_module>=2&&n24.proc_ok>=1,"net24 proc census");
    CHECK(n24.di_device_unknown==1&&n24.di_caps>=1,"net24 dinput census");
    CHECK(n24.xi_bad_user>=1&&n24.xi_bad_arg>=2,"net24 xinput census");
    CHECK(n24.bink_open_bad>=2&&n24.bink_close_bad>=1,"net24 bink census");

    printf("net24_test %s %d checks %d failures\n",
           failures?"FAIL":"PASS",checks,failures);
    return failures?1:0;
}
