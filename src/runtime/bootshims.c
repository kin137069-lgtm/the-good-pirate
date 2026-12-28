/* Boot shims phase 5. See bootshims.h. Offline/no-op semantics are
 * documented per group; anything that would fake real rendering or
 * networking logs loudly. D3D11/DXGI here only create logged fake COM
 * objects so boot can proceed to the Metal layer work (next phase). */
#include "bootshims.h"
#include "kernel32.h"
#include "runtime.h"
#include "d3d11trace.h"
#include "input_state.h"
#include "audio_backend.h" /* phase 35 sink wiring */
#include "bink_video.h" /* phase 60 pre-translated frames */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef AC4_IOS_SHIM
struct timespec { long tv_sec; long tv_nsec; };
int clock_gettime(int,struct timespec*);
int nanosleep(const struct timespec*,struct timespec*);
#else
#include <time.h>
#endif

/* Phase115: floor 960x540 -> 480x270 so Low scale33 really
 * renders 640x360 (Hamza fucked-resolution order); pct clamp
 * 50 -> 25. Resolution alone, tex/fx/pacing untouched. */
uint32_t ac4_display_w(void){static uint32_t v;if(!v){const char*e=getenv("AC4_RENDER_SCALE_PCT");
    int pct=e?atoi(e):100;if(pct<25)pct=25;if(pct>100)pct=100;
    v=pct==33?640u:(1920u*(uint32_t)pct/100u)&~1u;if(v<480)v=480;}return v;} /* phase115 pct33 = exact 640x360 */
uint32_t ac4_display_h(void){static uint32_t v;if(!v){const char*e=getenv("AC4_RENDER_SCALE_PCT");
    int pct=e?atoi(e):100;if(pct<25)pct=25;if(pct>100)pct=100;
    v=pct==33?360u:(1080u*(uint32_t)pct/100u)&~1u;if(v<270)v=270;}return v;}
static uint32_t arg(Cpu*c,int n){ return mem_r32(c,c->esp+4+4*(uint32_t)n); }
static void ret_s(Cpu*c,uint32_t v,int nargs){ /* stdcall */
    c->eax=v; c->eip=mem_r32(c,c->esp); c->esp+=4+4*(uint32_t)nargs; }
static void ret_c(Cpu*c,uint32_t v){ /* cdecl: caller cleans args */
    c->eax=v; c->eip=mem_r32(c,c->esp); c->esp+=4; }
static int gok(Cpu*c,uint32_t a,uint64_t n){ return a&&(uint64_t)a+n<=c->mem_size; } /* phase139 */
static int gstr(Cpu*c,uint32_t a,char*out,int cap){
    if(!a||a>=c->mem_size) return -1; int i=0;
    while(i<cap-1&&(uint64_t)a+(uint32_t)i<c->mem_size&&c->mem[a+i]) /* phase150 */{ out[i]=(char)c->mem[a+i]; i++; }
    out[i]=0; return i; }
static int gwstr(Cpu*c,uint32_t a,char*out,int cap){
    if(!gok(c,a,2)) return -1; int i=0; /* phase150 wrap */
    while(i<cap-1&&(uint64_t)a+2*(uint32_t)i+1<c->mem_size){
        uint16_t w=mem_r16(c,a+2*(uint32_t)i); if(!w) break;
        out[i++]=(char)(w<128?w:'?'); }
    out[i]=0; return i; }
static void put_str(Cpu*c,uint32_t a,const char*s,uint32_t cap){
    if(!a) return; uint32_t i=0;
    while(s[i]&&i+1<cap&&(uint64_t)a+i<c->mem_size){ c->mem[a+i]=(uint8_t)s[i]; i++; } /* phase150 */
    if((uint64_t)a+i<c->mem_size) c->mem[a+i]=0; }
static void put_wstr(Cpu*c,uint32_t a,const char*s,uint32_t cap){
    if(!a) return; uint32_t i=0;
    while(s[i]&&i+1<cap&&(uint64_t)a+2*(uint64_t)i+1<c->mem_size){ mem_w16(c,a+2*i,(uint8_t)s[i]); i++; } /* phase150 */
    if((uint64_t)a+2*(uint64_t)i+1<c->mem_size) mem_w16(c,a+2*i,0); }
static uint32_t guest_dup(Cpu*c,const char*s){
    uint32_t p=ac4_heap_alloc(c,(uint32_t)strlen(s)+1,0);
    if(p) put_str(c,p,s,(uint32_t)strlen(s)+1); return p; }
static uint64_t mono_ms(void){
    struct timespec ts;
#ifdef AC4_IOS_SHIM
    clock_gettime(6,&ts);
#else
    clock_gettime(CLOCK_MONOTONIC,&ts);
#endif
    return (uint64_t)ts.tv_sec*1000ull+(uint64_t)(ts.tv_nsec/1000000); }

/* Round24 census (see kernel32.h Ac4Net24Stats). */
static Ac4Net24Stats net24;
#define N24(f) __atomic_fetch_add(&net24.f,1,__ATOMIC_RELAXED)
void ac4_net24_stats(Ac4Net24Stats*out){
    if(!out) return; memset(out,0,sizeof*out);
    uint64_t*dst=(uint64_t*)out; const uint64_t*src=(const uint64_t*)&net24;
    for(unsigned i=0;i<sizeof(Ac4Net24Stats)/sizeof(uint64_t);i++)
        dst[i]=__atomic_load_n(&src[i],__ATOMIC_RELAXED);
    ac4_k32_net24_stats(out); }

/* ---- fake COM objects: vtable entries are dynamic stub VAs ---- */
#define COM_VA_BASE 0x7e000000u
#define COM_METHODS 128
static uint32_t com_vtable_va;
static const char*com_names[256]; static int com_count;
static void com_dispatch(Cpu*c,int method){
    fprintf(stderr,"AC4 COM method %d called this=0x%x args=%08x %08x %08x %08x (fake, S_OK)\n",
            method,arg(c,0),arg(c,1),arg(c,2),arg(c,3),arg(c,4));
    /* QueryInterface/AddRef/Release + everything: S_OK / refcount 2.
     * Out-params are NOT guessed here; boot trace will show where a
     * real object is needed (Metal layer phase). */
    ret_s(c,method==1||method==2?2:0,8);
}
#define COM_STUB(n) static void com_stub_##n(Cpu*c){ com_dispatch(c,n); }
COM_STUB(0) COM_STUB(1) COM_STUB(2) COM_STUB(3) COM_STUB(4) COM_STUB(5) COM_STUB(6) COM_STUB(7) COM_STUB(8) COM_STUB(9) COM_STUB(10) COM_STUB(11) COM_STUB(12) COM_STUB(13) COM_STUB(14) COM_STUB(15) COM_STUB(16) COM_STUB(17) COM_STUB(18) COM_STUB(19) COM_STUB(20) COM_STUB(21) COM_STUB(22) COM_STUB(23) COM_STUB(24) COM_STUB(25) COM_STUB(26) COM_STUB(27) COM_STUB(28) COM_STUB(29) COM_STUB(30) COM_STUB(31) COM_STUB(32) COM_STUB(33) COM_STUB(34) COM_STUB(35) COM_STUB(36) COM_STUB(37) COM_STUB(38) COM_STUB(39) COM_STUB(40) COM_STUB(41) COM_STUB(42) COM_STUB(43) COM_STUB(44) COM_STUB(45) COM_STUB(46) COM_STUB(47) COM_STUB(48) COM_STUB(49) COM_STUB(50) COM_STUB(51) COM_STUB(52) COM_STUB(53) COM_STUB(54) COM_STUB(55) COM_STUB(56) COM_STUB(57) COM_STUB(58) COM_STUB(59) COM_STUB(60) COM_STUB(61) COM_STUB(62) COM_STUB(63) 
static Ac4Fn com_stubs[64]={
 com_stub_0,com_stub_1,com_stub_2,com_stub_3,com_stub_4,com_stub_5,com_stub_6,com_stub_7,com_stub_8,com_stub_9,com_stub_10,com_stub_11,com_stub_12,com_stub_13,com_stub_14,com_stub_15,com_stub_16,com_stub_17,com_stub_18,com_stub_19,com_stub_20,com_stub_21,com_stub_22,com_stub_23,com_stub_24,com_stub_25,com_stub_26,com_stub_27,com_stub_28,com_stub_29,com_stub_30,com_stub_31,com_stub_32,com_stub_33,com_stub_34,com_stub_35,com_stub_36,com_stub_37,com_stub_38,com_stub_39,com_stub_40,com_stub_41,com_stub_42,com_stub_43,com_stub_44,com_stub_45,com_stub_46,com_stub_47,com_stub_48,com_stub_49,com_stub_50,com_stub_51,com_stub_52,com_stub_53,com_stub_54,com_stub_55,com_stub_56,com_stub_57,com_stub_58,com_stub_59,com_stub_60,com_stub_61,com_stub_62,com_stub_63};
/* Round24 Steam traced interfaces. Old fake COM: 8 thiscall stubs
 * cycling method%8, every method returned 1 and cleaned ZERO stack
 * args (thiscall callee-cleanup: any Steam method with args left
 * esp high and corrupted the caller), and every SteamUserStats()
 * call minted a fresh object (real API returns a singleton).
 * Tables below are the 2013-era SDK vtable order/nargs for the
 * three interfaces the guest imports; returns keep the proven
 * eax=1 shape, out-params are zeroed, string getters return a
 * cached empty string, 64-bit getters zero edx. */
typedef struct { const char*name; int8_t nargs; int8_t out_arg;
                 int8_t kind; } SteamMethod; /* kind 0 int 1 str 2 id64 */
#define SM(n,a,o,k) {n,a,o,k}
static const SteamMethod steam_stats_m[]={
 SM("RequestCurrentStats",0,-1,0),SM("GetStatI",2,1,0),
 SM("GetStatF",2,1,0),SM("SetStatI",2,-1,0),SM("SetStatF",2,-1,0),
 SM("UpdateAvgRateStat",4,-1,0),SM("GetAchievement",2,1,0),
 SM("SetAchievement",1,-1,0),SM("ClearAchievement",1,-1,0),
 SM("GetAchievementAndUnlockTime",3,1,0),SM("StoreStats",0,-1,0),
 SM("GetAchievementIcon",1,-1,0),
 SM("GetAchievementDisplayAttribute",2,-1,1),
 SM("IndicateAchievementProgress",3,-1,0),
 SM("GetNumAchievements",0,-1,0),SM("GetAchievementName",1,-1,1),
 SM("RequestUserStats",2,-1,0),SM("GetUserStatI",4,3,0),
 SM("GetUserStatF",4,3,0),SM("GetUserAchievement",4,3,0),
 SM("ResetAllStats",1,-1,0),SM("FindOrCreateLeaderboard",3,-1,0),
 SM("FindLeaderboard",1,-1,0),SM("GetLeaderboardName",1,-1,1),
 SM("GetLeaderboardEntryCount",1,-1,0),
 SM("GetLeaderboardSortMethod",1,-1,0),
 SM("GetLeaderboardDisplayType",1,-1,0),
 SM("DownloadLeaderboardEntries",4,-1,0),
 SM("DownloadLeaderboardEntriesForUsers",3,-1,0),
 SM("GetDownloadedLeaderboardEntry",5,2,0),
 SM("UploadLeaderboardScore",5,-1,0),
 SM("GetNumberOfCurrentPlayers",0,-1,0),
 SM("RequestGlobalStats",1,-1,0),SM("GetGlobalStatI",2,1,0),
 SM("GetGlobalStatD",2,1,0),SM("GetGlobalStatHistoryI",3,1,0),
 SM("GetGlobalStatHistoryD",3,1,0)};
static const SteamMethod steam_utils_m[]={
 SM("GetSecondsSinceAppActive",0,-1,0),
 SM("GetSecondsSinceComputerActive",0,-1,0),
 SM("GetConnectedUniverse",0,-1,0),SM("GetServerRealTime",0,-1,0),
 SM("GetIPCountry",0,-1,1),SM("GetImageSize",3,1,0),
 SM("GetImageRGBA",3,-1,0),SM("GetCSERIPPort",2,0,0),
 SM("GetCurrentBatteryPower",0,-1,0),SM("GetAppID",0,-1,0),
 SM("SetOverlayNotificationPosition",1,-1,0),
 SM("IsAPICallCompleted",3,2,0),SM("GetAPICallFailureReason",2,-1,0),
 SM("GetAPICallResult",6,4,0),SM("RunFrame",0,-1,0),
 SM("GetIPCCallCount",0,-1,0),SM("SetWarningMessageHook",1,-1,0),
 SM("IsOverlayEnabled",0,-1,0),SM("BOverlayNeedsPresent",0,-1,0),
 SM("CheckFileSignature",1,-1,0),SM("ShowGamepadTextInput",5,-1,0),
 SM("GetEnteredGamepadTextLength",0,-1,0),
 SM("GetEnteredGamepadText",2,-1,0),SM("GetSteamUILanguage",0,-1,1),
 SM("IsSteamRunningInVR",0,-1,0),
 SM("SetOverlayNotificationInset",2,-1,0),
 SM("IsSteamInBigPictureMode",0,-1,0),SM("StartVRDashboard",0,-1,0),
 SM("IsVRHeadsetStreamingEnabled",0,-1,0),
 SM("SetVRHeadsetStreamingEnabled",1,-1,0),
 SM("IsSteamChinaLauncher",0,-1,0)};
static const SteamMethod steam_friends_m[]={
 SM("GetPersonaName",0,-1,1),SM("SetPersonaName",1,-1,0),
 SM("GetPersonaState",0,-1,0),SM("GetFriendCount",1,-1,0),
 SM("GetFriendByIndex",2,-1,2),SM("GetFriendRelationship",2,-1,0),
 SM("GetFriendPersonaState",2,-1,0),SM("GetFriendPersonaName",2,-1,1),
 SM("GetFriendGamePlayed",3,2,0),
 SM("GetFriendPersonaNameHistory",3,-1,1),
 SM("GetFriendSteamLevel",2,-1,0),SM("GetPlayerNickname",2,-1,1),
 SM("GetFriendsGroupCount",0,-1,0),
 SM("GetFriendsGroupIDByIndex",1,-1,0),
 SM("GetFriendsGroupName",1,-1,1),
 SM("GetFriendsGroupMembersCount",1,-1,0),
 SM("GetFriendsGroupMembersList",3,-1,0),SM("HasFriend",3,-1,0),
 SM("GetClanCount",0,-1,0),SM("GetClanByIndex",1,-1,2),
 SM("GetClanName",2,-1,1),SM("GetClanTag",2,-1,1),
 SM("GetClanActivityCounts",5,2,0),
 SM("DownloadClanActivityCounts",2,-1,0),
 SM("GetFriendCountFromSource",2,-1,0),
 SM("GetFriendFromSourceByIndex",3,-1,2),
 SM("IsUserInSource",4,-1,0),SM("SetInGameVoiceSpeaking",3,-1,0),
 SM("ActivateGameOverlay",1,-1,0),
 SM("ActivateGameOverlayToUser",3,-1,0),
 SM("ActivateGameOverlayToWebPage",1,-1,0),
 SM("ActivateGameOverlayToStore",2,-1,0),SM("SetPlayedWith",2,-1,0),
 SM("ActivateGameOverlayInviteDialog",2,-1,0),
 SM("GetSmallFriendAvatar",2,-1,0),SM("GetMediumFriendAvatar",2,-1,0),
 SM("GetLargeFriendAvatar",2,-1,0),
 SM("RequestUserInformation",3,-1,0),
 SM("RequestClanOfficerList",2,-1,0),SM("GetClanOwner",2,-1,2),
 SM("GetClanOfficerCount",2,-1,0),
 SM("GetClanOfficerByIndex",3,-1,2),SM("GetUserRestrictions",0,-1,0)};
static const struct{const char*name; const SteamMethod*m; int n;}
steam_ifaces[3]={
 {"SteamUserStats",steam_stats_m,
  (int)(sizeof steam_stats_m/sizeof steam_stats_m[0])},
 {"SteamUtils",steam_utils_m,
  (int)(sizeof steam_utils_m/sizeof steam_utils_m[0])},
 {"SteamFriends",steam_friends_m,
  (int)(sizeof steam_friends_m/sizeof steam_friends_m[0])}};
static uint32_t steam_vtables[3], steam_objs[3], steam_empty_str;
static void steam_dispatch(Cpu*c,int iface,int method){
    N24(steam_method);
    const SteamMethod*M=(method<steam_ifaces[iface].n)?
        &steam_ifaces[iface].m[method]:NULL;
    static unsigned sn[3][48]; unsigned k=0;
    if(method<48) k=++sn[iface][method];
    if(k<=2||k%1000==0)
        fprintf(stderr,"AC4 Steam %s::%s #%u this=0x%x args=%08x %08x %08x\n",
            steam_ifaces[iface].name,M?M->name:"?",k,c->ecx,
            arg(c,0),arg(c,1),arg(c,2));
    uint32_t ret=1;
    /* phase165: ac4_metal_second_out_ok, inlined via
     * gok; a required out that does not fit guest
     * memory fails the call instead of true+garbage. */
    int out_ok=1;
    if(M&&M->out_arg>=0){
        if(!gok(c,arg(c,M->out_arg),4)) out_ok=0;
        else mem_w32(c,arg(c,M->out_arg),0);
        if(method==9&&M->out_arg+1<M->nargs){
            if(!gok(c,arg(c,M->out_arg+1),4)) out_ok=0;
            else mem_w32(c,arg(c,M->out_arg+1),0); } }
    if(M&&M->kind==1){
        if(!steam_empty_str) steam_empty_str=guest_dup(c,"");
        ret=steam_empty_str; }
    if(M&&M->kind==2){ ret=0; c->edx=0; }
    /* GetImageSize second out, GetCSERIPPort port out */
    if(iface==1&&method==5){
        if(!gok(c,arg(c,2),4)) out_ok=0;
        else mem_w32(c,arg(c,2),0); }
    if(iface==1&&method==7){
        if(!gok(c,arg(c,1),2)) out_ok=0;
        else mem_w16(c,arg(c,1),0); }
    if(M&&M->kind==0&&M->out_arg>=0&&!out_ok) ret=0;
    ret_s(c,ret,M?M->nargs:0); }
#define STEAM_STUB(i,m) static void steam_stub_##i##_##m(Cpu*c){ \
    steam_dispatch(c,i,m); }
STEAM_STUB(0,0)
STEAM_STUB(0,1)
STEAM_STUB(0,2)
STEAM_STUB(0,3)
STEAM_STUB(0,4)
STEAM_STUB(0,5)
STEAM_STUB(0,6)
STEAM_STUB(0,7)
STEAM_STUB(0,8)
STEAM_STUB(0,9)
STEAM_STUB(0,10)
STEAM_STUB(0,11)
STEAM_STUB(0,12)
STEAM_STUB(0,13)
STEAM_STUB(0,14)
STEAM_STUB(0,15)
STEAM_STUB(0,16)
STEAM_STUB(0,17)
STEAM_STUB(0,18)
STEAM_STUB(0,19)
STEAM_STUB(0,20)
STEAM_STUB(0,21)
STEAM_STUB(0,22)
STEAM_STUB(0,23)
STEAM_STUB(0,24)
STEAM_STUB(0,25)
STEAM_STUB(0,26)
STEAM_STUB(0,27)
STEAM_STUB(0,28)
STEAM_STUB(0,29)
STEAM_STUB(0,30)
STEAM_STUB(0,31)
STEAM_STUB(0,32)
STEAM_STUB(0,33)
STEAM_STUB(0,34)
STEAM_STUB(0,35)
STEAM_STUB(0,36)
STEAM_STUB(0,37)
STEAM_STUB(0,38)
STEAM_STUB(0,39)
STEAM_STUB(0,40)
STEAM_STUB(0,41)
STEAM_STUB(0,42)
STEAM_STUB(0,43)
STEAM_STUB(0,44)
STEAM_STUB(0,45)
STEAM_STUB(0,46)
STEAM_STUB(0,47)
STEAM_STUB(1,0)
STEAM_STUB(1,1)
STEAM_STUB(1,2)
STEAM_STUB(1,3)
STEAM_STUB(1,4)
STEAM_STUB(1,5)
STEAM_STUB(1,6)
STEAM_STUB(1,7)
STEAM_STUB(1,8)
STEAM_STUB(1,9)
STEAM_STUB(1,10)
STEAM_STUB(1,11)
STEAM_STUB(1,12)
STEAM_STUB(1,13)
STEAM_STUB(1,14)
STEAM_STUB(1,15)
STEAM_STUB(1,16)
STEAM_STUB(1,17)
STEAM_STUB(1,18)
STEAM_STUB(1,19)
STEAM_STUB(1,20)
STEAM_STUB(1,21)
STEAM_STUB(1,22)
STEAM_STUB(1,23)
STEAM_STUB(1,24)
STEAM_STUB(1,25)
STEAM_STUB(1,26)
STEAM_STUB(1,27)
STEAM_STUB(1,28)
STEAM_STUB(1,29)
STEAM_STUB(1,30)
STEAM_STUB(1,31)
STEAM_STUB(1,32)
STEAM_STUB(1,33)
STEAM_STUB(1,34)
STEAM_STUB(1,35)
STEAM_STUB(1,36)
STEAM_STUB(1,37)
STEAM_STUB(1,38)
STEAM_STUB(1,39)
STEAM_STUB(1,40)
STEAM_STUB(1,41)
STEAM_STUB(1,42)
STEAM_STUB(1,43)
STEAM_STUB(1,44)
STEAM_STUB(1,45)
STEAM_STUB(1,46)
STEAM_STUB(1,47)
STEAM_STUB(2,0)
STEAM_STUB(2,1)
STEAM_STUB(2,2)
STEAM_STUB(2,3)
STEAM_STUB(2,4)
STEAM_STUB(2,5)
STEAM_STUB(2,6)
STEAM_STUB(2,7)
STEAM_STUB(2,8)
STEAM_STUB(2,9)
STEAM_STUB(2,10)
STEAM_STUB(2,11)
STEAM_STUB(2,12)
STEAM_STUB(2,13)
STEAM_STUB(2,14)
STEAM_STUB(2,15)
STEAM_STUB(2,16)
STEAM_STUB(2,17)
STEAM_STUB(2,18)
STEAM_STUB(2,19)
STEAM_STUB(2,20)
STEAM_STUB(2,21)
STEAM_STUB(2,22)
STEAM_STUB(2,23)
STEAM_STUB(2,24)
STEAM_STUB(2,25)
STEAM_STUB(2,26)
STEAM_STUB(2,27)
STEAM_STUB(2,28)
STEAM_STUB(2,29)
STEAM_STUB(2,30)
STEAM_STUB(2,31)
STEAM_STUB(2,32)
STEAM_STUB(2,33)
STEAM_STUB(2,34)
STEAM_STUB(2,35)
STEAM_STUB(2,36)
STEAM_STUB(2,37)
STEAM_STUB(2,38)
STEAM_STUB(2,39)
STEAM_STUB(2,40)
STEAM_STUB(2,41)
STEAM_STUB(2,42)
STEAM_STUB(2,43)
STEAM_STUB(2,44)
STEAM_STUB(2,45)
STEAM_STUB(2,46)
STEAM_STUB(2,47)
static Ac4Fn steam_stubs[3][48]={
 {steam_stub_0_0,steam_stub_0_1,steam_stub_0_2,steam_stub_0_3,steam_stub_0_4,steam_stub_0_5,steam_stub_0_6,steam_stub_0_7,steam_stub_0_8,steam_stub_0_9,steam_stub_0_10,steam_stub_0_11,steam_stub_0_12,steam_stub_0_13,steam_stub_0_14,steam_stub_0_15,steam_stub_0_16,steam_stub_0_17,steam_stub_0_18,steam_stub_0_19,steam_stub_0_20,steam_stub_0_21,steam_stub_0_22,steam_stub_0_23,steam_stub_0_24,steam_stub_0_25,steam_stub_0_26,steam_stub_0_27,steam_stub_0_28,steam_stub_0_29,steam_stub_0_30,steam_stub_0_31,steam_stub_0_32,steam_stub_0_33,steam_stub_0_34,steam_stub_0_35,steam_stub_0_36,steam_stub_0_37,steam_stub_0_38,steam_stub_0_39,steam_stub_0_40,steam_stub_0_41,steam_stub_0_42,steam_stub_0_43,steam_stub_0_44,steam_stub_0_45,steam_stub_0_46,steam_stub_0_47},
 {steam_stub_1_0,steam_stub_1_1,steam_stub_1_2,steam_stub_1_3,steam_stub_1_4,steam_stub_1_5,steam_stub_1_6,steam_stub_1_7,steam_stub_1_8,steam_stub_1_9,steam_stub_1_10,steam_stub_1_11,steam_stub_1_12,steam_stub_1_13,steam_stub_1_14,steam_stub_1_15,steam_stub_1_16,steam_stub_1_17,steam_stub_1_18,steam_stub_1_19,steam_stub_1_20,steam_stub_1_21,steam_stub_1_22,steam_stub_1_23,steam_stub_1_24,steam_stub_1_25,steam_stub_1_26,steam_stub_1_27,steam_stub_1_28,steam_stub_1_29,steam_stub_1_30,steam_stub_1_31,steam_stub_1_32,steam_stub_1_33,steam_stub_1_34,steam_stub_1_35,steam_stub_1_36,steam_stub_1_37,steam_stub_1_38,steam_stub_1_39,steam_stub_1_40,steam_stub_1_41,steam_stub_1_42,steam_stub_1_43,steam_stub_1_44,steam_stub_1_45,steam_stub_1_46,steam_stub_1_47},
 {steam_stub_2_0,steam_stub_2_1,steam_stub_2_2,steam_stub_2_3,steam_stub_2_4,steam_stub_2_5,steam_stub_2_6,steam_stub_2_7,steam_stub_2_8,steam_stub_2_9,steam_stub_2_10,steam_stub_2_11,steam_stub_2_12,steam_stub_2_13,steam_stub_2_14,steam_stub_2_15,steam_stub_2_16,steam_stub_2_17,steam_stub_2_18,steam_stub_2_19,steam_stub_2_20,steam_stub_2_21,steam_stub_2_22,steam_stub_2_23,steam_stub_2_24,steam_stub_2_25,steam_stub_2_26,steam_stub_2_27,steam_stub_2_28,steam_stub_2_29,steam_stub_2_30,steam_stub_2_31,steam_stub_2_32,steam_stub_2_33,steam_stub_2_34,steam_stub_2_35,steam_stub_2_36,steam_stub_2_37,steam_stub_2_38,steam_stub_2_39,steam_stub_2_40,steam_stub_2_41,steam_stub_2_42,steam_stub_2_43,steam_stub_2_44,steam_stub_2_45,steam_stub_2_46,steam_stub_2_47},
};
static uint32_t steam_iface_obj(Cpu*c,int iface){
    N24(steam_iface);
    if(steam_objs[iface]) return steam_objs[iface];
    if(!steam_vtables[iface]){
        steam_vtables[iface]=ac4_heap_alloc(c,48*4,1);
        if(!steam_vtables[iface]) return 0; /* phase155 */
        for(int m=0;m<48;m++){
            uint32_t va=0x7e180000u+(uint32_t)iface*0x1000u+4u*(uint32_t)m;
            mem_w32(c,steam_vtables[iface]+4u*(uint32_t)m,va);
            ac4_register_fn_dynamic(va,steam_stubs[iface][m]); } }
    steam_objs[iface]=ac4_heap_alloc(c,64,1);
    if(steam_objs[iface]) mem_w32(c,steam_objs[iface],steam_vtables[iface]);
    fprintf(stderr,"AC4 Steam singleton %s at 0x%x\n",
            steam_ifaces[iface].name,steam_objs[iface]);
    return steam_objs[iface]; }
uint32_t ac4_fake_com(Cpu*c,const char*name){
    for(int i=0;i<3;i++) if(!strcmp(name,steam_ifaces[i].name))
        return steam_iface_obj(c,i); /* round24 traced singleton */
    if(!com_vtable_va){
        com_vtable_va=ac4_heap_alloc(c,COM_METHODS*4,1);
        if(!com_vtable_va) return 0; /* phase155 */
        for(int i=0;i<COM_METHODS;i++){
            uint32_t va=COM_VA_BASE+4*(uint32_t)i;
            mem_w32(c,com_vtable_va+4*(uint32_t)i,va);
            ac4_register_fn_dynamic(va,com_stubs[i&63]);
        }
    }
    uint32_t obj=ac4_heap_alloc(c,64,1);
    if(obj){ mem_w32(c,obj,com_vtable_va);
        if(com_count<256) com_names[com_count++]=name; }
    fprintf(stderr,"AC4 fake COM object %s at 0x%x\n",name,obj);
    return obj;
}

/* ---- USER32 ---- */
/* Phase 10 message queue + Round22 window/class/DC state.
 * Old defects: one global wndproc (registering a second class
 * hijacked dispatch), every CreateWindow returned the same hwnd
 * and DestroyWindow invalidated nothing, PeekMessage only looked
 * at the queue head (filtered waits missed later matches and
 * thread messages), DispatchMessage called the wndproc for
 * WM_QUIT, TranslateMessage never made WM_CHAR, AdjustWindowRect
 * and SystemParametersInfo were no-ops (SPI zeroed pvParam),
 * GetSystemMetrics knew 6 indices, MessageBox always IDOK.
 * Main window keeps FAKE_HWND and the phase-10 activation queue
 * exactly; extra windows get distinct hwnds/procs. */
#define FAKE_HWND 0x10001u
#define DESKTOP_HWND 0x10002u
static Ac4Win22Stats win22b;
#define B22(f) __atomic_fetch_add(&win22b.f,1,__ATOMIC_RELAXED)
void ac4_boot_win22_stats(Ac4Win22Stats*out){
    if(!out) return;
    uint64_t*dst=(uint64_t*)out; const uint64_t*src=(const uint64_t*)&win22b;
    for(unsigned i=0;i<sizeof(Ac4Win22Stats)/sizeof(uint64_t);i++)
        dst[i]+=__atomic_load_n(&src[i],__ATOMIC_RELAXED); }

static void set_last_err(Cpu*c,uint32_t e){ ac4_teb_w32(c,0x34,e); }
static int ci_eq_b(const char*a,const char*b){
    while(*a&&*b){ char x=*a++,y=*b++;
        if(x>='A'&&x<='Z')x+=32; if(y>='A'&&y<='Z')y+=32;
        if(x!=y) return 0; } return *a==*b; }
typedef struct { char name[64]; uint32_t proc,style,atom; int used; } WinClass;
static WinClass win_classes[16];
static uint32_t guest_wndproc; /* last registered (fallback) */
typedef struct { uint32_t hwnd,proc,style,exstyle,instance,id,userdata;
                 uint32_t w,h; int used,visible,iconic,is_main;
                 char cls[64]; uint32_t longs[16]; } WinState;
static WinState wins[8];
static WinState*win_find(uint32_t hwnd){
    for(int i=0;i<8;i++) if(wins[i].used&&wins[i].hwnd==hwnd) return &wins[i];
    return NULL; }
static WinState*win_main(void){
    for(int i=0;i<8;i++) if(wins[i].used&&wins[i].is_main) return &wins[i];
    return NULL; }
typedef struct { uint32_t hwnd,msg,w,l; } Ac4Msg;
static Ac4Msg msg_q[64]; static int msg_head,msg_tail;
static int msg_post(uint32_t hwnd,uint32_t msg,uint32_t w,uint32_t l){
    int next=(msg_tail+1)%64;
    if(next==msg_head){ B22(queue_full); return 0; }
    msg_q[msg_tail]=(Ac4Msg){hwnd,msg,w,l}; msg_tail=next;
    fprintf(stderr,"AC4 msg queue hwnd=0x%x msg=0x%x w=0x%x l=0x%x\n",
            hwnd,msg,w,l);
    return 1; }
static void queue_activation(void){
    static int done; if(done) return; done=1;
    msg_post(FAKE_HWND,0x0018,1,0);            /* WM_SHOWWINDOW TRUE */
    msg_post(FAKE_HWND,0x001c,1,0);            /* WM_ACTIVATEAPP TRUE */
    msg_post(FAKE_HWND,0x0006,1,0);            /* WM_ACTIVATE WA_ACTIVE */
    msg_post(FAKE_HWND,0x0007,0,0);            /* WM_SETFOCUS */
    msg_post(FAKE_HWND,0x0005,0,(ac4_display_h()<<16)|ac4_display_w());
    msg_post(FAKE_HWND,0x000f,0,0);            /* WM_PAINT */
}
/* phase210: ac4_metal_register_class_ok inlined;
 * was registration for atom 0 ("#0") and for a
 * guest-unreadable/unterminated class-name prefix
 * too. Nonzero atom/readable non-empty name exact
 * prior (long names truncated exact prior). */
static int register_class_name(Cpu*c,uint32_t v,char*name,int cap){
    if(v>0xffffu){ int n=gstr(c,v,name,cap);
        return n>=cap-1||(n>0&&gok(c,v+(uint32_t)n,1)&&
                          c->mem[v+(uint32_t)n]==0); }
    snprintf(name,(size_t)cap,"#%u",v); return v!=0; }
static uint32_t register_class(Cpu*c,uint32_t proc,uint32_t style,
                               const char*name,int class_ok){
    B22(class_reg);
    if(!class_ok||!proc||!name||!name[0]){
        set_last_err(c,87); return 0; }
    for(int i=0;i<16;i++) if(win_classes[i].used
        &&ci_eq_b(win_classes[i].name,name)){
        B22(class_dup); set_last_err(c,1410); /* CLASS_ALREADY_EXISTS */
        return 0; }
    for(int i=0;i<16;i++) if(!win_classes[i].used){
        WinClass*w=&win_classes[i]; memset(w,0,sizeof*w);
        snprintf(w->name,sizeof w->name,"%s",name);
        w->proc=proc; w->style=style; w->atom=0xc001u+(uint32_t)i;
        w->used=1; guest_wndproc=proc;
        fprintf(stderr,"AC4 RegisterClass %s wndproc=0x%x atom=0x%x\n",
                name,proc,w->atom);
        return w->atom; }
    set_last_err(c,8); return 0; }
void ac4_boot_RegisterClassExA(Cpu*c){
    /* WNDCLASSEXA 48B: cbSize,style,lpfnWndProc+8,...,lpszClassName+40 */
    uint32_t a=arg(c,0); char name[64]={0};
    if(!gok(c,a,48)||mem_r32(c,a)<48){ set_last_err(c,87);
        ret_s(c,0,1); return; }
    int class_ok=register_class_name(c,mem_r32(c,a+40),
                                     name,sizeof name);
    ret_s(c,register_class(c,mem_r32(c,a+8),mem_r32(c,a+4),
                           name,class_ok),1); }
void ac4_boot_RegisterClassA(Cpu*c){
    /* WNDCLASSA 40B: style,lpfnWndProc+4,...,lpszClassName+36 */
    uint32_t a=arg(c,0); char name[64]={0};
    if(!gok(c,a,40)){ set_last_err(c,87); ret_s(c,0,1); return; }
    int class_ok=register_class_name(c,mem_r32(c,a+36),
                                     name,sizeof name);
    ret_s(c,register_class(c,mem_r32(c,a+4),mem_r32(c,a),
                           name,class_ok),1); }
void ac4_boot_UnregisterClassA(Cpu*c){
    /* phase211: ac4_metal_unregister_atom_match inlined;
     * was "#<atom>" matched against names, so an issued
     * atom never unregistered. String path exact prior. */
    char name[64]={0};
    if(arg(c,0)<=0xffffu){
        for(int i=0;i<16;i++) if(win_classes[i].used
            &&arg(c,0)&&win_classes[i].atom==arg(c,0)){
            char atom_name[64];
            snprintf(atom_name,sizeof atom_name,"#%u",arg(c,0));
            for(int j=0;j<8;j++) if(wins[j].used
                &&(ci_eq_b(wins[j].cls,win_classes[i].name)
                   ||ci_eq_b(wins[j].cls,atom_name))){
                set_last_err(c,1412); ret_s(c,0,2); return; }
            win_classes[i].used=0; ret_s(c,1,2); return; }
        set_last_err(c,1411); ret_s(c,0,2); return; }
    gstr(c,arg(c,0),name,sizeof name);
    for(int i=0;i<8;i++) if(wins[i].used&&ci_eq_b(wins[i].cls,name)){
        set_last_err(c,1412); ret_s(c,0,2); return; } /* HAS_WINDOWS */
    for(int i=0;i<16;i++) if(win_classes[i].used
        &&ci_eq_b(win_classes[i].name,name)){
        win_classes[i].used=0; ret_s(c,1,2); return; }
    set_last_err(c,1411); ret_s(c,0,2); } /* CLASS_DOES_NOT_EXIST */
void ac4_boot_CreateWindowExA(Cpu*c){
    /* phase209: ac4_metal_create_window_ok inlined;
     * was a window for NULL/empty/unreadable class
     * names and unreadable titles too. Atom/readable
     * class and NULL/readable title exact prior
     * (long strings truncated exact prior). */
    char cls[128]={0},title[256]={0}; int class_ok,title_ok=1;
    if(arg(c,1)>0xffffu){ int n=gstr(c,arg(c,1),cls,sizeof cls);
        class_ok=n>=(int)sizeof cls-1||(n>0&&
            gok(c,arg(c,1)+(uint32_t)n,1)&&
            c->mem[arg(c,1)+(uint32_t)n]==0); }
    else { snprintf(cls,sizeof cls,"#%u",arg(c,1));
        class_ok=arg(c,1)!=0; }
    if(arg(c,2)){ int n=gstr(c,arg(c,2),title,sizeof title);
        title_ok=n>=(int)sizeof title-1||(n>=0&&
            gok(c,arg(c,2)+(uint32_t)n,1)&&
            c->mem[arg(c,2)+(uint32_t)n]==0); }
    B22(win_create);
    if(!class_ok||!title_ok){ set_last_err(c,87);
        ret_s(c,0,12); return; }
    fprintf(stderr,"AC4 CreateWindowExA class=%s title=%s %dx%d\n",cls,title,
            (int)arg(c,6),(int)arg(c,7));
    WinClass*wc=NULL;
    for(int i=0;i<16;i++) if(win_classes[i].used
        &&ci_eq_b(win_classes[i].name,cls)) wc=&win_classes[i];
    int is_static=ci_eq_b(cls,"STATIC")||ci_eq_b(cls,"Button")
        ||ci_eq_b(cls,"Edit");
    WinState*ws=NULL;
    for(int i=0;i<8;i++) if(!wins[i].used){ ws=&wins[i]; break; }
    if(!ws){ set_last_err(c,8); ret_s(c,0,12); return; }
    memset(ws,0,sizeof*ws);
    ws->used=1; ws->is_main=!is_static&&!win_main();
    ws->hwnd=ws->is_main?FAKE_HWND:0x10003u+(uint32_t)(ws-wins);
    if(win_find(ws->hwnd)&&!ws->is_main) ws->hwnd+=0x10;
    ws->proc=wc?wc->proc:guest_wndproc;
    ws->exstyle=arg(c,0); ws->style=arg(c,3);
    ws->w=arg(c,6)==0x80000000u?ac4_display_w():arg(c,6);
    ws->h=arg(c,7)==0x80000000u?ac4_display_h():arg(c,7);
    if(!ws->w) ws->w=ac4_display_w();
    if(!ws->h) ws->h=ac4_display_h();
    ws->instance=arg(c,10); ws->id=arg(c,9);
    ws->visible=!!(ws->style&0x10000000u); /* WS_VISIBLE */
    snprintf(ws->cls,sizeof ws->cls,"%s",cls);
    if(ws->is_main) queue_activation();
    ret_s(c,ws->hwnd,12); }
void ac4_boot_DestroyWindow(Cpu*c){
    WinState*ws=win_find(arg(c,0));
    if(!ws){ set_last_err(c,1400); ret_s(c,0,1); return; }
    B22(win_destroy);
    msg_post(ws->hwnd,0x0002,0,0); /* WM_DESTROY */
    ws->used=0; ret_s(c,1,1); }
void ac4_boot_ShowWindow(Cpu*c){
    WinState*ws=win_find(arg(c,0));
    if(!ws){ set_last_err(c,1400); ret_s(c,0,2); return; }
    int was=ws->visible;
    uint32_t cmd=arg(c,1);
    /* phase218: ac4_metal_show_window_cmd_ok inlined;
     * was any cmd showing the window. Valid exact. */
    if(cmd>11u){ set_last_err(c,87);
        ret_s(c,was?1:0,2); return; }
    ws->visible=cmd!=0; ws->iconic=(cmd==6||cmd==2||cmd==7);
    if(ws->is_main) queue_activation();
    ret_s(c,was?1:0,2); }
void ac4_boot_UpdateWindow(Cpu*c){
    WinState*ws=win_find(arg(c,0));
    if(!ws){ set_last_err(c,1400); ret_s(c,0,1); return; }
    msg_post(ws->hwnd,0x000f,0,0); ret_s(c,1,1); }
void ac4_boot_DefWindowProcA(Cpu*c){
    B22(defproc);
    uint32_t hwnd=arg(c,0),msg=arg(c,1);
    if(msg==0x0010){ /* WM_CLOSE: default destroys */
        WinState*ws=win_find(hwnd);
        if(ws){ B22(win_destroy); ws->used=0; }
        ret_s(c,0,4); return; }
    if(msg==0x0014){ ret_s(c,1,4); return; } /* ERASEBKGND handled */
    if(msg==0x0084){ ret_s(c,1,4); return; } /* NCHITTEST HTCLIENT */
    if(msg==0x0020){ ret_s(c,1,4); return; } /* SETCURSOR */
    ret_s(c,0,4); }
void ac4_boot_PeekMessageA(Cpu*c){
    uint32_t lp=arg(c,0),hwnd=arg(c,1),lo=arg(c,2),hi=arg(c,3),rm=arg(c,4);
    B22(peek);
    if(!lp||!gok(c,lp,28)){ set_last_err(c,87); ret_s(c,0,5); return; }
    /* phase226: ac4_metal_peek_remove_msg_ok inlined;
     * was any wRemoveMsg with bit0 removing a message.
     * Valid PM_/PM_QS_ flags exact prior. */
    if(rm&~0x046f0003u){ set_last_err(c,87);
        ret_s(c,0,5); return; }
    /* scan whole queue: filtered peek must find later matches;
     * hwnd=-1 = thread messages only (hwnd NULL, e.g. WM_QUIT) */
    for(int idx=msg_head;idx!=msg_tail;idx=(idx+1)%64){
        Ac4Msg*m=&msg_q[idx];
        int hok=!hwnd||(hwnd==0xffffffffu?m->hwnd==0:m->hwnd==hwnd);
        int mok=(!lo&&!hi)||(m->msg>=lo&&m->msg<=hi);
        if(!hok||!mok){ B22(peek_skip); continue; }
        memset(c->mem+lp,0,28);
        mem_w32(c,lp,m->hwnd); mem_w32(c,lp+4,m->msg);
        mem_w32(c,lp+8,m->w); mem_w32(c,lp+12,m->l);
        mem_w32(c,lp+16,(uint32_t)ac4_k32_tick_ms());
        if(rm&1){ /* PM_REMOVE: compact preserving order */
            for(int j=idx;j!=msg_tail;j=(j+1)%64){
                int nx=(j+1)%64; if(nx==msg_tail) break;
                msg_q[j]=msg_q[nx]; }
            msg_tail=(msg_tail+63)%64; }
        B22(peek_hit); ret_s(c,1,5); return; }
    ret_s(c,0,5); }
void ac4_boot_TranslateMessage(Cpu*c){
    uint32_t lp=arg(c,0);
    if(!gok(c,lp,16)){ ret_s(c,0,1); return; }
    uint32_t hwnd=mem_r32(c,lp),msg=mem_r32(c,lp+4),vk=mem_r32(c,lp+8);
    if(msg==0x0100||msg==0x0104){ /* KEYDOWN/SYSKEYDOWN -> WM_CHAR */
        uint32_t ch=0;
        if(vk>='A'&&vk<='Z') ch=vk+32;
        else if(vk>='0'&&vk<='9') ch=vk;
        else if(vk==0x20) ch=' ';
        else if(vk==0x0d) ch='\r';
        else if(vk==0x08) ch='\b';
        else if(vk==0x09) ch='\t';
        else if(vk==0x1b) ch=0x1b;
        if(ch&&hwnd){ msg_post(hwnd,0x0102,ch,mem_r32(c,lp+12));
            B22(translate_char); ret_s(c,1,1); return; } }
    ret_s(c,0,1); }
void ac4_boot_DispatchMessageA(Cpu*c){
    uint32_t lp=arg(c,0); uint32_t r=0; B22(dispatch);
    if(!gok(c,lp,16)){ ret_s(c,0,1); return; }
    uint32_t hwnd=mem_r32(c,lp),msg=mem_r32(c,lp+4);
    if(msg==0x0012||!hwnd){ B22(dispatch_skip); /* WM_QUIT/thread */
        ret_s(c,0,1); return; }
    WinState*ws=win_find(hwnd);
    uint32_t proc=ws?ws->proc:0;
    if(!proc){ B22(dispatch_skip); ret_s(c,0,1); return; }
    Ac4Fn fn=ac4_lookup_fn(proc);
    if(fn){ uint32_t saved=c->esp;
        ac4_push32(c,mem_r32(c,lp+12)); ac4_push32(c,mem_r32(c,lp+8));
        ac4_push32(c,msg); ac4_push32(c,hwnd);
        ac4_push32(c,0xdead0004u);
        fprintf(stderr,"AC4 DispatchMessage msg=0x%x -> wndproc 0x%x\n",
                msg,proc);
        fn(c); r=c->eax; c->esp=saved;
    } else fprintf(stderr,"AC4 DispatchMessage wndproc 0x%x not lifted\n",
                   proc);
    ret_s(c,r,1); }
void ac4_boot_PostQuitMessage(Cpu*c){
    fprintf(stderr,"AC4 PostQuitMessage %u\n",arg(c,0));
    B22(post); msg_post(0,0x0012,arg(c,0),0); ret_s(c,0,1); }
void ac4_boot_PostMessageA(Cpu*c){
    uint32_t hwnd=arg(c,0); B22(post);
    if(hwnd==0xffffu) hwnd=win_main()?FAKE_HWND:0; /* broadcast */
    if(hwnd&&hwnd!=DESKTOP_HWND&&!win_find(hwnd)){
        B22(post_bad); set_last_err(c,1400); ret_s(c,0,4); return; }
    if(!msg_post(hwnd,arg(c,1),arg(c,2),arg(c,3))){
        set_last_err(c,1816); ret_s(c,0,4); return; }
    ret_s(c,1,4); }
/* ---- GDI DC table (GetDC vs CreateDC lifetimes differ) ---- */
typedef struct { uint32_t dc,hwnd; int used,created,pixel_set; } DcState;
static DcState dcs[16];
static DcState*dc_find(uint32_t dc){
    for(int i=0;i<16;i++) if(dcs[i].used&&dcs[i].dc==dc) return &dcs[i];
    return NULL; }
static uint32_t dc_new(uint32_t hwnd,int created){
    for(int i=0;i<16;i++) if(!dcs[i].used){
        dcs[i]=(DcState){0x20001u+(uint32_t)i*4,hwnd,1,created,0};
        B22(gdi_dc); return dcs[i].dc; }
    B22(gdi_bad); return 0; }
void ac4_boot_GetDC(Cpu*c){
    uint32_t hwnd=arg(c,0);
    if(hwnd&&hwnd!=DESKTOP_HWND&&!win_find(hwnd)){
        B22(gdi_bad); set_last_err(c,1400); ret_s(c,0,1); return; }
    ret_s(c,dc_new(hwnd,0),1); }
void ac4_boot_ReleaseDC(Cpu*c){
    DcState*d=dc_find(arg(c,1));
    if(!d||d->created||d->hwnd!=arg(c,0)){
        B22(gdi_bad); ret_s(c,0,2); return; }
    d->used=0; ret_s(c,1,2); }
/* phase204: ac4_metal_load_resource_name_ok inlined;
 * was a handle for NULL/unreadable names too. Integer
 * ids and readable names exact prior. */
static int load_name_ok(Cpu*c,uint32_t a){
    if(!a) return 0;
    if(a<=0xffffu) return 1;
    char buf[256]={0}; int n=gstr(c,a,buf,sizeof buf);
    return n>0&&(n>=255||(gok(c,a+(uint32_t)n,1)&&
                          c->mem[a+(uint32_t)n]==0)); }
void ac4_boot_LoadIconA(Cpu*c){
    if(!load_name_ok(c,arg(c,1))){ B22(gdi_bad);
        set_last_err(c,87); ret_s(c,0,2); return; }
    ret_s(c,0x30001,2); }
void ac4_boot_LoadCursorA(Cpu*c){
    if(!load_name_ok(c,arg(c,1))){ B22(gdi_bad);
        set_last_err(c,87); ret_s(c,0,2); return; }
    ret_s(c,0x30002,2); }
void ac4_boot_LoadImageA(Cpu*c){
    /* phase228: ac4_metal_load_image_flags_ok inlined;
     * was fuLoad ignored, any flag word honoured.
     * Valid documented LR_ flags exact prior. */
    if(arg(c,2)>2||(arg(c,5)&~0xb0f1u)||
       !load_name_ok(c,arg(c,1))){
        B22(gdi_bad); set_last_err(c,87);
        ret_s(c,0,6); return; }
    ret_s(c,0x30010u+arg(c,2),6); }
void ac4_boot_AdjustWindowRect(Cpu*c){
    /* expand client rect by frame/caption/menu for style */
    uint32_t r=arg(c,0),style=arg(c,1),menu=arg(c,2); B22(adjust);
    if(!gok(c,r,16)){ set_last_err(c,87); ret_s(c,0,3); return; }
    int32_t l=(int32_t)mem_r32(c,r),t=(int32_t)mem_r32(c,r+4);
    int32_t rr=(int32_t)mem_r32(c,r+8),bb=(int32_t)mem_r32(c,r+12);
    int fx=0,fy=0,cap=0;
    if(style&0x00040000u){ fx=8; fy=8; }        /* THICKFRAME */
    else if(style&0x00800000u){ fx=1; fy=1; }   /* BORDER */
    if((style&0x00c00000u)==0x00c00000u) cap=23;/* CAPTION */
    l-=fx; rr+=fx; t-=fy+cap; bb+=fy;
    if(menu) t-=20;
    mem_w32(c,r,(uint32_t)l); mem_w32(c,r+4,(uint32_t)t);
    mem_w32(c,r+8,(uint32_t)rr); mem_w32(c,r+12,(uint32_t)bb);
    ret_s(c,1,3); }
void ac4_boot_SystemParametersInfoA(Cpu*c){
    uint32_t act=arg(c,0),ui=arg(c,1),pv=arg(c,2); B22(spi);
    /* phase227: ac4_metal_spi_winini_ok inlined;
     * was fWinIni ignored, any flag word honoured.
     * Valid SPIF_ flags exact prior, no pv writes. */
    if(arg(c,3)&~0x3u){ set_last_err(c,87);
        ret_s(c,0,4); return; }
    switch(act){
    case 0x30: /* SPI_GETWORKAREA */
        if(!gok(c,pv,16)){ set_last_err(c,87); ret_s(c,0,4); return; }
        mem_w32(c,pv,0); mem_w32(c,pv+4,0);
        mem_w32(c,pv+8,ac4_display_w()); mem_w32(c,pv+12,ac4_display_h());
        ret_s(c,1,4); return;
    case 0x29: /* SPI_GETNONCLIENTMETRICS: phase142 field
         * writes span 20B (ui>=40), not just the 4B head */
        if(!gok(c,pv,20)||ui<40){ set_last_err(c,87); ret_s(c,0,4); return; }
        { uint32_t n=ui<340?ui:340;
          if(gok(c,pv,n)) memset(c->mem+pv,0,n);
          mem_w32(c,pv,ui);
          if(ui>=12){ mem_w32(c,pv+4,1); mem_w32(c,pv+8,20); }
          if(ui>=20){ mem_w32(c,pv+12,8); mem_w32(c,pv+16,8); } }
        ret_s(c,1,4); return;
    case 0x03: /* SPI_GETMOUSE: 3 DWORDs */
        if(!gok(c,pv,12)){ set_last_err(c,87); ret_s(c,0,4); return; }
        mem_w32(c,pv,6); mem_w32(c,pv+4,10); mem_w32(c,pv+8,1);
        ret_s(c,1,4); return;
    case 0x16: case 0x0a: case 0x10: case 0x34: case 0x54:
        /* keyboard delay/speed, screensave/power BOOLs */
        if(!gok(c,pv,4)){ set_last_err(c,87); ret_s(c,0,4); return; }
        mem_w32(c,pv,act==0x16?1:act==0x0a?31:0);
        ret_s(c,1,4); return;
    default:
        if(act&1){ ret_s(c,1,4); return; } /* SET actions accepted */
        set_last_err(c,87); ret_s(c,0,4); return; } }
void ac4_boot_GetAsyncKeyState(Cpu*c){
    static const struct{uint16_t vk;uint8_t dik;} map[]={
      {0x1b,0x01},{0x0d,0x1c},{0x20,0x39},{0x09,0x0f},{0x10,0x2a},
      {0xa0,0x2a},{0xa1,0x36},{0x11,0x1d},{0xa2,0x1d},{0xa3,0x9d},
      {0x12,0x38},{0xa4,0x38},{0xa5,0xb8},
      {0x57,0x11},{0x41,0x1e},{0x53,0x1f},
      {0x44,0x20},{0x45,0x12},{0x51,0x10},{0x46,0x21},{0x4d,0x32},
      {0x26,0xc8},{0x28,0xd0},{0x25,0xcb},{0x27,0xcd},
      {0x08,0x0e}};
    /* phase217: ac4_metal_async_vk_ok inlined; was
     * &0xff, so vk past 255/negative wrapped onto a
     * real key. Valid codes exact prior. */
    uint32_t vk=arg(c,0), r=0; B22(async_key);
    if(vk>0xffu){ ret_s(c,0,1); return; }
    for(unsigned i=0;i<sizeof(map)/sizeof(map[0]);i++)
        if(map[i].vk==vk&&ac4_input_key_down(map[i].dik)) r=0x8000;
    if(vk==0x01&&ac4_input_mouse_button_down(0)) r=0x8000;
    if(vk==0x02&&ac4_input_mouse_button_down(1)) r=0x8000;
    if(vk==0x04&&ac4_input_mouse_button_down(2)) r=0x8000;
    /* low bit: pressed since previous call for this VK */
    static uint8_t prev_down[256];
    if(r&&!prev_down[vk]) r|=1;
    prev_down[vk]=r?1:0;
    ret_s(c,r,1); }
static uint32_t dev_notify_handles[256];
static uint32_t dev_notify_next=0x40001;
void ac4_boot_RegisterDeviceNotificationA(Cpu*c){
    /* phase214: ac4_metal_device_notify_register_ok
     * inlined; was a handle for a NULL recipient,
     * NULL/truncated filter and any Flags too. */
    uint32_t filt=arg(c,1);
    int filter_fits=gok(c,filt,12)&&mem_r32(c,filt)>=12&&
        gok(c,filt,mem_r32(c,filt));
    if(!win_find(arg(c,0))||!filter_fits||(arg(c,2)&~5u)){
        set_last_err(c,win_find(arg(c,0))?87:1400);
        ret_s(c,0,3); return; }
    for(int i=0;i<256;i++) if(!dev_notify_handles[i]){
        dev_notify_handles[i]=dev_notify_next+=4;
        ret_s(c,dev_notify_handles[i],3); return; }
    set_last_err(c,8); ret_s(c,0,3); }
void ac4_boot_RegisterDeviceNotificationW(Cpu*c){
    ac4_boot_RegisterDeviceNotificationA(c); }
void ac4_boot_UnregisterDeviceNotification(Cpu*c){
    /* phase198: ac4_metal_device_notify_handle_ok
     * inlined + issued-handle table; was TRUE for
     * any handle >=0x40001 incl. never-issued/repeat. */
    uint32_t h=arg(c,0);
    if(h>=0x40005u&&h<dev_notify_next&&((h-0x40005u)&3u)==0)
        for(int i=0;i<256;i++) if(dev_notify_handles[i]==h){
            dev_notify_handles[i]=0; ret_s(c,1,1); return; }
    set_last_err(c,6); ret_s(c,0,1); }
void ac4_boot_IsIconic(Cpu*c){
    WinState*ws=win_find(arg(c,0));
    ret_s(c,ws&&ws->iconic?1:0,1); }
void ac4_boot_IsWindow(Cpu*c){
    ret_s(c,arg(c,0)==DESKTOP_HWND||win_find(arg(c,0))?1:0,1); }
void ac4_boot_IsWindowVisible(Cpu*c){
    if(arg(c,0)==DESKTOP_HWND){ ret_s(c,1,1); return; }
    WinState*ws=win_find(arg(c,0));
    ret_s(c,ws&&ws->visible?1:0,1); }
void ac4_boot_GetDesktopWindow(Cpu*c){ ret_s(c,DESKTOP_HWND,0); }
void ac4_boot_GetActiveWindow(Cpu*c){
    ret_s(c,win_main()?FAKE_HWND:0,0); }
void ac4_boot_GetForegroundWindow(Cpu*c){
    ret_s(c,win_main()?FAKE_HWND:0,0); }
static void fill_rect(Cpu*c,uint32_t r,uint32_t w,uint32_t h){
    mem_w32(c,r,0); mem_w32(c,r+4,0); mem_w32(c,r+8,w); mem_w32(c,r+12,h); }
void ac4_boot_GetWindowRect(Cpu*c){
    uint32_t r=arg(c,1);
    if(!gok(c,r,16)){ set_last_err(c,87); ret_s(c,0,2); return; }
    if(arg(c,0)==DESKTOP_HWND){
        fill_rect(c,r,ac4_display_w(),ac4_display_h());
        ret_s(c,1,2); return; }
    WinState*ws=win_find(arg(c,0));
    if(!ws){ set_last_err(c,1400); ret_s(c,0,2); return; }
    /* 0.92 UNDO round22 main-window rect: 0.91 video/log proof
     * settings scale60% yet swap=1920x1080 (0.90: 1152x648),
     * attach_mb=1087/frame, fps1-4.5, ram_max1959. Round22 made
     * the main rect the guest CreateWindow size (ini 1920);
     * pre-round22 it was the scaled display size. Restore that
     * for the main window only; extra windows keep round22. */
    if(ws->is_main) fill_rect(c,r,ac4_display_w(),ac4_display_h());
    else fill_rect(c,r,ws->w,ws->h);
    ret_s(c,1,2); }
void ac4_boot_GetClientRect(Cpu*c){ ac4_boot_GetWindowRect(c); }
void ac4_boot_GetWindowPlacement(Cpu*c){
    uint32_t r=arg(c,1); WinState*ws=win_find(arg(c,0));
    if(!ws||!gok(c,r,44)||mem_r32(c,r)<44){
        set_last_err(c,ws?87:1400); ret_s(c,0,2); return; }
    memset(c->mem+r,0,44); mem_w32(c,r,44);
    mem_w32(c,r+8,ws->iconic?2:1); /* showCmd */
    mem_w32(c,r+12,0xffffffffu); mem_w32(c,r+16,0xffffffffu);
    /* 0.92: main placement = scaled display, as rect above. */
    mem_w32(c,r+28,ws->is_main?ac4_display_w():ws->w);
    mem_w32(c,r+32,ws->is_main?ac4_display_h():ws->h);
    ret_s(c,1,2); }
void ac4_boot_EnumDisplayDevicesA(Cpu*c){
    uint32_t dev=arg(c,2);
    /* phase221: ac4_metal_enum_display_flags_ok
     * inlined; was any dwFlags returning DISPLAY1.
     * Valid flags 0/1 exact prior. */
    if(arg(c,3)>1){ set_last_err(c,87);
        ret_s(c,0,4); return; }
    if(arg(c,1)>0){ ret_s(c,0,4); return; }
    if(!gok(c,dev,4)){ set_last_err(c,87); ret_s(c,0,4); return; }
    uint32_t cb=mem_r32(c,dev);
    if(cb<4){ set_last_err(c,87); ret_s(c,0,4); return; }
    uint32_t n=cb<424?cb:424;
    /* phase160: capped span must fit (ac4_metal_capped_struct_ok) */
    if(!gok(c,dev,n)){ set_last_err(c,87); ret_s(c,0,4); return; }
    memset(c->mem+dev,0,n);
    mem_w32(c,dev,cb);
    if(cb>=36) put_str(c,dev+4,"\\\\.\\DISPLAY1",32);
    if(cb>=164) put_str(c,dev+36,"AC4 Metal Display",128);
    if(cb>=168&&gok(c,dev,168)) mem_w32(c,dev+164,1|2); /* phase142 */
    if(cb>=296) put_str(c,dev+168,"MONITOR\\AC4",128);
    ret_s(c,1,4); }
void ac4_boot_MonitorFromWindow(Cpu*c){
    /* phase196/213: ac4_metal_monitor_from_window_ok
     * inlined; DEFAULTTONULL + non-window = NULL, and
     * flags past NEAREST(2) do not exist. */
    int is_win=arg(c,0)==DESKTOP_HWND||win_find(arg(c,0));
    if(arg(c,1)>2){ set_last_err(c,87); ret_s(c,0,2); return; }
    if(!is_win&&arg(c,1)==0){
        set_last_err(c,1400); ret_s(c,0,2); return; }
    ret_s(c,0x50001,2); }
void ac4_boot_GetMonitorInfoA(Cpu*c){
    /* phase197: ac4_metal_monitor_info_ok inlined;
     * only the issued 0x50001 monitor succeeds. */
    if(arg(c,0)!=0x50001u){
        set_last_err(c,1461); ret_s(c,0,2); return; }
    uint32_t mi=arg(c,1);
    /* phase142: field writes span 40B, not just 4B head */
    if(!gok(c,mi,40)){ set_last_err(c,87); ret_s(c,0,2); return; }
    uint32_t cb=mem_r32(c,mi);
    if(cb<40){ set_last_err(c,87); ret_s(c,0,2); return; }
    uint32_t n=cb<104?cb:104;
    /* phase160: capped span must fit (ac4_metal_capped_struct_ok) */
    if(!gok(c,mi,n)){ set_last_err(c,87); ret_s(c,0,2); return; }
    memset(c->mem+mi,0,n);
    mem_w32(c,mi,cb);
    mem_w32(c,mi+12,ac4_display_w()); mem_w32(c,mi+16,ac4_display_h());
    mem_w32(c,mi+28,ac4_display_w()); mem_w32(c,mi+32,ac4_display_h());
    mem_w32(c,mi+36,1);
    if(cb>=104) put_str(c,mi+40,"\\\\.\\DISPLAY1",32);
    ret_s(c,1,2); }
static uint32_t msgbox_result(uint32_t type){
    switch(type&0xf){
    case 1: return 1;  /* OKCANCEL -> IDOK */
    case 2: return 5;  /* ABORTRETRYIGNORE -> IDIGNORE */
    case 3: return 6;  /* YESNOCANCEL -> IDYES */
    case 4: return 6;  /* YESNO -> IDYES (was IDOK, invalid) */
    case 5: return 4;  /* RETRYCANCEL -> IDRETRY */
    case 6: return 11; /* CANCELTRYCONTINUE -> IDCONTINUE */
    default: return 1; } }
/* phase208: ac4_metal_msgbox_ok inlined; was IDOK
 * for button types 7..15 and printed uninitialised
 * buffers for unreadable text/caption. NULL strings
 * and types 0..6 exact prior (long strings truncated
 * exact prior). */
static int msgbox_str_ok(Cpu*c,uint32_t a,char*buf,int cap,int wide){
    if(!a){ buf[0]=0; return 1; }
    int n=wide?gwstr(c,a,buf,cap):gstr(c,a,buf,cap);
    if(n>=cap-1) return 1;
    if(n<0) return 0;
    return wide?(gok(c,a+2*(uint32_t)n,2)&&
                 mem_r16(c,a+2*(uint32_t)n)==0)
               :(gok(c,a+(uint32_t)n,1)&&
                 c->mem[a+(uint32_t)n]==0); }
void ac4_boot_MessageBoxA(Cpu*c){ char t[512]={0},cap[128]={0};
    int tok=msgbox_str_ok(c,arg(c,1),t,sizeof t,0);
    int cok=msgbox_str_ok(c,arg(c,2),cap,sizeof cap,0);
    B22(msgbox);
    if((arg(c,3)&0xfu)>6u||!tok||!cok){
        set_last_err(c,87); ret_s(c,0,4); return; }
    fprintf(stderr,"AC4 MessageBoxA [%s] %s\n",cap,t);
    ret_s(c,msgbox_result(arg(c,3)),4); }
void ac4_boot_MessageBoxW(Cpu*c){ char t[512]={0},cap[128]={0};
    int tok=msgbox_str_ok(c,arg(c,1),t,sizeof t,1);
    int cok=msgbox_str_ok(c,arg(c,2),cap,sizeof cap,1);
    B22(msgbox);
    if((arg(c,3)&0xfu)>6u||!tok||!cok){
        set_last_err(c,87); ret_s(c,0,4); return; }
    fprintf(stderr,"AC4 MessageBoxW [%s] %s\n",cap,t);
    ret_s(c,msgbox_result(arg(c,3)),4); }
void ac4_boot_GetRawInputDeviceInfoA(Cpu*c){
    set_last_err(c,87); ret_s(c,0xffffffffu,4); }
void ac4_boot_GetRawInputDeviceList(Cpu*c){
    /* phase230: ac4_metal_raw_input_list_ok inlined;
     * was any cbSize succeeding with count 0. Only
     * sizeof(RAWINPUTDEVICELIST)=8 exact prior. */
    if(arg(c,2)!=8u){ set_last_err(c,87);
        ret_s(c,0xffffffffu,3); return; }
    if(!gok(c,arg(c,1),4)){ set_last_err(c,87);
        ret_s(c,0xffffffffu,3); return; }
    mem_w32(c,arg(c,1),0); ret_s(c,0,3); }
void ac4_boot_CallWindowProcW(Cpu*c){
    uint32_t proc=arg(c,0); Ac4Fn fn=ac4_lookup_fn(proc);
    if(!fn){ ret_s(c,0,5); return; }
    uint32_t saved=c->esp;
    ac4_push32(c,arg(c,4)); ac4_push32(c,arg(c,3));
    ac4_push32(c,arg(c,2)); ac4_push32(c,arg(c,1));
    ac4_push32(c,0xdead0003u); fn(c);
    uint32_t r=c->eax; c->esp=saved; ret_s(c,r,5); }
void ac4_boot_SetWindowLongW(Cpu*c){
    WinState*ws=win_find(arg(c,0));
    int idx=(int)arg(c,1); uint32_t prev=0;
    if(!ws){ set_last_err(c,1400); ret_s(c,0,3); return; }
    switch(idx){
    case -4: prev=ws->proc; ws->proc=arg(c,2);
        if(ws->is_main) guest_wndproc=arg(c,2); break;
    case -16: prev=ws->style; ws->style=arg(c,2);
        ws->visible=!!(ws->style&0x10000000u); break;
    case -20: prev=ws->exstyle; ws->exstyle=arg(c,2); break;
    case -6: prev=ws->instance; ws->instance=arg(c,2); break;
    case -12: prev=ws->id; ws->id=arg(c,2); break;
    case -21: prev=ws->userdata; ws->userdata=arg(c,2); break;
    default:
        if(idx>=0&&idx<16){ prev=ws->longs[idx]; ws->longs[idx]=arg(c,2); }
        else { set_last_err(c,87); ret_s(c,0,3); return; } }
    ret_s(c,prev,3); }
void ac4_boot_GetWindowLongW(Cpu*c){
    /* phase212: ac4_metal_window_long_index_ok inlined;
     * was 0 with no error for indexes that do not
     * exist too. Valid indexes exact prior. */
    WinState*ws=win_find(arg(c,0)); int idx=(int)arg(c,1);
    if(!ws){ set_last_err(c,1400); ret_s(c,0,2); return; }
    if(!(idx==-21||idx==-20||idx==-16||idx==-12||
         idx==-6||idx==-4||(idx>=0&&idx<16))){
        set_last_err(c,87); ret_s(c,0,2); return; }
    uint32_t v=0;
    switch(idx){
    case -4: v=ws->proc; break; case -16: v=ws->style; break;
    case -20: v=ws->exstyle; break; case -6: v=ws->instance; break;
    case -12: v=ws->id; break; case -21: v=ws->userdata; break;
    default: v=(idx>=0&&idx<16)?ws->longs[idx]:0; }
    ret_s(c,v,2); }
void ac4_boot_GetUserObjectInformationW(Cpu*c){
    /* phase163: TRUE only if pvInfo span + optional
     * needed pointer fit (ac4_metal_info_out_ok) */
    int ok=(!arg(c,2)&&!arg(c,3))||
        (arg(c,2)&&gok(c,arg(c,2),arg(c,3)));
    ok=ok&&(!arg(c,4)||gok(c,arg(c,4),4));
    /* phase223: ac4_metal_user_object_index_ok
     * inlined; was TRUE for any nIndex. Valid
     * indexes 1..6 exact prior. */
    ok=ok&&arg(c,1)>=1u&&arg(c,1)<=6u;
    if(gok(c,arg(c,4),4)) mem_w32(c,arg(c,4),0);
    if(!ok) set_last_err(c,87);
    ret_s(c,ok?1:0,5); }
void ac4_boot_GetProcessWindowStation(Cpu*c){ ret_s(c,0x60001,0); }
void ac4_boot_ShowCursor(Cpu*c){
    static int32_t cursor_count;
    cursor_count+=arg(c,0)?1:-1;
    ret_s(c,(uint32_t)cursor_count,1); }
void ac4_boot_GetSystemMetrics(Cpu*c){
    B22(metrics);
    uint32_t r=0; switch(arg(c,0)){
    case 0: case 59: r=ac4_display_w(); break;
    case 1: case 60: r=ac4_display_h(); break;
    case 2: r=17; break;  /* CXVSCROLL */
    case 3: r=17; break;  /* CYHSCROLL */
    case 4: r=23; break;  /* CYCAPTION */
    case 5: case 6: r=1; break;   /* CX/YBORDER */
    case 7: case 8: r=3; break;   /* CX/YDLGFRAME */
    case 11: case 12: r=32; break;/* CX/YICON */
    case 13: case 14: r=32; break;/* CX/YCURSOR */
    case 15: r=20; break; /* CYMENU */
    case 16: r=ac4_display_w(); break; /* CXFULLSCREEN */
    case 17: r=ac4_display_h(); break;
    case 21: case 22: r=16; break; /* CX/YCAPTION button */
    case 28: case 29: r=16; break; /* CX/YMIN */
    case 30: case 31: r=16; break; /* CX/YMAX */
    case 32: case 33: r=8; break;  /* CX/YFRAME */
    case 36: case 37: r=16; break; /* CX/YMINTRACK */
    case 43: r=3; break;  /* CMOUSEBUTTONS */
    case 49: case 50: r=16; break; /* CX/YSMICON */
    case 51: case 52: r=16; break; /* CX/YSMCAPTION */
    case 61: case 62: r=0; break;  /* virtual screen origin */
    case 80: r=1; break;  /* CMONITORS */
    case 86: r=0; break;  /* TABLETPC */
    case 87: r=0; break;  /* MEDIACENTER */
    case 88: r=0; break;  /* STARTER */
    default: r=0; }
    ret_s(c,r,1); }

/* ---- ADVAPI32 registry (Round22 in-memory store) ----
 * Old: every open succeeded with the same handle, every query
 * FILE_NOT_FOUND, sets dropped. Unset values still not found
 * (guest defaults preserved); set->query now round-trips, key
 * existence/disposition/handle validity are truthful. */
typedef struct { char path[256]; int used; } RegKey;
typedef struct { char path[256],name[128]; uint32_t type,len;
                 uint8_t data[512]; int used; } RegVal;
typedef struct { uint32_t h; char path[256]; int used; } RegHandle;
static RegKey reg_keys[64]; static RegVal reg_vals[128];
static RegHandle reg_handles[32]; static uint32_t reg_next_h=0x70001;
static const char*reg_root_name(uint32_t h){
    switch(h){
    case 0x80000000u: return "HKCR"; case 0x80000001u: return "HKCU";
    case 0x80000002u: return "HKLM"; case 0x80000003u: return "HKU";
    case 0x80000005u: return "HKCC"; default: return NULL; } }
static int reg_path_of(uint32_t h,const char*sub,char*out,int cap){
    const char*root=reg_root_name(h);
    if(root){ snprintf(out,(size_t)cap,"%s\\%s",root,sub?sub:"");
        return 1; }
    for(int i=0;i<32;i++) if(reg_handles[i].used&&reg_handles[i].h==h){
        if(sub&&sub[0]) snprintf(out,(size_t)cap,"%s\\%s",
                                 reg_handles[i].path,sub);
        else snprintf(out,(size_t)cap,"%s",reg_handles[i].path);
        return 1; }
    return 0; }
static int reg_key_exists(const char*path){
    for(int i=0;i<64;i++) if(reg_keys[i].used
        &&ci_eq_b(reg_keys[i].path,path)) return 1;
    return 0; }
static void reg_key_add(const char*path){
    if(reg_key_exists(path)) return;
    for(int i=0;i<64;i++) if(!reg_keys[i].used){
        snprintf(reg_keys[i].path,256,"%s",path);
        reg_keys[i].used=1; return; } }
static uint32_t reg_handle_new(const char*path){
    for(int i=0;i<32;i++) if(!reg_handles[i].used){
        reg_handles[i].h=reg_next_h; reg_next_h+=4;
        snprintf(reg_handles[i].path,256,"%s",path);
        reg_handles[i].used=1; return reg_handles[i].h; }
    return 0; }
/* phase206: ac4_metal_reg_name_ok inlined; NULL/empty
 * = root/default exact prior, present name must be
 * readable NUL-terminated (long names truncated exact
 * prior). Was: unreadable read as empty. */
static int reg_name_ok(Cpu*c,uint32_t a,char*buf,int cap){
    if(!a){ buf[0]=0; return 1; }
    int n=gstr(c,a,buf,cap);
    return n>=cap-1||(n>=0&&gok(c,a+(uint32_t)n,1)&&
                       c->mem[a+(uint32_t)n]==0); }
static uint32_t reg_open_common(Cpu*c,int create){
    char sub[200]={0},path[256];
    uint32_t sub_a=create?arg(c,1):arg(c,1);
    uint32_t out_a=create?arg(c,7):arg(c,4);
    int sub_ok=reg_name_ok(c,sub_a,sub,sizeof sub);
    if(!gok(c,out_a,4)){ B22(reg_bad); return 87; }
    if(!sub_ok){ B22(reg_bad); return 87; }
    if(!reg_path_of(arg(c,0),sub,path,sizeof path)){
        B22(reg_bad); return 6; }
    /* phase234: ac4_metal_reg_open_arg2_ok inlined;
     * was arg2 ignored (open ulOptions / create
     * Reserved), invalid values creating keys and
     * issuing handles. Valid calls exact prior;
     * reject before any key/handle/disposition write. */
    if(create?arg(c,2)!=0u:(arg(c,2)!=0u&&arg(c,2)!=8u)){
        B22(reg_bad); return 87; }
    /* phase270: ac4_metal_reg_disposition_ok inlined;
     * was silently skipping a non-NULL unreadable
     * lpdwDisposition, then creating the key, issuing
     * a handle and returning ERROR_SUCCESS. NULL and
     * readable outs exact prior; non-NULL unreadable
     * now 87 before any key/handle creation. Checked
     * after bad-out/subkey/path/arg2 errors so those
     * stay exact. */
    if(create&&arg(c,8)&&!gok(c,arg(c,8),4)){
        B22(reg_bad); return 87; }
    int existed=reg_key_exists(path);
    if(create){ B22(reg_create); reg_key_add(path); }
    else B22(reg_open);
    uint32_t h=reg_handle_new(path);
    if(!h) return 8;
    mem_w32(c,out_a,h);
    if(create&&gok(c,arg(c,8),4))
        mem_w32(c,arg(c,8),existed?2:1); /* OPENED_EXISTING/CREATED */
    return 0; }
void ac4_boot_RegOpenKeyExA(Cpu*c){ ret_s(c,reg_open_common(c,0),5); }
void ac4_boot_RegCreateKeyExA(Cpu*c){ ret_s(c,reg_open_common(c,1),9); }
void ac4_boot_RegQueryValueExA(Cpu*c){
    B22(reg_query);
    char name[128]={0},path[256];
    int name_ok=reg_name_ok(c,arg(c,1),name,sizeof name);
    if(!reg_path_of(arg(c,0),NULL,path,sizeof path)){
        B22(reg_bad); ret_s(c,6,6); return; }
    if(!name_ok){ B22(reg_bad); ret_s(c,87,6); return; }
    for(int i=0;i<128;i++){ RegVal*v=&reg_vals[i];
        if(!v->used||!ci_eq_b(v->path,path)||!ci_eq_b(v->name,name))
            continue;
        B22(reg_query_hit);
        /* phase273: ac4_metal_reg_type_ok inlined; was
         * silently skipping a non-NULL unreadable
         * lpType, then writing size/data and returning
         * ERROR_SUCCESS/MORE_DATA, so caller never
         * learned the value type. NULL and readable
         * outs exact prior; non-NULL unreadable now
         * 87 before any size/data write on hit path.
         * Bad-handle/name and not-found exact prior. */
        if(arg(c,3)&&!gok(c,arg(c,3),4)){
            B22(reg_bad); ret_s(c,87,6); return; }
        /* phase274: ac4_metal_reg_data_size_ok inlined;
         * was silently skipping a non-NULL unreadable
         * lpcbData, treating capacity as 0, still
         * writing the type and returning ERROR_SUCCESS
         * on a size query / zero-length value, so caller
         * never learned the value size. NULL and
         * readable outs exact prior; non-NULL unreadable
         * now 87 before any type/size/data write on hit
         * path. Bad-handle/name/not-found exact prior. */
        if(arg(c,5)&&!gok(c,arg(c,5),4)){
            B22(reg_bad); ret_s(c,87,6); return; }
        if(gok(c,arg(c,3),4)) mem_w32(c,arg(c,3),v->type);
        uint32_t cap=gok(c,arg(c,5),4)?mem_r32(c,arg(c,5)):0;
        if(gok(c,arg(c,5),4)) mem_w32(c,arg(c,5),v->len);
        if(!arg(c,4)){ ret_s(c,0,6); return; } /* size query */
        if(cap<v->len){ ret_s(c,234,6); return; } /* MORE_DATA */
        if(!gok(c,arg(c,4),v->len)){ ret_s(c,87,6); return; }
        memcpy(c->mem+arg(c,4),v->data,v->len);
        ret_s(c,0,6); return; }
    if(gok(c,arg(c,5),4)) mem_w32(c,arg(c,5),0);
    ret_s(c,2,6); } /* FILE_NOT_FOUND: unset keeps guest default */
void ac4_boot_RegSetValueExA(Cpu*c){
    B22(reg_set);
    char name[128]={0},path[256];
    int name_ok=reg_name_ok(c,arg(c,1),name,sizeof name);
    if(!reg_path_of(arg(c,0),NULL,path,sizeof path)){
        B22(reg_bad); ret_s(c,6,6); return; }
    if(!name_ok){ B22(reg_bad); ret_s(c,87,6); return; }
    /* phase222: ac4_metal_reg_value_type_ok inlined;
     * was any dwType stored and later queried back.
     * Valid types 0..11 exact prior. */
    if(arg(c,3)>11u){ B22(reg_bad);
        ret_s(c,87,6); return; }
    uint32_t type=arg(c,3),len=arg(c,5);
    if(len>512||(len&&!gok(c,arg(c,4),len))){ B22(reg_bad);
        ret_s(c,87,6); return; }
    reg_key_add(path);
    RegVal*v=NULL;
    for(int i=0;i<128;i++) if(reg_vals[i].used
        &&ci_eq_b(reg_vals[i].path,path)
        &&ci_eq_b(reg_vals[i].name,name)) v=&reg_vals[i];
    if(!v) for(int i=0;i<128;i++) if(!reg_vals[i].used){
        v=&reg_vals[i]; break; }
    if(!v){ ret_s(c,8,6); return; }
    memset(v,0,sizeof*v); v->used=1; v->type=type; v->len=len;
    snprintf(v->path,sizeof v->path,"%s",path);
    snprintf(v->name,sizeof v->name,"%s",name);
    if(len) memcpy(v->data,c->mem+arg(c,4),len);
    ret_s(c,0,6); }
void ac4_boot_RegCloseKey(Cpu*c){
    B22(reg_close);
    if(reg_root_name(arg(c,0))){ ret_s(c,0,1); return; }
    for(int i=0;i<32;i++) if(reg_handles[i].used
        &&reg_handles[i].h==arg(c,0)){
        reg_handles[i].used=0; ret_s(c,0,1); return; }
    B22(reg_bad); ret_s(c,6,1); }
void ac4_boot_RegisterEventSourceA(Cpu*c){
    /* phase205: ac4_metal_event_source_name_ok
     * inlined; was the issued handle for NULL/empty/
     * unreadable source names too. NULL server (local)
     * and valid readable names exact prior. */
    char buf[256]={0}; int srv_ok=1,src_ok=0;
    if(arg(c,0)){ int n=gstr(c,arg(c,0),buf,sizeof buf);
        srv_ok=n>=255||(n>0&&gok(c,arg(c,0)+(uint32_t)n,1)&&
                        c->mem[arg(c,0)+(uint32_t)n]==0); }
    { int n=gstr(c,arg(c,1),buf,sizeof buf);
      src_ok=n>=255||(n>0&&gok(c,arg(c,1)+(uint32_t)n,1)&&
                      c->mem[arg(c,1)+(uint32_t)n]==0); }
    if(!srv_ok||!src_ok){ set_last_err(c,87);
        ret_s(c,0,2); return; }
    ret_s(c,0x70002,2); }
void ac4_boot_DeregisterEventSource(Cpu*c){
    /* phase192: ac4_metal_event_source_ok inlined;
     * was TRUE for any handle. Only the issued
     * 0x70002 handle counts. */
    if(arg(c,0)!=0x70002u){ set_last_err(c,6);
        ret_s(c,0,1); return; }
    ret_s(c,1,1); }
void ac4_boot_ReportEventA(Cpu*c){
    /* phase192: same issued-handle bound. */
    if(arg(c,0)!=0x70002u){ set_last_err(c,6);
        ret_s(c,0,9); return; }
    /* phase224: ac4_metal_report_event_type_ok
     * inlined; was TRUE for any wType. Valid
     * EVENTLOG types 0/1/2/4/8/16 exact prior. */
    if(!(arg(c,1)==0u||arg(c,1)==1u||arg(c,1)==2u||
         arg(c,1)==4u||arg(c,1)==8u||arg(c,1)==16u)){
        set_last_err(c,87); ret_s(c,0,9); return; }
    ret_s(c,1,9); }

/* ---- SHELL32 / GDI32 / VERSION / misc stdcall ---- */
void ac4_boot_SHGetSpecialFolderPathW(Cpu*c){
    /* phase163: 11 chars + NUL = 24 guest bytes must
     * fit (ac4_metal_wstr_out_bytes), else FALSE */
    if(!gok(c,arg(c,1),24)){ set_last_err(c,87);
        ret_s(c,0,4); return; }
    /* phase225: ac4_metal_special_folder_csidl_ok
     * inlined; was TRUE+save path for any csidl.
     * Valid CSIDL ids/flags exact prior. */
    if((arg(c,2)&~0xd8ffu)||(arg(c,2)&0xffu)>0x3du){
        set_last_err(c,87); ret_s(c,0,4); return; }
    put_wstr(c,arg(c,1),"C:\\AC4\\save",260); ret_s(c,1,4); }
void ac4_boot_SHCreateDirectoryExW(Cpu*c){
    /* phase199: ac4_metal_create_dir_path_ok inlined;
     * was ERROR_SUCCESS for NULL/empty/unreadable
     * paths. Valid readable paths exact prior. */
    char path[512]; uint32_t a=arg(c,1);
    int n=gwstr(c,a,path,sizeof path);
    int term=n>=511||(n>0&&gok(c,a+2*(uint32_t)n,2)&&
                      mem_r16(c,a+2*(uint32_t)n)==0);
    if(!(n>0&&term)){ ret_s(c,161,3); return; }
    ret_s(c,0,3); }
void ac4_boot_ShellExecuteA(Cpu*c){
    /* phase200: ac4_metal_shell_execute_file_ok
     * inlined; was success 33 for NULL/empty/
     * unreadable lpFile and logged uninitialised
     * f then. Valid readable names exact prior. */
    char f[256]={0}; uint32_t a=arg(c,2);
    int n=gstr(c,a,f,sizeof f);
    int term=n>=255||(n>0&&gok(c,a+(uint32_t)n,1)&&
                      c->mem[a+(uint32_t)n]==0);
    if(!(n>0&&term)){ ret_s(c,2,6); return; }
    fprintf(stderr,"AC4 ShellExecuteA %s (ignored)\n",f);
    ret_s(c,33,6); }
void ac4_boot_CreateDCA(Cpu*c){
    /* phase207: ac4_metal_create_dc_driver_ok
     * inlined; was a DC for unreadable/unterminated
     * driver names too (read as empty). NULL/empty/
     * DISPLAY exact prior, other readable names
     * already failed. */
    char drv[64]={0}; int ok=1;
    if(arg(c,0)){ int n=gstr(c,arg(c,0),drv,sizeof drv);
        int readable=n>=63||(n>=0&&
            gok(c,arg(c,0)+(uint32_t)n,1)&&
            c->mem[arg(c,0)+(uint32_t)n]==0);
        ok=readable&&(!drv[0]||ci_eq_b(drv,"DISPLAY")); }
    if(!ok){ B22(gdi_bad);
        set_last_err(c,87); ret_s(c,0,4); return; }
    ret_s(c,dc_new(0,1),4); }
void ac4_boot_DeleteDC(Cpu*c){
    DcState*d=dc_find(arg(c,0));
    if(!d||!d->created){ B22(gdi_bad); ret_s(c,0,1); return; }
    d->used=0; ret_s(c,1,1); }
void ac4_boot_ChoosePixelFormat(Cpu*c){
    if(!dc_find(arg(c,0))||!gok(c,arg(c,1),40)
       ||mem_r16(c,arg(c,1))<40||mem_r16(c,arg(c,1)+2)!=1){
        B22(gdi_bad); set_last_err(c,87); ret_s(c,0,2); return; }
    ret_s(c,1,2); }
void ac4_boot_SetPixelFormat(Cpu*c){
    DcState*d=dc_find(arg(c,0));
    /* phase233: ac4_metal_pixel_format_desc_ok inlined;
     * was ppfd ignored, NULL/truncated/wrong-version
     * succeeding and burning the one-shot slot. Valid
     * descriptor exact prior; failure leaves slot unset. */
    uint32_t pfd=arg(c,2); int pfd_ok=gok(c,pfd,40)&&
        mem_r16(c,pfd)>=40&&mem_r16(c,pfd+2)==1;
    if(!d||arg(c,1)!=1||d->pixel_set||!pfd_ok){ B22(gdi_bad);
        set_last_err(c,87); ret_s(c,0,3); return; }
    d->pixel_set=1; ret_s(c,1,3); }
void ac4_boot_ExtEscape(Cpu*c){
    if(!dc_find(arg(c,0))){ B22(gdi_bad);
        ret_s(c,0xffffffffu,6); return; }
    /* phase235: ac4_metal_ext_escape_args_ok inlined;
     * was cbInput/cbOutput and both buffers ignored, so
     * negative sizes or nonzero size with NULL/unreadable
     * buffer returned 0 (not implemented) not an error.
     * Valid calls exact prior (0, not implemented). */
    int32_t in_b=(int32_t)arg(c,2),out_b=(int32_t)arg(c,4);
    int in_ok=in_b==0||(in_b>0&&gok(c,arg(c,3),(uint32_t)in_b));
    int out_ok=out_b==0||(out_b>0&&gok(c,arg(c,5),(uint32_t)out_b));
    if(!(in_b>=0&&out_b>=0&&in_ok&&out_ok)){ B22(gdi_bad);
        set_last_err(c,87); ret_s(c,0xffffffffu,6); return; }
    ret_s(c,0,6); } /* valid DC, escape not implemented */
void ac4_boot_GetFileVersionInfoSizeA(Cpu*c){
    if(gok(c,arg(c,1),4)) mem_w32(c,arg(c,1),0); ret_s(c,0,2); }
void ac4_boot_GetFileVersionInfoA(Cpu*c){ ret_s(c,0,4); }
void ac4_boot_VerQueryValueA(Cpu*c){ ret_s(c,0,4); }
void ac4_boot_timeGetTime(Cpu*c){ uint32_t v=(uint32_t)ac4_k32_tick_ms();
    { static int mt=-1; static unsigned n; if(mt<0) mt=getenv("AC4_TRACE_MOVIE")?1:0;
      if(mt){ n++; if(n<=3||n%1000==0) fprintf(stderr,
        "[mv16] timeGetTime #%u -> %u ret=%x\n",n,v,mem_r32(c,c->esp)); } }
    ret_s(c,v,0); }
void ac4_boot_InternetSetCookieExA(Cpu*c){ N24(ws_cookie);
    /* phase216: ac4_metal_cookie_ok inlined; was
     * success for any non-NULL url/name incl. empty/
     * unreadable/unterminated, and unreadable data.
     * Long strings truncated exact prior; NULL/empty
     * data exact prior. Valid calls exact prior. */
    char buf[256];
    int ok[3];
    for(int i=0;i<3;i++){
        uint32_t a=arg(c,i);
        if(i==2&&!a){ ok[i]=1; continue; }
        int n=gstr(c,a,buf,sizeof buf);
        int term=n>=(int)sizeof buf-1||
            (n>=0&&gok(c,a+(uint32_t)n,1)&&
             c->mem[a+(uint32_t)n]==0);
        ok[i]=term&&(i==2||n>0); }
    if(!(ok[0]&&ok[1]&&ok[2])){
        set_last_err(c,87); ret_s(c,0,5); return; }
    ret_s(c,1,5); }
uint32_t ac4_dinput_new(Cpu*c); /* traced table below */
void ac4_boot_DirectInput8Create(Cpu*c){
    N24(di_create);
    /* Round24: NULL ppvOut returned DI_OK with nothing written;
     * dwVersion is DIRECTINPUT_VERSION 0x0800 (census others,
     * still accept: guest-proven value unknown). */
    if(!gok(c,arg(c,3),4)){ ret_s(c,0x80004003u,5); return; }
    mem_w32(c,arg(c,3),0);
    mem_w32(c,arg(c,3),ac4_dinput_new(c));
    ret_s(c,mem_r32(c,arg(c,3))?0:0x8007000eu,5); }
/* Phase 32 pad census / pad-from-boot (discovery only, env-gated,
 * default off = exact prior behaviour):
 * AC4_PAD_CONNECTED=1 connects the synthetic pad before the game's
 * first XInput poll (phase-31 AC4_INJECT_PAD only connected at the
 * first injection window, poll 2500, so boot-time pad detection was
 * never tested). AC4_TRACE_PAD32=1 sampled-logs XInput calls:
 * first 8 per ordinal, every button-state change, every 5000th. */
static void pad32_boot_connect(void){
    static int done; if(done) return; done=1;
    const char*e=getenv("AC4_PAD_CONNECTED");
    if(e&&atol(e)){ ac4_input_set_pad_connected(1);
        fprintf(stderr,"AC4 pad32: pad connected from boot (env)\n"); } }
static void pad32_log(const char*what,Cpu*c,int connected,uint16_t buttons){
    static int on=-1; static unsigned n[8]; static uint16_t last[8];
    static int16_t last_ax[8][4];
    if(on<0) on=getenv("AC4_TRACE_PAD32")?1:0;
    if(!on) return;
    int idx=what[7]-'0'; if(idx<0||idx>7) idx=0;
    unsigned k=++n[idx];
    /* Phase 41: also log axes (from input_state, same values
     * XInputGetState copies out) on change, so east/west delivery
     * to the guest is proven, not assumed. Trace-env only. */
    uint8_t st[16]; int16_t ax[4]={0,0,0,0};
    if(connected&&ac4_input_fill_xinput(st))
        for(int i=0;i<4;i++) ax[i]=(int16_t)(st[8+2*i]|(st[9+2*i]<<8));
    int axchg=memcmp(ax,last_ax[idx],sizeof ax)!=0;
    if(k<=8||buttons!=last[idx]||axchg||k%5000==0)
        fprintf(stderr,"[pad32] %s #%u user=%u connected=%d buttons=0x%04x "
                "axes=%d,%d,%d,%d ret=0x%x\n",
                what,k,arg(c,0),connected,buttons,ax[0],ax[1],ax[2],ax[3],
                mem_r32(c,c->esp));
    last[idx]=buttons; memcpy(last_ax[idx],ax,sizeof ax); }
void ac4_boot_XINPUT1_3_Ordinal2(Cpu*c){ /* XInputGetState */
    /* Phase 29: pad state from AC4Input/GCController via input_state;
     * disconnected (host default) keeps ERROR_DEVICE_NOT_CONNECTED.
     * Round24: user>3 / NULL state were answered as a normal
     * disconnected pad (and success-with-no-write when connected). */
    uint8_t st[16]; pad32_boot_connect(); N24(xi_state);
    if(arg(c,0)>3){ N24(xi_bad_user); ret_s(c,1167,2); return; }
    if(!gok(c,arg(c,1),16)){ N24(xi_bad_arg); ret_s(c,160,2); return; }
    if(arg(c,0)==0&&ac4_input_fill_xinput(st)){
        pad32_log("Ordinal2",c,1,(uint16_t)(st[4]|(st[5]<<8)));
        memcpy(c->mem+arg(c,1),st,16);
        ret_s(c,0,2); return; }
    N24(xi_notconn);
    pad32_log("Ordinal2",c,0,0);
    memset(c->mem+arg(c,1),0,16);
    ret_s(c,1167,2); } /* ERROR_DEVICE_NOT_CONNECTED */
void ac4_boot_XINPUT1_3_Ordinal3(Cpu*c){ /* SetState (rumble: accepted
    * when pad connected, no motor on touch; honest not-connected else) */
    uint8_t st[16]; pad32_boot_connect(); N24(xi_rumble);
    if(arg(c,0)>3){ N24(xi_bad_user); ret_s(c,1167,2); return; }
    if(!gok(c,arg(c,1),4)){ N24(xi_bad_arg); ret_s(c,160,2); return; }
    int conn=(arg(c,0)==0&&ac4_input_fill_xinput(st))?1:0;
    if(!conn) N24(xi_notconn);
    pad32_log("Ordinal3",c,conn,conn?(uint16_t)(st[4]|(st[5]<<8)):0);
    ret_s(c,conn?0:1167,2); }
void ac4_boot_XINPUT1_3_Ordinal4(Cpu*c){ /* GetCapabilities */
    uint8_t st[16]; pad32_boot_connect(); N24(xi_caps);
    if(arg(c,0)>3){ N24(xi_bad_user); ret_s(c,1167,3); return; }
    /* dwFlags: 0 or XINPUT_FLAG_GAMEPAD(1) only; NULL caps was
     * answered 1167 even with a pad connected. */
    if(arg(c,1)>1||!gok(c,arg(c,2),20)){
        N24(xi_bad_arg); ret_s(c,160,3); return; }
    if(arg(c,0)==0&&ac4_input_fill_xinput(st)){
        pad32_log("Ordinal4",c,1,(uint16_t)(st[4]|(st[5]<<8)));
        memset(c->mem+arg(c,2),0,20); c->mem[arg(c,2)]=1; /* type gamepad */
        c->mem[arg(c,2)+1]=1; /* subtype */
        /* Round9 truthful XINPUT_CAPABILITIES.Gamepad (was all
         * zero: guest could read no buttons/triggers/sticks).
         * wButtons all except Guide, triggers 255, thumbs
         * 32767, vibration 255/255. Offsets: flags2, buttons4,
         * lt6 rt7, lx8 ly10 rx12 ry14, vib16/18. */
        mem_w16(c,arg(c,2)+4,0xf3ff);
        c->mem[arg(c,2)+6]=255; c->mem[arg(c,2)+7]=255;
        mem_w16(c,arg(c,2)+8,32767); mem_w16(c,arg(c,2)+10,32767);
        mem_w16(c,arg(c,2)+12,32767); mem_w16(c,arg(c,2)+14,32767);
        mem_w16(c,arg(c,2)+16,255); mem_w16(c,arg(c,2)+18,255);
        ret_s(c,0,3); return; }
    N24(xi_notconn);
    pad32_log("Ordinal4",c,0,0);
    memset(c->mem+arg(c,2),0,20);
    ret_s(c,1167,3); }
void ac4_boot_CoInitialize(Cpu*c){
    /* phase201: ac4_metal_co_init_ok inlined; was
     * S_OK for non-NULL pvReserved. Valid exact prior. */
    ret_s(c,arg(c,0)?0x80070057u:0,1); }
void ac4_boot_CoInitializeEx(Cpu*c){
    /* phase201: same, plus unknown dwCoInit bits. */
    ret_s(c,(!arg(c,0)&&!(arg(c,1)&~0xeu))?0:0x80070057u,2); }
void ac4_boot_CoUninitialize(Cpu*c){ ret_s(c,0,0); }
void ac4_boot_CoSetProxyBlanket(Cpu*c){
    /* phase202: ac4_metal_proxy_blanket_ok inlined;
     * was S_OK even for a NULL proxy / bad levels.
     * Args: proxy,authn,authz,princ,authnLvl,impLvl,
     * authInfo,caps. Valid calls exact prior. */
    uint32_t a=arg(c,1),z=arg(c,2);
    int ok=arg(c,0)&&
        (a==0xffffffffu||a==0||a==1||a==2||a==4||a==9||
         a==10||a==14||a==16||a==17||a==18||a==20||
         a==21||a==30||a==31||a==100)&&
        (z==0xffffffffu||z<=2)&&arg(c,4)<=6&&arg(c,5)<=4;
    ret_s(c,ok?0:0x80070057u,8); }

/* ---- traced audio COM (phase 6): IMMDeviceEnumerator + XAudio2.7.
 * Correct stdcall cleanup per method; unknown CLSID returns
 * E_NOINTERFACE honestly instead of a stack-corrupting fake. ---- */
typedef struct { const char*name; int8_t nargs; int8_t out_arg; int8_t out_iface; } ComMethod;
typedef struct { const char*name; int n; const ComMethod*m; } ComIface;
#define CM(n,a,o,i) {n,a,o,i}
#define IUNK CM("QueryInterface",2,1,-2),CM("AddRef",0,-1,-1),CM("Release",0,-1,-1)
static const ComIface audio_ifaces[]={
 {"IMMDeviceEnumerator",8,(const ComMethod[]){IUNK,
  CM("EnumAudioEndpoints",3,2,2),CM("GetDefaultAudioEndpoint",3,2,1),
  CM("GetDevice",2,1,1),CM("RegisterEndpointNotificationCallback",1,-1,-1),
  CM("UnregisterEndpointNotificationCallback",1,-1,-1)}},
 {"IMMDevice",7,(const ComMethod[]){IUNK,
  CM("Activate",5,4,-1),CM("OpenPropertyStore",2,1,-1),
  CM("GetId",1,0,-1),CM("GetState",1,0,-1)}},
 {"IMMDeviceCollection",5,(const ComMethod[]){IUNK,
  CM("GetCount",1,0,-1),CM("Item",2,1,1)}},
 {"IXAudio2",16,(const ComMethod[]){IUNK,
  /* XAudio2.7 order (binary-proven: slot4=GetDeviceDetails,
   * slot5=Initialize, slot10=CreateMasteringVoice) */
  CM("GetDeviceCount",1,0,-1),CM("GetDeviceDetails",2,1,-1),
  CM("Initialize",2,-1,-1),CM("RegisterForCallbacks",1,-1,-1),
  CM("UnregisterForCallbacks",1,-1,-1),CM("CreateSourceVoice",7,0,4),
  CM("CreateSubmixVoice",7,0,5) /* round15: 7 args, was 6 (stack corrupt if called) */,CM("CreateMasteringVoice",6,0,6),
  CM("StartEngine",0,-1,-1),CM("StopEngine",0,-1,-1),
  CM("CommitChanges",1,-1,-1),CM("GetPerformanceData",1,0,-1),
  CM("SetDebugConfiguration",2,-1,-1)}},
#define VOICE_METHODS \
  CM("GetVoiceDetails",1,0,-1),CM("SetOutputVoices",1,-1,-1),\
  CM("SetEffectChain",1,-1,-1),CM("EnableEffect",2,-1,-1),\
  CM("DisableEffect",2,-1,-1),CM("GetEffectState",2,1,-1),\
  CM("SetEffectParameters",4,-1,-1),CM("GetEffectParameters",3,1,-1),\
  CM("SetFilterParameters",2,-1,-1),CM("GetFilterParameters",1,0,-1),\
  CM("SetOutputFilterParameters",3,-1,-1),CM("GetOutputFilterParameters",2,1,-1),\
  CM("SetVolume",2,-1,-1),CM("GetVolume",1,0,-1),\
  CM("SetChannelVolumes",3,-1,-1),CM("GetChannelVolumes",2,1,-1),\
  CM("SetOutputMatrix",5,-1,-1),CM("GetOutputMatrix",4,3,-1),\
  CM("DestroyVoice",0,-1,-1)
 {"IXAudio2SourceVoice",28,(const ComMethod[]){VOICE_METHODS,
  CM("Start",2,-1,-1),CM("Stop",2,-1,-1),
  CM("SubmitSourceBuffer",2,-1,-1),CM("FlushSourceBuffers",0,-1,-1),
  CM("Discontinuity",0,-1,-1),CM("ExitLoop",1,-1,-1),
  CM("GetState",1,0,-1),CM("SetFrequencyRatio",2,-1,-1),
  CM("GetFrequencyRatio",1,0,-1)}},
 {"IXAudio2SubmixVoice",19,(const ComMethod[]){VOICE_METHODS}},
 {"IXAudio2MasteringVoice",19,(const ComMethod[]){VOICE_METHODS}},
};
#define NAUDIO_IFACE 7
static uint32_t audio_vtables[NAUDIO_IFACE];
static uint32_t audio_new(Cpu*c,int iface);
/* Phase 31 track C audio census: counters + decoded args only, no
 * guest-visible behaviour change (same returns/cleanup/outs as
 * before). Census through Present 9000 (trace30_inject2): 18 audio
 * COM lines, ZERO SubmitSourceBuffer ever, so the native sink
 * surface cannot be sized until these counters/decodes fire on a
 * later run. High-frequency methods (Submit/GetState) log only the
 * first 8 calls + powers of two so a future working Wwise render
 * thread cannot flood stderr. See src/runtime/AUDIO_DESIGN.md. */
static uint64_t audio_counts[NAUDIO_IFACE][28];
static uint64_t audio_submit_bytes, audio_submit_last_ctx;
static uint32_t audio_src_fmt_tag, audio_src_channels, audio_src_rate,
                audio_src_bits, audio_src_mask, audio_src_callback;
/* Round15 guest voice state for truthful getters: volume /
 * channel volumes / matrix / freq / filter / details were
 * zeroed or hard-coded 1.0. Keyed by guest VA, all voice
 * kinds (source/submix/mastering), independent of sink gates
 * so getters are truthful even with the sink off. */
typedef struct { uint32_t va; int kind; /*4 src 5 submix 6 master*/
    uint32_t flags, channels, rate;
    float volume, chan_vol[2], matrix[4], freq_ratio;
    uint32_t filter_type; float filter_freq, filter_q;
    int destroyed; } AudioVoiceInfo;
static AudioVoiceInfo audio_voice_info[16];
static AudioVoiceInfo* audio_info_find(uint32_t va,int create){
    if(!va) return NULL;
    AudioVoiceInfo*free_slot=NULL;
    for(int i=0;i<16;i++){ AudioVoiceInfo*v=&audio_voice_info[i];
        if(v->va==va) return v;
        if((!v->va||v->destroyed)&&!free_slot) free_slot=v; }
    if(create&&free_slot){ memset(free_slot,0,sizeof*free_slot);
        free_slot->va=va; free_slot->volume=1.0f;
        free_slot->chan_vol[0]=free_slot->chan_vol[1]=1.0f;
        free_slot->matrix[0]=free_slot->matrix[3]=1.0f;
        free_slot->freq_ratio=1.0f; free_slot->filter_freq=1.0f;
        free_slot->filter_q=1.0f; free_slot->channels=2;
        free_slot->rate=48000; return free_slot; }
    return NULL; }
static const char*const bink_names[17]={
 "BinkOpen","BinkClose","BinkDoFrame","BinkWait","BinkShouldSkip",
 "BinkNextFrame","BinkPause","BinkGoto","BinkSetVolume",
 "BinkSetSoundSystem","BinkOpenXAudio2","BinkSetSpeakerVolumes",
 "BinkRegisterFrameBuffers","BinkGetFrameBuffersInfo","BinkSetMemory",
 "BinkSetIO","BinkSetSoundTrack"};
static uint64_t bink_counts[17];
static void bink_count(int i){ __sync_fetch_and_add(&bink_counts[i],1); }
static void audiocb_census_dump(void); /* phase 33, below */
void ac4_audio_census_dump(void){
    for(int i=0;i<NAUDIO_IFACE;i++)
        for(int m=0;m<audio_ifaces[i].n;m++)
            if(audio_counts[i][m])
                fprintf(stderr,"[audio-census] %s::%s x%llu\n",
                    audio_ifaces[i].name,audio_ifaces[i].m[m].name,
                    (unsigned long long)audio_counts[i][m]);
    fprintf(stderr,"[audio-census] submit_bytes=%llu last_ctx=0x%llx "
        "src_fmt tag=0x%x ch=%u rate=%u bits=%u mask=0x%x callback=0x%x\n",
        (unsigned long long)audio_submit_bytes,
        (unsigned long long)audio_submit_last_ctx,
        audio_src_fmt_tag,audio_src_channels,audio_src_rate,
        audio_src_bits,audio_src_mask,audio_src_callback);
    for(int i=0;i<17;i++) if(bink_counts[i])
        fprintf(stderr,"[audio-census] %s x%llu\n",bink_names[i],
            (unsigned long long)bink_counts[i]);
    audiocb_census_dump(); /* prints only when AC4_AUDIO_CALLBACK=1 */
}
/* Phase 32 track C: Wwise zero-submit cause logging ONLY
 * (AC4_TRACE_AUDIO32=1, off default; no guest-visible change: same
 * returns/cleanup/outs, callbacks are dumped, never invoked).
 * Adds tid/ret/time per audio COM call, callback vtable slots at
 * registration, GetState pre-state, and an atexit zero-inclusive
 * census (Present-cap exit(42) otherwise skips the census dump). */
#ifdef AC4_IOS_SHIM
int atexit(void (*fn)(void)); /* not in tools/ios-shim/stdlib.h */
#endif
static int audio32_on(void){ static int v=-1;
    if(v<0){ const char*e=getenv("AC4_TRACE_AUDIO32");
        v=(e&&e[0]&&e[0]!='0')?1:0; } return v; }
static void audio32_dump_cb(Cpu*c,const char*what,uint32_t obj,int nslots){
    if(!obj||!gok(c,obj,4)){
        fprintf(stderr,"[audio32] %s obj=0x%x (none)\n",what,obj); return; }
    uint32_t vt=mem_r32(c,obj);
    fprintf(stderr,"[audio32] %s obj=0x%x vt=0x%x slots=",what,obj,vt);
    for(int i=0;i<nslots;i++)
        fprintf(stderr,"%s0x%x",i?",":"",gok(c,vt,4u*(uint32_t)i+4u)?
            mem_r32(c,vt+4u*(uint32_t)i):0);
    fprintf(stderr,"\n");
}
static void audio32_atexit(void){
    fprintf(stderr,"[audio32-census] submit=%llu getstate=%llu start=%llu "
        "stop=%llu flush=%llu discontinuity=%llu exitloop=%llu "
        "destroyvoice=%llu setoutputvoices=%llu seteffectchain=%llu "
        "getvoicedetails=%llu registerforcallbacks=%llu startengine=%llu "
        "stopengine=%llu commitchanges=%llu createsubmix=%llu "
        "createmastering=%llu createsource=%llu shim_callback_sites=0\n",
        (unsigned long long)audio_counts[4][21],
        (unsigned long long)audio_counts[4][25],
        (unsigned long long)audio_counts[4][19],
        (unsigned long long)audio_counts[4][20],
        (unsigned long long)audio_counts[4][22],
        (unsigned long long)audio_counts[4][23],
        (unsigned long long)audio_counts[4][24],
        (unsigned long long)audio_counts[4][18],
        (unsigned long long)audio_counts[4][1],
        (unsigned long long)audio_counts[4][2],
        (unsigned long long)audio_counts[4][0],
        (unsigned long long)audio_counts[3][6],
        (unsigned long long)audio_counts[3][11],
        (unsigned long long)audio_counts[3][12],
        (unsigned long long)audio_counts[3][13],
        (unsigned long long)audio_counts[3][9],
        (unsigned long long)audio_counts[3][10],
        (unsigned long long)audio_counts[3][8]);
    ac4_audio_census_dump();
}
static void audio32_trace(Cpu*c,int iface,int method,uint64_t n){
    if(!audio32_on()) return;
    static int reg;
    if(__sync_bool_compare_and_swap(&reg,0,1)) atexit(audio32_atexit);
    if(iface==4&&(method==21||method==25)&&n>8&&(n&(n-1))!=0) return;
    uint32_t a[8];
    for(int i=0;i<8;i++) a[i]=gok(c,c->esp,8u+4u*(uint32_t)i)?arg(c,i):0;
    fprintf(stderr,"[audio32] t_ms=%llu tid=%u ret=0x%x esp=0x%x ecx=0x%x "
        "%s::%s #%llu this=0x%x args=%08x %08x %08x %08x %08x %08x %08x %08x\n",
        (unsigned long long)mono_ms(),ac4_teb_r32(c,0x24),
        gok(c,c->esp,4)?mem_r32(c,c->esp):0,c->esp,c->ecx,
        audio_ifaces[iface].name,audio_ifaces[iface].m[method].name,
        (unsigned long long)n,a[0],a[0],a[1],a[2],a[3],a[4],a[5],a[6],a[7]);
    if(iface==3&&method==8){ /* CreateSourceVoice: voice callback + fmt */
        audio32_dump_cb(c,"voice-callback",a[5],7);
        if(gok(c,a[2],40)) fprintf(stderr,"[audio32] source-fmt dwords="
            "%08x %08x %08x %08x %08x %08x %08x %08x %08x %08x\n",
            mem_r32(c,a[2]),mem_r32(c,a[2]+4),mem_r32(c,a[2]+8),
            mem_r32(c,a[2]+12),mem_r32(c,a[2]+16),mem_r32(c,a[2]+20),
            mem_r32(c,a[2]+24),mem_r32(c,a[2]+28),mem_r32(c,a[2]+32),
            mem_r32(c,a[2]+36));
    }
    if(iface==3&&method==6) audio32_dump_cb(c,"engine-callback",a[1],3);
    if(iface==0&&method==6) audio32_dump_cb(c,"endpoint-callback",a[1],8);
    if(iface==4&&method==25&&gok(c,a[1],20)) /* GetState pre-state */
        fprintf(stderr,"[audio32] getstate-pre ctx=0x%x queued=%u "
            "samples=%llu\n",mem_r32(c,a[1]),mem_r32(c,a[1]+4),
            (unsigned long long)mem_r32(c,a[1]+8)|
            ((unsigned long long)mem_r32(c,a[1]+12)<<32));
}
/* Phase 33 track C: XAudio2 voice-callback delivery, env-gated
 * AC4_AUDIO_CALLBACK=1 (default OFF = exact prior behaviour: no
 * thread, no callbacks, zeroed GetState, census unchanged).
 *
 * Why (phase 32, proven): Wwise's only SubmitSourceBuffer call site
 * is its IXAudio2VoiceCallback::OnVoiceProcessingPassStart
 * (0xd283d0); the shim never invoked voice callbacks, so the sink
 * ring (8x8192B, max 4 queued) filled once and render produced
 * 3992x0 quanta. This delivers the callbacks paced by consumption:
 * a dedicated guest thread (own Cpu/TEB/TLS/stack via
 * ac4_thread_create, host loop registered as a dynamic stub VA,
 * same mechanism as the COM vtable stubs) ticks one quantum
 * (default 1024 frames = the guest ring quantum, AC4_AUDIO_QUANTUM
 * overrides) per quantum/rate seconds on a monotonic deadline and
 * per tick: OnVoiceProcessingPassStart, consume one quantum from
 * the submitted-buffer queue (BufferStart/BufferEnd/LoopEnd/
 * StreamEnd as buffers start/finish), OnVoiceProcessingPassEnd.
 * This is the host virtual-clock backend of AUDIO_DESIGN.md sec.5;
 * on Apple the same queue/callback shape is driven by AVAudioEngine
 * render consumption instead of the deadline clock. Submitted PCM
 * is peak-scanned at submit (content proof) and consumed by frame
 * count only.
 *
 * Phase 35 track B: PCM sink wiring behind a SECOND default-OFF
 * gate, AC4_AUDIO_SINK=1 (both gates required; either off = exact
 * phase-33 behaviour, no backend call at all). When both are on:
 * CreateMasteringVoice inits the portable backend + registers the
 * mastering voice, CreateSourceVoice registers the source voice
 * (decoded fmt) and starts the sink, SubmitSourceBuffer copies the
 * guest PCM into the per-voice SPSC ring (guest HRESULT stays
 * success whatever the sink returns; drops/rejects counted), and
 * Start/Stop/Flush/Discontinuity/ExitLoop/DestroyVoice/SetVolume/
 * StartEngine/StopEngine forward to audio_backend. Pacing: on
 * Apple (platform hooks registered by ac4_audio_sink.m) the tick
 * waits for ac4_audio_sink_clock_frames() to cross the next
 * quantum boundary - the AVAudioEngine render pull is the clock,
 * no wall deadline, no fallback if the device stalls (stall is
 * logged, guest parks). On host (recording backend, no device
 * pull) the wall deadline still paces the tick and the tick pulls
 * one quantum from the ring into scratch after PassStart+consume
 * (virtual-clock consumption), so ring push/pull/drop/underrun/
 * peak counters describe the real guest PCM. Guest
 * OnBufferEnd/BuffersQueued authority stays here; the backend
 * descriptor accounting is printed in the census as a cross-check.
 *
 * Callback vtable order (IXAudio2VoiceCallback, no IUnknown),
 * verified from the guest, not assumed: vtable bytes at 0x25ed760
 * in AC4BFSP.exe .rdata = d283d0,1243a70,1243a70,54deb0,d284a0,
 * 54deb0,5efc90, identical to the phase-32 dynamic dump
 * (obj=0x315e0cac vt=0x25ed760). Slot0 d283d0 ret8 (this,bytes):
 * GetState via voice vt+0x64, SubmitSourceBuffer via vt+0x54.
 * Slot1/2 1243a70 ret4 (this only: PassEnd/StreamEnd). Slot3/5
 * 54deb0 ret8 (this,ctx: BufferStart/LoopEnd). Slot4 d284a0 ret8
 * (this,ctx: InterlockedDecrement sink+0x48, SetEvent). Slot6
 * 5efc90 ret12 (this,ctx,error: VoiceError, never delivered here).
 * All seven slot targets are in the lifted table.
 *
 * GetState (ON mode, tracked voice): real XAUDIO2_VOICE_STATE,
 * 16B {pCurrentBufferContext, BuffersQueued, SamplesPlayed u64} --
 * layout proven by d283d0 (state at ebp-0x10, queued at ebp-0xc,
 * samples at ebp-8/-4). The legacy zero path writes 20B, which
 * would clobber the caller's saved ebp if GetState were ever
 * called; it never is with callbacks off (census x0), and the ON
 * path writes exactly 16B. BuffersQueued = submitted-not-ended,
 * decrementing as the queue drains; SamplesPlayed advances by
 * frames consumed while started (incl. underrun ticks).
 *
 * Locking: one mutex guards voice queues/counters; it is never
 * held across a guest callback (PassStart re-enters this shim via
 * GetState/SubmitSourceBuffer on the callback thread). */
#include <pthread.h>
#include "threads.h"
#ifdef AC4_IOS_SHIM
int nanosleep(const struct timespec*,struct timespec*);
#endif
static int audiocb_on(void){ static int v=-1;
    if(v<0){ const char*e=getenv("AC4_AUDIO_CALLBACK");
        v=(e&&e[0]&&e[0]!='0')?1:0; } return v; }
static uint32_t audiocb_quantum(void){ static uint32_t q;
    if(!q){ const char*e=getenv("AC4_AUDIO_QUANTUM");
        long v=e?atol(e):0; q=(v>=128&&v<=8192)?(uint32_t)v:1024; }
    return q; }
/* Phase 35: sink forwarding only when BOTH gates are on. */
static int audiosink_on(void){ static int v=-1;
    if(v<0) v=(audiocb_on()&&ac4_audio_sink_enabled())?1:0;
    return v; }
static float arg_f32(Cpu*c,int n); /* defined below audio_dispatch */
#define AUDIOCB_MAX_VOICES 8
#define AUDIOCB_QCAP 64
#define AUDIOCB_THREAD_VA 0x7e600000u /* free: 7e0 com,7e1 d3d,7e2 audio,7e3 dinput,7e4 d3d9,7e5 misc */
typedef struct {
    uint32_t ctx, flags, bytes;
    uint64_t frames_total, frames_done, next_loop_at;
    uint32_t loop_length, loops_left; /* loops_left 255 = infinite */
    int started;
} AudiocbBuf;
typedef struct {
    uint32_t voice_va, callback_va, rate, frame_bytes, bits;
    int used, started, destroyed, thread_started, discontinuity;
    AudiocbBuf q[AUDIOCB_QCAP]; int q_head, q_len;
    uint32_t flush_ctx[AUDIOCB_QCAP]; int flush_len;
    uint64_t ticks, pass_start, pass_end, buffer_start, buffer_end,
             loop_end, stream_end, submitted, submitted_bytes,
             ended, dropped, samples_played, nonzero_submits;
    double peak;
    /* phase 35 sink wiring (all zero/inert unless both gates on) */
    uint32_t fmt_tag, channels, channel_mask;
    int sink_wired;
    uint64_t sink_submit_ok, sink_submit_partial, sink_submit_err,
             sink_pull_calls, sink_pull_frames, sink_pull_silence,
             sink_pull_err, sink_resyncs, sink_stall_logs,
             sink_catchups; /* round6 bounded catch-up ticks */
} AudiocbVoice;
static AudiocbVoice audiocb_voices[AUDIOCB_MAX_VOICES];
static pthread_mutex_t audiocb_mtx = PTHREAD_MUTEX_INITIALIZER;
static void audiocb_lock(void){ pthread_mutex_lock(&audiocb_mtx); }
static void audiocb_unlock(void){ pthread_mutex_unlock(&audiocb_mtx); }
static AudiocbVoice* audiocb_find(uint32_t voice_va){
    for(int i=0;i<AUDIOCB_MAX_VOICES;i++)
        if(audiocb_voices[i].used&&audiocb_voices[i].voice_va==voice_va)
            return &audiocb_voices[i];
    return NULL;
}
static uint64_t audiocb_mono_ns(void){
    struct timespec ts;
#ifdef AC4_IOS_SHIM
    clock_gettime(6,&ts); /* CLOCK_MONOTONIC in tools/ios-shim/time.h */
#else
    clock_gettime(CLOCK_MONOTONIC,&ts);
#endif
    return (uint64_t)ts.tv_sec*1000000000ull+(uint64_t)ts.tv_nsec;
}
static void audiocb_sleep_until(uint64_t deadline_ns){
    for(;;){
        uint64_t now=audiocb_mono_ns();
        if(now>=deadline_ns) return;
        uint64_t d=deadline_ns-now;
        struct timespec ts; ts.tv_sec=(long)(d/1000000000ull);
        ts.tv_nsec=(long)(d%1000000000ull);
        if(nanosleep(&ts,NULL)==0) return;
    }
}
/* Invoke one guest IXAudio2VoiceCallback slot, stdcall
 * (this[,arg1]); same push/sentinel/restore shape as the
 * EnumDevices/EnumObjects guest callbacks above. Caller must not
 * hold audiocb_mtx. */
static void audiocb_call(Cpu*c,AudiocbVoice*v,int slot,uint32_t a1,int nargs){
    uint32_t obj=v->callback_va;
    if(!obj||!gok(c,obj,4)) return;
    uint32_t vt=mem_r32(c,obj);
    if(!gok(c,vt,4u*(uint32_t)slot+4u)) return;
    uint32_t fn_va=mem_r32(c,vt+4u*(uint32_t)slot);
    Ac4Fn fn=ac4_lookup_fn(fn_va);
    if(!fn){ fprintf(stderr,"[audiocb] callback slot%d va=0x%x not lifted, skipped\n",
                     slot,fn_va); return; }
    uint32_t save_esp=c->esp;
    if(nargs>=1) ac4_push32(c,a1);
    ac4_push32(c,obj);
    ac4_push32(c,0xdead0033u);
    fn(c);
    c->esp=save_esp;
}
/* Phase 35 sink pacing helpers. Apple: wait for the device clock
 * (AVAudioEngine render pull) to cross the next quantum boundary;
 * poll, never signal from the render block. Returns 0 normally,
 * 1 if the voice was destroyed while waiting (clock may be frozen
 * by interruption/stop, the thread must still be able to exit).
 * A stall >=2 s is logged once per stall episode and counted; no
 * wall-clock fallback (a timer-paced guest against a dead device
 * would drift - phase 34 design). */
static int audiosink_wait_clock(AudiocbVoice*v,uint64_t boundary){
    uint64_t wait_start=audiocb_mono_ns(), last_clock=
        ac4_audio_sink_clock_frames();
    int stall_logged=0;
    uint64_t slept_ns=0;
    for(;;){
        uint64_t clock=ac4_audio_sink_clock_frames();
        if(clock>=boundary) return 0;
        if(clock!=last_clock){ last_clock=clock;
            wait_start=audiocb_mono_ns(); stall_logged=0; }
        else if(!stall_logged&&
                audiocb_mono_ns()-wait_start>=2000000000ull){
            stall_logged=1;
            __sync_fetch_and_add(&v->sink_stall_logs,1);
            fprintf(stderr,"[audiosink] clock stalled voice=0x%x "
                "clock=%llu boundary=%llu (device stopped/"
                "interrupted; guest parked, no wall fallback)\n",
                v->voice_va,(unsigned long long)clock,
                (unsigned long long)boundary);
        }
        if(slept_ns>=100000000ull){ /* ~100 ms: destroyed check */
            slept_ns=0;
            audiocb_lock(); int d=v->destroyed; audiocb_unlock();
            if(d) return 1;
        }
        /* Round11: was a fixed 500us poll (2000 wakeups/s on
         * the audio callback thread for a 21.3ms quantum).
         * Sleep half the estimated time to the boundary
         * (device clock advances in realtime), clamped
         * [500us,5ms]: fine poll only near the boundary,
         * stall/destroyed checks unchanged. */
        uint64_t remain=boundary-clock;
        uint64_t est_ns=remain*1000000000ull/(v->rate?v->rate:48000)/2;
        if(est_ns<500000ull) est_ns=500000ull;
        if(est_ns>5000000ull) est_ns=5000000ull;
        slept_ns+=est_ns;
        struct timespec ts; ts.tv_sec=0; ts.tv_nsec=(long)est_ns;
        nanosleep(&ts,NULL);
    }
}
static void audiocb_thread_main(Cpu*c){
    int idx=(int)mem_r32(c,c->esp+4)-1; /* stdcall param = voice idx+1 */
    if(idx<0||idx>=AUDIOCB_MAX_VOICES) return;
    AudiocbVoice*v=&audiocb_voices[idx];
    uint32_t quantum=audiocb_quantum();
    uint64_t period_ns=(uint64_t)quantum*1000000000ull/(v->rate?v->rate:48000);
    /* Phase 35: sink mode is fixed at thread start (voice was
     * registered before Start). Apple = device-clock wait; host =
     * wall deadline + one ring pull per tick (recording backend). */
    audiocb_lock(); int sink=v->sink_wired; audiocb_unlock();
    int apple_clock=sink&&ac4_audio_is_apple();
    float*scratch=NULL;
    if(sink&&!apple_clock){
        scratch=(float*)malloc((size_t)quantum*2*sizeof(float));
        if(!scratch) fprintf(stderr,"[audiosink] scratch alloc FAILED "
            "voice=0x%x, host pull disabled (ring will overflow-count)\n",
            v->voice_va);
    }
    fprintf(stderr,"[audiocb] callback thread tid=%u voice=0x%x callback=0x%x "
        "rate=%u frame_bytes=%u quantum=%u period_us=%llu sink=%d clock=%s\n",
        ac4_teb_r32(c,0x24),v->voice_va,v->callback_va,v->rate,
        v->frame_bytes,quantum,(unsigned long long)(period_ns/1000),
        sink,apple_clock?"device":(sink?"host-pull":"wall"));
    uint64_t deadline=audiocb_mono_ns()+period_ns;
    uint64_t boundary=ac4_audio_sink_clock_frames()+quantum;
    for(;;){
        int extra=0; /* round6 bounded catch-up ticks */
        if(apple_clock){
            if(audiosink_wait_clock(v,boundary)) break;
            boundary+=quantum;
            uint64_t clock=ac4_audio_sink_clock_frames();
            /* Round6: the old resync dropped every missed
             * PassStart when this thread stalled >4 quanta
             * (scene load: underrun 160768 frames = 3.35s),
             * so Wwise never rendered those quanta and guest
             * SamplesPlayed drifted permanently behind the
             * device clock. Real XAudio2 calls PassStart per
             * processing pass; do bounded catch-up (max 8
             * extra quanta = 170ms, ring is 16384 frames and
             * the guest queue caps at 4 buffers, so a full
             * queue simply refuses) and resync only the
             * remainder past the bound. */
            if(clock>boundary+quantum){
                uint64_t missed=(clock-boundary)/quantum;
                extra=missed>8?8:(int)missed;
                __sync_fetch_and_add(&v->sink_catchups,
                                     (uint64_t)extra);
                boundary+=(uint64_t)extra*quantum;
                if(boundary+4ull*quantum<clock){
                    boundary=clock+quantum;
                    __sync_fetch_and_add(&v->sink_resyncs,1);
                }
            }
        }else{
            audiocb_sleep_until(deadline);
            deadline+=period_ns;
            uint64_t now=audiocb_mono_ns();
            if(deadline+period_ns<now) deadline=now+period_ns; /* stalled host: resync, no burst catch-up */
        }
        for(;;){ /* one tick + bounded catch-up ticks */
        /* flushed buffers end even while stopped */
        uint32_t fctx[AUDIOCB_QCAP]; int fn=0, destroyed, started;
        audiocb_lock();
        destroyed=v->destroyed; started=v->started;
        fn=v->flush_len; v->flush_len=0;
        for(int i=0;i<fn;i++) fctx[i]=v->flush_ctx[i];
        if(fn) v->buffer_end+=(uint64_t)fn;
        audiocb_unlock();
        for(int i=0;i<fn;i++) audiocb_call(c,v,4,fctx[i],1); /* OnBufferEnd */
        if(destroyed) goto audiocb_exit;
        if(!started) break;
        audiocb_lock(); v->ticks++; v->pass_start++; audiocb_unlock();
        audiocb_call(c,v,0,quantum*v->frame_bytes,1); /* OnVoiceProcessingPassStart(bytes) */
        /* consume one quantum; collect callback events under lock,
         * deliver after unlock, in order */
        struct { int slot; uint32_t ctx; } ev[128]; int nev=0;
        audiocb_lock();
        uint32_t left=quantum;
        while(left&&v->q_len&&nev<120){
            AudiocbBuf*e=&v->q[v->q_head];
            if(!e->started){ e->started=1; v->buffer_start++;
                ev[nev].slot=3; ev[nev].ctx=e->ctx; nev++; } /* OnBufferStart */
            uint64_t avail=e->frames_total-e->frames_done;
            uint32_t take=avail<(uint64_t)left?(uint32_t)avail:left;
            e->frames_done+=take; left-=take; v->samples_played+=take;
            while(e->loop_length&&e->loops_left&&
                  e->frames_done>=e->next_loop_at&&nev<120){
                ev[nev].slot=5; ev[nev].ctx=e->ctx; nev++; /* OnLoopEnd */
                v->loop_end++;
                if(e->loops_left!=255) e->loops_left--;
                e->next_loop_at+=e->loop_length;
            }
            if(e->frames_done>=e->frames_total){
                ev[nev].slot=4; ev[nev].ctx=e->ctx; nev++; /* OnBufferEnd */
                v->buffer_end++; v->ended++;
                int eos=(e->flags&0x40)!=0; /* XAUDIO2_END_OF_STREAM */
                v->q_head=(v->q_head+1)%AUDIOCB_QCAP; v->q_len--;
                if(eos){ ev[nev].slot=2; ev[nev].ctx=0; nev++; v->stream_end++; }
                if(!v->q_len&&v->discontinuity){
                    ev[nev].slot=2; ev[nev].ctx=0; nev++;
                    v->stream_end++; v->discontinuity=0;
                }
            }
        }
        if(left&&!v->q_len) v->samples_played+=left; /* underrun: output clock advances */
        uint64_t tick=v->ticks, sub=v->submitted, ended=v->ended,
                 samples=v->samples_played; int queued=v->q_len;
        double peak=v->peak;
        audiocb_unlock();
        /* Phase 35 host recording pull: one quantum from the ring
         * after PassStart (which pushed this tick's submit) and
         * descriptor consume, so push/pull balance per tick and
         * underrun means the guest really submitted nothing.
         * Apple pulls in the render block instead - never here. */
        if(sink&&!apple_clock&&scratch){
            /* render mixes every started voice: exactly one thread
             * may pull (lowest started sink voice; census has 1) */
            audiocb_lock(); int puller=1;
            for(int i=0;i<idx;i++)
                if(audiocb_voices[i].used&&audiocb_voices[i].sink_wired&&
                   audiocb_voices[i].started&&!audiocb_voices[i].destroyed)
                    puller=0;
            audiocb_unlock();
            int pulled=puller?
                ac4_audio_sink_render_interleaved(scratch,quantum):-2;
            __sync_fetch_and_add(&v->sink_pull_calls,1);
            if(pulled>0) __sync_fetch_and_add(&v->sink_pull_frames,
                                              (uint64_t)pulled);
            else if(pulled==0) __sync_fetch_and_add(&v->sink_pull_silence,1);
            else if(pulled==-1) __sync_fetch_and_add(&v->sink_pull_err,1);
            /* pulled==-2: another voice thread is the puller */
        }
        for(int i=0;i<nev;i++)
            audiocb_call(c,v,ev[i].slot,ev[i].ctx,ev[i].slot==2?0:1);
        audiocb_lock(); v->pass_end++; audiocb_unlock();
        audiocb_call(c,v,1,0,0); /* OnVoiceProcessingPassEnd */
        if(tick<=4||tick%512==0)
            fprintf(stderr,"[audiocb] tick=%llu submit=%llu ended=%llu queued=%d "
                "samples=%llu peak=%.4f\n",(unsigned long long)tick,
                (unsigned long long)sub,(unsigned long long)ended,queued,
                (unsigned long long)samples,peak);
        if(sink&&(tick<=4||tick%512==0)){
            Ac4AudioStats st; ac4_audio_backend_stats(&st);
            fprintf(stderr,"[audiosink] tick=%llu clock=%llu rendered=%llu "
                "consumed=%llu submit=%llu buffer_ends=%llu "
                "underrun_frames=%llu overflow_dropped=%llu peak=%.4f\n",
                (unsigned long long)tick,
                (unsigned long long)ac4_audio_sink_clock_frames(),
                (unsigned long long)st.frames_rendered,
                (unsigned long long)st.frames_consumed,
                (unsigned long long)st.submits,
                (unsigned long long)st.buffer_ends,
                (unsigned long long)st.underrun_frames,
                (unsigned long long)st.overflow_dropped_frames,st.peak);
        }
        if(extra<=0) break;
        extra--;
        } /* catch-up ticks */
    }
    audiocb_exit:
    free(scratch);
    audiocb_lock(); v->thread_started=0; audiocb_unlock();
    fprintf(stderr,"[audiocb] callback thread voice=0x%x exiting (destroyed)\n",
            v->voice_va);
    c->eax=0;
}
static void audiocb_census_dump(void){
    if(!audiocb_on()) return;
    static int printed;
    if(__sync_bool_compare_and_swap(&printed,0,1)==0) return;
    audiocb_lock();
    for(int i=0;i<AUDIOCB_MAX_VOICES;i++){
        AudiocbVoice*v=&audiocb_voices[i];
        if(!v->used) continue;
        fprintf(stderr,"[audiocb-census] voice=0x%x callback=0x%x rate=%u "
            "ticks=%llu pass_start=%llu pass_end=%llu buffer_start=%llu "
            "buffer_end=%llu loop_end=%llu stream_end=%llu submit=%llu "
            "submit_bytes=%llu ended=%llu queued=%d dropped=%llu "
            "samples_played=%llu nonzero_submits=%llu peak=%.4f\n",
            v->voice_va,v->callback_va,v->rate,
            (unsigned long long)v->ticks,(unsigned long long)v->pass_start,
            (unsigned long long)v->pass_end,(unsigned long long)v->buffer_start,
            (unsigned long long)v->buffer_end,(unsigned long long)v->loop_end,
            (unsigned long long)v->stream_end,(unsigned long long)v->submitted,
            (unsigned long long)v->submitted_bytes,(unsigned long long)v->ended,
            v->q_len,(unsigned long long)v->dropped,
            (unsigned long long)v->samples_played,
            (unsigned long long)v->nonzero_submits,v->peak);
    }
    audiocb_unlock();
    if(audiosink_on()){ /* phase 35: ring push/pull/drop/underrun */
        Ac4AudioStats st; ac4_audio_backend_stats(&st);
        fprintf(stderr,"[audiosink-census] enabled=%u started=%u apple=%d "
            "submit=%llu submit_bytes=%llu rendered=%llu consumed=%llu "
            "buffer_ends=%llu underrun_events=%llu underrun_frames=%llu "
            "overflow_dropped_frames=%llu dropped_submits=%llu "
            "submit_rejected=%llu flushed=%llu render_calls=%llu "
            "clipped=%llu loop_unsupported=%llu stored_not_applied=%llu "
            "peak=%.4f live_source=%u live_mastering=%u clock=%llu\n",
            st.enabled,st.started,ac4_audio_is_apple(),
            (unsigned long long)st.submits,
            (unsigned long long)st.submit_bytes,
            (unsigned long long)st.frames_rendered,
            (unsigned long long)st.frames_consumed,
            (unsigned long long)st.buffer_ends,
            (unsigned long long)st.underruns,
            (unsigned long long)st.underrun_frames,
            (unsigned long long)st.overflow_dropped_frames,
            (unsigned long long)st.dropped_submits,
            (unsigned long long)st.submit_rejected,
            (unsigned long long)st.flushed_buffers,
            (unsigned long long)st.render_calls,
            (unsigned long long)st.clipped_frames,
            (unsigned long long)st.loop_unsupported,
            (unsigned long long)st.stored_not_applied_calls,st.peak,
            st.live_source_voices,st.live_mastering_voices,
            (unsigned long long)ac4_audio_sink_clock_frames());
        audiocb_lock();
        for(int i=0;i<AUDIOCB_MAX_VOICES;i++){
            AudiocbVoice*v=&audiocb_voices[i];
            if(!v->used) continue;
            uint32_t sctx=0,squeued=0; uint64_t ssamples=0;
            if(v->sink_wired) ac4_audio_voice_state(v->voice_va,&sctx,
                                                    &squeued,&ssamples);
            fprintf(stderr,"[audiosink-voice] voice=0x%x wired=%d "
                "submit_ok=%llu submit_partial=%llu submit_err=%llu "
                "pull_calls=%llu pull_frames=%llu pull_silence=%llu "
                "pull_err=%llu resyncs=%llu stall_logs=%llu catchups=%llu "
                "sink_queued=%u sink_samples=%llu sink_ctx=0x%x "
                "cb_queued=%d cb_samples=%llu\n",
                v->voice_va,v->sink_wired,
                (unsigned long long)v->sink_submit_ok,
                (unsigned long long)v->sink_submit_partial,
                (unsigned long long)v->sink_submit_err,
                (unsigned long long)v->sink_pull_calls,
                (unsigned long long)v->sink_pull_frames,
                (unsigned long long)v->sink_pull_silence,
                (unsigned long long)v->sink_pull_err,
                (unsigned long long)v->sink_resyncs,
                (unsigned long long)v->sink_stall_logs,
                (unsigned long long)v->sink_catchups,
                squeued,(unsigned long long)ssamples,sctx,
                v->q_len,(unsigned long long)v->samples_played);
        }
        audiocb_unlock();
    }
}
static void audiocb_atexit(void){ audiocb_census_dump(); }
/* CreateSourceVoice post-step (ON mode): register voice+callback+fmt
 * from the just-written out pointer. */
static void audiocb_register_voice(Cpu*c){
    uint32_t out=arg(c,1), fmt=arg(c,2), callback=arg(c,5);
    if(!gok(c,out,4)) return;
    uint32_t voice=mem_r32(c,out);
    if(!voice) return;
    uint32_t ch=2, rate=48000, bits=32, tag=0xfffe, mask=0;
    if(gok(c,fmt,18)){ tag=mem_r16(c,fmt); ch=mem_r16(c,fmt+2);
        rate=mem_r32(c,fmt+4); bits=mem_r16(c,fmt+14);
        if(tag==0xfffe&&gok(c,fmt,24)) mask=mem_r32(c,fmt+20); /* phase146 */ }
    if(!ch) ch=2; if(!rate) rate=48000; if(!bits) bits=32;
    audiocb_lock();
    AudiocbVoice*v=audiocb_find(voice);
    if(!v) for(int i=0;i<AUDIOCB_MAX_VOICES;i++)
        if(!audiocb_voices[i].used){ v=&audiocb_voices[i]; break; }
    if(!v){ audiocb_unlock();
        fprintf(stderr,"[audiocb] voice table full, voice=0x%x untracked\n",voice);
        return; }
    memset(v,0,sizeof *v);
    v->used=1; v->voice_va=voice; v->callback_va=callback;
    v->rate=rate; v->bits=bits; v->frame_bytes=ch*(bits/8);
    v->fmt_tag=tag; v->channels=ch; v->channel_mask=mask;
    if(!v->frame_bytes) v->frame_bytes=8;
    audiocb_unlock();
    static int reg;
    if(__sync_bool_compare_and_swap(&reg,0,1)) atexit(audiocb_atexit);
    fprintf(stderr,"[audiocb] registered voice=0x%x callback=0x%x ch=%u rate=%u "
        "bits=%u frame_bytes=%u quantum=%u\n",voice,callback,ch,rate,bits,
        v->frame_bytes,audiocb_quantum());
    if(audiosink_on()){ /* phase 35: backend voice + sink start,
        before the guest Start spawns the callback thread, so the
        first tick already has a clock (Apple renders silence and
        crosses the first boundary; host pulls per tick) */
        Ac4AudioConfig cfg; memset(&cfg,0,sizeof cfg);
        cfg.quantum_frames=audiocb_quantum(); /* rate/ch/ring default:
            48000 stereo, mastering-proven; a voice at another rate
            is rejected+counted at submit, never resampled/guessed */
        int irc=ac4_audio_backend_init(&cfg);
        Ac4WaveFormat wf; memset(&wf,0,sizeof wf);
        wf.format_tag=(uint16_t)tag; wf.channels=(uint16_t)ch;
        wf.sample_rate=rate; wf.bits_per_sample=(uint16_t)bits;
        wf.channel_mask=mask;
        if(irc==0) ac4_audio_create_source(arg(c,0),voice,&wf,arg(c,3),
                                           arg_f32(c,4),callback);
        int src=(irc==0)?ac4_audio_sink_start():-1;
        audiocb_lock(); v->sink_wired=(irc==0); audiocb_unlock();
        fprintf(stderr,"[audiosink-wire] voice=0x%x init_rc=%d "
            "start_rc=%d apple=%d clock=%llu fmt tag=0x%x ch=%u "
            "rate=%u bits=%u mask=0x%x\n",voice,irc,src,
            ac4_audio_is_apple(),
            (unsigned long long)ac4_audio_sink_clock_frames(),
            tag,ch,rate,bits,mask);
        if(src!=0) fprintf(stderr,"[audiosink-wire] sink start FAILED "
            "rc=%d: Apple tick will park on the frozen clock (logged), "
            "host pull will count pull_err; guest HRESULTs unchanged\n",
            src);
    }
}
/* SubmitSourceBuffer (ON mode): enqueue descriptor (PCM peak-scanned,
 * not copied; consumption is by frame count). */
static void audiocb_submit(Cpu*c,uint32_t voice_va,uint32_t b){
    if(!gok(c,b,36)) return;
    uint32_t flags=mem_r32(c,b), bytes=mem_r32(c,b+4), data=mem_r32(c,b+8);
    uint32_t play_begin=mem_r32(c,b+12), play_len=mem_r32(c,b+16);
    uint32_t loop_begin=mem_r32(c,b+20);
    uint32_t loop_len=mem_r32(c,b+24), loop_count=mem_r32(c,b+28);
    uint32_t ctx=mem_r32(c,b+32);
    audiocb_lock();
    AudiocbVoice*v=audiocb_find(voice_va);
    if(!v){ audiocb_unlock();
        fprintf(stderr,"[audiocb] submit to untracked voice=0x%x\n",voice_va);
        return; }
    if(v->q_len>=AUDIOCB_QCAP){ v->dropped++; audiocb_unlock();
        fprintf(stderr,"[audiocb] queue full voice=0x%x, submit dropped\n",voice_va);
        return; }
    uint32_t total_frames=v->frame_bytes?bytes/v->frame_bytes:0;
    uint32_t frames=play_len?play_len:
        (total_frames>play_begin?total_frames-play_begin:0);
    AudiocbBuf*e=&v->q[(v->q_head+v->q_len)%AUDIOCB_QCAP];
    memset(e,0,sizeof *e);
    e->ctx=ctx; e->flags=flags; e->bytes=bytes;
    e->loop_length=loop_len; e->loops_left=loop_count;
    e->next_loop_at=frames; /* first loop end after first pass */
    e->frames_total=frames;
    if(loop_count==255&&loop_len) e->frames_total=~0ull/4; /* infinite until ExitLoop/Flush */
    else if(loop_count&&loop_len)
        e->frames_total+=(uint64_t)loop_len*loop_count;
    v->q_len++; v->submitted++; v->submitted_bytes+=bytes;
    uint64_t n=v->submitted; int queued=v->q_len;
    int sink_wired=v->sink_wired;
    audiocb_unlock();
    /* Phase 35: copy guest PCM into the sink ring (outside
     * audiocb_mtx; producer side by design). Only for buffers the
     * descriptor queue accepted above, so ring/descriptor
     * accounting cannot desync on a queue-full drop. Guest
     * HRESULT stays success whatever the sink returns. */
    if(sink_wired){
        int src;
        if(data&&gok(c,data,bytes)){
            Ac4AudioBuffer ab; memset(&ab,0,sizeof ab);
            ab.flags=flags; ab.audio_bytes=bytes; ab.audio_data_va=data;
            ab.play_begin=play_begin; ab.play_length=play_len;
            ab.loop_begin=loop_begin; ab.loop_length=loop_len;
            ab.loop_count=loop_count; ab.context_va=ctx;
            src=ac4_audio_submit(voice_va,&ab,c->mem+data,bytes);
        }else src=-4; /* guest data VA/bytes out of range */
        uint64_t errn=0;
        if(src==0) __sync_fetch_and_add(&v->sink_submit_ok,1);
        else if(src==1) __sync_fetch_and_add(&v->sink_submit_partial,1);
        else errn=__sync_fetch_and_add(&v->sink_submit_err,1)+1;
        if(src!=0&&(n<=8||(n&(n-1))==0))
            fprintf(stderr,"[audiosink] submit#%llu voice=0x%x rc=%d "
                "bytes=%u data=0x%x err_total=%llu (guest HRESULT "
                "unchanged)\n",(unsigned long long)n,voice_va,src,
                bytes,data,(unsigned long long)errn);
    }
    /* peak scan outside lock (guest ring buffer, stable until ended) */
    double peak=0;
    if(data&&gok(c,data,bytes)){
        if(v->bits==32){ const float*f=(const float*)(c->mem+data);
            uint32_t nf=bytes/4; if(nf>16384) nf=16384;
            for(uint32_t i=0;i<nf;i++){ double a=f[i]<0?-f[i]:f[i];
                if(a==a&&a>peak) peak=a; } }
        else if(v->bits==16){ const int16_t*s=(const int16_t*)(c->mem+data);
            uint32_t nf=bytes/2; if(nf>32768) nf=32768;
            for(uint32_t i=0;i<nf;i++){ double a=(s[i]<0?-s[i]:s[i])/32768.0;
                if(a>peak) peak=a; } }
    }
    if(peak>0){ audiocb_lock();
        if(peak>v->peak) v->peak=peak;
        v->nonzero_submits++; audiocb_unlock(); }
    if(n<=8||(n&(n-1))==0)
        fprintf(stderr,"[audiocb] submit#%llu voice=0x%x bytes=%u frames=%u "
            "ctx=0x%x queued=%d peak=%.4f\n",(unsigned long long)n,voice_va,
            bytes,frames,ctx,queued,peak);
}
/* GetState (ON mode, tracked voice): real 16B state. Returns 1 if
 * handled (generic zero path must be skipped). */
static int audiocb_getstate(Cpu*c,int iface,int method){
    if(!audiocb_on()||iface!=4||method!=25) return 0;
    uint32_t out=arg(c,1);
    audiocb_lock();
    AudiocbVoice*v=audiocb_find(arg(c,0));
    if(!v){ audiocb_unlock(); return 0; }
    uint32_t ctx=v->q_len?v->q[v->q_head].ctx:0;
    uint32_t queued=(uint32_t)v->q_len;
    uint64_t samples=v->samples_played;
    audiocb_unlock();
    if(gok(c,out,16)){ mem_w32(c,out,ctx); mem_w32(c,out+4,queued);
        mem_w32(c,out+8,(uint32_t)samples);
        mem_w32(c,out+12,(uint32_t)(samples>>32)); }
    return 1;
}
/* Post-dispatch hooks (ON mode only; OFF = no-op). */
static void audiocb_dispatch_post(Cpu*c,int iface,int method){
    /* Round15 voice-info tracking (all gates): creates read the
     * out pointer the generic path just wrote; setters update
     * the table the getters answer from. */
    if(iface==3&&(method==8||method==9||method==10)&&gok(c,arg(c,1),4)){
        uint32_t va=mem_r32(c,arg(c,1));
        AudioVoiceInfo*vi=audio_info_find(va,1);
        if(vi){ vi->kind=method==8?4:(method==9?5:6);
            vi->destroyed=0;
            if(method==8){ /* fmt at arg2, flags arg3 */
                if(gok(c,arg(c,2),18)){ uint32_t f=arg(c,2);
                    vi->channels=mem_r16(c,f+2);
                    vi->rate=mem_r32(c,f+4); }
                vi->flags=arg(c,3);
            } else { /* submix/mastering: channels arg2 rate arg3
                      * (0 = default stereo/48000), flags arg4 */
                vi->channels=arg(c,2)?arg(c,2):2;
                vi->rate=arg(c,3)?arg(c,3):48000;
                vi->flags=arg(c,4); } }
    } else if(iface>=4){
        AudioVoiceInfo*vi=audio_info_find(arg(c,0),0);
        if(!vi&&method!=18) vi=audio_info_find(arg(c,0),1);
        if(vi){ vi->kind=iface;
            switch(method){
            case 12: vi->volume=arg_f32(c,1); break; /* SetVolume */
            case 14: /* SetChannelVolumes(ch,ptr,op) */
                if(gok(c,arg(c,2),4ull*arg(c,1)) /* phase139 */)
                    for(uint32_t i=0;i<arg(c,1)&&i<2;i++){ uint32_t u=mem_r32(c,arg(c,2)+4*i);
                        memcpy(&vi->chan_vol[i],&u,4); }
                break;
            case 16: /* SetOutputMatrix(dst,srcCh,dstCh,ptr,op) */
                if(arg(c,2)==2&&arg(c,3)==2&&gok(c,arg(c,4),16))
                    for(int i=0;i<4;i++){ uint32_t u=mem_r32(c,arg(c,4)+4*i);
                        memcpy(&vi->matrix[i],&u,4); }
                break;
            case 8: /* SetFilterParameters(ptr,op): type,freq,q */
                if(gok(c,arg(c,1),12)){ uint32_t u;
                    vi->filter_type=mem_r32(c,arg(c,1));
                    u=mem_r32(c,arg(c,1)+4); memcpy(&vi->filter_freq,&u,4);
                    u=mem_r32(c,arg(c,1)+8); memcpy(&vi->filter_q,&u,4); }
                break;
            case 26: if(iface==4) vi->freq_ratio=arg_f32(c,1); break;
            case 18: vi->destroyed=1; break; /* DestroyVoice */
            default: break; } }
    }
    if(!audiocb_on()) return;
    if(iface==3&&method==8){ audiocb_register_voice(c); return; }
    if(audiosink_on()){ /* phase 35 forwards; backend guards
        unknown/uninitialized handles, guest returns unchanged */
        if(iface==3&&method==10){ /* CreateMasteringVoice */
            Ac4AudioConfig cfg; memset(&cfg,0,sizeof cfg);
            cfg.quantum_frames=audiocb_quantum();
            if(ac4_audio_backend_init(&cfg)==0&&gok(c,arg(c,1),4))
                ac4_audio_create_mastering(arg(c,0),
                    mem_r32(c,arg(c,1)),arg(c,2),arg(c,3));
            /* sink start waits for CreateSourceVoice (register) */
        }
        else if(iface==3&&method==11) ac4_audio_engine_start(arg(c,0));
        else if(iface==3&&method==12) ac4_audio_engine_stop(arg(c,0));
        else if(iface>=4&&method==12) /* SetVolume (source/mastering) */
            ac4_audio_set_volume(arg(c,0),arg_f32(c,1),arg(c,2));
        else if(iface==4&&method==19)
            ac4_audio_voice_start(arg(c,0),arg(c,1),arg(c,2));
        else if(iface==4&&method==20)
            ac4_audio_voice_stop(arg(c,0),arg(c,1),arg(c,2));
        else if(iface==4&&method==22) ac4_audio_flush(arg(c,0));
        else if(iface==4&&method==23) ac4_audio_discontinuity(arg(c,0));
        else if(iface==4&&method==24)
            ac4_audio_exit_loop(arg(c,0),arg(c,1));
        else if(iface>=4&&method==18) /* DestroyVoice, any voice kind */
            ac4_audio_destroy_voice(arg(c,0));
        else if(iface>=4&&method==14&&gok(c,arg(c,2),4ull*arg(c,1)) /* phase139 */){
            float vols[2]={1.0f,1.0f};
            for(uint32_t i=0;i<arg(c,1)&&i<2;i++){ uint32_t u=mem_r32(c,arg(c,2)+4*i);
                memcpy(&vols[i],&u,4); }
            ac4_audio_set_channel_volumes(arg(c,0),arg(c,1),vols,arg(c,3)); }
        else if(iface>=4&&method==16&&gok(c,arg(c,4),16)){
            float m[4]; for(int i=0;i<4;i++){ uint32_t u=mem_r32(c,arg(c,4)+4*i);
                memcpy(&m[i],&u,4); }
            ac4_audio_set_output_matrix(arg(c,0),arg(c,2),arg(c,3),m,arg(c,5)); }
        else if(iface>=4&&method==8&&gok(c,arg(c,1),12)){
            uint32_t u; float fr,q;
            u=mem_r32(c,arg(c,1)+4); memcpy(&fr,&u,4);
            u=mem_r32(c,arg(c,1)+8); memcpy(&q,&u,4);
            ac4_audio_set_filter(arg(c,0),mem_r32(c,arg(c,1)),fr,q,arg(c,2)); }
        else if(iface==4&&method==26)
            ac4_audio_set_frequency_ratio(arg(c,0),arg_f32(c,1),arg(c,2));
    }
    if(iface!=4) return;
    uint32_t voice_va=arg(c,0);
    audiocb_lock();
    AudiocbVoice*v=audiocb_find(voice_va);
    if(!v){ audiocb_unlock(); return; }
    int idx=(int)(v-audiocb_voices);
    int spawn=0;
    switch(method){
    case 19: /* Start */
        v->started=1;
        if(!v->thread_started&&!v->destroyed){ v->thread_started=1; spawn=1; }
        break;
    case 20: v->started=0; break; /* Stop: buffers stay queued */
    case 22: /* FlushSourceBuffers: queue ends via OnBufferEnd */
        while(v->q_len&&v->flush_len<AUDIOCB_QCAP){
            v->flush_ctx[v->flush_len++]=v->q[v->q_head].ctx;
            v->q_head=(v->q_head+1)%AUDIOCB_QCAP; v->q_len--; v->ended++;
        }
        break;
    case 23: v->discontinuity=1; break; /* Discontinuity */
    case 24: /* ExitLoop: current buffer stops looping */
        if(v->q_len){ AudiocbBuf*e=&v->q[v->q_head];
            if(e->loops_left){ e->loops_left=0;
                if(e->frames_total>e->next_loop_at)
                    e->frames_total=e->next_loop_at; } }
        break;
    case 18: v->started=0; v->destroyed=1; break; /* DestroyVoice */
    default: break;
    }
    audiocb_unlock();
    if(spawn){
        static int reg;
        if(__sync_bool_compare_and_swap(&reg,0,1))
            ac4_register_fn_dynamic(AUDIOCB_THREAD_VA,audiocb_thread_main);
        uint32_t tid=0;
        Ac4Thread*t=ac4_thread_create(c,AUDIOCB_THREAD_VA,(uint32_t)idx+1,
                                      0,0,&tid);
        if(t) fprintf(stderr,"[audiocb] Start voice=0x%x: callback thread "
                      "tid=%u spawned\n",voice_va,tid);
        else { fprintf(stderr,"[audiocb] Start voice=0x%x: thread create FAILED\n",
                       voice_va);
               audiocb_lock(); v->thread_started=0; audiocb_unlock(); }
    }
}
static float arg_f32(Cpu*c,int n){ uint32_t u=arg(c,n); float f;
    memcpy(&f,&u,4); return f; }
static void audio_dispatch(Cpu*c,int iface,int method){
    const ComIface*I=&audio_ifaces[iface]; const ComMethod*M=&I->m[method];
    uint64_t n=__sync_fetch_and_add(&audio_counts[iface][method],1)+1;
    audio32_trace(c,iface,method,n); /* phase32c, env-gated, logging only */
    int hi_freq=(iface==4&&(method==21||method==25)); /* Submit/GetState */
    if(!hi_freq||n<=8||(n&(n-1))==0)
    fprintf(stderr,"[audio] %s::%s this=0x%x args=%08x %08x %08x %08x\n",
        I->name,M->name,arg(c,0),arg(c,1),arg(c,2),arg(c,3),arg(c,4));
    /* Decoded census lines (stderr only). */
    if(iface==3&&method==10) /* CreateMasteringVoice */
        fprintf(stderr,"[audio]   mastering channels=%u rate=%u flags=0x%x dev=%u\n",
            arg(c,2),arg(c,3),arg(c,4),arg(c,5));
    else if(iface==3&&method==8&&gok(c,arg(c,2),18)){ /* CreateSourceVoice */
        uint32_t f=arg(c,2);
        audio_src_fmt_tag=mem_r16(c,f); audio_src_channels=mem_r16(c,f+2);
        audio_src_rate=mem_r32(c,f+4); audio_src_bits=mem_r16(c,f+14);
        audio_src_mask=(audio_src_fmt_tag==0xfffe&&gok(c,f,24))? /* phase146 */
            mem_r32(c,f+20):0;
        audio_src_callback=arg(c,5);
        fprintf(stderr,"[audio]   source fmt tag=0x%x ch=%u rate=%u bits=%u "
            "mask=0x%x flags=0x%x maxfreq=%g callback=0x%x sends=0x%x fx=0x%x\n",
            audio_src_fmt_tag,audio_src_channels,audio_src_rate,
            audio_src_bits,audio_src_mask,arg(c,3),arg_f32(c,4),
            arg(c,5),arg(c,6),arg(c,7));
    }
    else if(iface==4&&method==21&&gok(c,arg(c,1),36)){ /* SubmitSourceBuffer */
        uint32_t b=arg(c,1); /* XAUDIO2_BUFFER, 36B */
        __sync_fetch_and_add(&audio_submit_bytes,mem_r32(c,b+4));
        audio_submit_last_ctx=mem_r32(c,b+32);
        if(n<=8||(n&(n-1))==0)
        fprintf(stderr,"[audio]   submit#%llu flags=0x%x bytes=%u data=0x%x "
            "play=%u+%u loop=%u+%ux%u ctx=0x%x total_bytes=%llu\n",
            (unsigned long long)n,mem_r32(c,b),mem_r32(c,b+4),
            mem_r32(c,b+8),mem_r32(c,b+12),mem_r32(c,b+16),
            mem_r32(c,b+20),mem_r32(c,b+24),mem_r32(c,b+28),
            mem_r32(c,b+32),(unsigned long long)audio_submit_bytes);
        if(audiocb_on()) audiocb_submit(c,arg(c,0),b); /* phase 33 */
    }
    else if(iface>=4&&method==12) /* SetVolume */
        fprintf(stderr,"[audio]   volume=%g op=0x%x\n",arg_f32(c,1),arg(c,2));
    uint32_t ret=0;
    if(audiocb_getstate(c,iface,method)){ /* phase 33: real state, ON only */ }
    else if(method==0){ /* phase161 */
        if(gok(c,arg(c,2),4)) mem_w32(c,arg(c,2),arg(c,0));
        else ret=0x80004003u; }
    else if(method==1||method==2) ret=2;
    else if(M->out_arg>=0&&M->out_iface>=0){
        uint32_t out=arg(c,1+M->out_arg);
        if(!gok(c,out,4)) ret=0x80004003u; /* phase161 */
        else { uint32_t obj=audio_new(c,M->out_iface);
            mem_w32(c,out,obj);
            if(!obj) /* ac4_metal_com_publish_ok */
                ret=0x8007000eu; }
    }
    else if(M->out_arg>=0){ /* scalar/struct out: zero exact size */
        uint32_t out=arg(c,1+M->out_arg); uint32_t sz=4;
        if(iface==3&&method==4) sz=1068;      /* XAUDIO2_DEVICE_DETAILS */
        else if(iface==3&&method==14) sz=56;  /* PERFORMANCE_DATA */
        else if(iface>=4&&method==0) sz=12;   /* VOICE_DETAILS */
        else if(iface>=4&&(method==9||method==11)) sz=12; /* FILTER_PARAMS */
        else if(iface==4&&method==25) sz=20;  /* VOICE_STATE */
        /* phase165: truncated required out is
         * E_POINTER, not S_OK with nothing written. */
        if(gok(c,out,sz)) memset(c->mem+out,0,sz);
        else ret=0x80004003u;
        if(iface==3&&method==3&&gok(c,out,4)) mem_w32(c,out,1); /* device count */
        if(iface==3&&method==4&&gok(c,out,1068)){
            /* stereo 48kHz default device; channels@1030 is what
             * Wwise reads to pick its channel mask */
            put_wstr(c,out,"AC4 Metal Audio",256);
            put_wstr(c,out+512,"AC4 Metal Audio",256);
            mem_w32(c,out+1024,15);            /* GlobalDefaultDevice */
            mem_w16(c,out+1028,0xfffe);        /* WAVE_FORMAT_EXTENSIBLE */
            mem_w16(c,out+1030,2);             /* nChannels */
            mem_w32(c,out+1032,48000);
            mem_w32(c,out+1036,48000*4);
            mem_w16(c,out+1040,4); mem_w16(c,out+1042,16);
            mem_w16(c,out+1044,22); mem_w16(c,out+1046,16);
            mem_w32(c,out+1048,3);             /* FL|FR mask */
        }
        if(iface==2&&method==3&&gok(c,out,4)) mem_w32(c,out,1); /* collection count */
        if(iface==1&&method==6&&gok(c,out,4)) mem_w32(c,out,1); /* DEVICE_STATE_ACTIVE */
        /* Round15 truthful getters from voice-info table
         * (defaults when unknown: volume/ratio 1, channels 1,
         * identity matrix, filter lowpass/1/1, details stereo
         * 48000). Before: volume/freq hard-coded 1.0, channel
         * volumes/matrix/details/filter zeroed. */
        if(iface>=4){ AudioVoiceInfo*vi=audio_info_find(arg(c,0),0);
            uint32_t u;
            if(method==0&&gok(c,out,12)){ /* GetVoiceDetails */
                mem_w32(c,out,vi?vi->flags:0);
                mem_w32(c,out+4,vi?vi->channels:2);
                mem_w32(c,out+8,vi?vi->rate:48000); }
            else if(method==13&&gok(c,out,4)){ /* GetVolume */
                float v=vi?vi->volume:1.0f; memcpy(&u,&v,4);
                mem_w32(c,out,u); }
            else if(method==15){ /* GetChannelVolumes(ch,ptr) */
                uint32_t ch=arg(c,1); if(ch>8)ch=8;
                if(gok(c,out,4*ch)) for(uint32_t i=0;i<ch;i++){
                    float v=(vi&&i<2)?vi->chan_vol[i]:1.0f;
                    memcpy(&u,&v,4); mem_w32(c,out+4*i,u); } }
            else if(method==17){ /* GetOutputMatrix(dst,src,dst,ptr) */
                uint32_t sc=arg(c,2),dc=arg(c,3);
                if(sc<=8&&dc<=8&&gok(c,out,4*sc*dc))
                    for(uint32_t i=0;i<sc*dc;i++){
                        float v=(sc==2&&dc==2&&vi)?vi->matrix[i]
                            :((dc&&(i/dc)==(i%dc))?1.0f:0.0f);
                        memcpy(&u,&v,4); mem_w32(c,out+4*i,u); } }
            else if((method==9||method==11)&&gok(c,out,12)){
                /* GetFilterParameters / GetOutputFilterParameters */
                mem_w32(c,out,vi?vi->filter_type:0);
                float fr=vi?vi->filter_freq:1.0f,q=vi?vi->filter_q:1.0f;
                memcpy(&u,&fr,4); mem_w32(c,out+4,u);
                memcpy(&u,&q,4); mem_w32(c,out+8,u); }
            else if(iface==4&&method==27&&gok(c,out,4)){
                float v=vi?vi->freq_ratio:1.0f; memcpy(&u,&v,4);
                mem_w32(c,out,u); } }
    }
    audiocb_dispatch_post(c,iface,method); /* phase 33, no-op when OFF */
    ret_s(c,ret,1+M->nargs);
}
#define ASTUB(i,m) static void astub_##i##_##m(Cpu*c){ audio_dispatch(c,i,m); }
ASTUB(0,0) ASTUB(0,1) ASTUB(0,2) ASTUB(0,3) ASTUB(0,4) ASTUB(0,5) ASTUB(0,6) ASTUB(0,7)
ASTUB(1,0) ASTUB(1,1) ASTUB(1,2) ASTUB(1,3) ASTUB(1,4) ASTUB(1,5) ASTUB(1,6)
ASTUB(2,0) ASTUB(2,1) ASTUB(2,2) ASTUB(2,3) ASTUB(2,4)
ASTUB(3,0) ASTUB(3,1) ASTUB(3,2) ASTUB(3,3) ASTUB(3,4) ASTUB(3,5) ASTUB(3,6) ASTUB(3,7)
ASTUB(3,8) ASTUB(3,9) ASTUB(3,10) ASTUB(3,11) ASTUB(3,12) ASTUB(3,13) ASTUB(3,14) ASTUB(3,15)
#define VOICE_STUBS(i) ASTUB(i,0) ASTUB(i,1) ASTUB(i,2) ASTUB(i,3) ASTUB(i,4) ASTUB(i,5) \
 ASTUB(i,6) ASTUB(i,7) ASTUB(i,8) ASTUB(i,9) ASTUB(i,10) ASTUB(i,11) ASTUB(i,12) \
 ASTUB(i,13) ASTUB(i,14) ASTUB(i,15) ASTUB(i,16) ASTUB(i,17) ASTUB(i,18) ASTUB(i,19) \
 ASTUB(i,20) ASTUB(i,21) ASTUB(i,22) ASTUB(i,23) ASTUB(i,24) ASTUB(i,25) ASTUB(i,26) ASTUB(i,27)
VOICE_STUBS(4) VOICE_STUBS(5) VOICE_STUBS(6)
static Ac4Fn audio_stubs[NAUDIO_IFACE][28]={
 {astub_0_0,astub_0_1,astub_0_2,astub_0_3,astub_0_4,astub_0_5,astub_0_6,astub_0_7},
 {astub_1_0,astub_1_1,astub_1_2,astub_1_3,astub_1_4,astub_1_5,astub_1_6},
 {astub_2_0,astub_2_1,astub_2_2,astub_2_3,astub_2_4},
 {astub_3_0,astub_3_1,astub_3_2,astub_3_3,astub_3_4,astub_3_5,astub_3_6,astub_3_7,
  astub_3_8,astub_3_9,astub_3_10,astub_3_11,astub_3_12,astub_3_13,astub_3_14,astub_3_15},
 {astub_4_0,astub_4_1,astub_4_2,astub_4_3,astub_4_4,astub_4_5,astub_4_6,astub_4_7,
  astub_4_8,astub_4_9,astub_4_10,astub_4_11,astub_4_12,astub_4_13,astub_4_14,astub_4_15,
  astub_4_16,astub_4_17,astub_4_18,astub_4_19,astub_4_20,astub_4_21,
  astub_4_22,astub_4_23,astub_4_24,astub_4_25,astub_4_26,astub_4_27},
 {astub_5_0,astub_5_1,astub_5_2,astub_5_3,astub_5_4,astub_5_5,astub_5_6,astub_5_7,
  astub_5_8,astub_5_9,astub_5_10,astub_5_11,astub_5_12,astub_5_13,astub_5_14,astub_5_15,
  astub_5_16,astub_5_17,astub_5_18,astub_5_19,astub_5_20,astub_5_21,
  astub_5_22,astub_5_23,astub_5_24,astub_5_25,astub_5_26,astub_5_27},
 {astub_6_0,astub_6_1,astub_6_2,astub_6_3,astub_6_4,astub_6_5,astub_6_6,astub_6_7,
  astub_6_8,astub_6_9,astub_6_10,astub_6_11,astub_6_12,astub_6_13,astub_6_14,astub_6_15,
  astub_6_16,astub_6_17,astub_6_18,astub_6_19,astub_6_20,astub_6_21,
  astub_6_22,astub_6_23,astub_6_24,astub_6_25,astub_6_26,astub_6_27},
};
static uint32_t audio_new(Cpu*c,int iface){
    if(!audio_vtables[iface]){
        audio_vtables[iface]=ac4_heap_alloc(c,28*4,1);
        if(!audio_vtables[iface]) return 0; /* phase155 */
        for(int m=0;m<audio_ifaces[iface].n;m++){
            uint32_t va=0x7e200000u+(uint32_t)iface*0x1000u+4u*(uint32_t)m;
            mem_w32(c,audio_vtables[iface]+4u*(uint32_t)m,va);
            ac4_register_fn_dynamic(va,audio_stubs[iface][m]);
        }
    }
    uint32_t obj=ac4_heap_alloc(c,64,1);
    if(obj) mem_w32(c,obj,audio_vtables[iface]);
    fprintf(stderr,"[audio] new %s at 0x%x\n",audio_ifaces[iface].name,obj);
    return obj;
}

/* ---- traced DirectInput8 COM (phase 6): generic fake COM cleaned
 * 8 args for every method, corrupting the stack on CreateDevice
 * (3 args). Correct per-method stdcall cleanup; keyboard/mouse
 * devices exist, state reads as no input. ---- */
static const ComIface dinput_ifaces[]={
 {"IDirectInput8",11,(const ComMethod[]){IUNK,
  /* nargs excludes `this` (ret_s adds it). Phase 7 root cause:
   * EnumObjects was 4 not 3, cleaning one extra dword and
   * clobbering ebp/edi/ebx in the input ctor 9efba0. */
  CM("CreateDevice",3,1,1),CM("EnumDevices",4,-1,-1),
  CM("GetDeviceStatus",1,-1,-1),CM("RunControlPanel",2,-1,-1),
  CM("Initialize",2,-1,-1),CM("FindDevice",3,2,1),
  CM("EnumDevicesBySemantics",5,-1,-1),CM("ConfigureDevices",3,-1,-1)}},
 {"IDirectInputDevice8",32,(const ComMethod[]){IUNK,
  CM("GetCapabilities",1,0,-1),CM("EnumObjects",3,-1,-1),
  CM("GetProperty",2,-1,-1),CM("SetProperty",2,-1,-1),
  CM("Acquire",0,-1,-1),CM("Unacquire",0,-1,-1),
  CM("GetDeviceState",2,1,-1),CM("GetDeviceData",4,-1,-1),
  CM("SetDataFormat",1,-1,-1),CM("SetEventNotification",1,-1,-1),
  CM("SetCooperativeLevel",2,-1,-1),CM("GetObjectInfo",3,-1,-1),
  CM("GetDeviceInfo",1,0,-1),CM("RunControlPanel",2,-1,-1),
  CM("Initialize",3,-1,-1),CM("CreateEffect",4,3,-1),
  CM("EnumEffects",3,-1,-1),CM("GetEffectInfo",2,-1,-1),
  CM("GetForceFeedbackState",1,0,-1),CM("SendForceFeedbackCommand",1,-1,-1),
  CM("EnumCreatedEffectObjects",2,-1,-1),CM("Escape",1,-1,-1),
  CM("Poll",0,-1,-1),CM("SendDeviceData",4,-1,-1),
  CM("EnumEffectsInFile",4,-1,-1),CM("WriteEffectToFile",4,-1,-1),
  CM("BuildActionMap",3,-1,-1),CM("SetActionMap",3,-1,-1),
  CM("GetImageInfo",1,0,-1)}},
};
static uint32_t dinput_vtables[2];
static uint32_t dinput_new_iface(Cpu*c,int iface);

/* ---- phase 36 sustained injection + delivery proof (env-gated).
 * Combo keys "w+shift" (up to 4 per entry), second phase from
 * AC4_INJECT2_AFTER_SEQ=N overriding KEYS/CLICK/HOLD/REPEAT and adding
 * AC4_INJECT2_MOUSE="dx,dy;dx,dy" DirectInput mouse-look delta per
 * mouse poll during the hold window (lX/lY; button only if click set).
 * All unset = exact phase 12/14/31 behaviour. Delivery counters prove
 * what reached the guest buffers, sampled by ac4_watch36_input_dump. */
static long inj36_kb_polls, inj36_kb_down_polls, inj36_mouse_polls;
static long inj36_mouse_delta_polls, inj36_sum_dx, inj36_sum_dy;
static long inj36_windows, inj36_phase2_windows, inj36_seq_now;
static long inj38_pad_windows,inj38_pad_down_polls; /* phase38 pad A/B */
static unsigned bink38_opens,bink38_closes; /* tentative; defined at Bink */
static int bink38_attract_open;
static int inj38_state38_phase; /* 0 wait-menu 1 confirm 2 scene/phase2 3 done */
static int inj36_phase2_on;
void ac4_watch36_input_dump(const char*tag){
    if(!ac4_watch36_on()) return;
    uint64_t kb=0,ms=0,nz=0; ac4_input_stats(&kb,&ms,&nz);
    fprintf(stderr,"[watch36] input %s seq=%ld phase2=%d windows=%ld "
        "phase2_windows=%ld kb_polls=%ld kb_down_polls=%ld mouse_polls=%ld "
        "mouse_delta_polls=%ld sum_dx=%ld sum_dy=%ld input_state kb=%llu "
        "mouse=%llu nonzero=%llu pad_windows=%ld pad_btn_windows=%ld "
        "state38_phase=%d\n",tag,inj36_seq_now,inj36_phase2_on,
        inj36_windows,inj36_phase2_windows,inj36_kb_polls,
        inj36_kb_down_polls,inj36_mouse_polls,inj36_mouse_delta_polls,
        inj36_sum_dx,inj36_sum_dy,(unsigned long long)kb,
        (unsigned long long)ms,(unsigned long long)nz,
        inj38_pad_windows,inj38_pad_down_polls,inj38_state38_phase); }
static const struct{const char*n;uint8_t dik,vk,ext;} inj36_kt[]={
  {"enter",0x1c,0x0d,0},{"space",0x39,0x20,0},{"esc",0x01,0x1b,0},
  {"tab",0x0f,0x09,0},{"up",0xc8,0x26,1},{"down",0xd0,0x28,1},
  {"left",0xcb,0x25,1},{"right",0xcd,0x27,1},{"w",0x11,0x57,0},
  {"a",0x1e,0x41,0},{"s",0x1f,0x53,0},{"d",0x20,0x44,0},
  {"e",0x12,0x45,0},{"q",0x10,0x51,0},{"f",0x21,0x46,0},
  {"shift",0x2a,0x10,0},{"ctrl",0x1d,0x11,0},
  {"backspace",0x0e,0x08,0},{"none",0,0,0}};
static int inj36_parse_keys(const char*ks,uint8_t dik[64][4],
        uint8_t vk[64][4],uint8_t ext[64][4],int ncombo[64]){
    /* manual split on ',' then '+': nested strtok clobbers outer scan,
     * strtok_r is absent from the iOS shim headers */
    int n=0; char buf[1024]; snprintf(buf,sizeof buf,"%s",ks);
    char*t=buf;
    while(t&&*t&&n<64){
        char*comma=strchr(t,','); if(comma)*comma=0;
        int nc=0; char*u=t;
        while(u&&*u&&nc<4){
            char*plus=strchr(u,'+'); if(plus)*plus=0;
            int f=0;
            for(unsigned i=0;i<sizeof(inj36_kt)/sizeof(inj36_kt[0]);i++)
                if(!strcmp(u,inj36_kt[i].n)){
                    if(inj36_kt[i].dik){ dik[n][nc]=inj36_kt[i].dik;
                        vk[n][nc]=inj36_kt[i].vk; ext[n][nc]=inj36_kt[i].ext;
                        nc++; }
                    f=1; break; }
            if(!f) fprintf(stderr,"AC4 inject: unknown key '%s' ignored\n",u);
            u=plus?plus+1:NULL; }
        ncombo[n]=nc; n++;
        t=comma?comma+1:NULL; }
    return n; }
static int inj36_parse_pairs(const char*cl,int xs[64],int ys[64]){
    int n=0; char buf[1024]; snprintf(buf,sizeof buf,"%s",cl);
    for(char*t=strtok(buf,";");t&&n<64;t=strtok(NULL,";")){
        int x,y; if(sscanf(t,"%d,%d",&x,&y)==2){ xs[n]=x; ys[n]=y; n++; }
        else fprintf(stderr,"AC4 inject: bad pair '%s' ignored\n",t); }
    return n; }

static void dinput_dispatch(Cpu*c,int iface,int method){
    const ComIface*I=&dinput_ifaces[iface]; const ComMethod*M=&I->m[method];
    { static unsigned di_n[4][32]; unsigned dn=0;
      if(iface<4&&method<32) dn=++di_n[iface][method];
      if(dn<=4||dn%300==0)
        fprintf(stderr,"[dinput] %s::%s #%u this=0x%x args=%08x %08x %08x %08x\n",
        I->name,M->name,dn,arg(c,0),arg(c,1),arg(c,2),arg(c,3),arg(c,4)); }
    uint32_t ret=0;
    if(method==0){ if(gok(c,arg(c,2),4)) mem_w32(c,arg(c,2),arg(c,0));
        else ret=0x80004003u; }
    else if(method==1||method==2){ /* AddRef/Release: real refcount
        * (was constant 2; object fields +8 acquired +12 fmt size
        * +16 refcount +20 buffer size). Never freed: guest may
        * reuse after Release, heap slot is one 64B alloc. */
        N24(di_ref);
        uint32_t obj=arg(c,0);
        int32_t rc=gok(c,obj,20)?(int32_t)mem_r32(c,obj+16):1; /* phase146 */
        rc+=method==1?1:-1; if(rc<0)rc=0;
        if(gok(c,obj,20)) mem_w32(c,obj+16,(uint32_t)rc); /* phase146 */
        ret=(uint32_t)rc; }
    else if(iface==0&&method==3){ /* CreateDevice(guid,ppv,unk) */
        N24(di_device);
        uint32_t out=arg(c,2);
        uint32_t kind=gok(c,arg(c,1),4)?mem_r32(c,arg(c,1)):0;
        if(!gok(c,out,4)) ret=0x80004003u;
        else if(kind!=0x6f1d2b61u&&kind!=0x6f1d2b60u){
            /* Round24: unknown GUID (joystick etc) minted a fake
             * device EnumObjects then treated as a mouse. No such
             * device exists here: DIERR_DEVICENOTREG, *out=NULL. */
            N24(di_device_unknown); mem_w32(c,out,0);
            ret=0x80040154u; }
        else { uint32_t obj=dinput_new_iface(c,1);
            if(obj) mem_w32(c,obj+4,kind); /* SysKeyboard/SysMouse */
            mem_w32(c,out,obj);
            if(!obj) ret=0x8007000eu; }
    }
    else if(iface==0&&method==5){ /* GetDeviceStatus(guid) */
        uint32_t kind=gok(c,arg(c,1),4)?mem_r32(c,arg(c,1)):0;
        ret=(kind==0x6f1d2b61u||kind==0x6f1d2b60u)?0:0x80040154u; }
    else if(iface==0&&method==4){ /* EnumDevices(class,cb,ref,flags) */
        N24(di_enum);
        uint32_t cls=arg(c,1),cb=arg(c,2),ref=arg(c,3);
        if(!cb) ret=0x80004003u; else {
        uint32_t inst=ac4_heap_alloc(c,0x244,1);
        /* keyboard + mouse instances; class filter: 0 all,2 pointer,
         * 3 keyboard,4 gamectrl (none). DIDEVICEINSTANCE 0x244. */
        static const struct{uint32_t cls,guid_lo,devtype;const char*name;} devs[2]={
          {3,0x6f1d2b61u,0x13,"AC4 Keyboard"},{2,0x6f1d2b60u,0x12,"AC4 Mouse"}};
        for(int i=0;i<2&&inst;i++){
            if(cls&&cls!=1&&cls!=devs[i].cls) continue;
            memset(c->mem+inst,0,0x244); mem_w32(c,inst,0x244);
            static const uint8_t guid_tail[12]={0xa0,0xd5,0xcf,0x11,0xbf,0xc7,0x44,0x45,0x53,0x54,0,0};
            mem_w32(c,inst+4,devs[i].guid_lo); memcpy(c->mem+inst+8,guid_tail,12);
            mem_w32(c,inst+20,devs[i].guid_lo); memcpy(c->mem+inst+24,guid_tail,12);
            mem_w32(c,inst+36,devs[i].devtype);
            put_str(c,inst+40,devs[i].name,260);
            put_str(c,inst+300,devs[i].name,260);
            uint32_t save_esp=c->esp;
            ac4_push32(c,ref); ac4_push32(c,inst); ac4_push32(c,0xdead0004u);
            ac4_call(c,cb);
            c->esp=save_esp;
            if(!c->eax) break; /* DIENUM_STOP */
        } }
    }
    else if(iface==1&&method==4){ /* EnumObjects(callback,pvRef,flags) */
        uint32_t cb=arg(c,1),ref=arg(c,2),kind=gok(c,arg(c,0),8)?mem_r32(c,arg(c,0)+4):0 /* phase145 */;
        uint32_t inst=ac4_heap_alloc(c,0x208,1);
        /* GUID_Key / GUID_Button / GUID_X/Y/ZAxis (dinput.h) */
        static const uint8_t guid_key[16]={0x20,0x82,0x72,0x55,0x3c,0xd3,0xcf,0x11,0xbf,0xc7,0x44,0x45,0x53,0x54,0,0};
        static const uint8_t guid_btn[16]={0xf0,0x02,0x6d,0xa3,0xf3,0xc9,0xcf,0x11,0xbf,0xc7,0x44,0x45,0x53,0x54,0,0};
        int n=kind==0x6f1d2b61u?256:11; /* SysKeyboard */
        for(int i=0;i<n&&inst;i++){
            memset(c->mem+inst,0,0x208); mem_w32(c,inst,0x208);
            const uint8_t*g=guid_key; uint32_t ofs=(uint32_t)i; char nm[32];
            if(kind!=0x6f1d2b61u){ /* mouse: 3 axes + 8 buttons */
                if(i<3){ static const uint8_t ax[3][16]={
                    {0xe0,0x02,0x6d,0xa3,0xf3,0xc9,0xcf,0x11,0xbf,0xc7,0x44,0x45,0x53,0x54,0,0},
                    {0xe1,0x02,0x6d,0xa3,0xf3,0xc9,0xcf,0x11,0xbf,0xc7,0x44,0x45,0x53,0x54,0,0},
                    {0xe2,0x02,0x6d,0xa3,0xf3,0xc9,0xcf,0x11,0xbf,0xc7,0x44,0x45,0x53,0x54,0,0}};
                    g=ax[i]; ofs=(uint32_t)i*4; snprintf(nm,sizeof nm,"Axis %d",i);
                } else { g=guid_btn; ofs=12+(uint32_t)i-3;
                    snprintf(nm,sizeof nm,"Button %d",i-3); }
            } else snprintf(nm,sizeof nm,"Key %d",i);
            memcpy(c->mem+inst+4,g,16);
            mem_w32(c,inst+20,ofs);            /* dwOfs */
            mem_w32(c,inst+24,ofs<<8|0x80000000u); /* dwType-ish */
            put_str(c,inst+32,nm,260);         /* tszName */
            uint32_t save_esp=c->esp;
            ac4_push32(c,ref); ac4_push32(c,inst); ac4_push32(c,0xdead0002u);
            ac4_call(c,cb);
            c->esp=save_esp;
            if(!c->eax) break;                 /* DIENUM_STOP */
        }
    }
    else if(M->out_arg>=0&&M->out_iface>=0){
        uint32_t out=arg(c,1+M->out_arg);
        if(!gok(c,out,4)) ret=0x80004003u; /* phase161 */
        else { uint32_t obj=dinput_new_iface(c,M->out_iface);
            mem_w32(c,out,obj);
            if(!obj) /* ac4_metal_com_publish_ok */
                ret=0x8007000eu; }
    }
    else if(iface==1&&method==3){ /* GetCapabilities(DIDEVCAPS*) */
        N24(di_caps);
        uint32_t out=arg(c,1),kind=gok(c,arg(c,0),8)?mem_r32(c,arg(c,0)+4):0 /* phase145 */;
        uint32_t sz=gok(c,out,4)?mem_r32(c,out):0;
        if(!gok(c,out,44)||sz<44) ret=0x80070057u; /* DIERR_INVALIDPARAM */
        else { int kb=kind==0x6f1d2b61u;
            memset(c->mem+out,0,44); mem_w32(c,out,44);
            mem_w32(c,out+4,0x00000001u); /* DIDC_ATTACHED */
            mem_w32(c,out+8,kb?0x13u:0x12u); /* dwDevType */
            mem_w32(c,out+12,kb?0:3);    /* dwAxes */
            mem_w32(c,out+16,kb?256:8);  /* dwButtons */
            mem_w32(c,out+20,0);          /* dwPOVs */ }
    }
    else if(iface==1&&(method==5||method==6)){ /* Get/SetProperty */
        N24(di_prop);
        /* rguidProp is a small integer for DIPROP_* (RANGE=4,
         * DEADZONE=5, SATURATION=6, BUFFERSIZE=1, AXISMODE=2);
         * header DIPROPHEADER{dwSize,dwHeaderSize,dwObj,dwHow}.
         * Was DI_OK with the struct left as guest garbage. */
        uint32_t prop=arg(c,1),hdr=arg(c,2);
        if(prop>0xffffu||!gok(c,hdr,16)) ret=0x80070057u;
        else if(method==6){ /* SetProperty */
            if(prop==1&&gok(c,hdr,20)&&gok(c,arg(c,0),24)) /* phase145 */
                mem_w32(c,arg(c,0)+20,mem_r32(c,hdr+16));
        } else { uint32_t sz=mem_r32(c,hdr);
            if(sz>=24&&gok(c,hdr,24)){
                if(prop==4){ mem_w32(c,hdr+16,(uint32_t)-10000);
                             mem_w32(c,hdr+20,10000); }
                else if(prop==5) mem_w32(c,hdr+16,0);
                else if(prop==6) mem_w32(c,hdr+16,10000);
                else if(prop==1) mem_w32(c,hdr+16,
                                         gok(c,arg(c,0),24)?mem_r32(c,arg(c,0)+20):0); /* phase145 */
                else if(prop==2) mem_w32(c,hdr+16,0); /* DIPROPAXISMODE_REL */
                else ret=0x80004001u; /* DIERR_UNSUPPORTED */
            } else ret=0x80070057u; }
    }
    else if(iface==1&&(method==7||method==8)){ /* Acquire/Unacquire */
        N24(di_acquire);
        if(gok(c,arg(c,0),12)) mem_w32(c,arg(c,0)+8,method==7?1:0); /* phase145 */
        ret=method==7?0:0; /* DI_OK / DI_NOEFFECT both 0/1: keep 0 */
    }
    else if(iface==1&&method==11){ /* SetDataFormat(DIDATAFORMAT*) */
        uint32_t fmt=arg(c,1);
        if(!gok(c,fmt,20)) ret=0x80070057u;
        else if(gok(c,arg(c,0),16)) mem_w32(c,arg(c,0)+12,mem_r32(c,fmt+12)); /* dwDataSize, phase145 */
    }
    else if(iface==1&&method==14){ /* GetObjectInfo(inst,dwObj,dwHow) */
        uint32_t out=arg(c,1),kind=gok(c,arg(c,0),8)?mem_r32(c,arg(c,0)+4):0 /* phase145 */;
        uint32_t sz=gok(c,out,4)?mem_r32(c,out):0;
        uint32_t n=sz<0x208?sz:0x208; /* phase141: capped
         * memset span must fit guest, not just 32B head */
        if(!gok(c,out,32)||sz<32||!gok(c,out,n))
            ret=0x80070057u;
        else {
            memset(c->mem+out,0,n); mem_w32(c,out,sz);
            mem_w32(c,out+20,arg(c,2)); /* dwOfs echo */
            put_str(c,out+32,kind==0x6f1d2b61u?"Key":"Button",
                    (n>32?n-32:0)<260?(n>32?n-32:0):260); }
    }
    else if(iface==1&&method==15){ /* GetDeviceInfo(DIDEVICEINSTANCE*) */
        uint32_t out=arg(c,1),kind=gok(c,arg(c,0),8)?mem_r32(c,arg(c,0)+4):0 /* phase145 */;
        uint32_t sz=gok(c,out,4)?mem_r32(c,out):0;
        uint32_t n=sz<0x244?sz:0x244; /* phase141 */
        if(!gok(c,out,40)||sz<40||!gok(c,out,n))
            ret=0x80070057u;
        else { int kb=kind==0x6f1d2b61u;
            memset(c->mem+out,0,n); mem_w32(c,out,sz);
            static const uint8_t tail[12]={0xa0,0xd5,0xcf,0x11,0xbf,
                0xc7,0x44,0x45,0x53,0x54,0,0};
            mem_w32(c,out+4,kind); memcpy(c->mem+out+8,tail,12);
            mem_w32(c,out+20,kind); memcpy(c->mem+out+24,tail,12);
            mem_w32(c,out+36,kb?0x13u:0x12u);
            if(n>40) put_str(c,out+40,kb?"AC4 Keyboard":"AC4 Mouse",
                             (n-40)<260?(n-40):260); }
    }
    else if(iface==1&&method==25){ /* Poll: state always current;
        * DI_OK kept even unacquired (guarded poll path). */
        ret=0; }
    else if(iface==1&&method==10){ /* GetDeviceData: buffered
         * path unimplemented; report 0 events truthfully instead
         * of DI_OK with the count left as guest garbage. State
         * polling (GetDeviceState) is the proven path.
         * phase275: ac4_metal_di_data_count_ok inlined; the
         * required pdwInOut was silently skipped when it did
         * not fit guest memory, still DI_OK. Readable count
         * exact prior; NULL/unreadable DIERR_INVALIDPARAM. */
        if(gok(c,arg(c,3),4)) mem_w32(c,arg(c,3),0);
        else ret=0x80070057u;
    }
    else if(iface==1&&method==9){ /* GetDeviceState(cbData,lpvData) */
        N24(di_state);
        /* Census only: state still served unacquired (guarded
         * proven poll path), but the verdict now proves whether
         * the guest ever Acquires. */
        if(!gok(c,arg(c,0),12)||!mem_r32(c,arg(c,0)+8)) N24(di_state_unacquired); /* phase145 */
        uint32_t sz=arg(c,1),out=arg(c,2); if(sz>1024)sz=1024;
        if(gok(c,out,sz)) memset(c->mem+out,0,sz);
        /* Phase 29: fill from AC4Input bridge (touch/controller shapes).
         * Zero default state keeps host census identical; synthetic
         * injection below overlays on top for discovery runs. */
        if(gok(c,out,sz)){
            uint32_t kind0=gok(c,arg(c,0),8)?mem_r32(c,arg(c,0)+4):0 /* phase145 */;
            if(kind0==0x6f1d2b61u&&sz>=256)
                ac4_input_fill_keyboard(c->mem+out);
            else if(kind0==0x6f1d2b60u&&sz>=20)
                ac4_input_fill_mouse(c->mem+out);
        }
        /* Phase 12 synthetic press-start (discovery only, env-gated):
         * AC4_INJECT_AFTER_POLLS=N holds Enter (DIK_RETURN 0x1c) and
         * mouse button 0 for 60 keyboard polls starting at poll N, and
         * posts matching WM_KEYDOWN/UP + WM_LBUTTONDOWN/UP once. This
         * is how a real player's press would arrive; nothing is faked
         * in game state. Default off.
         * Phase 31 varied mode (only when any of these is set; unset =
         * exact phase-12/14 behaviour above): each repeat window cycles
         * to the next entry of AC4_INJECT_KEYS (comma names: enter,
         * space, esc, tab, up/down/left/right, w/a/s/d/e/q/f, shift,
         * ctrl, backspace, none), AC4_INJECT_CLICK ("x,y;x,y" list or
         * none), AC4_INJECT_PAD (comma XInput names a/b/x/y/start/
         * back/lb/rb/up/down/left/right/lthumb/rthumb, none, or 0x
         * mask; pad connects at first window, buttons only in-window),
         * AC4_INJECT_HOLD=polls (default 60). Varied mode also mirrors
         * key/button into input_state so GetAsyncKeyState agrees with
         * DirectInput/WM, and posts WM_MOUSEMOVE before the click. */
        static long inject_at=-2; static long kb_polls; static int inject_phase;
        static long inject_repeat=-1; static long inject_hold=60;
        static int inject_varied; static long inject_seq;
        static uint8_t inj_dik[64][4],inj_vk[64][4],inj_ext[64][4];
        static int inj_ncombo[64],inj_nkeys;
        static int inj_cx[64],inj_cy[64]; static int inj_nclick,inj_click_none;
        static uint16_t inj_pad[64]; static int inj_npad;
        static uint8_t cur_dik[4],cur_vk[4],cur_ext[4]; static int cur_ncombo;
        static int cur_cx,cur_cy,cur_dx,cur_dy;
        static uint16_t cur_pad;
        static long inj2_after=-1; static int inj2_done;
        static int inj_mdx[64],inj_mdy[64],inj_nmouse;
        if(inject_at==-2){ const char*e=getenv("AC4_INJECT_AFTER_POLLS");
            inject_at=e?atol(e):-1;
            const char*r=getenv("AC4_INJECT_REPEAT");
            inject_repeat=r?atol(r):0;
            const char*ks=getenv("AC4_INJECT_KEYS");
            const char*cl=getenv("AC4_INJECT_CLICK");
            const char*pd=getenv("AC4_INJECT_PAD");
            const char*hd=getenv("AC4_INJECT_HOLD");
            const char*a2=getenv("AC4_INJECT2_AFTER_SEQ");
            if(a2) inj2_after=atol(a2);
            inject_varied=(ks||cl||pd||hd||a2)?1:0;
            if(hd&&atol(hd)>0) inject_hold=atol(hd);
            if(ks) inj_nkeys=inj36_parse_keys(ks,inj_dik,inj_vk,inj_ext,
                                              inj_ncombo);
            if(!inj_nkeys){ inj_dik[0][0]=0x1c; inj_vk[0][0]=0x0d;
                inj_ncombo[0]=1; inj_nkeys=1; }
            if(cl&&!strcmp(cl,"none")) inj_click_none=1;
            else if(cl) inj_nclick=inj36_parse_pairs(cl,inj_cx,inj_cy);
            if(!inj_nclick&&!inj_click_none){
              inj_cx[0]=960; inj_cy[0]=540; inj_nclick=1; }
            static const struct{const char*n;uint16_t b;} pt[]={
              {"a",0x1000},{"b",0x2000},{"x",0x4000},{"y",0x8000},
              {"start",0x0010},{"back",0x0020},{"lb",0x0100},{"rb",0x0200},
              {"up",0x0001},{"down",0x0002},{"left",0x0004},{"right",0x0008},
              {"lthumb",0x0040},{"rthumb",0x0080},{"none",0}};
            if(pd){ char buf[1024]; snprintf(buf,sizeof buf,"%s",pd);
              for(char*t=strtok(buf,",");t&&inj_npad<64;t=strtok(NULL,",")){
                int f=0;
                if(t[0]=='0'&&(t[1]=='x'||t[1]=='X')){
                  inj_pad[inj_npad++]=(uint16_t)strtol(t,NULL,16); f=1; }
                else for(unsigned i=0;i<sizeof(pt)/sizeof(pt[0]);i++)
                  if(!strcmp(t,pt[i].n)){ inj_pad[inj_npad++]=pt[i].b; f=1; break; }
                if(!f) fprintf(stderr,"AC4 inject: unknown pad '%s' ignored\n",t); } }
            if(inject_varied) fprintf(stderr,
              "AC4 inject varied: keys=%d clicks=%d%s pad=%d hold=%ld inj2_after=%ld\n",
              inj_nkeys,inj_nclick,inj_click_none?"(none)":"",inj_npad,
              inject_hold,inj2_after); }
        if(inject_at>=0&&gok(c,out,sz)){
            uint32_t kind=gok(c,arg(c,0),8)?mem_r32(c,arg(c,0)+4):0 /* phase145 */;
            if(kind==0x6f1d2b61u&&sz>=256){ /* keyboard */
                kb_polls++; inj36_kb_polls=kb_polls;
                /* Phase 38 state-driven confirm (AC4_INJECT_STATE38=1,
                 * default OFF = exact poll-timed recipe). Confirm
                 * windows (enter/space only, never down/up: no menu
                 * selection divergence) start only when state says
                 * menu: DI46 signature streak>=150 presents, tex>=400,
                 * no attract movie open, video-manager done. Each
                 * later window re-gates on the same predicate (holds
                 * through attract/movie instead of firing blind).
                 * Phase2 input starts only on scene signature
                 * (DI>150 streak>=50), aligning A/B to scene state.
                 * Max 20 confirm windows, then stop (logged). */
                static int st38_on=-1,st38_menu_ready,st38_scene_ready;
                static uint16_t st38_pad2[64]; static int st38_pad2_n;
                static int st38_axes[4]; static int st38_pad2_set;
                /* Phase 41: optional per-window axes sequence
                 * AC4_INJECT2_PAD_AXES_SEQ="lx,ly,rx,ry;lx,ly,rx,ry;..."
                 * indexed by phase2 window (last entry repeats).
                 * Default unset = exact sustained-axes behaviour. */
                static int st38_axes_seq[64][4]; static int st38_axes_seq_n;
                if(st38_on<0){ const char*e=getenv("AC4_INJECT_STATE38");
                    st38_on=(e&&e[0]&&e[0]!='0')?1:0;
                    if(st38_on) fprintf(stderr,"[state38] enabled\n"); }
                if(st38_on){
                    Ac4State38 st; ac4_state38(&st);
                    uint32_t vm=gok(c,0x2ac0ba8u,4)?
                        mem_r32(c,0x2ac0ba8u):0;
                    unsigned vmidx=0,vmdone=0;
                    if(vm>=0x400000u&&gok(c,vm,0x44)){ /* phase146 */
                        vmidx=mem_r32(c,vm+0x1c); vmdone=c->mem[vm+0x23]; }
                    st38_menu_ready=st.present>0&&st.menu_streak>=150&&
                        st.tex>=400&&!bink38_attract_open&&vmdone==1;
                    st38_scene_ready=st.scene_streak>=50;
                    if(kb_polls%500==0) fprintf(stderr,"[state38] poll=%ld "
                        "present=%u last_di=%u menu_streak=%u "
                        "scene_streak=%u tex=%u vmidx=%u vmdone=%u "
                        "bink_opens=%u bink_closes=%u attract_open=%d "
                        "eye=%.3f,%.3f,%.3f eye_valid=%d phase=%d seq=%ld "
                        "menu_ready=%d scene_ready=%d\n",kb_polls,
                        st.present,st.last_di,st.menu_streak,
                        st.scene_streak,st.tex,vmidx,vmdone,bink38_opens,
                        bink38_closes,bink38_attract_open,st.eye[0],
                        st.eye[1],st.eye[2],st.eye_valid,
                        inj38_state38_phase,inject_seq,st38_menu_ready,
                        st38_scene_ready);
                    /* Phase 42 velocity/bound logging (AC4_TRACE_VEL42=1,
                     * default OFF = no log, no behaviour change). Eye
                     * velocity sampled every 5 presents in phase2 from
                     * state38; entity velocity is derived by the phase42
                     * analyzer from cam38 ent rows (not exposed here).
                     * bound_candidate: axes sustained nonzero while eye
                     * speed <0.002 units/present for >=20 samples
                     * (100 presents) -- a signature to test, not proof
                     * of geometry vs scripted bound. */
                    { static int vel42_on=-1; static unsigned vel42_p;
                      static float vel42_eye[3]; static int vel42_have;
                      static unsigned vel42_still;
                      if(vel42_on<0){ const char*e=getenv("AC4_TRACE_VEL42");
                          vel42_on=(e&&e[0]&&e[0]!='0')?1:0; }
                      if(vel42_on&&inj38_state38_phase==2&&st.eye_valid&&
                         st.present%5==0&&st.present!=vel42_p){
                          unsigned dp=vel42_have?st.present-vel42_p:0;
                          float dx=vel42_have?st.eye[0]-vel42_eye[0]:0;
                          float dy=vel42_have?st.eye[1]-vel42_eye[1]:0;
                          float dz=vel42_have?st.eye[2]-vel42_eye[2]:0;
                          float d2=dx*dx+dy*dy+dz*dz;
                          float lim=0.002f*(float)(dp?dp:1);
                          if((st38_axes[0]||st38_axes[1])&&dp&&
                             d2<lim*lim) vel42_still++;
                          else vel42_still=0;
                          fprintf(stderr,"[vel42] present=%u seq=%ld "
                              "axes=%d,%d,%d,%d eye=%.4f,%.4f,%.4f "
                              "deye=%.4f,%.4f,%.4f dp=%u dist2=%.6f "
                              "still=%u bound_candidate=%d\n",
                              st.present,inj36_seq_now,
                              st38_axes[0],st38_axes[1],st38_axes[2],
                              st38_axes[3],st.eye[0],st.eye[1],st.eye[2],
                              dx,dy,dz,dp,d2,vel42_still,
                              vel42_still>=20?1:0);
                          vel42_p=st.present;
                          memcpy(vel42_eye,st.eye,sizeof vel42_eye);
                          vel42_have=1; } }
                    if(inj38_state38_phase==0&&st38_menu_ready){
                        inj38_state38_phase=1; inject_at=kb_polls;
                        inject_phase=0;
                        fprintf(stderr,"[state38] MENU_READY poll=%ld "
                            "present=%u menu_streak=%u tex=%u eye=%.3f,"
                            "%.3f,%.3f confirm start\n",kb_polls,
                            st.present,st.menu_streak,st.tex,st.eye[0],
                            st.eye[1],st.eye[2]); }
                    else if(inj38_state38_phase==1&&st38_scene_ready&&
                            !inj2_done&&inject_phase==0){
                        inj38_state38_phase=2;
                        if(inj2_after>=0){ inject_seq=inj2_after;
                            inject_at=kb_polls+5; inject_phase=0; }
                        fprintf(stderr,"[state38] SCENE_READY poll=%ld "
                            "present=%u scene_streak=%u last_di=%u "
                            "phase2 trigger seq=%ld\n",kb_polls,
                            st.present,st.scene_streak,st.last_di,
                            inject_seq); }
                    else if(inj38_state38_phase==1&&inject_seq>=20&&
                            inject_phase==0&&!inj2_done){
                        inj38_state38_phase=3;
                        inject_at=kb_polls+100000000L;
                        fprintf(stderr,"[state38] CONFIRM_EXHAUSTED "
                            "poll=%ld present=%u seq=%ld no scene\n",
                            kb_polls,st.present,inject_seq); }
                    if(inj38_state38_phase==1&&inject_phase==0&&
                       inject_seq>0&&kb_polls>=inject_at&&
                       !st38_menu_ready&&!st38_scene_ready){
                        inject_at=kb_polls+350;
                        fprintf(stderr,"[state38] HOLD poll=%ld "
                            "present=%u menu_streak=%u attract_open=%d "
                            "seq=%ld window deferred\n",kb_polls,
                            st.present,st.menu_streak,
                            bink38_attract_open,inject_seq); }
                }
                if(kb_polls>=inject_at&&kb_polls<inject_at+inject_hold){
                    if(!inject_varied) c->mem[out+0x1c]=0x80; /* DIK_RETURN */
                    else if(inject_phase==1)
                        for(int q=0;q<cur_ncombo;q++)
                            c->mem[out+cur_dik[q]]=0x80;
                    if(inject_phase==1&&cur_ncombo>0) inj36_kb_down_polls++;
                    if(!inject_phase){ inject_phase=1;
                      if(!inject_varied){
                        fprintf(stderr,"AC4 inject: Enter+click down at kb poll %ld\n",kb_polls);
                        msg_post(FAKE_HWND,0x0100,0x0d,0x001c0001u); /* WM_KEYDOWN VK_RETURN */
                        msg_post(FAKE_HWND,0x0201,1,(540u<<16)|960u); /* WM_LBUTTONDOWN */
                      } else {
                        /* phase 36: sustained second phase switch */
                        if(inj2_after>=0&&!inj2_done&&inject_seq>=inj2_after){
                            inj2_done=1; inj36_phase2_on=1;
                            const char*ks2=getenv("AC4_INJECT2_KEYS");
                            const char*cl2=getenv("AC4_INJECT2_CLICK");
                            const char*hd2=getenv("AC4_INJECT2_HOLD");
                            const char*rp2=getenv("AC4_INJECT2_REPEAT");
                            const char*ms2=getenv("AC4_INJECT2_MOUSE");
                            if(ks2){ int n=inj36_parse_keys(ks2,inj_dik,
                                inj_vk,inj_ext,inj_ncombo);
                                if(n) inj_nkeys=n; }
                            if(cl2){ if(!strcmp(cl2,"none")){
                                    inj_click_none=1; inj_nclick=0; }
                                else { inj_click_none=0;
                                    inj_nclick=inj36_parse_pairs(cl2,
                                        inj_cx,inj_cy); } }
                            if(hd2&&atol(hd2)>0) inject_hold=atol(hd2);
                            if(rp2) inject_repeat=atol(rp2);
                            if(ms2) inj_nmouse=inj36_parse_pairs(ms2,
                                        inj_mdx,inj_mdy);
                            /* Phase 38 pad phase2: buttons + sustained
                             * stick axes (AC4_INJECT2_PAD/_PAD_AXES). */
                            { const char*pd2=getenv("AC4_INJECT2_PAD");
                              const char*ax2=getenv("AC4_INJECT2_PAD_AXES");
                              static const struct{const char*n;
                                  uint16_t b;} pt2[]={
                                {"a",0x1000},{"b",0x2000},{"x",0x4000},
                                {"y",0x8000},{"start",0x0010},
                                {"back",0x0020},{"lb",0x0100},{"rb",0x0200},
                                {"up",0x0001},{"down",0x0002},
                                {"left",0x0004},{"right",0x0008},
                                {"lthumb",0x0040},{"rthumb",0x0080},
                                {"none",0}};
                              if(pd2){ char buf[1024];
                                snprintf(buf,sizeof buf,"%s",pd2);
                                for(char*t=strtok(buf,",");
                                    t&&st38_pad2_n<64;t=strtok(NULL,",")){
                                  int f=0;
                                  if(t[0]=='0'&&(t[1]=='x'||t[1]=='X')){
                                    st38_pad2[st38_pad2_n++]=
                                      (uint16_t)strtol(t,NULL,16); f=1; }
                                  else for(unsigned i=0;
                                      i<sizeof(pt2)/sizeof(pt2[0]);i++)
                                    if(!strcmp(t,pt2[i].n)){
                                      st38_pad2[st38_pad2_n++]=pt2[i].b;
                                      f=1; break; }
                                  if(!f) fprintf(stderr,"AC4 inject: "
                                    "unknown pad2 '%s' ignored\n",t); } }
                              if(ax2) sscanf(ax2,"%d,%d,%d,%d",
                                  &st38_axes[0],&st38_axes[1],
                                  &st38_axes[2],&st38_axes[3]);
                              { const char*aq=getenv(
                                    "AC4_INJECT2_PAD_AXES_SEQ");
                                if(aq){ char buf[4096];
                                  snprintf(buf,sizeof buf,"%s",aq);
                                  for(char*t=strtok(buf,";");
                                      t&&st38_axes_seq_n<64;
                                      t=strtok(NULL,";")){
                                    int v[4]={0,0,0,0};
                                    if(sscanf(t,"%d,%d,%d,%d",&v[0],&v[1],
                                              &v[2],&v[3])>=2)
                                      memcpy(st38_axes_seq[
                                          st38_axes_seq_n++],v,sizeof v);
                                    else fprintf(stderr,"AC4 inject: "
                                      "bad axes_seq '%s' ignored\n",t); }
                                  if(st38_axes_seq_n) fprintf(stderr,
                                    "[state38] axes_seq windows=%d\n",
                                    st38_axes_seq_n); } }
                              st38_pad2_set=(pd2||ax2||st38_axes_seq_n)?1:0;
                              if(st38_pad2_set) fprintf(stderr,
                                "[state38] pad2 buttons=%d axes=%d,%d,"
                                "%d,%d\n",st38_pad2_n,st38_axes[0],
                                st38_axes[1],st38_axes[2],st38_axes[3]); }
                            fprintf(stderr,"[inject36] phase2 switch seq=%ld "
                              "kb poll %ld keys=%d hold=%ld repeat=%ld "
                              "click_none=%d mouse_pairs=%d\n",
                              inject_seq,kb_polls,inj_nkeys,inject_hold,
                              inject_repeat,inj_click_none,inj_nmouse); }
                        long idx=inj2_done?inject_seq-inj2_after:inject_seq;
                        int ki=(int)(idx%inj_nkeys);
                        cur_ncombo=inj_ncombo[ki];
                        for(int q=0;q<cur_ncombo;q++){
                            cur_dik[q]=inj_dik[ki][q];
                            cur_vk[q]=inj_vk[ki][q];
                            cur_ext[q]=inj_ext[ki][q];
                            c->mem[out+cur_dik[q]]=0x80; }
                        if(cur_ncombo>0) inj36_kb_down_polls++;
                        cur_cx=cur_cy=-1;
                        if(!inj_click_none&&inj_nclick>0){
                          int ci=(int)(idx%inj_nclick);
                          cur_cx=inj_cx[ci]; cur_cy=inj_cy[ci]; }
                        cur_dx=cur_dy=0;
                        if(inj_nmouse>0){ int mi=(int)(idx%inj_nmouse);
                            cur_dx=inj_mdx[mi]; cur_dy=inj_mdy[mi]; }
                        cur_pad=inj_npad?inj_pad[inject_seq%inj_npad]:0;
                        inj36_windows++; inj36_seq_now=inject_seq;
                        if(inj2_done) inj36_phase2_windows++;
                        fprintf(stderr,"AC4 inject varied #%ld down kb poll %ld "
                          "ncombo=%d dik0=0x%02x click=%d,%d pad=0x%04x "
                          "mouse_delta=%d,%d phase2=%d\n",
                          inject_seq,kb_polls,cur_ncombo,
                          cur_ncombo?cur_dik[0]:0,cur_cx,cur_cy,cur_pad,
                          cur_dx,cur_dy,inj2_done);
                        for(int q=0;q<cur_ncombo;q++){
                          ac4_input_set_key(cur_dik[q],1);
                          msg_post(FAKE_HWND,0x0100,cur_vk[q],
                            1u|((uint32_t)cur_dik[q]<<16)|
                            ((uint32_t)cur_ext[q]<<24)); }
                        if(cur_cx>=0){ ac4_input_set_mouse_button(0,1);
                          uint32_t pos=((uint32_t)cur_cy<<16)|(uint32_t)cur_cx;
                          msg_post(FAKE_HWND,0x0200,0,pos); /* WM_MOUSEMOVE */
                          msg_post(FAKE_HWND,0x0201,1,pos); }
                        if(inj2_done&&st38_pad2_set){
                          uint16_t pb=st38_pad2_n?
                            st38_pad2[(inject_seq-inj2_after)%
                                      st38_pad2_n]:0;
                          if(st38_axes_seq_n){
                            long wi=inject_seq-inj2_after;
                            int ai=wi<st38_axes_seq_n?(int)wi
                                                     :st38_axes_seq_n-1;
                            memcpy(st38_axes,st38_axes_seq[ai],
                                   sizeof st38_axes);
                            fprintf(stderr,"[state38] axes_seq win=%ld "
                              "axes=%d,%d,%d,%d\n",wi,st38_axes[0],
                              st38_axes[1],st38_axes[2],st38_axes[3]); }
                          ac4_input_set_pad_connected(1);
                          ac4_input_set_pad(pb,0,0,(int16_t)st38_axes[0],
                            (int16_t)st38_axes[1],(int16_t)st38_axes[2],
                            (int16_t)st38_axes[3]);
                          inj38_pad_windows++;
                          if(pb) inj38_pad_down_polls++; }
                        else if(inj_npad){ ac4_input_set_pad_connected(1);
                          ac4_input_set_pad(cur_pad,0,0,0,0,0,0); }
                      } }
                } else if(inject_phase==1&&kb_polls>=inject_at+inject_hold){
                    inject_phase=2;
                    if(!inject_varied){
                      fprintf(stderr,"AC4 inject: Enter+click up at kb poll %ld\n",kb_polls);
                      msg_post(FAKE_HWND,0x0101,0x0d,0xc01c0001u); /* WM_KEYUP */
                      msg_post(FAKE_HWND,0x0202,0,(540u<<16)|960u); /* WM_LBUTTONUP */
                    } else {
                      fprintf(stderr,"AC4 inject varied #%ld up kb poll %ld\n",
                        inject_seq,kb_polls);
                      for(int q=cur_ncombo-1;q>=0;q--){
                        ac4_input_set_key(cur_dik[q],0);
                        msg_post(FAKE_HWND,0x0101,cur_vk[q],
                          1u|((uint32_t)cur_dik[q]<<16)|
                          ((uint32_t)cur_ext[q]<<24)|0xc0000000u); }
                      if(cur_cx>=0){ ac4_input_set_mouse_button(0,0);
                        msg_post(FAKE_HWND,0x0202,0,
                          ((uint32_t)cur_cy<<16)|(uint32_t)cur_cx); }
                      if(inj2_done&&st38_pad2_set)
                        ac4_input_set_pad(0,0,0,(int16_t)st38_axes[0],
                          (int16_t)st38_axes[1],(int16_t)st38_axes[2],
                          (int16_t)st38_axes[3]); /* sticks sustained */
                      else if(inj_npad) ac4_input_set_pad(0,0,0,0,0,0,0);
                      inject_seq++; inj36_seq_now=inject_seq;
                    }
                    /* Phase 14: AC4_INJECT_REPEAT=N re-arms every N polls
                     * (press-start window timing unknown; discovery only). */
                    if(inject_repeat>0){ inject_at=kb_polls+inject_repeat; inject_phase=0; } }
            } else if(kind==0x6f1d2b60u&&sz>=20){ /* mouse DIMOUSESTATE */
                inj36_mouse_polls++;
                if(kb_polls>=inject_at&&kb_polls<inject_at+inject_hold){
                    if(!inject_varied||(inject_phase==1&&cur_cx>=0))
                        c->mem[out+12]=0x80; /* rgbButtons[0] */
                    /* phase 36 mouse-look: lX/lY delta each mouse poll */
                    if(inject_varied&&inject_phase==1&&(cur_dx||cur_dy)){
                        mem_w32(c,out,(uint32_t)cur_dx);
                        mem_w32(c,out+4,(uint32_t)cur_dy);
                        inj36_mouse_delta_polls++;
                        inj36_sum_dx+=cur_dx; inj36_sum_dy+=cur_dy; }
                }
            }
        }
    }
    else if(M->out_arg>=0){
        uint32_t out=arg(c,1+M->out_arg);
        uint32_t sz=gok(c,out,4)?mem_r32(c,out):0;
        if(sz<4||sz>1024) sz=64;
        if(gok(c,out,sz)){ memset(c->mem+out,0,sz); mem_w32(c,out,sz); }
    }
    ret_s(c,ret,1+M->nargs);
}
#define DSTUB(i,m) static void dstub_##i##_##m(Cpu*c){ dinput_dispatch(c,i,m); }
DSTUB(0,0) DSTUB(0,1) DSTUB(0,2) DSTUB(0,3) DSTUB(0,4) DSTUB(0,5)
DSTUB(0,6) DSTUB(0,7) DSTUB(0,8) DSTUB(0,9) DSTUB(0,10)
DSTUB(1,0) DSTUB(1,1) DSTUB(1,2) DSTUB(1,3) DSTUB(1,4) DSTUB(1,5)
DSTUB(1,6) DSTUB(1,7) DSTUB(1,8) DSTUB(1,9) DSTUB(1,10) DSTUB(1,11)
DSTUB(1,12) DSTUB(1,13) DSTUB(1,14) DSTUB(1,15) DSTUB(1,16) DSTUB(1,17)
DSTUB(1,18) DSTUB(1,19) DSTUB(1,20) DSTUB(1,21) DSTUB(1,22) DSTUB(1,23)
DSTUB(1,24) DSTUB(1,25) DSTUB(1,26) DSTUB(1,27) DSTUB(1,28) DSTUB(1,29)
DSTUB(1,30) DSTUB(1,31)
static Ac4Fn dinput_stubs[2][32]={
 {dstub_0_0,dstub_0_1,dstub_0_2,dstub_0_3,dstub_0_4,dstub_0_5,
  dstub_0_6,dstub_0_7,dstub_0_8,dstub_0_9,dstub_0_10},
 {dstub_1_0,dstub_1_1,dstub_1_2,dstub_1_3,dstub_1_4,dstub_1_5,
  dstub_1_6,dstub_1_7,dstub_1_8,dstub_1_9,dstub_1_10,dstub_1_11,
  dstub_1_12,dstub_1_13,dstub_1_14,dstub_1_15,dstub_1_16,dstub_1_17,
  dstub_1_18,dstub_1_19,dstub_1_20,dstub_1_21,dstub_1_22,dstub_1_23,
  dstub_1_24,dstub_1_25,dstub_1_26,dstub_1_27,dstub_1_28,dstub_1_29,
  dstub_1_30,dstub_1_31},
};
static uint32_t dinput_new_iface(Cpu*c,int iface){
    if(!dinput_vtables[iface]){
        dinput_vtables[iface]=ac4_heap_alloc(c,32*4,1);
        if(!dinput_vtables[iface]) return 0; /* phase155 */
        for(int m=0;m<dinput_ifaces[iface].n;m++){
            uint32_t va=0x7e300000u+(uint32_t)iface*0x1000u+4u*(uint32_t)m;
            mem_w32(c,dinput_vtables[iface]+4u*(uint32_t)m,va);
            ac4_register_fn_dynamic(va,dinput_stubs[iface][m]);
        }
    }
    uint32_t obj=ac4_heap_alloc(c,64,1);
    if(obj){ mem_w32(c,obj,dinput_vtables[iface]);
             mem_w32(c,obj+16,1); /* refcount */ }
    fprintf(stderr,"[dinput] new %s at 0x%x\n",dinput_ifaces[iface].name,obj);
    return obj;
}
uint32_t ac4_dinput_new(Cpu*c){ return dinput_new_iface(c,0); }
static int guid_eq(Cpu*c,uint32_t a,const uint8_t*g){
    return gok(c,a,16)&&memcmp(c->mem+a,g,16)==0; }
static void log_guid(Cpu*c,const char*what,uint32_t a){
    if(gok(c,a,16)) fprintf(stderr,"AC4 CoCreateInstance %s {%08x-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}\n",
        what,mem_r32(c,a),mem_r16(c,a+4),mem_r16(c,a+6),
        c->mem[a+8],c->mem[a+9],c->mem[a+10],c->mem[a+11],
        c->mem[a+12],c->mem[a+13],c->mem[a+14],c->mem[a+15]);
}
void ac4_boot_CoCreateInstance(Cpu*c){
    { static unsigned cc_n; unsigned k=__atomic_add_fetch(&cc_n,1,__ATOMIC_RELAXED);
      if(k<=6||k%50==0){ log_guid(c,"clsid",arg(c,0)); log_guid(c,"iid",arg(c,3)); } }
    static const uint8_t mm_enum[]={0x95,0x03,0xde,0xbc,0x2f,0xe5,0x7c,0x46,
                                    0x8e,0x3d,0xc4,0x57,0x92,0x91,0x69,0x2e};
    static const uint8_t xaudio2[]={0x85,0x86,0x50,0x5a,0x54,0xa2,0xba,0x4f,
                                   0x9b,0x82,0x9a,0x24,0xb0,0x03,0x06,0xaf};
    int iface=-1;
    if(guid_eq(c,arg(c,0),mm_enum)) iface=0;
    else if(guid_eq(c,arg(c,0),xaudio2)) iface=3;
    if(iface<0){ if(gok(c,arg(c,4),4)) mem_w32(c,arg(c,4),0);
        ret_s(c,0x80004002u,5); return; } /* E_NOINTERFACE, honest */
    if(!gok(c,arg(c,4),4)){ ret_s(c,0x80004003u,5); return; }
    { uint32_t obj=audio_new(c,iface); /* phase161 */
      mem_w32(c,arg(c,4),obj);
      ret_s(c,obj?0:0x8007000eu,5); /* ac4_metal_com_publish_ok */ } }
void ac4_boot_OLEAUT32_Ordinal2(Cpu*c){ /* SysAllocString */
    char s[512]; gwstr(c,arg(c,0),s,sizeof s);
    uint32_t len=(uint32_t)strlen(s);
    uint32_t p=ac4_heap_alloc(c,4+(len+1)*2,1);
    if(p){ mem_w32(c,p,len*2); put_wstr(c,p+4,s,len+1); ret_s(c,p+4,1); return; }
    ret_s(c,0,1); }
void ac4_boot_OLEAUT32_Ordinal6(Cpu*c){ /* SysFreeString */
    /* phase195: ac4_metal_free_bstr_ok inlined; was a
     * no-op leaking every BSTR block. NULL legal,
     * heap magic validation makes garbage safe. */
    if(arg(c,0)>=4) ac4_heap_free(c,arg(c,0)-4);
    ret_s(c,0,1); }
void ac4_boot_OLEAUT32_Ordinal8(Cpu*c){ /* SysAllocStringLen */
    /* phase140: len*2+6 must fit guest in 64-bit and
     * source span checked; wrap lengths return NULL. */
    uint32_t len=arg(c,1);
    if((uint64_t)len*2+6>c->mem_size||
       (arg(c,0)&&!gok(c,arg(c,0),2ull*len))){
        ret_s(c,0,2); return; }
    uint32_t p=ac4_heap_alloc(c,4+(len+1)*2,1);
    if(p){ mem_w32(c,p,len*2);
        if(arg(c,0)) memcpy(c->mem+p+4,c->mem+arg(c,0),len*2);
        ret_s(c,p+4,2); return; }
    ret_s(c,0,2); }
void ac4_boot_OLEAUT32_Ordinal9(Cpu*c){ /* SysReAllocStringLen */
    /* phase194: was TRUE doing nothing, leaving *pbstr
     * NULL/short while guest believed cch chars fit
     * (ac4_metal_realloc_bstr_ok inlined). Really
     * allocate+copy+publish, free old after the copy
     * (psz may alias *pbstr); failure FALSE, *pbstr
     * unchanged. */
    uint32_t out=arg(c,0),src=arg(c,1),len=arg(c,2);
    if(!gok(c,out,4)||(src&&len&&!gok(c,src,2ull*len))||
       (uint64_t)len*2+6>c->mem_size){ ret_s(c,0,3); return; }
    uint32_t old=mem_r32(c,out);
    uint32_t p=ac4_heap_alloc(c,4+(len+1)*2,1);
    if(!p){ ret_s(c,0,3); return; }
    mem_w32(c,p,len*2);
    if(src&&len) memcpy(c->mem+p+4,c->mem+src,len*2);
    mem_w32(c,out,p+4);
    if(old>=4) ac4_heap_free(c,old-4);
    ret_s(c,1,3); }

/* ---- traced Direct3D9 COM (phase 7): generic fake COM cleaned
 * 8 args for every method. Correct per-method stdcall cleanup;
 * adapter enumeration plausible, device/resource are traced stubs
 * (no rendering claimed; D3D11/Metal is the real path). ---- */
static const ComIface d3d9_ifaces[]={
 {"IDirect3D9",17,(const ComMethod[]){IUNK,
  CM("RegisterSoftwareDevice",1,-1,-1),CM("GetAdapterCount",0,-1,-1),
  CM("GetAdapterIdentifier",3,2,-1),CM("GetAdapterModeCount",2,-1,-1),
  CM("EnumAdapterModes",4,3,-1),CM("GetAdapterDisplayMode",2,1,-1),
  CM("CheckDeviceType",5,-1,-1),CM("CheckDeviceFormat",6,-1,-1),
  CM("CheckDeviceMultiSampleType",6,5,-1),CM("CheckDepthStencilMatch",5,-1,-1),
  CM("CheckDeviceFormatConversion",4,-1,-1),CM("GetDeviceCaps",3,2,-1),
  CM("GetAdapterMonitor",1,-1,-1),CM("CreateDevice",6,5,1)}},
 {"IDirect3DDevice9",119,(const ComMethod[]){IUNK,
  CM("TestCooperativeLevel",0,-1,-1),CM("GetAvailableTextureMem",0,-1,-1),CM("EvictManagedResources",0,-1,-1),CM("GetDirect3D",1,-1,-1),
  CM("GetDeviceCaps",1,-1,-1),CM("GetDisplayMode",2,-1,-1),CM("GetCreationParameters",1,-1,-1),CM("SetCursorProperties",4,-1,-1),
  CM("SetCursorPosition",3,-1,-1),CM("ShowCursor",1,-1,-1),CM("CreateAdditionalSwapChain",2,-1,-1),CM("GetSwapChain",2,-1,-1),
  CM("GetNumberOfSwapChains",0,-1,-1),CM("Reset",1,-1,-1),CM("Present",5,-1,-1),CM("GetBackBuffer",4,-1,-1),
  CM("GetRasterStatus",2,-1,-1),CM("SetDialogBoxMode",1,-1,-1),CM("SetGammaRamp",3,-1,-1),CM("GetGammaRamp",2,-1,-1),
  CM("CreateTexture",9,-1,-1),CM("CreateVolumeTexture",10,-1,-1),CM("CreateCubeTexture",8,-1,-1),CM("CreateVertexBuffer",6,-1,-1),
  CM("CreateIndexBuffer",6,-1,-1),CM("CreateRenderTarget",8,-1,-1),CM("CreateDepthStencilSurface",8,-1,-1),CM("UpdateSurface",2,-1,-1),
  CM("UpdateTexture",2,-1,-1),CM("GetRenderTargetData",2,-1,-1),CM("GetFrontBufferData",2,-1,-1),CM("StretchRect",5,-1,-1),
  CM("ColorFill",3,-1,-1),CM("CreateOffscreenPlainSurface",6,-1,-1),CM("SetRenderTarget",2,-1,-1),CM("GetRenderTarget",2,-1,-1),
  CM("SetDepthStencilSurface",1,-1,-1),CM("GetDepthStencilSurface",1,-1,-1),CM("BeginScene",0,-1,-1),CM("EndScene",0,-1,-1),
  CM("Clear",6,-1,-1),CM("SetTransform",2,-1,-1),CM("GetTransform",2,-1,-1),CM("MultiplyTransform",2,-1,-1),
  CM("SetViewport",1,-1,-1),CM("GetViewport",1,-1,-1),CM("SetMaterial",1,-1,-1),CM("GetMaterial",1,-1,-1),
  CM("SetLight",2,-1,-1),CM("GetLight",2,-1,-1),CM("LightEnable",2,-1,-1),CM("GetLightEnable",2,-1,-1),
  CM("SetClipPlane",2,-1,-1),CM("GetClipPlane",2,-1,-1),CM("SetRenderState",2,-1,-1),CM("GetRenderState",2,-1,-1),
  CM("CreateStateBlock",2,-1,-1),CM("BeginStateBlock",0,-1,-1),CM("EndStateBlock",1,-1,-1),CM("SetClipStatus",1,-1,-1),
  CM("GetClipStatus",1,-1,-1),CM("GetTexture",2,-1,-1),CM("SetTexture",2,-1,-1),CM("GetTextureStageState",3,-1,-1),
  CM("SetTextureStageState",3,-1,-1),CM("GetSamplerState",3,-1,-1),CM("SetSamplerState",3,-1,-1),CM("ValidateDevice",1,-1,-1),
  CM("SetPaletteEntries",2,-1,-1),CM("GetPaletteEntries",2,-1,-1),CM("SetCurrentTexturePalette",1,-1,-1),CM("GetCurrentTexturePalette",1,-1,-1),
  CM("SetScissorRect",1,-1,-1),CM("GetScissorRect",1,-1,-1),CM("SetSoftwareVertexProcessing",1,-1,-1),CM("GetSoftwareVertexProcessing",0,-1,-1),
  CM("SetNPatchMode",1,-1,-1),CM("GetNPatchMode",0,-1,-1),CM("DrawPrimitive",3,-1,-1),CM("DrawIndexedPrimitive",6,-1,-1),
  CM("DrawPrimitiveUP",4,-1,-1),CM("DrawIndexedPrimitiveUP",8,-1,-1),CM("ProcessVertices",5,-1,-1),CM("CreateVertexDeclaration",2,-1,-1),
  CM("SetVertexDeclaration",1,-1,-1),CM("GetVertexDeclaration",1,-1,-1),CM("SetFVF",1,-1,-1),CM("GetFVF",1,-1,-1),
  CM("CreateVertexShader",2,-1,-1),CM("SetVertexShader",1,-1,-1),CM("GetVertexShader",1,-1,-1),CM("SetVertexShaderConstantF",3,-1,-1),
  CM("GetVertexShaderConstantF",3,-1,-1),CM("SetVertexShaderConstantI",3,-1,-1),CM("GetVertexShaderConstantI",3,-1,-1),CM("SetVertexShaderConstantB",3,-1,-1),
  CM("GetVertexShaderConstantB",3,-1,-1),CM("SetStreamSource",4,-1,-1),CM("GetStreamSource",4,-1,-1),CM("SetStreamSourceFreq",2,-1,-1),
  CM("GetStreamSourceFreq",2,-1,-1),CM("SetIndices",1,-1,-1),CM("GetIndices",1,-1,-1),CM("CreatePixelShader",2,-1,-1),
  CM("SetPixelShader",1,-1,-1),CM("GetPixelShader",1,-1,-1),CM("SetPixelShaderConstantF",3,-1,-1),CM("GetPixelShaderConstantF",3,-1,-1),
  CM("SetPixelShaderConstantI",3,-1,-1),CM("GetPixelShaderConstantI",3,-1,-1),CM("SetPixelShaderConstantB",3,-1,-1),CM("GetPixelShaderConstantB",3,-1,-1),
  CM("DrawRectPatch",3,-1,-1),CM("DrawTriPatch",3,-1,-1),CM("DeletePatch",1,-1,-1),CM("CreateQuery",2,-1,-1),
 }},
 {"IDirect3DSurface9",17,(const ComMethod[]){IUNK,
  CM("GetDevice",1,0,1),CM("SetPrivateData",4,-1,-1),CM("GetPrivateData",3,-1,-1),
  CM("FreePrivateData",1,-1,-1),CM("SetPriority",1,-1,-1),CM("GetPriority",0,-1,-1),
  CM("PreLoad",0,-1,-1),CM("GetType",0,-1,-1),CM("GetContainer",2,1,-1),
  CM("GetDesc",1,0,-1),CM("LockRect",3,0,-1),CM("UnlockRect",0,-1,-1),
  CM("GetDC",1,0,-1),CM("ReleaseDC",1,-1,-1)}},
};
#define ND3D9_IFACE 3
static uint32_t d3d9_vtables[ND3D9_IFACE];
static uint32_t d3d9_new(Cpu*c,int iface);
static void d3d9_dispatch(Cpu*c,int iface,int method){
    const ComIface*I=&d3d9_ifaces[iface]; const ComMethod*M=&I->m[method];
    fprintf(stderr,"[d3d9] %s::%s this=0x%x args=%08x %08x %08x %08x\n",
        I->name,M->name,arg(c,0),arg(c,1),arg(c,2),arg(c,3),arg(c,4));
    uint32_t ret=0;
    if(method==0){ /* phase161 */
        if(gok(c,arg(c,2),4)) mem_w32(c,arg(c,2),arg(c,0));
        else ret=0x80004003u; }
    else if(method==1||method==2) ret=2;
    else if(iface==0&&method==4) ret=1;              /* adapter count */
    else if(iface==0&&method==6) ret=1;              /* mode count */
    else if(iface==0&&(method==7||method==8)){       /* mode/displaymode */
        uint32_t out=arg(c,1+M->out_arg);
        if(gok(c,out,24)){ memset(c->mem+out,0,24);
            mem_w32(c,out,ac4_display_w()); mem_w32(c,out+4,ac4_display_h());
            mem_w32(c,out+8,60); mem_w32(c,out+12,22); } }
    else if(M->out_iface>=0){
        uint32_t out=arg(c,1+M->out_arg);
        if(!gok(c,out,4)) ret=0x80004003u; /* phase161 */
        else { uint32_t obj=d3d9_new(c,M->out_iface);
            mem_w32(c,out,obj);
            if(!obj) /* ac4_metal_com_publish_ok */
                ret=0x8007000eu; } }
    else if(M->out_arg>=0){
        uint32_t out=arg(c,1+M->out_arg);
        if(gok(c,out,64)) memset(c->mem+out,0,64); }
    ret_s(c,ret,1+M->nargs);
}
static void d9stub_0_0(Cpu*c){ d3d9_dispatch(c,0,0); }
static void d9stub_0_1(Cpu*c){ d3d9_dispatch(c,0,1); }
static void d9stub_0_2(Cpu*c){ d3d9_dispatch(c,0,2); }
static void d9stub_0_3(Cpu*c){ d3d9_dispatch(c,0,3); }
static void d9stub_0_4(Cpu*c){ d3d9_dispatch(c,0,4); }
static void d9stub_0_5(Cpu*c){ d3d9_dispatch(c,0,5); }
static void d9stub_0_6(Cpu*c){ d3d9_dispatch(c,0,6); }
static void d9stub_0_7(Cpu*c){ d3d9_dispatch(c,0,7); }
static void d9stub_0_8(Cpu*c){ d3d9_dispatch(c,0,8); }
static void d9stub_0_9(Cpu*c){ d3d9_dispatch(c,0,9); }
static void d9stub_0_10(Cpu*c){ d3d9_dispatch(c,0,10); }
static void d9stub_0_11(Cpu*c){ d3d9_dispatch(c,0,11); }
static void d9stub_0_12(Cpu*c){ d3d9_dispatch(c,0,12); }
static void d9stub_0_13(Cpu*c){ d3d9_dispatch(c,0,13); }
static void d9stub_0_14(Cpu*c){ d3d9_dispatch(c,0,14); }
static void d9stub_0_15(Cpu*c){ d3d9_dispatch(c,0,15); }
static void d9stub_0_16(Cpu*c){ d3d9_dispatch(c,0,16); }
static void d9stub_1_0(Cpu*c){ d3d9_dispatch(c,1,0); }
static void d9stub_1_1(Cpu*c){ d3d9_dispatch(c,1,1); }
static void d9stub_1_2(Cpu*c){ d3d9_dispatch(c,1,2); }
static void d9stub_1_3(Cpu*c){ d3d9_dispatch(c,1,3); }
static void d9stub_1_4(Cpu*c){ d3d9_dispatch(c,1,4); }
static void d9stub_1_5(Cpu*c){ d3d9_dispatch(c,1,5); }
static void d9stub_1_6(Cpu*c){ d3d9_dispatch(c,1,6); }
static void d9stub_1_7(Cpu*c){ d3d9_dispatch(c,1,7); }
static void d9stub_1_8(Cpu*c){ d3d9_dispatch(c,1,8); }
static void d9stub_1_9(Cpu*c){ d3d9_dispatch(c,1,9); }
static void d9stub_1_10(Cpu*c){ d3d9_dispatch(c,1,10); }
static void d9stub_1_11(Cpu*c){ d3d9_dispatch(c,1,11); }
static void d9stub_1_12(Cpu*c){ d3d9_dispatch(c,1,12); }
static void d9stub_1_13(Cpu*c){ d3d9_dispatch(c,1,13); }
static void d9stub_1_14(Cpu*c){ d3d9_dispatch(c,1,14); }
static void d9stub_1_15(Cpu*c){ d3d9_dispatch(c,1,15); }
static void d9stub_1_16(Cpu*c){ d3d9_dispatch(c,1,16); }
static void d9stub_1_17(Cpu*c){ d3d9_dispatch(c,1,17); }
static void d9stub_1_18(Cpu*c){ d3d9_dispatch(c,1,18); }
static void d9stub_1_19(Cpu*c){ d3d9_dispatch(c,1,19); }
static void d9stub_1_20(Cpu*c){ d3d9_dispatch(c,1,20); }
static void d9stub_1_21(Cpu*c){ d3d9_dispatch(c,1,21); }
static void d9stub_1_22(Cpu*c){ d3d9_dispatch(c,1,22); }
static void d9stub_1_23(Cpu*c){ d3d9_dispatch(c,1,23); }
static void d9stub_1_24(Cpu*c){ d3d9_dispatch(c,1,24); }
static void d9stub_1_25(Cpu*c){ d3d9_dispatch(c,1,25); }
static void d9stub_1_26(Cpu*c){ d3d9_dispatch(c,1,26); }
static void d9stub_1_27(Cpu*c){ d3d9_dispatch(c,1,27); }
static void d9stub_1_28(Cpu*c){ d3d9_dispatch(c,1,28); }
static void d9stub_1_29(Cpu*c){ d3d9_dispatch(c,1,29); }
static void d9stub_1_30(Cpu*c){ d3d9_dispatch(c,1,30); }
static void d9stub_1_31(Cpu*c){ d3d9_dispatch(c,1,31); }
static void d9stub_1_32(Cpu*c){ d3d9_dispatch(c,1,32); }
static void d9stub_1_33(Cpu*c){ d3d9_dispatch(c,1,33); }
static void d9stub_1_34(Cpu*c){ d3d9_dispatch(c,1,34); }
static void d9stub_1_35(Cpu*c){ d3d9_dispatch(c,1,35); }
static void d9stub_1_36(Cpu*c){ d3d9_dispatch(c,1,36); }
static void d9stub_1_37(Cpu*c){ d3d9_dispatch(c,1,37); }
static void d9stub_1_38(Cpu*c){ d3d9_dispatch(c,1,38); }
static void d9stub_1_39(Cpu*c){ d3d9_dispatch(c,1,39); }
static void d9stub_1_40(Cpu*c){ d3d9_dispatch(c,1,40); }
static void d9stub_1_41(Cpu*c){ d3d9_dispatch(c,1,41); }
static void d9stub_1_42(Cpu*c){ d3d9_dispatch(c,1,42); }
static void d9stub_1_43(Cpu*c){ d3d9_dispatch(c,1,43); }
static void d9stub_1_44(Cpu*c){ d3d9_dispatch(c,1,44); }
static void d9stub_1_45(Cpu*c){ d3d9_dispatch(c,1,45); }
static void d9stub_1_46(Cpu*c){ d3d9_dispatch(c,1,46); }
static void d9stub_1_47(Cpu*c){ d3d9_dispatch(c,1,47); }
static void d9stub_1_48(Cpu*c){ d3d9_dispatch(c,1,48); }
static void d9stub_1_49(Cpu*c){ d3d9_dispatch(c,1,49); }
static void d9stub_1_50(Cpu*c){ d3d9_dispatch(c,1,50); }
static void d9stub_1_51(Cpu*c){ d3d9_dispatch(c,1,51); }
static void d9stub_1_52(Cpu*c){ d3d9_dispatch(c,1,52); }
static void d9stub_1_53(Cpu*c){ d3d9_dispatch(c,1,53); }
static void d9stub_1_54(Cpu*c){ d3d9_dispatch(c,1,54); }
static void d9stub_1_55(Cpu*c){ d3d9_dispatch(c,1,55); }
static void d9stub_1_56(Cpu*c){ d3d9_dispatch(c,1,56); }
static void d9stub_1_57(Cpu*c){ d3d9_dispatch(c,1,57); }
static void d9stub_1_58(Cpu*c){ d3d9_dispatch(c,1,58); }
static void d9stub_1_59(Cpu*c){ d3d9_dispatch(c,1,59); }
static void d9stub_1_60(Cpu*c){ d3d9_dispatch(c,1,60); }
static void d9stub_1_61(Cpu*c){ d3d9_dispatch(c,1,61); }
static void d9stub_1_62(Cpu*c){ d3d9_dispatch(c,1,62); }
static void d9stub_1_63(Cpu*c){ d3d9_dispatch(c,1,63); }
static void d9stub_1_64(Cpu*c){ d3d9_dispatch(c,1,64); }
static void d9stub_1_65(Cpu*c){ d3d9_dispatch(c,1,65); }
static void d9stub_1_66(Cpu*c){ d3d9_dispatch(c,1,66); }
static void d9stub_1_67(Cpu*c){ d3d9_dispatch(c,1,67); }
static void d9stub_1_68(Cpu*c){ d3d9_dispatch(c,1,68); }
static void d9stub_1_69(Cpu*c){ d3d9_dispatch(c,1,69); }
static void d9stub_1_70(Cpu*c){ d3d9_dispatch(c,1,70); }
static void d9stub_1_71(Cpu*c){ d3d9_dispatch(c,1,71); }
static void d9stub_1_72(Cpu*c){ d3d9_dispatch(c,1,72); }
static void d9stub_1_73(Cpu*c){ d3d9_dispatch(c,1,73); }
static void d9stub_1_74(Cpu*c){ d3d9_dispatch(c,1,74); }
static void d9stub_1_75(Cpu*c){ d3d9_dispatch(c,1,75); }
static void d9stub_1_76(Cpu*c){ d3d9_dispatch(c,1,76); }
static void d9stub_1_77(Cpu*c){ d3d9_dispatch(c,1,77); }
static void d9stub_1_78(Cpu*c){ d3d9_dispatch(c,1,78); }
static void d9stub_1_79(Cpu*c){ d3d9_dispatch(c,1,79); }
static void d9stub_1_80(Cpu*c){ d3d9_dispatch(c,1,80); }
static void d9stub_1_81(Cpu*c){ d3d9_dispatch(c,1,81); }
static void d9stub_1_82(Cpu*c){ d3d9_dispatch(c,1,82); }
static void d9stub_1_83(Cpu*c){ d3d9_dispatch(c,1,83); }
static void d9stub_1_84(Cpu*c){ d3d9_dispatch(c,1,84); }
static void d9stub_1_85(Cpu*c){ d3d9_dispatch(c,1,85); }
static void d9stub_1_86(Cpu*c){ d3d9_dispatch(c,1,86); }
static void d9stub_1_87(Cpu*c){ d3d9_dispatch(c,1,87); }
static void d9stub_1_88(Cpu*c){ d3d9_dispatch(c,1,88); }
static void d9stub_1_89(Cpu*c){ d3d9_dispatch(c,1,89); }
static void d9stub_1_90(Cpu*c){ d3d9_dispatch(c,1,90); }
static void d9stub_1_91(Cpu*c){ d3d9_dispatch(c,1,91); }
static void d9stub_1_92(Cpu*c){ d3d9_dispatch(c,1,92); }
static void d9stub_1_93(Cpu*c){ d3d9_dispatch(c,1,93); }
static void d9stub_1_94(Cpu*c){ d3d9_dispatch(c,1,94); }
static void d9stub_1_95(Cpu*c){ d3d9_dispatch(c,1,95); }
static void d9stub_1_96(Cpu*c){ d3d9_dispatch(c,1,96); }
static void d9stub_1_97(Cpu*c){ d3d9_dispatch(c,1,97); }
static void d9stub_1_98(Cpu*c){ d3d9_dispatch(c,1,98); }
static void d9stub_1_99(Cpu*c){ d3d9_dispatch(c,1,99); }
static void d9stub_1_100(Cpu*c){ d3d9_dispatch(c,1,100); }
static void d9stub_1_101(Cpu*c){ d3d9_dispatch(c,1,101); }
static void d9stub_1_102(Cpu*c){ d3d9_dispatch(c,1,102); }
static void d9stub_1_103(Cpu*c){ d3d9_dispatch(c,1,103); }
static void d9stub_1_104(Cpu*c){ d3d9_dispatch(c,1,104); }
static void d9stub_1_105(Cpu*c){ d3d9_dispatch(c,1,105); }
static void d9stub_1_106(Cpu*c){ d3d9_dispatch(c,1,106); }
static void d9stub_1_107(Cpu*c){ d3d9_dispatch(c,1,107); }
static void d9stub_1_108(Cpu*c){ d3d9_dispatch(c,1,108); }
static void d9stub_1_109(Cpu*c){ d3d9_dispatch(c,1,109); }
static void d9stub_1_110(Cpu*c){ d3d9_dispatch(c,1,110); }
static void d9stub_1_111(Cpu*c){ d3d9_dispatch(c,1,111); }
static void d9stub_1_112(Cpu*c){ d3d9_dispatch(c,1,112); }
static void d9stub_1_113(Cpu*c){ d3d9_dispatch(c,1,113); }
static void d9stub_1_114(Cpu*c){ d3d9_dispatch(c,1,114); }
static void d9stub_1_115(Cpu*c){ d3d9_dispatch(c,1,115); }
static void d9stub_1_116(Cpu*c){ d3d9_dispatch(c,1,116); }
static void d9stub_1_117(Cpu*c){ d3d9_dispatch(c,1,117); }
static void d9stub_1_118(Cpu*c){ d3d9_dispatch(c,1,118); }
static void d9stub_2_0(Cpu*c){ d3d9_dispatch(c,2,0); }
static void d9stub_2_1(Cpu*c){ d3d9_dispatch(c,2,1); }
static void d9stub_2_2(Cpu*c){ d3d9_dispatch(c,2,2); }
static void d9stub_2_3(Cpu*c){ d3d9_dispatch(c,2,3); }
static void d9stub_2_4(Cpu*c){ d3d9_dispatch(c,2,4); }
static void d9stub_2_5(Cpu*c){ d3d9_dispatch(c,2,5); }
static void d9stub_2_6(Cpu*c){ d3d9_dispatch(c,2,6); }
static void d9stub_2_7(Cpu*c){ d3d9_dispatch(c,2,7); }
static void d9stub_2_8(Cpu*c){ d3d9_dispatch(c,2,8); }
static void d9stub_2_9(Cpu*c){ d3d9_dispatch(c,2,9); }
static void d9stub_2_10(Cpu*c){ d3d9_dispatch(c,2,10); }
static void d9stub_2_11(Cpu*c){ d3d9_dispatch(c,2,11); }
static void d9stub_2_12(Cpu*c){ d3d9_dispatch(c,2,12); }
static void d9stub_2_13(Cpu*c){ d3d9_dispatch(c,2,13); }
static void d9stub_2_14(Cpu*c){ d3d9_dispatch(c,2,14); }
static void d9stub_2_15(Cpu*c){ d3d9_dispatch(c,2,15); }
static void d9stub_2_16(Cpu*c){ d3d9_dispatch(c,2,16); }
static Ac4Fn d3d9_stubs[ND3D9_IFACE][128]={
 {d9stub_0_0,d9stub_0_1,d9stub_0_2,d9stub_0_3,d9stub_0_4,d9stub_0_5,d9stub_0_6,d9stub_0_7,d9stub_0_8,d9stub_0_9,d9stub_0_10,d9stub_0_11,d9stub_0_12,d9stub_0_13,d9stub_0_14,d9stub_0_15,d9stub_0_16},
 {d9stub_1_0,d9stub_1_1,d9stub_1_2,d9stub_1_3,d9stub_1_4,d9stub_1_5,d9stub_1_6,d9stub_1_7,d9stub_1_8,d9stub_1_9,d9stub_1_10,d9stub_1_11,d9stub_1_12,d9stub_1_13,d9stub_1_14,d9stub_1_15,d9stub_1_16,d9stub_1_17,d9stub_1_18,d9stub_1_19,d9stub_1_20,d9stub_1_21,d9stub_1_22,d9stub_1_23,d9stub_1_24,d9stub_1_25,d9stub_1_26,d9stub_1_27,d9stub_1_28,d9stub_1_29,d9stub_1_30,d9stub_1_31,d9stub_1_32,d9stub_1_33,d9stub_1_34,d9stub_1_35,d9stub_1_36,d9stub_1_37,d9stub_1_38,d9stub_1_39,d9stub_1_40,d9stub_1_41,d9stub_1_42,d9stub_1_43,d9stub_1_44,d9stub_1_45,d9stub_1_46,d9stub_1_47,d9stub_1_48,d9stub_1_49,d9stub_1_50,d9stub_1_51,d9stub_1_52,d9stub_1_53,d9stub_1_54,d9stub_1_55,d9stub_1_56,d9stub_1_57,d9stub_1_58,d9stub_1_59,d9stub_1_60,d9stub_1_61,d9stub_1_62,d9stub_1_63,d9stub_1_64,d9stub_1_65,d9stub_1_66,d9stub_1_67,d9stub_1_68,d9stub_1_69,d9stub_1_70,d9stub_1_71,d9stub_1_72,d9stub_1_73,d9stub_1_74,d9stub_1_75,d9stub_1_76,d9stub_1_77,d9stub_1_78,d9stub_1_79,d9stub_1_80,d9stub_1_81,d9stub_1_82,d9stub_1_83,d9stub_1_84,d9stub_1_85,d9stub_1_86,d9stub_1_87,d9stub_1_88,d9stub_1_89,d9stub_1_90,d9stub_1_91,d9stub_1_92,d9stub_1_93,d9stub_1_94,d9stub_1_95,d9stub_1_96,d9stub_1_97,d9stub_1_98,d9stub_1_99,d9stub_1_100,d9stub_1_101,d9stub_1_102,d9stub_1_103,d9stub_1_104,d9stub_1_105,d9stub_1_106,d9stub_1_107,d9stub_1_108,d9stub_1_109,d9stub_1_110,d9stub_1_111,d9stub_1_112,d9stub_1_113,d9stub_1_114,d9stub_1_115,d9stub_1_116,d9stub_1_117,d9stub_1_118},
 {d9stub_2_0,d9stub_2_1,d9stub_2_2,d9stub_2_3,d9stub_2_4,d9stub_2_5,d9stub_2_6,d9stub_2_7,d9stub_2_8,d9stub_2_9,d9stub_2_10,d9stub_2_11,d9stub_2_12,d9stub_2_13,d9stub_2_14,d9stub_2_15,d9stub_2_16},
};
static uint32_t d3d9_new(Cpu*c,int iface){
    if(!d3d9_vtables[iface]){
        d3d9_vtables[iface]=ac4_heap_alloc(c,128*4,1);
        if(!d3d9_vtables[iface]) return 0; /* phase155 */
        for(int m=0;m<d3d9_ifaces[iface].n;m++){
            uint32_t va=0x7e400000u+(uint32_t)iface*0x1000u+4u*(uint32_t)m;
            mem_w32(c,d3d9_vtables[iface]+4u*(uint32_t)m,va);
            ac4_register_fn_dynamic(va,d3d9_stubs[iface][m]);
        }
    }
    uint32_t obj=ac4_heap_alloc(c,64,1);
    if(obj) mem_w32(c,obj,d3d9_vtables[iface]);
    fprintf(stderr,"[d3d9] new %s at 0x%x\n",d3d9_ifaces[iface].name,obj);
    return obj;
}
uint32_t ac4_d3d9_new(Cpu*c){ return d3d9_new(c,0); }

/* ---- graphics creation stubs (logged fake COM; Metal layer next) ---- */
void ac4_boot_Direct3DCreate9(Cpu*c){ ret_s(c,ac4_d3d9_new(c),1); }
void ac4_boot_D3D11CreateDevice(Cpu*c){
    /* D3D11CreateDevice(adapter,driver,software,flags,levels,nlevels,
     * sdk,ppDevice,pFeatureLevel,ppContext) */
    fprintf(stderr,"AC4 D3D11CreateDevice adapter=0x%x driver=%u software=0x%x flags=0x%x nlevels=%u sdk=%u levels=",
            arg(c,0),arg(c,1),arg(c,2),arg(c,3),arg(c,5),arg(c,6));
    for(uint32_t i=0;i<arg(c,5)&&i<8;i++)
        fprintf(stderr,"%s0x%x",i?",":"",gok(c,arg(c,4),4ull*i+4) /* phase153 */?mem_r32(c,arg(c,4)+4*i):0);
    fprintf(stderr," (traced COM, Metal next)\n");
    ac4_d3d_set_creation_flags(arg(c,3));
    { uint32_t dev=ac4_d3d_device(c),ctx=ac4_d3d_context(c);
      /* phase162: ppDevice/pFeatureLevel/ppContext are
       * optional (NULL legal), but a truncated non-NULL
       * out or a requested device/context that failed
       * to allocate is not S_OK with garbage/0
       * published (ac4_metal_optional_publish_ok). */
      int ptr_ok=(!arg(c,7)||gok(c,arg(c,7),4))&&
                 (!arg(c,8)||gok(c,arg(c,8),4))&&
                 (!arg(c,9)||gok(c,arg(c,9),4));
      int obj_ok=(!arg(c,7)||dev)&&(!arg(c,9)||ctx);
      if(ptr_ok&&obj_ok){
        if(gok(c,arg(c,7),4)) mem_w32(c,arg(c,7),dev);
        if(gok(c,arg(c,8),4)) mem_w32(c,arg(c,8),0xb000);
        if(gok(c,arg(c,9),4)) mem_w32(c,arg(c,9),ctx);
        ret_s(c,0,10);
      } else {
        if(gok(c,arg(c,7),4)) mem_w32(c,arg(c,7),0);
        if(gok(c,arg(c,9),4)) mem_w32(c,arg(c,9),0);
        ret_s(c,ptr_ok?0x8007000eu:0x80004003u,10);
      } } }
void ac4_boot_CreateDXGIFactory1(Cpu*c){
    fprintf(stderr,"AC4 CreateDXGIFactory1 riid=0x%x (traced COM)\n",arg(c,0));
    /* phase162: ppFactory required; invalid out or
     * alloc-failed factory is not S_OK (phase161 gate) */
    if(!gok(c,arg(c,1),4)){ ret_s(c,0x80004003u,2); return; }
    { uint32_t fac=ac4_d3d_factory(c); /* round21 singleton */
      mem_w32(c,arg(c,1),fac);
      ret_s(c,fac?0:0x8007000eu,2); } }
/* ID3DBlob traced (phase 7): D3DCompile E_FAIL made the game deref
 * a null blob after main-window creation. Return a blob wrapping a
 * copy of the HLSL source (NOT compiled DXBC; shader creation from
 * it is census-only until DXBC->MSL pre-translation). */
static uint32_t blob_vtable;
static void blob_dispatch(Cpu*c,int method){
    static const char*names[5]={"QueryInterface","AddRef","Release",
        "GetBufferPointer","GetBufferSize"};
    fprintf(stderr,"[d3d] ID3DBlob::%s this=0x%x\n",names[method],arg(c,0));
    uint32_t ret=0;
    if(method==0){ /* phase162 QI publish gate */
        if(gok(c,arg(c,2),4)&&arg(c,0))
            mem_w32(c,arg(c,2),arg(c,0));
        else { if(gok(c,arg(c,2),4)) mem_w32(c,arg(c,2),0);
               ret=0x80004003u; } }
    else if(method==1||method==2) ret=2;
    /* phase144: this fields need their full span; real
     * blob is a 64B heap alloc, truncated this returns 0 */
    else if(method==3) ret=gok(c,arg(c,0),8)?mem_r32(c,arg(c,0)+4):0;
    else if(method==4) ret=gok(c,arg(c,0),12)?mem_r32(c,arg(c,0)+8):0;
    ret_s(c,ret,method==0?3:1); /* this+args */
}
#define BLOB_STUB(m) static void blob_stub_##m(Cpu*c){ blob_dispatch(c,m); }
BLOB_STUB(0) BLOB_STUB(1) BLOB_STUB(2) BLOB_STUB(3) BLOB_STUB(4)
static uint32_t blob_new(Cpu*c,uint32_t src,uint32_t size){
    if(!blob_vtable){
        static Ac4Fn stubs[5]={blob_stub_0,blob_stub_1,blob_stub_2,
                               blob_stub_3,blob_stub_4};
        blob_vtable=ac4_heap_alloc(c,5*4,1);
        if(!blob_vtable) return 0; /* phase155 */
        for(int m=0;m<5;m++){
            uint32_t va=0x7e500000u+4u*(uint32_t)m;
            mem_w32(c,blob_vtable+4u*(uint32_t)m,va);
            ac4_register_fn_dynamic(va,stubs[m]);
        }
    }
    uint32_t buf=ac4_heap_alloc(c,size?size:1,1);
    if(buf&&gok(c,src,size)) memcpy(c->mem+buf,c->mem+src,size);
    uint32_t obj=ac4_heap_alloc(c,64,1);
    /* phase159: complete blob only (ac4_metal_blob_ok) */
    if(!obj||(size&&!buf)) return 0;
    mem_w32(c,obj,blob_vtable); mem_w32(c,obj+4,buf);
    mem_w32(c,obj+8,size);
    return obj;
}
void ac4_boot_D3DCompile(Cpu*c){
    char entry[128],target[128];
    gstr(c,arg(c,5),entry,sizeof entry); gstr(c,arg(c,6),target,sizeof target);
    { static unsigned dc_n; unsigned k=__atomic_add_fetch(&dc_n,1,__ATOMIC_RELAXED);
      if(k<=4||k%50==0) fprintf(stderr,"AC4 D3DCompile #%u src=0x%x size=%u entry=%s target=%s flags=0x%x (blob=source copy)\n",
            k,arg(c,0),arg(c,1),entry,target,arg(c,7)); }
    uint32_t blob=blob_new(c,arg(c,0),arg(c,1)); /* phase159 */
    /* phase162: ppCode required, ppErrorMsgs optional
     * (NULL legal); truncated non-NULL out is
     * E_POINTER, not S_OK with nothing written. */
    int ptr_ok=gok(c,arg(c,9),4)&&
               (!arg(c,10)||gok(c,arg(c,10),4));
    if(gok(c,arg(c,9),4)) mem_w32(c,arg(c,9),ptr_ok?blob:0);
    if(gok(c,arg(c,10),4)) mem_w32(c,arg(c,10),0);
    ret_s(c,!ptr_ok?0x80004003u:(blob?0:0x8007000eu),11); } /* D3DCompile has 11 args, not 12 (phase 7) */
void ac4_boot_D3DX11CreateTextureFromFileA(Cpu*c){
    char f[256]; gstr(c,arg(c,1),f,sizeof f);
    fprintf(stderr,"AC4 D3DX11CreateTextureFromFileA %s (E_FAIL, Metal next)\n",f);
    ret_s(c,0x80004005u,6); }
void ac4_boot_wglCreateContext(Cpu*c){
    /* phase203: ac4_metal_wgl_ok inlined; was the
     * context handle even for a NULL/garbage HDC.
     * Only GetDC/CreateDC table DCs are real here. */
    if(!dc_find(arg(c,0))){ set_last_err(c,6);
        ret_s(c,0,1); return; }
    ret_s(c,0x80001,1); }
void ac4_boot_wglMakeCurrent(Cpu*c){
    /* phase203: NULL context deselects (legal); the
     * issued context needs a known DC. */
    uint32_t ctx=arg(c,1);
    int ok=!ctx||(ctx==0x80001u&&dc_find(arg(c,0)));
    if(!ok) set_last_err(c,6);
    ret_s(c,ok?1:0,2); }
void ac4_boot_wglDeleteContext(Cpu*c){
    /* phase203: only the issued context deletes. */
    int ok=arg(c,0)==0x80001u;
    if(!ok) set_last_err(c,6);
    ret_s(c,ok?1:0,1); }
void ac4_boot_glGetString(Cpu*c){
    /* phase215: ac4_metal_gl_string_name_ok inlined;
     * was the string for every name incl. bogus enums.
     * Valid GL string names exact prior. */
    uint32_t n=arg(c,0);
    int ok=n==0x1f00u||n==0x1f01u||n==0x1f02u||
           n==0x1f03u||n==0x8b8cu;
    ret_s(c,ok?guest_dup(c,"AC4 Metal"):0,1); }

/* ---- GFSDK (cdecl, generic success) ---- */
static Ac4BinkStats bink_stats; /* fwd: defined with Bink state */
static void gfsdk_log(Cpu*c,const char*name){
    /* Round11: per-frame render entry points logged EVERY call
     * unbuffered. Sample first 20 + every 1000th, count all.
     * Round24: named entry points (below) so the census separates
     * SSAO/ShadowLib/Godrays and out-params get written. */
    uint64_t n=__sync_fetch_and_add(&bink_stats.gfsdk_calls,1)+1;
    if(n<=20||n%1000==0)
        fprintf(stderr,"AC4 GFSDK %s call #%llu ret=%08x args=%08x %08x %08x (success)\n",
            name,(unsigned long long)n,
            mem_r32(c,c->esp),arg(c,0),arg(c,1),arg(c,2)); }
void ac4_boot_GFSDK_Generic(Cpu*c){ gfsdk_log(c,"generic"); ret_c(c,0); }
/* SSAO: status 0 = NV_SSAO_OK. No out-params in these signatures. */
#define GFSDK_FN(name,field) void ac4_boot_GFSDK_##name(Cpu*c){ \
    N24(field); gfsdk_log(c,#name); ret_c(c,0); }
GFSDK_FN(SSAO_Initialize,gfsdk_ssao)
GFSDK_FN(SSAO_SetInputDepths,gfsdk_ssao)
GFSDK_FN(SSAO_ReleaseResources,gfsdk_ssao)
GFSDK_FN(SSAO_RenderAO,gfsdk_ssao)
GFSDK_FN(SSAO_SetParameters,gfsdk_ssao)
GFSDK_FN(SSAO_SetInputNormals,gfsdk_ssao)
GFSDK_FN(Shadow_OpenDX,gfsdk_shadow)
GFSDK_FN(Shadow_CloseDX,gfsdk_shadow)
GFSDK_FN(Shadow_RenderExternal,gfsdk_shadow)
GFSDK_FN(Shadow_ClearBuffer,gfsdk_shadow)
GFSDK_FN(Godrays_RenderVolume,gfsdk_godrays)
GFSDK_FN(Godrays_OpenDX,gfsdk_godrays)
GFSDK_FN(Godrays_CloseDX,gfsdk_godrays)
void ac4_boot_GFSDK_Shadow_AddBuffer(Cpu*c){
    /* (ctx, desc, unsigned int** outBuffer): out was left as
     * guest garbage, later passed to Finalize/Remove. Write a
     * deterministic zeroed buffer-id block. */
    N24(gfsdk_shadow); gfsdk_log(c,"Shadow_AddBuffer");
    uint32_t id=gok(c,arg(c,2),4)?ac4_heap_alloc(c,64,1):0;
    if(id){ mem_w32(c,arg(c,2),id); N24(gfsdk_out_write); }
    ret_c(c,id?0:1); } /* phase164 */
void ac4_boot_GFSDK_Shadow_FinalizeBuffer(Cpu*c){
    /* (ctx, unsigned int* buffer, ID3D11ShaderResourceView** out):
     * no shadow map exists offline; *out=NULL deterministically
     * instead of garbage SRV the guest could bind. */
    N24(gfsdk_shadow); gfsdk_log(c,"Shadow_FinalizeBuffer");
    int ok=gok(c,arg(c,2),4);
    if(ok){ mem_w32(c,arg(c,2),0); N24(gfsdk_out_write); }
    ret_c(c,ok?0:1); } /* phase164 */
void ac4_boot_GFSDK_Shadow_RemoveBuffer(Cpu*c){
    /* (ctx, unsigned int** buffer): null the guest handle. */
    N24(gfsdk_shadow); gfsdk_log(c,"Shadow_RemoveBuffer");
    int ok=gok(c,arg(c,1),4);
    if(ok){ mem_w32(c,arg(c,1),0); N24(gfsdk_out_write); }
    ret_c(c,ok?0:1); } /* phase164 */
void ac4_boot_GFSDK_Godrays_GetVersion(Cpu*c){
    /* (float* version): was success with *version garbage. */
    N24(gfsdk_godrays); gfsdk_log(c,"Godrays_GetVersion");
    int ok=gok(c,arg(c,0),4);
    if(ok){ float v=1.0f; uint32_t u;
        memcpy(&u,&v,4); mem_w32(c,arg(c,0),u); N24(gfsdk_out_write); }
    ret_c(c,ok?0:1); } /* phase164 */
void ac4_boot_GFSDK_GSA_InitializeSDK(Cpu*c){ N24(gfsdk_gsa); ret_c(c,1); }
void ac4_boot_GFSDK_GSA_ReleaseSDK(Cpu*c){ N24(gfsdk_gsa); ret_c(c,0); }
void ac4_boot_GFSDK_GSA_RegisterOption(Cpu*c){ N24(gfsdk_gsa); ret_c(c,0); }
void ac4_boot_GFSDK_GSA_RegisterResolutions(Cpu*c){ N24(gfsdk_gsa); ret_c(c,0); }
void ac4_boot_GFSDK_GSA_LoadConfigFile(Cpu*c){ N24(gfsdk_gsa); ret_c(c,0); }
void ac4_boot_GFSDK_GSA_SaveConfigFile(Cpu*c){ N24(gfsdk_gsa); ret_c(c,0); }
void ac4_boot_GFSDK_GSA_SetOptionValue(Cpu*c){ N24(gfsdk_gsa); ret_c(c,0); }
void ac4_boot_GFSDK_GSA_GetOptionValue(Cpu*c){ N24(gfsdk_gsa); ret_c(c,0); }
void ac4_boot_GFSDK_GSA_SetResolution(Cpu*c){ N24(gfsdk_gsa); ret_c(c,0); }
void ac4_boot_GFSDK_GSA_GetResolution(Cpu*c){
    N24(gfsdk_gsa);
    int ok=gok(c,arg(c,0),4)&&gok(c,arg(c,1),4);
    /* ac4_metal_required_outs_ok, inlined via gok */
    if(ok){ mem_w32(c,arg(c,0),ac4_display_w());
        mem_w32(c,arg(c,1),ac4_display_h()); }
    ret_c(c,ok?0:1); } /* phase164 */
void ac4_boot_GFSDK_MultiRes_CreateClassInterface(Cpu*c){
    /* Interface layout unknown: honest failure (feature off) beats
     * a fake COM object whose methods clean the wrong arg count.
     * Caller-proven (86161f): single version arg, interface
     * pointer returned in eax and stored. Round24: sampled log
     * (was every call) + census. */
    N24(gfsdk_unsupported);
    static unsigned mr_n; unsigned k=++mr_n;
    if(k<=4||k%1000==0)
        fprintf(stderr,"AC4 GFSDK_MultiRes_CreateClassInterface ver=0x%x (unsupported, NULL)\n",arg(c,0));
    ret_c(c,0); }
void ac4_boot_GFSDK_PSM_Create(Cpu*c){
    N24(gfsdk_unsupported);
    static unsigned psm_n; unsigned k=++psm_n;
    if(k<=4||k%1000==0)
        fprintf(stderr,"AC4 GFSDK_PSM_Create (unsupported, failing)\n");
    if(arg(c,0)>=0x10000&&gok(c,arg(c,0),4)) mem_w32(c,arg(c,0),0);
    ret_c(c,1); }

/* Round6 movie/save counters: bink_stats defined above with
 * the GFSDK stubs (round11) so UPLAY_SAVE stubs count too. */
/* ---- Uplay offline (cdecl). DLC owned, no network, no events. ---- */
/* Phase 16 track B: AC4_TRACE_UPLAY=1 logs every offline Uplay/Steam
 * shim answer (first 3 + every 1000th per name) with args and caller,
 * so a bounded run proves what the game polls/registers and what we
 * answer. Logging only; answers unchanged. */
static void uplay_log(Cpu*c,const char*name,uint32_t ret){
    static int on=-1; if(on<0) on=(getenv("AC4_TRACE_UPLAY")||
        ac4_watch36_on())?1:0; /* phase 36: SAVE stubs write nothing,
        so watch must count UPLAY_SAVE_* calls, not just file writes */
    if(!on) return;
    static struct{const char*n;unsigned c;} tab[40]; static int tn;
    unsigned cnt=0;
    for(int i=0;i<tn;i++) if(tab[i].n==name){ cnt=++tab[i].c; break; }
    if(!cnt&&tn<40){ tab[tn].n=name; cnt=tab[tn].c=1; tn++; }
    if(cnt<=3||cnt%1000==0||strstr(name,"SAVE"))
        fprintf(stderr,"[uplay16] %s #%u args=%08x %08x %08x %08x caller=%x -> %x\n",
                name,cnt,arg(c,0),arg(c,1),arg(c,2),arg(c,3),
                mem_r32(c,c->esp),ret);
}
/* Round15 offline profile persistence: achievement earns and
 * save metadata append to save_root/uplay_offline.txt (fsynced,
 * via kernel32 save helper) and are read back at Startup, so
 * unlocks survive relaunch and the verdict proves it. The
 * guest-visible lists stay empty: UPLAY_SAVE_Write buffer /
 * achievement struct formats are still unobserved (phase41/47:
 * Write never called in traces), so inventing guest structs
 * would risk the proven menu path. Metadata only, no buffer. */
static void uplay_persist(Cpu*c,const char*what){
    char line[192];
    snprintf(line,sizeof line,"%s args=%08x %08x %08x %08x caller=%08x\n",
             what,arg(c,0),arg(c,1),arg(c,2),arg(c,3),mem_r32(c,c->esp));
    if(ac4_k32_save_append("uplay_offline.txt",line))
        __sync_fetch_and_add(&bink_stats.uplay_persisted,1);
    else fprintf(stderr,"AC4 Uplay persist FAILED %s\n",what);
}
static uint32_t uplay_str_user,uplay_str_email,uplay_str_pass;
static uint32_t uplay_cdkey_list,uplay_ach_list,uplay_save_list;
static uint32_t uplay_singleton_str(Cpu*c,uint32_t*slot,const char*txt){
    if(!*slot){ *slot=guest_dup(c,txt); }
    else N24(uplay_singleton);
    return *slot; }
void ac4_boot_UPLAY_Startup(Cpu*c){
    N24(uplay_startup24);
    uplay_log(c,"UPLAY_Startup",0);
    __sync_fetch_and_add(&bink_stats.uplay_startup,1);
    { char buf[8192]; int n=ac4_k32_save_read("uplay_offline.txt",buf,sizeof buf);
      uint64_t lines=0;
      if(n>0) for(int i=0;i<n;i++) if(buf[i]=='\n') lines++;
      bink_stats.uplay_loaded=lines;
      fprintf(stderr,"AC4 UPLAY_Startup offline (owned, no network) "
              "persisted_profile_lines=%llu\n",(unsigned long long)lines); }
    ret_c(c,0); }
void ac4_boot_UPLAY_Quit(Cpu*c){ N24(uplay_quit); uplay_log(c,"UPLAY_Quit",0); ret_c(c,0); }
void ac4_boot_UPLAY_Release(Cpu*c){ N24(uplay_quit); uplay_log(c,"UPLAY_Release",0); ret_c(c,0); }
void ac4_boot_UPLAY_Update(Cpu*c){ N24(uplay_update); uplay_log(c,"UPLAY_Update",1); ret_c(c,1); } /* success, no events queued */
void ac4_boot_UPLAY_GetLastError(Cpu*c){ uplay_log(c,"UPLAY_GetLastError",0); ret_c(c,0); }
void ac4_boot_UPLAY_GetNextEvent(Cpu*c){ N24(uplay_event);
    uplay_log(c,"UPLAY_GetNextEvent",0);
    /* No events offline: zero the event out-pointer if the
     * caller passed one (was left as guest garbage). */
    if(gok(c,arg(c,0),4)) mem_w32(c,arg(c,0),0);
    ret_c(c,0); }
void ac4_boot_UPLAY_HasOverlappedOperationCompleted(Cpu*c){ uplay_log(c,"UPLAY_HasOverlappedOperationCompleted",1); ret_c(c,1); }
void ac4_boot_UPLAY_GetOverlappedOperationResult(Cpu*c){
    uplay_log(c,"UPLAY_GetOverlappedOperationResult",1);
    /* (overlapped, out_result): caller 0x51dd50 requires *out_result==0
     * for success; not writing it left stack garbage and the whole
     * Uplay init chain (fn 0x525fd0) skipped creating [obj+0x34],
     * which later callers dereference (phase 12 SIGSEGV). */
    int ok=gok(c,arg(c,1),4);
    if(ok) mem_w32(c,arg(c,1),0);
    ret_c(c,ok?1:0); } /* phase164 */
void ac4_boot_UPLAY_USER_IsOwned(Cpu*c){ __sync_fetch_and_add(&bink_stats.uplay_isowned,1); uplay_log(c,"UPLAY_USER_IsOwned",1); ret_c(c,1); }
void ac4_boot_UPLAY_USER_GetUsernameUtf8(Cpu*c){ uplay_log(c,"UPLAY_USER_GetUsernameUtf8",0x2a); ret_c(c,uplay_singleton_str(c,&uplay_str_user,"player")); }
void ac4_boot_UPLAY_USER_GetEmailUtf8(Cpu*c){ uplay_log(c,"UPLAY_USER_GetEmailUtf8",0x2a); ret_c(c,uplay_singleton_str(c,&uplay_str_email,"player@example.com")); }
void ac4_boot_UPLAY_USER_GetPasswordUtf8(Cpu*c){
    /* Offline dummy profile: fn 0x517fa0 requires username, password
     * and email all non-empty before Uplay init creates [obj+0x34];
     * empty password silently skipped it (phase 12 SIGSEGV). */
    uplay_log(c,"UPLAY_USER_GetPasswordUtf8",0x2a);
    ret_c(c,uplay_singleton_str(c,&uplay_str_pass,"player")); }
void ac4_boot_UPLAY_USER_GetCdKeys(Cpu*c){
    uplay_log(c,"UPLAY_USER_GetCdKeys",1);
    /* out param receives pointer to {count, items} list; caller
     * 0x51dd50 requires count>0 (returns count!=0) and strips an
     * "ORBIT" prefix from each key string. Offline owned copy: one
     * dummy key. Empty list silently skipped Uplay init (phase 12). */
    if(!uplay_cdkey_list){
        uint32_t lst=ac4_heap_alloc(c,8,1);
        uint32_t items=ac4_heap_alloc(c,4,1);
        uint32_t item=ac4_heap_alloc(c,16,1);
        uint32_t key=item?guest_dup(c,"ORBIT-0000-0000-0000"):0;
        /* phase157: publish/cache only a complete list; a
         * failed alloc left count=1 over null items/item/key
         * for the guest to deref, cached forever. */
        if(lst&&items&&item&&key){
            mem_w32(c,item,key); mem_w32(c,items,item);
            mem_w32(c,lst,1); mem_w32(c,lst+4,items);
            uplay_cdkey_list=lst; }
    } else N24(uplay_singleton);
    int out_ok=gok(c,arg(c,0),4);
    if(out_ok) mem_w32(c,arg(c,0),uplay_cdkey_list);
    else N24(uplay_bad_out);
    ret_c(c,(out_ok&&uplay_cdkey_list)?1:0); } /* phase164 */
void ac4_boot_UPLAY_ACH_GetAchievements(Cpu*c){
    __sync_fetch_and_add(&bink_stats.uplay_ach_get,1);
    uplay_log(c,"UPLAY_ACH_GetAchievements",1);
    /* Args (0,0,out_list,overlapped) per caller 0x50be20: out list is
     * arg2, stored at [obj+0x6c] and dereferenced by 0x51dbe0.
     * Offline: empty {count,items} list. */
    if(!uplay_ach_list) uplay_ach_list=ac4_heap_alloc(c,8,1);
    else N24(uplay_singleton);
    int out_ok=gok(c,arg(c,2),4);
    if(out_ok) mem_w32(c,arg(c,2),uplay_ach_list);
    else N24(uplay_bad_out);
    ret_c(c,(out_ok&&uplay_ach_list)?1:0); } /* phase157/164 */
void ac4_boot_UPLAY_ACH_EarnAchievement(Cpu*c){ __sync_fetch_and_add(&bink_stats.uplay_ach_earn,1); uplay_persist(c,"ACH_EARN"); uplay_log(c,"UPLAY_ACH_EarnAchievement",1); ret_c(c,1); }
void ac4_boot_UPLAY_OVERLAY_Show(Cpu*c){ uplay_log(c,"UPLAY_OVERLAY_Show",0); ret_c(c,0); }
void ac4_boot_UPLAY_OVERLAY_SetShopUrl(Cpu*c){ uplay_log(c,"UPLAY_OVERLAY_SetShopUrl",0); ret_c(c,0); }
/* Phase115 Uplay save API implemented from exe call sites
 * (disasm 2026-12-25): Open(slot,mode,out_handle,overlapped)
 * 0x518196 write-mode1 / 0x51840e read-mode0, nonzero=success;
 * Read(handle,nbytes,offset,buf{ptr,cap},out_bytes,overlapped)
 * 0x5184b9; Write(handle,size,buf{ptr,size},overlapped)
 * 0x518299; SetName(handle,name) 0x51838f; Close(handle)
 * 0x51839f/0x51855d; Remove(slot,overlapped) 0x50f321;
 * GetSavegames(out_list{count,items},overlapped) 0x525d0a,
 * item{slot,name_utf8}. Guest XORs payload itself (16B key
 * this+0x24, 0x518270/0x518541); Uplay file = 0x228 header
 * (u32 0x224, UTF-16LE name at +0x28) + payload. Read serves
 * payload only; Write buffers payload, SetName names it,
 * Close finalizes header+payload to save_root/<slot>.save.
 * Bundled story save copied by shell if absent, never
 * overwritten. Overlapped NEVER written (phase116: the
 * phase115 0x1c zeroing overwrote caller stack locals --
 * GetSavegames caller allocates <=16B, zeroed `this` at
 * ebp-24, guest deref this+56 = addr 56, SIGBUS signal10
 * on device 1.14; guest never reads overlapped fields,
 * Has/GetResult ignore it, 1.13 stub never touched it). */
#define AC4_SAVE_HDR 0x228
static struct { uint32_t slot; int mode; int woff; char name[128]; }
    g_save_open[8];
static void save_zero_overlapped(Cpu*c,uint32_t a){
    (void)c; (void)a; /* phase116 undo: no-op, see above */ }
static int save_slot_ok(uint32_t slot){ return slot>=1&&slot<=64; }
static void save_rel(char*out,int cap,uint32_t slot){
    snprintf(out,(size_t)cap,"%u.save",slot); }
static int save_handle_idx(uint32_t h){
    if((h&0xffff0000u)!=0xac4e0000u) return -1;
    uint32_t i=h&0xffffu; return i<8?(int)i:-1; }
void ac4_boot_UPLAY_SAVE_Open(Cpu*c){
    __sync_fetch_and_add(&bink_stats.uplay_save_open,1);
    uint32_t slot=arg(c,0),mode=arg(c,1);
    save_zero_overlapped(c,arg(c,3));
    int ok=0;
    if(save_slot_ok(slot)&&(mode==0||mode==1)&&
       gok(c,arg(c,2),4)){ /* phase164 */
        char rel[32]; save_rel(rel,sizeof rel,slot);
        int exists=ac4_k32_save_file_size(rel)>=AC4_SAVE_HDR;
        if(mode==1||exists){
            for(int i=0;i<8;i++) if(!g_save_open[i].slot){
                g_save_open[i].slot=slot; g_save_open[i].mode=(int)mode;
                g_save_open[i].woff=0; g_save_open[i].name[0]=0;
                mem_w32(c,arg(c,2),0xac4e0000u|(uint32_t)i);
                ok=1; break; }
        }
    }
    __sync_lock_test_and_set(&bink_stats.save_last_open_slot,slot);
    __sync_lock_test_and_set(&bink_stats.save_last_open_mode,mode);
    __sync_lock_test_and_set(&bink_stats.save_last_open_ok,(uint64_t)ok);
    fprintf(stderr,"AC4 UPLAY_SAVE_Open115 slot=%u mode=%u ok=%d\n",
            slot,mode,ok);
    uplay_log(c,"UPLAY_SAVE_Open",ok); ret_c(c,ok?1:0); }
void ac4_boot_UPLAY_SAVE_Close(Cpu*c){
    __sync_fetch_and_add(&bink_stats.uplay_save_close,1);
    int idx=save_handle_idx(arg(c,0)); int ok=0;
    if(idx>=0&&g_save_open[idx].slot){
        uint32_t slot=g_save_open[idx].slot;
        if(g_save_open[idx].mode==1){
            /* finalize: header + buffered payload */
            char rel[32],tmp[40];
            save_rel(rel,sizeof rel,slot);
            snprintf(tmp,sizeof tmp,"%u.save.payload",slot);
            int psz=ac4_k32_save_file_size(tmp);
            if(psz>=0){
                unsigned char hdr[AC4_SAVE_HDR]; memset(hdr,0,sizeof hdr);
                hdr[0]=0x24; hdr[1]=0x02; /* u32 0x224 LE */
                const char*nm=g_save_open[idx].name[0]
                    ?g_save_open[idx].name:"AC4BF[0]-tm_save";
                for(int i=0;nm[i]&&0x28+2*i+1<AC4_SAVE_HDR;i++){
                    hdr[0x28+2*i]=(unsigned char)nm[i]; hdr[0x28+2*i+1]=0; }
                ok=ac4_k32_save_write_bin(rel,hdr,AC4_SAVE_HDR,0,1);
                int off=0;
                while(ok&&off<psz){
                    unsigned char buf[8192];
                    int want=psz-off>8192?8192:psz-off;
                    int got=ac4_k32_save_read_bin(tmp,buf,want,off);
                    if(got<=0){ ok=0; break; }
                    ok=ac4_k32_save_write_bin(rel,buf,got,
                                              AC4_SAVE_HDR+off,0);
                    off+=got;
                }
                ac4_k32_save_remove_file(tmp);
            }
        } else ok=1;
        fprintf(stderr,"AC4 UPLAY_SAVE_Close115 slot=%u mode=%d ok=%d\n",
                slot,g_save_open[idx].mode,ok);
        g_save_open[idx].slot=0;
    }
    uplay_persist(c,"SAVE_CLOSE");
    uplay_log(c,"UPLAY_SAVE_Close",ok); ret_c(c,ok?1:0); }
void ac4_boot_UPLAY_SAVE_Read(Cpu*c){
    __sync_fetch_and_add(&bink_stats.uplay_save_reads,1);
    int idx=save_handle_idx(arg(c,0)); int ok=0; uint32_t got=0;
    save_zero_overlapped(c,arg(c,5));
    if(idx>=0&&g_save_open[idx].slot&&g_save_open[idx].mode==0){
        char rel[32]; save_rel(rel,sizeof rel,g_save_open[idx].slot);
        uint32_t want=arg(c,1),off=arg(c,2);
        uint32_t bufp=gok(c,arg(c,3),8)?mem_r32(c,arg(c,3)):0;
        uint32_t cap=gok(c,arg(c,3),8)?mem_r32(c,arg(c,3)+4):0;
        if(want>cap) want=cap;
        if(bufp&&gok(c,bufp,want)){
            int n=ac4_k32_save_read_bin(rel,c->mem+bufp,(int)want,
                                        AC4_SAVE_HDR+(int)off);
            if(n>=0){ got=(uint32_t)n; ok=1; }
        }
    }
    if(gok(c,arg(c,4),4)) mem_w32(c,arg(c,4),got);
    __sync_lock_test_and_set(&bink_stats.save_last_read_want,arg(c,1));
    __sync_lock_test_and_set(&bink_stats.save_last_read_off,arg(c,2));
    __sync_lock_test_and_set(&bink_stats.save_last_read_got,got);
    fprintf(stderr,"AC4 UPLAY_SAVE_Read115 want=%u off=%u got=%u ok=%d\n",
            arg(c,1),arg(c,2),got,ok);
    uplay_log(c,"UPLAY_SAVE_Read",ok); ret_c(c,ok?1:0); }
void ac4_boot_UPLAY_SAVE_Write(Cpu*c){
    uint64_t n=__sync_fetch_and_add(&bink_stats.uplay_save_writes,1)+1;
    int idx=save_handle_idx(arg(c,0)); int ok=0;
    save_zero_overlapped(c,arg(c,3));
    if(idx>=0&&g_save_open[idx].slot&&g_save_open[idx].mode==1){
        char tmp[40];
        snprintf(tmp,sizeof tmp,"%u.save.payload",g_save_open[idx].slot);
        uint32_t size=arg(c,1);
        uint32_t bufp=gok(c,arg(c,2),8)?mem_r32(c,arg(c,2)):0;
        if(bufp&&gok(c,bufp,size)&&
           ac4_k32_save_write_bin(tmp,c->mem+bufp,(int)size,
                                  g_save_open[idx].woff,
                                  g_save_open[idx].woff==0)){
            g_save_open[idx].woff+=(int)size; ok=1; }
    }
    fprintf(stderr,"AC4 UPLAY_SAVE_Write115 #%llu size=%u ok=%d\n",
            (unsigned long long)n,arg(c,1),ok);
    uplay_persist(c,"SAVE_WRITE");
    uplay_log(c,"UPLAY_SAVE_Write",ok); ret_c(c,ok?1:0); }
void ac4_boot_UPLAY_SAVE_SetName(Cpu*c){
    __sync_fetch_and_add(&bink_stats.uplay_save_setname,1);
    int idx=save_handle_idx(arg(c,0)); int ok=0;
    if(idx>=0&&g_save_open[idx].slot){
        char nm[128];
        if(gstr(c,arg(c,1),nm,sizeof nm)>0){
            snprintf(g_save_open[idx].name,
                     sizeof g_save_open[idx].name,"%s",nm); ok=1; }
        fprintf(stderr,"AC4 UPLAY_SAVE_SetName115 slot=%u name=%s ok=%d\n",
                g_save_open[idx].slot,g_save_open[idx].name,ok);
    }
    uplay_persist(c,"SAVE_SETNAME");
    uplay_log(c,"UPLAY_SAVE_SetName",ok); ret_c(c,ok?1:0); }
void ac4_boot_UPLAY_SAVE_Remove(Cpu*c){
    __sync_fetch_and_add(&bink_stats.uplay_save_remove,1);
    save_zero_overlapped(c,arg(c,1));
    int ok=0;
    if(save_slot_ok(arg(c,0))){
        char rel[32]; save_rel(rel,sizeof rel,arg(c,0));
        ok=ac4_k32_save_remove_file(rel);
    }
    fprintf(stderr,"AC4 UPLAY_SAVE_Remove115 slot=%u ok=%d\n",arg(c,0),ok);
    uplay_persist(c,"SAVE_REMOVE");
    uplay_log(c,"UPLAY_SAVE_Remove",ok); ret_c(c,ok?1:0); }
void ac4_boot_UPLAY_SAVE_GetSavegames(Cpu*c){
    __sync_fetch_and_add(&bink_stats.uplay_save_getsavegames,1);
    save_zero_overlapped(c,arg(c,1));
    /* scan slots 1..8 for <slot>.save, name from header */
    uint32_t slots[8]; char names[8][128]; uint32_t count=0;
    for(uint32_t slot=1;slot<=8&&count<8;slot++){
        char rel[32]; save_rel(rel,sizeof rel,slot);
        if(ac4_k32_save_file_size(rel)<AC4_SAVE_HDR) continue;
        unsigned char hdr[AC4_SAVE_HDR];
        if(ac4_k32_save_read_bin(rel,hdr,AC4_SAVE_HDR,0)!=AC4_SAVE_HDR)
            continue;
        char nm[128]; int j=0;
        for(int i=0x28;i+1<AC4_SAVE_HDR&&j<127;i+=2){
            if(!hdr[i]&&!hdr[i+1]) break;
            nm[j++]=(char)(hdr[i]<128?hdr[i]:'?'); }
        nm[j]=0;
        slots[count]=slot;
        snprintf(names[count],128,"%s",nm[0]?nm:"AC4BF[0]-tm_save");
        count++;
    }
    uint32_t items=ac4_heap_alloc(c,(count?count:1)*4,1);
    int complete=items!=0;
    for(uint32_t i=0;i<count;i++){
        uint32_t item=ac4_heap_alloc(c,8,1);
        uint32_t nm=item?guest_dup(c,names[i]):0;
        if(!item||!nm) complete=0;
        if(item){ mem_w32(c,item,slots[i]);
                  mem_w32(c,item+4,nm); }
        if(items) mem_w32(c,items+i*4,item);
    }
    if(!uplay_save_list) uplay_save_list=ac4_heap_alloc(c,8,1);
    /* phase157: never publish count>0 over null items/
     * item/name (guest dereferences them); an alloc
     * failure publishes an empty list and fails, so a
     * later call can retry. Normal path exact prior. */
    uint32_t pub=(complete&&uplay_save_list)?count:0;
    if(uplay_save_list){
        mem_w32(c,uplay_save_list,pub);
        mem_w32(c,uplay_save_list+4,pub?items:0);
    }
    int out_ok=gok(c,arg(c,0),4);
    if(out_ok) mem_w32(c,arg(c,0),uplay_save_list);
    __sync_lock_test_and_set(
        &bink_stats.save_last_getsavegames_count,pub);
    fprintf(stderr,"AC4 UPLAY_SAVE_GetSavegames115 count=%u\n",pub);
    uplay_log(c,"UPLAY_SAVE_GetSavegames",
              pub==count&&uplay_save_list&&out_ok);
    ret_c(c,(pub==count&&uplay_save_list&&out_ok)?1:0); } /* phase164 */

/* ---- Steam offline (delay-load, cdecl) ---- */
static int steam_inited;
static uint32_t steam_cbs[64]; static int steam_ncb;
void ac4_boot_SteamAPI_RestartAppIfNecessary(Cpu*c){
    N24(steam_restart);
    uplay_log(c,"SteamAPI_RestartAppIfNecessary",0); ret_c(c,0); }
void ac4_boot_SteamAPI_Init(Cpu*c){
    N24(steam_init); steam_inited=1;
    uplay_log(c,"SteamAPI_Init",1);
    fprintf(stderr,"AC4 SteamAPI_Init offline stub\n"); ret_c(c,1); }
void ac4_boot_SteamAPI_Shutdown(Cpu*c){
    N24(steam_shutdown); steam_inited=0; steam_ncb=0;
    uplay_log(c,"SteamAPI_Shutdown",0); ret_c(c,0); }
void ac4_boot_SteamUserStats(Cpu*c){ ret_c(c,ac4_fake_com(c,"SteamUserStats")); }
void ac4_boot_SteamUtils(Cpu*c){ ret_c(c,ac4_fake_com(c,"SteamUtils")); }
void ac4_boot_SteamFriends(Cpu*c){ ret_c(c,ac4_fake_com(c,"SteamFriends")); }
void ac4_boot_SteamAPI_RegisterCallback(Cpu*c){
    /* (CCallbackBase* pCallback, int iCallback): registry so
     * duplicate registration / unregister-of-unknown is census
     * visible; callbacks are never invoked offline (no events). */
    N24(steam_cb_reg);
    uint32_t cb=arg(c,0); int found=0;
    for(int i=0;i<steam_ncb;i++) if(steam_cbs[i]==cb) found=1;
    if(cb&&!found&&steam_ncb<64) steam_cbs[steam_ncb++]=cb;
    uplay_log(c,"SteamAPI_RegisterCallback",0); ret_c(c,0); }
void ac4_boot_SteamAPI_UnregisterCallback(Cpu*c){
    N24(steam_cb_unreg);
    uint32_t cb=arg(c,0);
    for(int i=0;i<steam_ncb;i++) if(steam_cbs[i]==cb){
        steam_cbs[i]=steam_cbs[--steam_ncb]; break; }
    uplay_log(c,"SteamAPI_UnregisterCallback",0); ret_c(c,0); }

/* ---- Bink (stdcall, decorated names) ---- */
/* Phase 10: no decoder yet (Metal/Bink decode is a later layer), but
 * the BINK struct carries the REAL file's dimensions/frame count/fps
 * parsed from its BIKi header, and frame counters advance with
 * BinkNextFrame semantics so attract/logo flow completes honestly:
 * FrameNum starts at 1, NextFrame increments it capped at Frames
 * (no wrap: boot opens without BINKLOOP), BinkWait=0 (frame ready),
 * BinkShouldSkip=0. BINK layout: Width,Height,Frames,FrameNum,
 * LastFrameNum,FrameRate,FrameRateDiv,ReadError,... */
/* Phase 36: honour the real KB2 (.bk2) header below. Phase 37 flipped
 * the default ON (AC4_BINK_KB2=0 = exact pre-36 guest values/log
 * lines: 1-frame defaults, attract2 closes 1/1 and re-triggers).
 * Justification: A/B cap6000 both exit42 tex419 unknown0 (OFF attract
 * x4 close1/1 DI94076; ON frames2585 progress512/1024, still playing
 * at cap, DI22248 = Presents spent in attract), cap9000 ON exit42
 * tex419 with attract self-closing 1621/2585 and 1624/2585 then
 * reopening (phase36: 1633/2585) - guest timer stable, no stuck
 * movie, retrigger loop gone. ON also enables log-only sampled frame
 * progress + SetSoundTrack array dump; no other guest-visible change.
 * Still counter-only: no pixels/clock pacing/input-skip proof yet. */
/* Phase 38 movie state for state-driven confirm: open/close counts
 * + attract-open flag. Counters only, no guest-visible change. */
static unsigned bink38_opens,bink38_closes; static int bink38_attract_open;
static void bink_stat_add(uint64_t*f,uint64_t v){
    __sync_fetch_and_add(f,v); }
void ac4_bink_stats(Ac4BinkStats*out){
    if(!out) return;
    uint64_t*dst=(uint64_t*)out;
    const uint64_t*src=(const uint64_t*)&bink_stats;
    for(unsigned i=0;i<sizeof(Ac4BinkStats)/sizeof(uint64_t);i++)
        dst[i]=__sync_fetch_and_add((uint64_t*)&src[i],0); }
static int bink_kb2_on(void){ static int v=-1;
    if(v<0){ const char*e=getenv("AC4_BINK_KB2");
        v=(e&&e[0]) ? (e[0]!='0') : 1; } return v; }
/* Phase 60: real frame buffers. Device 0.58 proof: guest drew the
 * Bink quad every Present (Draw(6), vp 1920x1080) sampling
 * g_Ytex/g_cRtex/g_cBtex with NO SRVs bound, because
 * BinkGetFrameBuffersInfo zeroed the info struct, so the guest
 * allocated/registered no planes. The placeholder zero texture
 * through the guest YUV->RGB constants is exactly the green
 * fullscreen Hamza photographed (Y=cR=cB=0 -> G=0.529,R=B=0).
 * Fix: report the real BINKFRAMEBUFFERS plane geometry
 * (TotalFrames=1; Y w x h, cR/cB w/2 x h/2, no alpha; guest
 * disasm 0x914870/0x912300/0x84f6a7 proves header is
 * {TotalFrames,YW,YH,cRW,cRH,curIndex} and each frame is 4
 * planes {gate,ptr,pitch} at +24/+36/+48/+60 -- the gate word
 * is what guest tests before creating/uploading that plane
 * texture, and +20 is the current-buffer index guest draws/
 * uploads from, so it must start 0, not a dimension), capture
 * the guest-registered plane pointers/pitches, and decode each
 * frame into them in BinkDoFrame from the pre-translated source
 * (bink_video.h). No source (host/public/.bk2) = TV-range black
 * planes (Y=16,cR=cB=128), logged, never green. BinkWait paces
 * multi-frame movies to their real fps (frame 1 immediate);
 * the 1-frame disclaimer keeps Wait=0 exactly as before, since
 * the guest holds it on its own timer (3643 Presents host). */
typedef struct { uint32_t handle,w,h,frames,fpsn,fpsd;
    uint32_t audio_tracks; float volume; /* round15 Bink audio */
    char path[256]; void*vid; int vid_tried;
    uint32_t y_ptr,cr_ptr,cb_ptr; int32_t y_pitch,cr_pitch,cb_pitch;
    uint32_t decoded_frame; int decoded_ok, logged_decode;
    uint32_t flags; int attract; /* round24 BINKLOOP + per-movie */
    uint64_t start_ms,pause_ms; int paused; } BinkState;
static BinkState bink_states[8];
static BinkState*bink_state(uint32_t h,int create){
    BinkState*free_slot=NULL;
    for(int i=0;i<8;i++){ if(bink_states[i].handle==h&&h)
            return &bink_states[i];
        if(!bink_states[i].handle&&!free_slot) free_slot=&bink_states[i]; }
    if(create&&free_slot){ memset(free_slot,0,sizeof*free_slot);
        free_slot->handle=h; return free_slot; }
    return NULL; }
static void bink_fill_black(Cpu*c,BinkState*s){
    struct { uint32_t ptr; int32_t pitch; uint32_t w,h; uint8_t v; }
    planes[3]={{s->y_ptr,s->y_pitch,s->w,s->h,16},
               {s->cr_ptr,s->cr_pitch,s->w/2,s->h/2,128},
               {s->cb_ptr,s->cb_pitch,s->w/2,s->h/2,128}};
    for(int i=0;i<3;i++){ uint32_t p=planes[i].ptr;
        int32_t pitch=planes[i].pitch;
        if(!p||pitch<(int32_t)planes[i].w) continue;
        for(uint32_t row=0;row<planes[i].h;row++){
            uint64_t off=(uint64_t)row*(uint32_t)pitch;
            if(gok(c,p,off+planes[i].w)) /* phase148 */
                memset(c->mem+p+off,planes[i].v,planes[i].w); } } }
void ac4_boot_BinkOpen(Cpu*c){ bink_count(0); N24(bink_open24);
    char f[256]; f[0]=0; gstr(c,arg(c,0),f,sizeof f);
    if(!f[0]){ N24(bink_open_bad);
        fprintf(stderr,"AC4 BinkOpen NULL/empty path -> NULL\n");
        ret_s(c,0,2); return; }
    uint32_t w=1280,hgt=720,frames=1,fpsn=30,fpsd=1; int real=0;
    uint32_t audio_tracks=0; /* round15: KB2 header +40 (proven) */
    unsigned char hdr[64];
    int n=ac4_k32_read_bundle_file(f,hdr,sizeof hdr);
    if(n>=36&&hdr[0]=='B'&&hdr[1]=='I'&&hdr[2]=='K'){
        uint32_t v[9]; for(int i=0;i<9;i++)
            v[i]=(uint32_t)hdr[4*i]|(uint32_t)hdr[4*i+1]<<8|
                 (uint32_t)hdr[4*i+2]<<16|(uint32_t)hdr[4*i+3]<<24;
        /* BIKi: sig,size,frames,largest,internal_frames,w,h,fpsn,fpsd.
         * Round24: same sanity gate KB2 already had; an insane
         * header previously set guest Width/Height/Frames raw. */
        if(v[2]&&v[2]<=1000000&&v[5]>=16&&v[5]<=7680&&
           v[6]>=16&&v[6]<=4320&&v[7]&&v[7]<=10000000&&v[8]&&v[8]<=1000000){
            frames=v[2]; w=v[5]; hgt=v[6]; fpsn=v[7]; fpsd=v[8];
            real=1;
        } else { N24(bink_open_bad);
            fprintf(stderr,"AC4 BinkOpen BIKi INSANE header %s "
                "%ux%u frames=%u fps=%u/%u (defaults kept)\n",
                f,v[5],v[6],v[2],v[7],v[8]); }
    } else if(n>=44&&hdr[0]=='K'&&hdr[1]=='B'&&hdr[2]=='2'){
        /* KB2* (.bk2) shares the BIKi field offsets above (proven
         * on all 11 shipped .bk2: size-8, frames, w/h, fps all
         * sane; attract2 = 1280x720, 2585f, 24fps, 11 audio
         * tracks at +40). Phase 31 logged it census-only because
         * honouring the real frame count changes title/attract
         * timing; phase 36 honoured it under AC4_BINK_KB2=1 and
         * phase 37 flipped that default ON (AC4_BINK_KB2=0 keeps
         * the exact 1-frame defaults), only when every field is
         * sane, else defaults + loud log. */
        uint32_t v[11]; for(int i=0;i<11;i++)
            v[i]=(uint32_t)hdr[4*i]|(uint32_t)hdr[4*i+1]<<8|
                 (uint32_t)hdr[4*i+2]<<16|(uint32_t)hdr[4*i+3]<<24;
        int sane=v[2]&&v[2]<=1000000&&v[5]>=16&&v[5]<=7680&&
                 v[6]>=16&&v[6]<=4320&&v[7]&&v[7]<=10000000&&
                 v[8]&&v[8]<=1000000&&v[10]<=16;
        if(sane) audio_tracks=v[10];
        if(bink_kb2_on()&&sane){
            frames=v[2]; w=v[5]; hgt=v[6]; fpsn=v[7]; fpsd=v[8];
            real=1;
            fprintf(stderr,"AC4 BinkOpen KB2 census %s real %ux%u frames=%u "
                "fps=%u/%u flags=0x%x audiotracks=%u "
                "(honoured)\n",
                f,v[5],v[6],v[2],v[7],v[8],v[9],v[10]);
        } else {
            fprintf(stderr,"AC4 BinkOpen KB2 census %s real %ux%u frames=%u "
                "fps=%u/%u flags=0x%x audiotracks=%u (defaults kept%s)\n",
                f,v[5],v[6],v[2],v[7],v[8],v[9],v[10],
                (bink_kb2_on()&&!sane)?", INSANE header":"");
        }
    }
    bink38_opens++; bink_stat_add(&bink_stats.opens,1);
    bink_stat_add(&bink_stats.bink_audio_tracks,audio_tracks);
    if(strstr(f,"attract")) bink38_attract_open=1;
    fprintf(stderr,"AC4 BinkOpen %s flags=0x%x %ux%u frames=%u fps=%u/%u%s\n",
            f,arg(c,1),w,hgt,frames,fpsn,fpsd,real?"":" (header NOT found, defaults)");
    uint32_t h=ac4_heap_alloc(c,256,1);
    if(h){ mem_w32(c,h,w); mem_w32(c,h+4,hgt); mem_w32(c,h+8,frames);
           mem_w32(c,h+12,1); mem_w32(c,h+16,0);
           mem_w32(c,h+20,fpsn); mem_w32(c,h+24,fpsd); }
    { BinkState*s=bink_state(h,1);
      if(s){ s->w=w; s->h=hgt; s->frames=frames;
             s->fpsn=fpsn; s->fpsd=fpsd;
             s->audio_tracks=audio_tracks; s->volume=1.0f;
             s->flags=arg(c,1); s->attract=strstr(f,"attract")?1:0;
             snprintf(s->path,sizeof s->path,"%s",f); } }
    ret_s(c,h,2); }
void ac4_boot_BinkClose(Cpu*c){ bink_count(1); uint32_t h=arg(c,0);
    BinkState*s=bink_state(h,0);
    if(!s) N24(bink_close_bad); /* double/invalid close */
    bink38_closes++; bink_stat_add(&bink_stats.closes,1);
    if(gok(c,h,20)) fprintf(stderr,"AC4 BinkClose frame %u/%u\n",
                            mem_r32(c,h+12),mem_r32(c,h+8));
    if(s){ if(s->vid) ac4_binkvid_close(s->vid);
           memset(s,0,sizeof*s); }
    /* Round24: attract flag from live states, not opens/closes
     * totals (closing a logo while attract played cleared it). */
    bink38_attract_open=0;
    for(int i=0;i<8;i++) if(bink_states[i].handle&&bink_states[i].attract)
        bink38_attract_open=1;
    ret_s(c,0,1); }
void ac4_boot_BinkDoFrame(Cpu*c){ bink_count(2); uint32_t h=arg(c,0);
    bink_stat_add(&bink_stats.doframe,1);
    BinkState*s=bink_state(h,0);
    if(!s) N24(bink_bad_handle);
    else if(!s->y_ptr) N24(bink_no_planes);
    if(s&&s->y_ptr&&gok(c,h,20)){
        uint32_t fn=mem_r32(c,h+12);
        if(fn<1)fn=1; if(fn>s->frames)fn=s->frames;
        if(fn==1&&!s->start_ms&&!s->paused) s->start_ms=mono_ms();
        if(fn!=s->decoded_frame){
            uint64_t dt0=audiocb_mono_ns();
            if(!s->vid_tried){ s->vid_tried=1;
                s->vid=ac4_binkvid_open(s->path,s->w,s->h,s->frames,
                                        s->fpsn,s->fpsd); }
            int ok=0;
            if(s->vid&& /* phase148: full plane spans */
               gok(c,s->y_ptr,s->h?(uint64_t)(uint32_t)s->y_pitch*(s->h-1)+s->w:0)&&
               s->y_pitch>=(int32_t)s->w&&
               gok(c,s->cr_ptr,s->h/2?(uint64_t)(uint32_t)s->cr_pitch*(s->h/2-1)+s->w/2:0)&&
               s->cr_pitch>=(int32_t)(s->w/2)&&
               gok(c,s->cb_ptr,s->h/2?(uint64_t)(uint32_t)s->cb_pitch*(s->h/2-1)+s->w/2:0)&&
               s->cb_pitch>=(int32_t)(s->w/2))
                ok=ac4_binkvid_frame(s->vid,fn,
                    c->mem+s->y_ptr,s->y_pitch,
                    c->mem+s->cr_ptr,s->cr_pitch,
                    c->mem+s->cb_ptr,s->cb_pitch,s->w,s->h);
            if(!ok) bink_fill_black(c,s);
            { uint64_t dus=(audiocb_mono_ns()-dt0)/1000;
              bink_stat_add(&bink_stats.decode_us,dus);
              uint64_t cur=__sync_fetch_and_add(
                  &bink_stats.decode_max_us,0);
              while(dus>cur&&!__sync_bool_compare_and_swap(
                  &bink_stats.decode_max_us,cur,dus))
                  cur=__sync_fetch_and_add(
                      &bink_stats.decode_max_us,0);
              bink_stat_add(ok?&bink_stats.decoded
                              :&bink_stats.black_fallback,1); }
            s->decoded_frame=fn; s->decoded_ok=ok;
            if(!s->logged_decode){ s->logged_decode=1;
                /* Phase 69 green verdict: plane means prove decode
                 * chroma (~128) vs zero at the guest buffers. */
                unsigned ym=0,crm=0,cbm=0;
                if(gok(c,s->y_ptr,s->w)) for(uint32_t i=0;i<s->w;i+=16)
                    ym+=c->mem[s->y_ptr+i];
                if(gok(c,s->cr_ptr,s->w/2)) for(uint32_t i=0;i<s->w/2;i+=8)
                    crm+=c->mem[s->cr_ptr+i];
                if(gok(c,s->cb_ptr,s->w/2)) for(uint32_t i=0;i<s->w/2;i+=8)
                    cbm+=c->mem[s->cb_ptr+i];
                fprintf(stderr,"AC4 BinkDoFrame %s frame %u/%u planes "
                    "Y=0x%x/%d cR=0x%x/%d cB=0x%x/%d decode=%s "
                    "meanY=%u meanCR=%u meanCB=%u\n",
                    s->path,fn,s->frames,s->y_ptr,s->y_pitch,
                    s->cr_ptr,s->cr_pitch,s->cb_ptr,s->cb_pitch,
                    ok?"pre-translated":"BLACK fallback",
                    s->w?ym/(s->w/16):0, s->w?crm/(s->w/16):0,
                    s->w?cbm/(s->w/16):0); } } }
    ret_s(c,0,1); }
void ac4_boot_BinkWait(Cpu*c){ bink_count(3); uint32_t h=arg(c,0);
    /* 0 = frame ready, 1 = not yet. Pace multi-frame movies to
     * real fps so a 175-frame/25fps logo lasts 7s, not 175
     * Presents. Frame 1 and past-end are always ready; the
     * 1-frame disclaimer is never paced (guest timer holds it). */
    BinkState*s=bink_state(h,0); uint32_t ready=0;
    if(!s) N24(bink_bad_handle);
    if(s&&s->frames>1&&!s->paused&&gok(c,h,20)){
        uint32_t fn=mem_r32(c,h+12);
        if(fn>1&&fn<=s->frames&&s->fpsn){
            uint64_t now=mono_ms();
            if(!s->start_ms) s->start_ms=now;
            uint64_t due=ac4_bink_due_ms(s->start_ms,fn,
                                         s->fpsn,s->fpsd);
            if(now<due){ ready=1;
                bink_stat_add(&bink_stats.wait_notready,1); } } }
    ret_s(c,ready,1); }
void ac4_boot_BinkShouldSkip(Cpu*c){ bink_count(4);
    /* Round6: was stubbed 0. Behind schedule by >1 frame the
     * guest must skip decode or the movie slow-motions and
     * never catches up (cutscene watchability). Frame 1, the
     * 1-frame disclaimer and paused movies never skip. */
    uint32_t h=arg(c,0); BinkState*s=bink_state(h,0);
    if(!s) N24(bink_bad_handle);
    uint32_t skip=0;
    if(s&&s->frames>1&&!s->paused&&s->start_ms&&gok(c,h,20)){
        uint32_t fn=mem_r32(c,h+12);
        if(fn>1&&fn<=s->frames&&ac4_bink_should_skip(
               mono_ms(),s->start_ms,fn,s->fpsn,s->fpsd)){
            skip=1; bink_stat_add(&bink_stats.skipped,1); } }
    ret_s(c,skip,1); }
void ac4_boot_BinkNextFrame(Cpu*c){ bink_count(5); uint32_t h=arg(c,0);
    if(gok(c,h,20)){ uint32_t frames=mem_r32(c,h+8),fn=mem_r32(c,h+12);
        mem_w32(c,h+16,fn); /* LastFrameNum */
        /* Advance past the end (Frames+1 = done): capping AT Frames
         * left the 1-frame disclaimer playing forever at Present
         * #1000, so the engine's end test is FrameNum>Frames.
         * Round24: BINKLOOP (0x00010000) movies wrap to frame 1
         * and rebase the pacing clock instead of ending. */
        { BinkState*s=bink_state(h,0);
          if(s&&(s->flags&0x00010000u)&&fn>=frames&&frames>1){
              N24(bink_loop); mem_w32(c,h+12,1);
              s->decoded_frame=0; s->start_ms=mono_ms();
              if(gok(c,h,204)) mem_w32(c,h+200,0); /* phase143 */
          } else if(fn<=frames) mem_w32(c,h+12,fn+1); }
        /* Phase 36 log-only (gate ON): sampled progress so a
         * bounded A/B proves a long KB2 advances instead of
         * closing 1/1. Guest values above are unchanged. */
        if(bink_kb2_on()&&frames>512&&(fn%512)==0)
            fprintf(stderr,"AC4 BinkNextFrame progress frame %u/%u\n",
                    fn,frames);
        /* phase143: end-flag at h+200 needs 204B span,
         * head check above is only 20B */
        if(fn==frames&&gok(c,h,204)&&!mem_r32(c,h+200)){
            mem_w32(c,h+200,1);
            fprintf(stderr,"AC4 BinkNextFrame at end frame %u/%u\n",fn,frames); } }
    ret_s(c,0,1); }
/* Phase 31: the setup calls below were silent, so no trace proves
 * whether/how the game wires Bink audio (sound system fn, XAudio2
 * handle, track mask, volumes). Count every call; log args on the
 * first 4 calls of each. Returns unchanged. */
#define BINK_LOG1(i,name,fmt,...) do{ bink_count(i); \
    if(bink_counts[i]<=4) fprintf(stderr,"AC4 %s " fmt "\n",name,__VA_ARGS__); \
    }while(0)
void ac4_boot_BinkPause(Cpu*c){ BINK_LOG1(6,"BinkPause","h=0x%x pause=%u",arg(c,0),arg(c,1));
    N24(bink_pause);
    BinkState*s=bink_state(arg(c,0),0);
    uint32_t prev=s&&s->paused?1:0; /* BinkPause returns prev state */
    if(!s) N24(bink_bad_handle);
    if(s){ if(arg(c,1)&&!s->paused){ s->paused=1;
               s->pause_ms=mono_ms(); }
           else if(!arg(c,1)&&s->paused){ s->paused=0;
               if(s->start_ms) s->start_ms+=mono_ms()-s->pause_ms; } }
    ret_s(c,prev,2); }
void ac4_boot_BinkGoto(Cpu*c){ BINK_LOG1(7,"BinkGoto","h=0x%x frame=%u flags=0x%x",arg(c,0),arg(c,1),arg(c,2));
    uint32_t h=arg(c,0);
    BinkState*s=bink_state(h,0);
    if(!s) N24(bink_bad_handle);
    uint32_t fn=arg(c,1)?arg(c,1):1;
    /* Round24: clamp to [1,Frames] (seek past end left FrameNum
     * beyond the movie and Wait/DoFrame clamped differently) and
     * keep the paused state (was silently unpaused). */
    if(s&&fn>s->frames){ fn=s->frames; N24(bink_goto_clamp); }
    if(gok(c,h,20)){ mem_w32(c,h+16,mem_r32(c,h+12));
                     mem_w32(c,h+12,fn);
                     if(gok(c,h,204)) mem_w32(c,h+200,0); } /* phase143 */
    if(s){ s->decoded_frame=0;
           /* Round6: rebase so frame fn is due NOW. The old
            * start=now made Wait block (fn-1) intervals
            * (seek to frame 1000 at 24fps = 41s freeze). */
           uint64_t now=mono_ms();
           uint64_t back=ac4_bink_due_ms(0,fn,s->fpsn,s->fpsd);
           s->start_ms=now>back?now-back:1;
           if(s->paused) s->pause_ms=now;
           bink_stat_add(&bink_stats.gotos,1); }
    ret_s(c,0,3); }
void ac4_boot_BinkSetVolume(Cpu*c){ BINK_LOG1(8,"BinkSetVolume","a=0x%x b=0x%x c=0x%x",arg(c,0),arg(c,1),arg(c,2));
    /* Round15: c is 0..32768 (proven 0x8000 full). Store per
     * movie + forward to the backend movie volume (stored
     * only today, no movie PCM mixed -- audible path unchanged,
     * guarded sound path untouched). */
    bink_stat_add(&bink_stats.bink_setvolume,1);
    { uint32_t cv=arg(c,2); float v=cv>32768?1.0f:(float)cv/32768.0f;
      bink_stats.bink_last_volume_milli=(uint64_t)(v*1000.0f);
      BinkState*s=bink_state(arg(c,0),0); if(s) s->volume=v;
      ac4_audio_movie_set_volume(v); }
    ret_s(c,0,3); }
void ac4_boot_BinkSetSoundSystem(Cpu*c){ BINK_LOG1(9,"BinkSetSoundSystem","fn=0x%x param=0x%x",arg(c,0),arg(c,1)); bink_stat_add(&bink_stats.bink_soundsystem,1); ret_s(c,1,2); }
void ac4_boot_BinkOpenXAudio2(Cpu*c){ BINK_LOG1(10,"BinkOpenXAudio2","param=0x%x",arg(c,0)); bink_stat_add(&bink_stats.bink_openxaudio2,1); ret_s(c,1,1); }
void ac4_boot_BinkSetSpeakerVolumes(Cpu*c){ BINK_LOG1(11,"BinkSetSpeakerVolumes","a=0x%x b=0x%x c=0x%x d=0x%x e=0x%x",arg(c,0),arg(c,1),arg(c,2),arg(c,3),arg(c,4)); bink_stat_add(&bink_stats.bink_speaker_vol,1); ret_s(c,0,5); }
void ac4_boot_BinkRegisterFrameBuffers(Cpu*c){ BINK_LOG1(12,"BinkRegisterFrameBuffers","h=0x%x info=0x%x",arg(c,0),arg(c,1));
    /* Guest filled Frames[0] plane pointers/pitches after
     * allocating its CPU planes. Capture them for BinkDoFrame;
     * log the exact registered shape once per open. */
    BinkState*s=bink_state(arg(c,0),0); uint32_t info=arg(c,1);
    if(s&&gok(c,info,76)){
        /* Empirical guest layout (words dump + disasm, phase
         * 60): header {TotalFrames,YW,YH,cRW,cRH,curIndex},
         * then per-plane {gate,ptr,pitch} at +24/+36/+48/+60
         * (Y/cR/cB/A). Guest allocates an A CPU plane too even
         * with A gate 0; it just never creates/uploads it. */
        s->y_ptr=mem_r32(c,info+28); s->cr_ptr=mem_r32(c,info+40);
        s->cb_ptr=mem_r32(c,info+52);
        s->y_pitch=(int32_t)mem_r32(c,info+32);
        s->cr_pitch=(int32_t)mem_r32(c,info+44);
        s->cb_pitch=(int32_t)mem_r32(c,info+56);
        if(s->y_pitch<(int32_t)s->w||s->cr_pitch<(int32_t)(s->w/2)||
           s->cb_pitch<(int32_t)(s->w/2)) N24(bink_bad_pitch);
        s->decoded_frame=0;
        { fprintf(stderr,"AC4 BinkRegisterFrameBuffers words %s:",s->path);
          for(int wi=0;wi<32&&gok(c,info,4*wi+4);wi++)
              fprintf(stderr," [%d]=0x%x",wi,mem_r32(c,info+4*wi));
          fprintf(stderr,"\n"); }
        fprintf(stderr,"AC4 BinkRegisterFrameBuffers %s total=%u "
            "Y %ux%u ptr=0x%x pitch=%d cR %ux%u ptr=0x%x pitch=%d "
            "cB %ux%u ptr=0x%x pitch=%d A gate=%u ptr=0x%x pitch=%d\n",
            s->path,mem_r32(c,info),
            mem_r32(c,info+4),mem_r32(c,info+8),s->y_ptr,s->y_pitch,
            mem_r32(c,info+12),mem_r32(c,info+16),s->cr_ptr,s->cr_pitch,
            s->w/2,s->h/2,s->cb_ptr,s->cb_pitch,
            mem_r32(c,info+60),
            mem_r32(c,info+64),(int32_t)mem_r32(c,info+68)); }
    ret_s(c,0,2); }
void ac4_boot_BinkGetFrameBuffersInfo(Cpu*c){ BINK_LOG1(13,"BinkGetFrameBuffersInfo","h=0x%x info=0x%x",arg(c,0),arg(c,1));
    /* BINKFRAMEBUFFERS as this guest actually reads it
     * (disasm-proven, phase 60): header {TotalFrames, YW, YH,
     * cRW, cRH, curIndex} (24B), then TotalFrames frames of
     * 4 planes {gate, ptr, pitch} (48B). Guest creates a
     * plane texture only when its gate word is nonzero
     * (0x9149b3/0x9149e5/0x914a17/0x914a47), uploads only
     * gated planes (0x912300), and draws/uploads buffer
     * curIndex (0x84f6a7/0x91230b). First probe wrote cB
     * dims at +20/+24: curIndex=640 and cR/cB gates 0, so
     * only the Y texture existed and SRVs stayed default
     * garbage. Report Y/cR/cB gates = plane heights, A gate
     * 0 (Bink1 logos carry no alpha), curIndex 0,
     * TotalFrames 1 (single buffer guest always uses). */
    BinkState*s=bink_state(arg(c,0),0); uint32_t info=arg(c,1);
    if(gok(c,info,72)){ memset(c->mem+info,0,72);
        uint32_t w=s?s->w:1280,h=s?s->h:720;
        mem_w32(c,info,1);                 /* TotalFrames */
        mem_w32(c,info+4,w);  mem_w32(c,info+8,h);       /* Y */
        mem_w32(c,info+12,w/2); mem_w32(c,info+16,h/2);  /* cR/cB */
        mem_w32(c,info+20,0);              /* curIndex */
        mem_w32(c,info+24,h);              /* Y gate */
        mem_w32(c,info+36,h/2);            /* cR gate */
        mem_w32(c,info+48,h/2);            /* cB gate */
        mem_w32(c,info+60,0);              /* A gate: no alpha */ }
    ret_s(c,0,2); }
void ac4_boot_BinkSetMemory(Cpu*c){ BINK_LOG1(14,"BinkSetMemory","alloc=0x%x free=0x%x",arg(c,0),arg(c,1)); ret_s(c,0,2); }
void ac4_boot_BinkSetIO(Cpu*c){ BINK_LOG1(15,"BinkSetIO","fn=0x%x",arg(c,0)); ret_s(c,0,1); }
void ac4_boot_BinkSetSoundTrack(Cpu*c){ BINK_LOG1(16,"BinkSetSoundTrack","a=0x%x b=0x%x",arg(c,0),arg(c,1));
    bink_stat_add(&bink_stats.bink_soundtrack,1);
    /* Phase 36 log-only (gate ON): dump the guest array b[0..a)
     * (census a=4 before every open; contents unproven until
     * this fires) so track selection is designed from data. */
    if(bink_kb2_on()&&arg(c,0)<=16&&gok(c,arg(c,1),4*arg(c,0))){
        fprintf(stderr,"AC4 BinkSetSoundTrack tracks[%u]=",arg(c,0));
        for(uint32_t i=0;i<arg(c,0);i++)
            fprintf(stderr,"%s%u",i?",":"",mem_r32(c,arg(c,1)+4*i));
        fprintf(stderr,"\n"); }
    ret_s(c,0,2); }

/* ---- WS2/WSOCK/IPHLPAPI offline ----
 * Round24 deep pass. Old defects: one global wsa_error shared by
 * every guest thread; socket ops failed WSAENETDOWN even before
 * WSAStartup (real: WSANOTINITIALISED) and WSACleanup had no
 * refcount; ordinal 11 (inet_ntoa) dispatched to inet_addr;
 * inet_addr accepted 999.x and no BSD shorthand; gethostbyname
 * resolved ANY name to localhost (offline game could believe a
 * server resolved) and leaked a hostent per call; getaddrinfo
 * failed without clearing *res (guest frees garbage) and could
 * not resolve localhost/numeric; getnameinfo wrote nothing;
 * WSA events were one fake handle for all, Reset/Close always
 * succeeded, Wait never returned WAIT_TIMEOUT, overlapped byte
 * counts left garbage; select failed instantly instead of
 * timing out; GetAdaptersAddresses returned BUFFER_OVERFLOW
 * with size 0 (retry loop), GetBestInterface/GetIfEntry wrote
 * nothing. Offline truth kept: no sockets ever connect. */
static __thread uint32_t wsa_error;
static int wsa_refcount;
#define SOCKET_ERROR 0xffffffffu
static int wsa_ready(Cpu*c){
    if(wsa_refcount>0) return 1;
    N24(ws_notinit); wsa_error=10093; /* WSANOTINITIALISED */
    (void)c; return 0; }
void ac4_boot_WS2_32_Ordinal115(Cpu*c){ /* WSAStartup */
    N24(ws_startup);
    uint32_t want=arg(c,0),data=arg(c,1);
    if(!gok(c,data,400)){ wsa_error=10014; ret_s(c,10014,2); return; }
    memset(c->mem+data,0,400);
    mem_w16(c,data,0x0202); mem_w16(c,data+2,0x0202);
    put_str(c,data+4,"AC4 offline Winsock",257);
    /* iMaxSockets/iMaxUdpDg at +390/+392, lpVendorInfo +396 */
    mem_w16(c,data+390,0); mem_w16(c,data+392,0);
    /* phase323: ac4_metal_wsa_version_ok inlined;
     * only major>2 / 2.minor>2 was rejected, so
     * version 0.x (and 1.2+) succeeded and bumped
     * the refcount. Documented 1.0/1.1/2.0-2.2
     * exact prior; else WSAVERNOTSUPPORTED, no
     * refcount bump (WSADATA already written with
     * highest supported 2.2, exact prior). */
    if(!(((want&0xff)==1&&((want>>8)&0xff)<=1)||
         ((want&0xff)==2&&((want>>8)&0xff)<=2))){
        ret_s(c,10092,2); return; } /* WSAVERNOTSUPPORTED */
    wsa_refcount++;
    ret_s(c,0,2); }
void ac4_boot_WS2_32_Ordinal116(Cpu*c){ /* WSACleanup */
    N24(ws_cleanup);
    if(wsa_refcount<=0){ wsa_error=10093;
        ret_s(c,SOCKET_ERROR,0); return; }
    wsa_refcount--;
    ret_s(c,0,0); }
void ac4_boot_WS2_32_Ordinal111(Cpu*c){ ret_s(c,wsa_error,0); }
void ac4_boot_WS2_32_Ordinal112(Cpu*c){ wsa_error=arg(c,0); ret_s(c,0,1); }
void ac4_boot_WS2_32_Ordinal23(Cpu*c){ /* socket */
    N24(ws_socket_fail);
    if(!wsa_ready(c)){ ret_s(c,SOCKET_ERROR,3); return; }
    wsa_error=10050; ret_s(c,SOCKET_ERROR,3); } /* WSAENETDOWN */
void ac4_boot_WS2_32_Ordinal3(Cpu*c){ /* closesocket */
    /* phase324: ac4_metal_closesocket_ready_ok inlined;
     * no wsa_ready check, so before WSAStartup (or
     * after last WSACleanup) WSAENOTSOCK returned
     * instead of WSANOTINITIALISED. Initialised exact
     * prior; uninitialised wsa_ready fails 10093. */
    if(!wsa_ready(c)){ ret_s(c,SOCKET_ERROR,1); return; }
    /* No socket was ever created offline: closing anything is
     * WSAENOTSOCK (was success, hiding guest double-close). */
    N24(ws_close_bad); wsa_error=10038; ret_s(c,SOCKET_ERROR,1); }
void ac4_boot_WS2_32_Ordinal9(Cpu*c){ uint32_t v=arg(c,0)&0xffff;
    ret_s(c,(v>>8)|((v&0xff)<<8),1); } /* htons */
void ac4_boot_WS2_32_Ordinal15(Cpu*c){ ac4_boot_WS2_32_Ordinal9(c); } /* ntohs */
void ac4_boot_WS2_32_Ordinal8(Cpu*c){ uint32_t v=arg(c,0);
    ret_s(c,((v&0xff)<<24)|((v&0xff00)<<8)|((v>>8)&0xff00)|(v>>24),1); } /* htonl */
void ac4_boot_WS2_32_Ordinal14(Cpu*c){ ac4_boot_WS2_32_Ordinal8(c); } /* ntohl */
static int parse_ipv4(const char*s,uint32_t*out){
    /* BSD inet_addr forms: a, a.b, a.b.c, a.b.c.d with per-part
     * range rules; decimal only (guest passes dotted decimal). */
    unsigned long parts[4]; int n=0; const char*p=s;
    if(!s||!*s) return 0;
    while(n<4){
        if(*p<'0'||*p>'9') return 0;
        unsigned long v=0;
        while(*p>='0'&&*p<='9'){ v=v*10+(unsigned long)(*p-'0');
            if(v>0xfffffffful) return 0; p++; }
        parts[n++]=v;
        if(*p=='.'){ p++; if(n==4) return 0; continue; }
        break; }
    if(*p) return 0;
    uint32_t a,b,c2,d;
    if(n==1){ a=(uint32_t)(parts[0]>>24); b=(uint32_t)(parts[0]>>16)&0xff;
              c2=(uint32_t)(parts[0]>>8)&0xff; d=(uint32_t)parts[0]&0xff; }
    else if(n==2){ if(parts[0]>255||parts[1]>0xffffff) return 0;
              a=(uint32_t)parts[0]; b=(uint32_t)(parts[1]>>16);
              c2=(uint32_t)(parts[1]>>8)&0xff; d=(uint32_t)parts[1]&0xff; }
    else if(n==3){ if(parts[0]>255||parts[1]>255||parts[2]>0xffff) return 0;
              a=(uint32_t)parts[0]; b=(uint32_t)parts[1];
              c2=(uint32_t)(parts[2]>>8); d=(uint32_t)parts[2]&0xff; }
    else { for(int i=0;i<4;i++) if(parts[i]>255) return 0;
              a=(uint32_t)parts[0]; b=(uint32_t)parts[1];
              c2=(uint32_t)parts[2]; d=(uint32_t)parts[3]; }
    *out=a|(b<<8)|(c2<<16)|(d<<24); return 1; }
void ac4_boot_WS2_32_Ordinal10(Cpu*c){ /* inet_addr */
    char s[64]; uint32_t v;
    if(gstr(c,arg(c,0),s,sizeof s)>=0&&parse_ipv4(s,&v)){
        N24(ws_addr_ok); ret_s(c,v,1); }
    else { N24(ws_addr_bad); ret_s(c,SOCKET_ERROR,1); } }
static uint32_t inet_ntoa_buf;
void ac4_boot_WS2_32_Ordinal11(Cpu*c){ /* inet_ntoa (was inet_addr!) */
    uint32_t v=arg(c,0); char s[32];
    snprintf(s,sizeof s,"%u.%u.%u.%u",v&0xff,(v>>8)&0xff,(v>>16)&0xff,v>>24);
    /* Real inet_ntoa returns a per-thread static buffer; one
     * cached guest buffer, rewritten per call (no leak). */
    if(!inet_ntoa_buf) inet_ntoa_buf=ac4_heap_alloc(c,32,1);
    if(inet_ntoa_buf) put_str(c,inet_ntoa_buf,s,32);
    N24(ws_addr_ok); ret_s(c,inet_ntoa_buf,1); }
void ac4_boot_WS2_32_Ordinal12(Cpu*c){
    /* Ordinal12 evidence from boot trace: 1 arg IP dword, char*
     * expected (inet_ntoa), not ioctlsocket. Kept exactly. */
    ac4_boot_WS2_32_Ordinal11(c); }
void ac4_boot_WS2_32_Ordinal57(Cpu*c){ /* gethostname */
    if(!wsa_ready(c)){ ret_s(c,SOCKET_ERROR,2); return; }
    /* phase163: declared length was checked but not
     * the guest span; "iphone"+NUL must fit guest */
    if(!arg(c,0)||arg(c,1)<8||!gok(c,arg(c,0),7)){
        wsa_error=10014;
        ret_s(c,SOCKET_ERROR,2); return; }
    put_str(c,arg(c,0),"iphone",arg(c,1)); ret_s(c,0,2); }
static uint32_t hostent_local;
void ac4_boot_WS2_32_Ordinal52(Cpu*c){ /* gethostbyname */
    /* phase311: ac4_metal_gethostbyname_name_ok
     * inlined; arg0 name non-NULL unreadable was never
     * checked: gstr failed, name stayed empty, local
     * test passed and a hostent success returned.
     * NULL/readable exact prior; non-NULL unreadable
     * WSAEFAULT returning NULL, nothing written. */
    if(arg(c,0)&&!gok(c,arg(c,0),1)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,0,1); return; }
    char name[128]; name[0]=0; gstr(c,arg(c,0),name,sizeof name);
    int local=!name[0]||ci_eq_b(name,"localhost")||
              ci_eq_b(name,"iphone")||!strcmp(name,"127.0.0.1");
    if(!wsa_ready(c)){ ret_s(c,0,1); return; }
    /* phase354: ac4_metal_gethostbyname_name_value_ok
     * inlined; an empty name string was treated like
     * NULL (name stayed empty, local test passed,
     * hostent success returned), although the
     * documented name is a host name or dotted-
     * address string and an empty string is neither.
     * NULL / non-empty name exact prior (phase311
     * unreadable and wsa_ready precedence above kept);
     * empty name WSAHOST_NOT_FOUND(11001) returning
     * NULL, same class as phase349 empty node. */
    if(arg(c,0)&&gok(c,arg(c,0),1)&&!c->mem[arg(c,0)]){
        N24(ws_host_remote); wsa_error=11001;
        ret_s(c,0,1); return; }
    if(!local){ N24(ws_host_remote); wsa_error=11001;
        ret_s(c,0,1); return; } /* WSAHOST_NOT_FOUND offline */
    N24(ws_host_local);
    if(!hostent_local){
        uint32_t he=ac4_heap_alloc(c,64,1);
        uint32_t nm=guest_dup(c,"iphone");
        uint32_t addr=ac4_heap_alloc(c,4,1);
        uint32_t list=ac4_heap_alloc(c,8,1);
        if(addr) mem_w32(c,addr,0x0100007fu); /* 127.0.0.1 net order */
        if(list){ mem_w32(c,list,addr); mem_w32(c,list+4,0); }
        if(he){ mem_w32(c,he,nm); mem_w32(c,he+4,0);
            mem_w16(c,he+8,2); mem_w16(c,he+10,4);
            mem_w32(c,he+12,list); }
        /* phase158: cache/publish only a complete
         * hostent; partial alloc failure returns 0
         * (WSAENOBUFS) and a later call can retry. */
        if(he&&nm&&addr&&list) /* ac4_metal_all_ok */
            hostent_local=he;
        else wsa_error=10055; }
    ret_s(c,hostent_local,1); }
void ac4_boot_WS2_32_Ordinal151(Cpu*c){ /* __WSAFDIsSet(fd,fd_set*) */
    uint32_t set=arg(c,1);
    if(!gok(c,set,4)){ ret_s(c,0,2); return; }
    uint32_t n=mem_r32(c,set); if(n>64)n=64;
    for(uint32_t i=0;i<n;i++)
        if(gok(c,set,8+4*i)&&mem_r32(c,set+4+4*i)==arg(c,0)){
            ret_s(c,1,2); return; }
    ret_s(c,0,2); }
#define WSA_FAIL(name,n) void ac4_boot_##name(Cpu*c){ \
    if(!wsa_ready(c)){ ret_s(c,SOCKET_ERROR,n); return; } \
    wsa_error=10050; ret_s(c,SOCKET_ERROR,n); }
void ac4_boot_WS2_32_Ordinal1(Cpu*c){ /* accept */
    /* phase284: ac4_metal_accept_len_ok inlined;
     * (s,addr,addrlen): a non-NULL unreadable arg2 was
     * never checked, then WSAENETDOWN returned.
     * NULL/readable exact prior; non-NULL unreadable
     * WSAEFAULT. */
    if(arg(c,2)&&!gok(c,arg(c,2),4)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,3); return; }
    /* phase304: ac4_metal_accept_addr_ok inlined;
     * declared arg1 addr span (*arg2 bytes) was never
     * checked, then WSAENETDOWN returned. NULL addrlen /
     * *addrlen 0 / fully readable span exact prior;
     * nonzero span not fitting guest WSAEFAULT (gok
     * rejects NULL ptr and overflow). */
    if(arg(c,2)&&gok(c,arg(c,2),4)&&mem_r32(c,arg(c,2))&&
       !gok(c,arg(c,1),mem_r32(c,arg(c,2)))){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,3); return; }
    if(!wsa_ready(c)){ ret_s(c,SOCKET_ERROR,3); return; }
    wsa_error=10050; ret_s(c,SOCKET_ERROR,3); }
void ac4_boot_WS2_32_Ordinal2(Cpu*c){ /* bind */
    /* phase292: ac4_metal_bind_addr_ok inlined;
     * (s,addr,addrlen): declared arg1/arg2 span was
     * never checked, then WSAENETDOWN returned.
     * addrlen 0 / fully readable span exact prior;
     * nonzero span not fitting guest WSAEFAULT (gok
     * rejects NULL ptr and overflow). */
    if(arg(c,2)&&!gok(c,arg(c,1),arg(c,2))){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,3); return; }
    if(!wsa_ready(c)){ ret_s(c,SOCKET_ERROR,3); return; }
    wsa_error=10050; ret_s(c,SOCKET_ERROR,3); }
void ac4_boot_WS2_32_Ordinal4(Cpu*c){ /* connect */
    /* phase293: ac4_metal_connect_addr_ok inlined;
     * (s,addr,addrlen): declared arg1/arg2 span was
     * never checked, then WSAENETDOWN returned.
     * addrlen 0 / fully readable span exact prior;
     * nonzero span not fitting guest WSAEFAULT (gok
     * rejects NULL ptr and overflow). */
    if(arg(c,2)&&!gok(c,arg(c,1),arg(c,2))){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,3); return; }
    if(!wsa_ready(c)){ ret_s(c,SOCKET_ERROR,3); return; }
    wsa_error=10050; ret_s(c,SOCKET_ERROR,3); }
void ac4_boot_WS2_32_Ordinal5(Cpu*c){ /* getpeername */
    /* phase283: ac4_metal_getpeername_len_ok inlined;
     * (s,name,namelen): a non-NULL unreadable arg2 was
     * never checked, then WSAENETDOWN returned.
     * NULL/readable exact prior; non-NULL unreadable
     * WSAEFAULT. */
    if(arg(c,2)&&!gok(c,arg(c,2),4)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,3); return; }
    /* phase305: ac4_metal_getpeername_name_ok inlined;
     * declared arg1 name span (*arg2 bytes) was never
     * checked, then WSAENETDOWN returned. NULL namelen /
     * *namelen 0 / fully readable span exact prior;
     * nonzero span not fitting guest WSAEFAULT (gok
     * rejects NULL ptr and overflow). */
    if(arg(c,2)&&gok(c,arg(c,2),4)&&mem_r32(c,arg(c,2))&&
       !gok(c,arg(c,1),mem_r32(c,arg(c,2)))){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,3); return; }
    if(!wsa_ready(c)){ ret_s(c,SOCKET_ERROR,3); return; }
    wsa_error=10050; ret_s(c,SOCKET_ERROR,3); }
void ac4_boot_WS2_32_Ordinal6(Cpu*c){ /* getsockname */
    /* phase282: ac4_metal_getsockname_len_ok inlined;
     * (s,name,namelen): a non-NULL unreadable arg2 was
     * never checked, then WSAENETDOWN returned.
     * NULL/readable exact prior; non-NULL unreadable
     * WSAEFAULT. Same bound on WSOCK32 ordinal5 below. */
    if(arg(c,2)&&!gok(c,arg(c,2),4)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,3); return; }
    /* phase306: ac4_metal_getsockname_name_ok inlined;
     * declared arg1 name span (*arg2 bytes) was never
     * checked, then WSAENETDOWN returned. NULL namelen /
     * *namelen 0 / fully readable span exact prior;
     * nonzero span not fitting guest WSAEFAULT (gok
     * rejects NULL ptr and overflow). Same bound on
     * WSOCK32 ordinal5 below. */
    if(arg(c,2)&&gok(c,arg(c,2),4)&&mem_r32(c,arg(c,2))&&
       !gok(c,arg(c,1),mem_r32(c,arg(c,2)))){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,3); return; }
    if(!wsa_ready(c)){ ret_s(c,SOCKET_ERROR,3); return; }
    wsa_error=10050; ret_s(c,SOCKET_ERROR,3); }
void ac4_boot_WS2_32_Ordinal7(Cpu*c){ /* getsockopt */
    /* phase281: ac4_metal_getsockopt_len_ok inlined;
     * (s,level,optname,optval,optlen): a non-NULL
     * unreadable arg4 was never checked, then
     * WSAENETDOWN returned. NULL/readable exact
     * prior; non-NULL unreadable WSAEFAULT. */
    if(arg(c,4)&&!gok(c,arg(c,4),4)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,5); return; }
    /* phase303: ac4_metal_getsockopt_val_ok inlined;
     * declared arg3 optval span (*arg4 bytes) was never
     * checked, then WSAENETDOWN returned. NULL optlen /
     * *optlen 0 / fully readable span exact prior;
     * nonzero span not fitting guest WSAEFAULT (gok
     * rejects NULL ptr and overflow). */
    if(arg(c,4)&&gok(c,arg(c,4),4)&&mem_r32(c,arg(c,4))&&
       !gok(c,arg(c,3),mem_r32(c,arg(c,4)))){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,5); return; }
    if(!wsa_ready(c)){ ret_s(c,SOCKET_ERROR,5); return; }
    wsa_error=10050; ret_s(c,SOCKET_ERROR,5); }
WSA_FAIL(WS2_32_Ordinal13,2) /* listen */
void ac4_boot_WS2_32_Ordinal16(Cpu*c){ /* recv */
    /* phase295: ac4_metal_recv_buf_ok inlined;
     * (s,buf,len,flags): declared arg1/arg2 span was
     * never checked, then WSAENETDOWN returned.
     * len 0 / fully readable span exact prior;
     * nonzero span not fitting guest WSAEFAULT (gok
     * rejects NULL ptr and overflow). */
    if(arg(c,2)&&!gok(c,arg(c,1),arg(c,2))){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,4); return; }
    if(!wsa_ready(c)){ ret_s(c,SOCKET_ERROR,4); return; }
    wsa_error=10050; ret_s(c,SOCKET_ERROR,4); }
void ac4_boot_WS2_32_Ordinal17(Cpu*c){ /* recvfrom */
    /* phase297: ac4_metal_recvfrom_buf_ok inlined;
     * (s,buf,len,flags,from,fromlen): declared arg1/arg2
     * span was never checked (only arg5, phase285), then
     * WSAENETDOWN returned. len 0 / fully readable span
     * exact prior; nonzero span not fitting guest
     * WSAEFAULT (gok rejects NULL ptr and overflow). */
    if(arg(c,2)&&!gok(c,arg(c,1),arg(c,2))){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,6); return; }
    /* phase285: ac4_metal_recvfrom_len_ok inlined;
     * (s,buf,len,flags,from,fromlen): a non-NULL
     * unreadable arg5 was never checked, then
     * WSAENETDOWN returned. NULL/readable exact prior;
     * non-NULL unreadable WSAEFAULT. */
    if(arg(c,5)&&!gok(c,arg(c,5),4)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,6); return; }
    /* phase307: ac4_metal_recvfrom_from_ok inlined;
     * declared arg4 from span (*arg5 bytes) was never
     * checked, then WSAENETDOWN returned. NULL fromlen /
     * *fromlen 0 / fully readable span exact prior;
     * nonzero span not fitting guest WSAEFAULT (gok
     * rejects NULL ptr and overflow). Same bound on
     * WSARecvFrom arg5/arg6 below. */
    if(arg(c,5)&&gok(c,arg(c,5),4)&&mem_r32(c,arg(c,5))&&
       !gok(c,arg(c,4),mem_r32(c,arg(c,5)))){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,6); return; }
    if(!wsa_ready(c)){ ret_s(c,SOCKET_ERROR,6); return; }
    wsa_error=10050; ret_s(c,SOCKET_ERROR,6); }
void ac4_boot_WS2_32_Ordinal19(Cpu*c){ /* send */
    /* phase294: ac4_metal_send_buf_ok inlined;
     * (s,buf,len,flags): declared arg1/arg2 span was
     * never checked, then WSAENETDOWN returned.
     * len 0 / fully readable span exact prior;
     * nonzero span not fitting guest WSAEFAULT (gok
     * rejects NULL ptr and overflow). */
    if(arg(c,2)&&!gok(c,arg(c,1),arg(c,2))){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,4); return; }
    if(!wsa_ready(c)){ ret_s(c,SOCKET_ERROR,4); return; }
    wsa_error=10050; ret_s(c,SOCKET_ERROR,4); }
void ac4_boot_WS2_32_Ordinal20(Cpu*c){ /* sendto */
    /* phase296: ac4_metal_sendto_buf_ok inlined;
     * (s,buf,len,flags,to,tolen): declared arg1/arg2
     * span was never checked, then WSAENETDOWN
     * returned. len 0 / fully readable span exact
     * prior; nonzero span not fitting guest WSAEFAULT
     * (gok rejects NULL ptr and overflow). */
    if(arg(c,2)&&!gok(c,arg(c,1),arg(c,2))){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,6); return; }
    /* phase298: ac4_metal_sendto_addr_ok inlined;
     * declared arg4/arg5 to/tolen span was never
     * checked, then WSAENETDOWN returned. tolen 0 /
     * fully readable span exact prior; nonzero span
     * not fitting guest WSAEFAULT (gok rejects NULL
     * ptr and overflow). */
    if(arg(c,5)&&!gok(c,arg(c,4),arg(c,5))){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,6); return; }
    if(!wsa_ready(c)){ ret_s(c,SOCKET_ERROR,6); return; }
    wsa_error=10050; ret_s(c,SOCKET_ERROR,6); }
void ac4_boot_WS2_32_Ordinal21(Cpu*c){ /* setsockopt */
    /* phase290: ac4_metal_setsockopt_val_ok inlined;
     * (s,level,optname,optval,optlen): declared arg3/arg4
     * span was never checked, then WSAENETDOWN returned.
     * optlen 0 / fully readable span exact prior; nonzero
     * span not fitting guest WSAEFAULT (gok rejects NULL
     * ptr and overflow). */
    if(arg(c,4)&&!gok(c,arg(c,3),arg(c,4))){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,5); return; }
    if(!wsa_ready(c)){ ret_s(c,SOCKET_ERROR,5); return; }
    wsa_error=10050; ret_s(c,SOCKET_ERROR,5); }
void ac4_boot_WS2_32_Ordinal22(Cpu*c){ /* shutdown */
    if(!wsa_ready(c)){ ret_s(c,SOCKET_ERROR,2); return; }
    /* phase337: ac4_metal_shutdown_how_ok inlined;
     * how outside SD_RECEIVE(0)/SD_SEND(1)/
     * SD_BOTH(2) was ignored, then WSAENETDOWN
     * returned. Documented how exact prior;
     * other how WSAEINVAL. Same bound on
     * WSOCK32 ordinal22 below. */
    if(!((int32_t)arg(c,1)>=0&&(int32_t)arg(c,1)<=2)){
        wsa_error=10022; /* WSAEINVAL */
        ret_s(c,SOCKET_ERROR,2); return; }
    wsa_error=10050; ret_s(c,SOCKET_ERROR,2); }
void ac4_boot_WS2_32_Ordinal18(Cpu*c){ /* select */
    N24(ws_select);
    if(!wsa_ready(c)){ ret_s(c,SOCKET_ERROR,5); return; }
    /* Any fd in the sets is not a real socket offline. Empty
     * sets + timeout = sleep-then-0 (real select semantics);
     * was instant WSAENETDOWN, a busy-loop/error-path trigger. */
    int any=0;
    for(int a=1;a<=3;a++){ uint32_t set=arg(c,a);
        if(gok(c,set,4)&&mem_r32(c,set)) any=1; }
    if(any){ wsa_error=10038; ret_s(c,SOCKET_ERROR,5); return; }
    /* phase308: ac4_metal_select_fdset_ok inlined;
     * arg1-arg3 fd_set non-NULL unreadable (fd_count
     * word) was silently treated as empty, then timeout
     * 0 returned. NULL/readable exact prior (nonempty
     * readable still WSAENOTSOCK above); non-NULL
     * unreadable WSAEFAULT before any write/sleep. */
    for(int a=1;a<=3;a++)
        if(arg(c,a)&&!gok(c,arg(c,a),4)){
            wsa_error=10014; /* WSAEFAULT */
            ret_s(c,SOCKET_ERROR,5); return; }
    /* phase288: ac4_metal_select_timeout_ok inlined;
     * arg4 timeval non-NULL unreadable (8 bytes) was
     * silently ignored, then timeout 0 returned.
     * NULL/readable exact prior; non-NULL unreadable
     * WSAEFAULT before any write/sleep. */
    if(arg(c,4)&&!gok(c,arg(c,4),8)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,5); return; }
    uint32_t tv=arg(c,4);
    /* phase334: ac4_metal_select_timeout_value_ok
     * inlined; a negative tv_sec/tv_usec was treated
     * as an expired timeout, zeroed, success 0.
     * Non-negative exact prior; either negative
     * WSAEINVAL before any write/sleep. */
    if(gok(c,tv,8)&&((int32_t)mem_r32(c,tv)<0||
                     (int32_t)mem_r32(c,tv+4)<0)){
        wsa_error=10022; /* WSAEINVAL */
        ret_s(c,SOCKET_ERROR,5); return; }
    if(gok(c,tv,8)){
        int64_t us=(int64_t)(int32_t)mem_r32(c,tv)*1000000+
                   (int32_t)mem_r32(c,tv+4);
        if(us>0){ if(us>100000)us=100000; /* cap 100ms: guest
            thread must not park unbounded in a shim */
            struct timespec ts; ts.tv_sec=us/1000000;
            ts.tv_nsec=(long)(us%1000000)*1000l;
            nanosleep(&ts,NULL); }
        mem_w32(c,tv,0); mem_w32(c,tv+4,0); }
    N24(ws_select_timeout);
    ret_s(c,0,5); }
void ac4_boot_WS2_32_Ordinal101(Cpu*c){ ret_s(c,0,0); }
void ac4_boot_getaddrinfo(Cpu*c){
    /* phase312: ac4_metal_getaddrinfo_node_ok inlined;
     * arg0 node non-NULL unreadable was never checked:
     * gstr failed, node stayed empty, local test passed
     * and a loopback success returned. NULL/readable
     * exact prior; non-NULL unreadable WSAEFAULT,
     * nothing written (not even *res). */
    if(arg(c,0)&&!gok(c,arg(c,0),1)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,10014,4); return; }
    /* phase313: ac4_metal_getaddrinfo_service_ok inlined;
     * arg1 service non-NULL unreadable was never checked:
     * gstr failed, svc stayed empty, port 0, loopback
     * success returned. NULL/readable exact prior;
     * non-NULL unreadable WSAEFAULT, nothing written. */
    if(arg(c,1)&&!gok(c,arg(c,1),1)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,10014,4); return; }
    /* phase314: ac4_metal_getaddrinfo_hints_ok inlined;
     * arg2 hints non-NULL unreadable was never checked:
     * per-field gok fallbacks supplied defaults and a
     * loopback success returned. NULL/readable exact
     * prior; non-NULL unreadable WSAEFAULT, nothing
     * written. */
    if(arg(c,2)&&!gok(c,arg(c,2),4)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,10014,4); return; }
    /* phase315: ac4_metal_getaddrinfo_res_ok inlined;
     * arg3 res is the required result out-pointer and
     * was never checked: NULL/unreadable fell through
     * to the phase164 fallback returning 11001 after
     * allocating. Readable slot exact prior;
     * NULL/unreadable WSAEFAULT, nothing written. */
    if(!gok(c,arg(c,3),4)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,10014,4); return; }
    /* phase326: ac4_metal_getaddrinfo_ready_ok
     * inlined; Winsock initialisation was never
     * checked, so before WSAStartup (or after last
     * WSACleanup) *res was written, memory allocated
     * and loopback success (or 11001) returned
     * instead of WSANOTINITIALISED. Pointer checks
     * above keep precedence; initialised exact
     * prior; uninitialised wsa_ready fails 10093
     * before any write/alloc. */
    if(!wsa_ready(c)){ ret_s(c,10093,4); return; }
    /* phase322: ac4_metal_getaddrinfo_node_service_ok
     * inlined; node and service both NULL was never
     * checked, so node stayed empty, the local test
     * passed and loopback success returned. Either
     * pointer given exact prior; both NULL 11001
     * with *res cleared (slot proven readable by
     * phase315), before any alloc. */
    if(!arg(c,0)&&!arg(c,1)){
        mem_w32(c,arg(c,3),0);
        wsa_error=11001; /* EAI_NONAME class */
        ret_s(c,11001,4); return; }
    /* (node, service, hints, res): localhost/numeric resolves to
     * loopback offline; anything else EAI_NONAME with *res=NULL
     * (was garbage for the guest's freeaddrinfo). */
    /* phase335: ac4_metal_getaddrinfo_family_ok
     * inlined; hints ai_family other than AF_UNSPEC/
     * AF_INET was ignored and an AF_INET loopback
     * success returned. No hints / unreadable family
     * word / AF_UNSPEC / AF_INET exact prior; other
     * readable family EAI_FAMILY(10047), *res cleared
     * (slot proven readable phase315), before alloc. */
    if(arg(c,2)&&gok(c,arg(c,2),8)&&
       !((int32_t)mem_r32(c,arg(c,2)+4)==0||
         (int32_t)mem_r32(c,arg(c,2)+4)==2)){
        mem_w32(c,arg(c,3),0);
        wsa_error=10047; /* EAI_FAMILY */
        ret_s(c,10047,4); return; }
    /* phase336: ac4_metal_getaddrinfo_socktype_ok
     * inlined; hints ai_socktype outside documented
     * 0..5 was copied into the result and loopback
     * success returned. No hints / unreadable
     * socktype word / documented socktype exact
     * prior; other readable socktype
     * EAI_SOCKTYPE(10044), *res cleared (slot
     * proven readable phase315), before alloc. */
    if(arg(c,2)&&gok(c,arg(c,2),12)&&
       !((int32_t)mem_r32(c,arg(c,2)+8)>=0&&
         (int32_t)mem_r32(c,arg(c,2)+8)<=5)){
        mem_w32(c,arg(c,3),0);
        wsa_error=10044; /* EAI_SOCKTYPE */
        ret_s(c,10044,4); return; }
    /* phase338: ac4_metal_getaddrinfo_protocol_ok
     * inlined; hints ai_protocol outside the IP
     * protocol-number range 0..255 was copied
     * into the result and loopback success
     * returned. No hints / unreadable protocol
     * word / protocol 0..255 exact prior; other
     * readable protocol WSAEPROTONOSUPPORT
     * (10043), *res cleared (slot proven readable
     * phase315), before alloc. */
    if(arg(c,2)&&gok(c,arg(c,2),16)&&
       !((int32_t)mem_r32(c,arg(c,2)+12)>=0&&
         (int32_t)mem_r32(c,arg(c,2)+12)<=255)){
        mem_w32(c,arg(c,3),0);
        wsa_error=10043; /* WSAEPROTONOSUPPORT */
        ret_s(c,10043,4); return; }
    /* phase339: ac4_metal_getaddrinfo_flags_ok
     * inlined; hints ai_flags unknown bits (outside
     * documented AI_* mask 0xfcd0f; phase345 added
     * documented DISABLE_IDN_ENCODING 0x80000 and
     * phase347 documented NUMERICSERV 0x08, both
     * left out of the phase339 mask, the latter
     * making phase343 handling unreachable) and
     * FQDN with
     * CANONNAME were copied into the result and
     * loopback success returned. No hints /
     * unreadable flags word / documented flags
     * exact prior; other readable flags
     * EAI_BADFLAGS/WSAEINVAL(10022), *res cleared
     * (slot proven readable phase315), before
     * alloc. */
    if(arg(c,2)&&gok(c,arg(c,2),4)&&
       !(!(mem_r32(c,arg(c,2))&~0xfcd0fu)&&
         !((mem_r32(c,arg(c,2))&0x20000u)&&
           (mem_r32(c,arg(c,2))&0x02u)))){
        mem_w32(c,arg(c,3),0);
        wsa_error=10022; /* EAI_BADFLAGS */
        ret_s(c,10022,4); return; }
    /* phase340: ac4_metal_getaddrinfo_tail_ok
     * inlined; hints ai_addrlen/ai_canonname/
     * ai_addr/ai_next (+16..+28) must be zero/NULL
     * in the documented hints contract but were
     * never checked, so nonzero values were ignored
     * and loopback success returned. No hints /
     * tail not fully readable / all-zero tail exact
     * prior; other readable tail
     * EAI_BADFLAGS/WSAEINVAL(10022), *res cleared
     * (slot proven readable phase315), before
     * alloc. */
    if(arg(c,2)&&gok(c,arg(c,2),32)&&
       (mem_r32(c,arg(c,2)+16)||mem_r32(c,arg(c,2)+20)||
        mem_r32(c,arg(c,2)+24)||mem_r32(c,arg(c,2)+28))){
        mem_w32(c,arg(c,3),0);
        wsa_error=10022; /* EAI_BADFLAGS */
        ret_s(c,10022,4); return; }
    /* phase341: ac4_metal_getaddrinfo_canon_node_ok
     * inlined; AI_CANONNAME/AI_FQDN with node NULL
     * (service given; both-NULL keeps phase322
     * precedence above) was never checked, so node
     * stayed empty and loopback success returned.
     * Node given / no hints / unreadable flags word
     * / neither bit exact prior; other readable
     * flags WSANO_RECOVERY(11003), *res cleared
     * (slot proven readable phase315), before
     * alloc. */
    if(!arg(c,0)&&arg(c,2)&&gok(c,arg(c,2),4)&&
       (mem_r32(c,arg(c,2))&0x20002u)){
        mem_w32(c,arg(c,3),0);
        wsa_error=11003; /* WSANO_RECOVERY */
        ret_s(c,11003,4); return; }
    /* phase342: ac4_metal_getaddrinfo_numeric_host_ok
     * inlined; AI_NUMERICHOST with node NULL, empty
     * or a name was never checked, so the local test
     * passed and loopback success returned. No hints
     * / unreadable flags word / bit clear / numeric
     * node exact prior; other readable flags
     * EAI_NONAME/WSAHOST_NOT_FOUND(11001), *res
     * cleared (slot proven readable phase315),
     * before alloc. */
    if(arg(c,2)&&gok(c,arg(c,2),4)&&
       (mem_r32(c,arg(c,2))&0x04u)){
        char nbuf[128]; nbuf[0]=0; uint32_t ndummy=0;
        int numeric=arg(c,0)&&
            gstr(c,arg(c,0),nbuf,sizeof nbuf)>=0&&
            parse_ipv4(nbuf,&ndummy);
        if(!numeric){
            mem_w32(c,arg(c,3),0);
            wsa_error=11001; /* EAI_NONAME */
            ret_s(c,11001,4); return; } }
    /* phase343: ac4_metal_getaddrinfo_numeric_serv_ok
     * inlined; AI_NUMERICSERV with service NULL,
     * empty or a name was never checked, so atoi
     * supplied port 0 and loopback success returned.
     * No hints / unreadable flags word / bit clear /
     * numeric service exact prior; other readable
     * flags EAI_NONAME/WSAHOST_NOT_FOUND(11001),
     * *res cleared (slot proven readable phase315),
     * before alloc. */
    if(arg(c,2)&&gok(c,arg(c,2),4)&&
       (mem_r32(c,arg(c,2))&0x08u)){
        char sbuf[32]; sbuf[0]=0;
        int numeric=arg(c,1)&&
            gstr(c,arg(c,1),sbuf,sizeof sbuf)>=0&&sbuf[0];
        for(int i=0;numeric&&sbuf[i];i++)
            if(sbuf[i]<'0'||sbuf[i]>'9') numeric=0;
        if(!numeric){
            mem_w32(c,arg(c,3),0);
            wsa_error=11001; /* EAI_NONAME */
            ret_s(c,11001,4); return; } }
    /* phase344: ac4_metal_getaddrinfo_port_ok inlined;
     * an all-digits service above 65535 was never
     * range-checked, so atoi plus the uint16_t cast
     * wrapped the port and loopback success returned.
     * Non-numeric service / numeric 0..65535 exact
     * prior; numeric above 65535 EAI_NONAME/
     * WSAHOST_NOT_FOUND(11001), *res cleared (slot
     * proven readable phase315), before alloc.
     * Accumulation caps above 65535, no overflow. */
    if(arg(c,1)){
        char pbuf[32]; pbuf[0]=0;
        int numeric=gstr(c,arg(c,1),pbuf,sizeof pbuf)>=0&&pbuf[0];
        int32_t value=0;
        for(int i=0;numeric&&pbuf[i];i++){
            if(pbuf[i]<'0'||pbuf[i]>'9') numeric=0;
            else if(value<=65535)
                value=value*10+(pbuf[i]-'0'); }
        if(numeric&&value>65535){
            mem_w32(c,arg(c,3),0);
            wsa_error=11001; /* EAI_NONAME */
            ret_s(c,11001,4); return; } }
    /* phase349: ac4_metal_getaddrinfo_node_name_ok
     * inlined; an empty node string was treated
     * like NULL (node stayed empty, local test
     * passed, loopback success returned), although
     * only a NULL pNodeName has the documented
     * loopback/wildcard meaning and an empty name
     * does not resolve. NULL / non-empty node exact
     * prior; empty node EAI_NONAME/
     * WSAHOST_NOT_FOUND(11001), *res cleared (slot
     * proven readable phase315), before alloc. */
    if(arg(c,0)&&gok(c,arg(c,0),1)&&!c->mem[arg(c,0)]){
        mem_w32(c,arg(c,3),0);
        wsa_error=11001; /* EAI_NONAME */
        ret_s(c,11001,4); return; }
    /* phase350: ac4_metal_getaddrinfo_service_name_ok
     * inlined; an empty service string was treated
     * like NULL (svc stayed empty, atoi port 0,
     * loopback success returned), although only a
     * NULL pServiceName means not provided and an
     * empty string is neither a service alias nor
     * a port number. NULL / non-empty service exact
     * prior; empty service EAI_NONAME/
     * WSAHOST_NOT_FOUND(11001), *res cleared (slot
     * proven readable phase315), before alloc. */
    if(arg(c,1)&&gok(c,arg(c,1),1)&&!c->mem[arg(c,1)]){
        mem_w32(c,arg(c,3),0);
        wsa_error=11001; /* EAI_NONAME */
        ret_s(c,11001,4); return; }
    /* phase351: ac4_metal_getaddrinfo_service_sign_ok
     * inlined; a service starting with '-' escaped
     * the phase344 all-digits range check, matched
     * no documented alias, and atoi plus the
     * uint16_t cast wrapped "-1" to port 65535
     * with loopback success returned, although a
     * service is an alias or a non-negative port
     * number. NULL / non-dash service exact prior;
     * dash-leading service EAI_NONAME/
     * WSAHOST_NOT_FOUND(11001), *res cleared (slot
     * proven readable phase315), before alloc. */
    if(arg(c,1)&&gok(c,arg(c,1),1)&&c->mem[arg(c,1)]=='-'){
        mem_w32(c,arg(c,3),0);
        wsa_error=11001; /* EAI_NONAME */
        ret_s(c,11001,4); return; }
    char node[128]; node[0]=0;
    if(arg(c,0)) gstr(c,arg(c,0),node,sizeof node);
    uint32_t res=arg(c,3);
    if(gok(c,res,4)) mem_w32(c,res,0);
    uint32_t ip=0x0100007fu; int local=0;
    /* phase346: ac4_metal_getaddrinfo_passive_wildcard
     * inlined; AI_PASSIVE with node NULL returned
     * loopback 127.0.0.1 instead of the documented
     * wildcard 0.0.0.0. Node given (including empty)
     * / no hints / unreadable flags word / bit clear
     * exact prior; readable passive flags with NULL
     * node select INADDR_ANY. */
    if(!arg(c,0)&&arg(c,2)&&gok(c,arg(c,2),4)&&
       (mem_r32(c,arg(c,2))&0x01u)) ip=0;
    if(!node[0]||ci_eq_b(node,"localhost")||ci_eq_b(node,"iphone"))
        local=1;
    else if(parse_ipv4(node,&ip)) local=1;
    if(!local){ N24(ws_gai_remote); wsa_error=11001;
        ret_s(c,11001,4); return; }
    N24(ws_gai_local);
    uint32_t ai=ac4_heap_alloc(c,32,1);      /* addrinfo (32-bit) */
    uint32_t sa=ac4_heap_alloc(c,16,1);      /* sockaddr_in */
    /* phase352: ac4_metal_getaddrinfo_canonname_
     * wanted inlined; ai_canonname was always
     * published, although Microsoft docs make it
     * valid only with AI_CANONNAME/AI_FQDN in the
     * hints ai_flags and NULL otherwise (including
     * no hints). Canon alloc is last, so ai/sa
     * addresses are unchanged; wanted case exact
     * prior, otherwise ai_canonname NULL. */
    uint32_t canon=(arg(c,2)&&gok(c,arg(c,2),4)&&
        (mem_r32(c,arg(c,2))&0x20002u))?
        guest_dup(c,node[0]?node:"localhost"):0;
    uint16_t port=0;
    if(arg(c,1)){ char svc[32]; svc[0]=0;
        gstr(c,arg(c,1),svc,sizeof svc);
        /* phase348: ac4_metal_getaddrinfo_service_
         * name_port inlined; a documented service
         * name alias ("http"=80 per Microsoft docs)
         * went through atoi and returned port 0.
         * Numeric/NULL/unknown-name exact prior;
         * known alias selects its documented port. */
        int named=-1;
        if(ci_eq_b(svc,"echo")) named=7;
        else if(ci_eq_b(svc,"discard")) named=9;
        else if(ci_eq_b(svc,"daytime")) named=13;
        else if(ci_eq_b(svc,"ftp")) named=21;
        else if(ci_eq_b(svc,"ssh")) named=22;
        else if(ci_eq_b(svc,"telnet")) named=23;
        else if(ci_eq_b(svc,"smtp")) named=25;
        else if(ci_eq_b(svc,"domain")) named=53;
        else if(ci_eq_b(svc,"bootps")) named=67;
        else if(ci_eq_b(svc,"bootpc")) named=68;
        else if(ci_eq_b(svc,"tftp")) named=69;
        else if(ci_eq_b(svc,"gopher")) named=70;
        else if(ci_eq_b(svc,"finger")) named=79;
        else if(ci_eq_b(svc,"http")) named=80;
        else if(ci_eq_b(svc,"kerberos")) named=88;
        else if(ci_eq_b(svc,"pop3")) named=110;
        else if(ci_eq_b(svc,"ntp")) named=123;
        else if(ci_eq_b(svc,"imap")) named=143;
        else if(ci_eq_b(svc,"snmp")) named=161;
        else if(ci_eq_b(svc,"ldap")) named=389;
        else if(ci_eq_b(svc,"https")) named=443;
        else if(ci_eq_b(svc,"microsoft-ds")) named=445;
        else if(ci_eq_b(svc,"submission")) named=587;
        else if(ci_eq_b(svc,"ldaps")) named=636;
        else if(ci_eq_b(svc,"imaps")) named=993;
        else if(ci_eq_b(svc,"pop3s")) named=995;
        else if(ci_eq_b(svc,"socks")) named=1080;
        else if(ci_eq_b(svc,"mysql")) named=3306;
        else if(ci_eq_b(svc,"rdp")) named=3389;
        port=(uint16_t)(named>=0?named:atoi(svc)); }
    if(sa){ mem_w16(c,sa,2); /* AF_INET */
        mem_w16(c,sa+2,(uint16_t)((port>>8)|((port&0xff)<<8)));
        mem_w32(c,sa+4,ip); }
    if(ai){ uint32_t hints=arg(c,2);
        mem_w32(c,ai,gok(c,hints,4)?mem_r32(c,hints):0);
        mem_w32(c,ai+4,2);                   /* ai_family */
        mem_w32(c,ai+8,gok(c,hints,12)?mem_r32(c,hints+8):1); /* phase146 */
        mem_w32(c,ai+12,gok(c,hints,16)?mem_r32(c,hints+12):0); /* phase146 */
        mem_w32(c,ai+16,16);                 /* ai_addrlen */
        mem_w32(c,ai+20,canon);              /* ai_canonname */
        mem_w32(c,ai+24,sa);                 /* ai_addr */
        mem_w32(c,ai+28,0); }                /* ai_next */
    /* phase158: success needs ai_addr too (canonname
     * may be null); sockaddr alloc failure keeps
     * *res=0 and the existing 11001 error. */
    int res_ok=gok(c,res,4);
    if(ai&&sa&&res_ok) mem_w32(c,res,ai);
    ret_s(c,(ai&&sa&&res_ok)?0:11001,4); } /* phase164 */
void ac4_boot_freeaddrinfo(Cpu*c){
    /* phase333: ac4_metal_freeaddrinfo_ready_ok
     * inlined; no wsa_ready check, so before
     * WSAStartup (or after last WSACleanup) the
     * call silently succeeded with stale last-error
     * instead of WSANOTINITIALISED. Initialised
     * exact prior; uninitialised wsa_ready sets
     * 10093 (void return kept). */
    (void)wsa_ready(c);
    ret_s(c,0,1); }
void ac4_boot_getnameinfo(Cpu*c){
    /* (sa, salen, host, hostlen, serv, servlen, flags): numeric
     * formatting for AF_INET; buffers always written/cleared. */
    N24(ws_gni);
    uint32_t sa=arg(c,0),host=arg(c,2),hostlen=arg(c,3);
    uint32_t serv=arg(c,4),servlen=arg(c,5);
    /* phase316: ac4_metal_getnameinfo_sa_ok inlined;
     * arg0 sa is a required in-pointer and was never
     * distinguished: NULL/unreadable 16-byte sockaddr
     * returned 11001 after clearing host/serv.
     * Readable sa exact prior; NULL/unreadable
     * WSAEFAULT before any write. */
    if(!gok(c,sa,16)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,10014,7); return; }
    /* phase317: ac4_metal_getnameinfo_host_ok inlined;
     * arg2/arg3 host/hostlen declared span was never
     * checked before clearing buffers, so a NULL or
     * guest-unfitting host span could clear serv, write
     * a partial host prefix, then return 11001 or a late
     * WSAEFAULT. hostlen 0 / fully readable span exact
     * prior; nonzero unfitting span WSAEFAULT before
     * any write. */
    if(hostlen&&!gok(c,host,hostlen)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,10014,7); return; }
    /* phase318: ac4_metal_getnameinfo_serv_ok inlined;
     * arg4/arg5 serv/servlen declared span was never
     * checked before clearing buffers, so a NULL or
     * guest-unfitting serv span could clear host, write
     * a partial serv prefix, then return 11001 or a late
     * WSAEFAULT. servlen 0 / fully readable span exact
     * prior; nonzero unfitting span WSAEFAULT before
     * any write. */
    if(servlen&&!gok(c,serv,servlen)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,10014,7); return; }
    /* phase319: ac4_metal_getnameinfo_outs_ok inlined;
     * hostlen 0 and servlen 0 was never checked, so a
     * call requesting neither output buffer formatted
     * the address and returned success 0. Either
     * length nonzero exact prior; both zero WSAEINVAL
     * before any write. */
    if(!hostlen&&!servlen){
        wsa_error=10022; /* WSAEINVAL */
        ret_s(c,10022,7); return; }
    /* phase320: ac4_metal_getnameinfo_salen_ok inlined;
     * arg1 salen was ignored, so a declared length
     * below sizeof(sockaddr_in)=16 still read the
     * 16-byte sa, cleared/wrote host/serv and returned
     * success or 11001 from bytes beyond the declared
     * sockaddr. salen>=16 exact prior; salen<16
     * WSAEINVAL before any write. */
    if(arg(c,1)<16){
        wsa_error=10022; /* WSAEINVAL */
        ret_s(c,10022,7); return; }
    /* phase321: ac4_metal_getnameinfo_flags_ok inlined;
     * arg6 flags was ignored, so unknown bits outside
     * the documented NI_* mask 0x1f still cleared/wrote
     * host/serv and returned success or 11001. Any
     * documented subset exact prior; unknown bits
     * WSAEINVAL before any write. */
    if(arg(c,6)&~0x1fu){
        wsa_error=10022; /* WSAEINVAL */
        ret_s(c,10022,7); return; }
    /* phase327: ac4_metal_getnameinfo_ready_ok
     * inlined; no wsa_ready check, so before
     * WSAStartup (or after last WSACleanup) host/serv
     * were cleared/written and success (or 11001)
     * returned instead of WSANOTINITIALISED. Pointer
     * checks keep precedence; initialised exact
     * prior; uninitialised wsa_ready fails 10093
     * before any write. */
    if(!wsa_ready(c)){ ret_s(c,10093,7); return; }
    if(host&&hostlen) put_str(c,host,"",hostlen);
    if(serv&&servlen) put_str(c,serv,"",servlen);
    if(mem_r16(c,sa)!=2){ wsa_error=11001;
        ret_s(c,11001,7); return; }
    uint32_t ip=mem_r32(c,sa+4);
    char hbuf[32],sbuf[32];
    snprintf(hbuf,sizeof hbuf,"%u.%u.%u.%u",ip&0xff,(ip>>8)&0xff,
             (ip>>16)&0xff,ip>>24);
    { uint16_t p=mem_r16(c,sa+2);
      unsigned int port=(unsigned)((p>>8)|((p&0xff)<<8));
      /* phase353: ac4_metal_getnameinfo_service_name
       * inlined; the service was always numeric,
       * although NI_NUMERICSERV(0x08) is the bit
       * requesting the numeric form and without it
       * the documented services-file name is
       * returned (80="http", reverse of phase348),
       * NI_DGRAM(0x10) selecting UDP over default
       * TCP. NI_NUMERICSERV set / no name for that
       * protocol exact prior numeric string; the
       * phase170 fit check below sees the name. */
      const char *sname=NULL;
      if(!(arg(c,6)&0x08u)){
        int dgram=(arg(c,6)&0x10u)!=0;
        if(port==7) sname="echo";
        else if(port==9) sname="discard";
        else if(port==13) sname="daytime";
        else if(port==21&&!dgram) sname="ftp";
        else if(port==22) sname="ssh";
        else if(port==23&&!dgram) sname="telnet";
        else if(port==25&&!dgram) sname="smtp";
        else if(port==53) sname="domain";
        else if(port==67&&dgram) sname="bootps";
        else if(port==68&&dgram) sname="bootpc";
        else if(port==69&&dgram) sname="tftp";
        else if(port==70&&!dgram) sname="gopher";
        else if(port==79&&!dgram) sname="finger";
        else if(port==80) sname="http";
        else if(port==88) sname="kerberos";
        else if(port==110&&!dgram) sname="pop3";
        else if(port==123&&dgram) sname="ntp";
        else if(port==143&&!dgram) sname="imap";
        else if(port==161&&dgram) sname="snmp";
        else if(port==389) sname="ldap";
        else if(port==443) sname="https";
        else if(port==445) sname="microsoft-ds";
        else if(port==587&&!dgram) sname="submission";
        else if(port==636) sname="ldaps";
        else if(port==993&&!dgram) sname="imaps";
        else if(port==995&&!dgram) sname="pop3s";
        else if(port==1080&&!dgram) sname="socks";
        else if(port==3306&&!dgram) sname="mysql";
        else if(port==3389) sname="rdp"; }
      if(sname) snprintf(sbuf,sizeof sbuf,"%s",sname);
      else snprintf(sbuf,sizeof sbuf,"%u",port); }
    /* phase170: whole string+NUL must fit cap+guest,
     * else partial numeric string reported success */
    /* ac4_metal_str_out_ok inlined via gok */
    if((hostlen&&(!host||strlen(hbuf)+1>hostlen||
            !gok(c,host,strlen(hbuf)+1)))||
       (servlen&&(!serv||strlen(sbuf)+1>servlen||
            !gok(c,serv,strlen(sbuf)+1)))){
        wsa_error=10014; ret_s(c,10014,7); return; }
    if(host&&hostlen) put_str(c,host,hbuf,hostlen);
    if(serv&&servlen) put_str(c,serv,sbuf,servlen);
    ret_s(c,0,7); }
void ac4_boot_WSAIoctl(Cpu*c){
    /* phase280: ac4_metal_wsa_ioctl_bytes_ok inlined;
     * (s,dwIoControlCode,lpvInBuffer,cbInBuffer,
     * lpvOutBuffer,cbOutBuffer,lpcbBytesReturned,...):
     * a non-NULL unreadable arg6 was silently skipped,
     * then WSAENETDOWN returned. NULL/readable exact
     * prior; non-NULL unreadable WSAEFAULT. */
    if(arg(c,6)&&!gok(c,arg(c,6),4)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,9); return; }
    /* phase289: ac4_metal_wsa_ioctl_outbuf_ok inlined;
     * arg4/arg5 lpvOutBuffer/cbOutBuffer declared span
     * was never checked, then WSAENETDOWN returned.
     * cb 0 / fully readable span exact prior; nonzero
     * span not fitting guest WSAEFAULT before any write
     * (gok rejects NULL ptr and overflow). */
    if(arg(c,5)&&!gok(c,arg(c,4),arg(c,5))){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,9); return; }
    /* phase291: ac4_metal_wsa_ioctl_inbuf_ok inlined;
     * arg2/arg3 lpvInBuffer/cbInBuffer declared span
     * was never checked, then WSAENETDOWN returned.
     * cb 0 / fully readable span exact prior; nonzero
     * span not fitting guest WSAEFAULT before any write
     * (gok rejects NULL ptr and overflow). */
    if(arg(c,3)&&!gok(c,arg(c,2),arg(c,3))){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,9); return; }
    /* phase309: ac4_metal_wsa_overlapped_arg_ok
     * inlined; arg7 lpOverlapped non-NULL unreadable
     * was never checked, then WSAENETDOWN returned.
     * NULL/readable exact prior; non-NULL unreadable
     * WSAEFAULT before any write. Same bound on
     * WSASendTo/WSARecvFrom arg7 below. */
    if(arg(c,7)&&!gok(c,arg(c,7),4)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,9); return; }
    if(!wsa_ready(c)){ ret_s(c,SOCKET_ERROR,9); return; }
    if(gok(c,arg(c,6),4)) mem_w32(c,arg(c,6),0); /* bytes returned */
    wsa_error=10050; ret_s(c,SOCKET_ERROR,9); }
void ac4_boot_WSAGetOverlappedResult(Cpu*c){
    N24(ws_overlapped);
    /* phase277: ac4_metal_wsa_overlapped_outs_ok inlined;
     * (s,lpOverlapped,lpcbTransfer,fWait,lpdwFlags): flags
     * zero was written to arg3 fWait, arg4 never written,
     * and NULL/unreadable required outs were skipped. */
    if(!(arg(c,2)&&gok(c,arg(c,2),4)&&
         arg(c,4)&&gok(c,arg(c,4),4))){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,0,5); return; }
    /* phase302: ac4_metal_wsa_overlapped_ptr_ok inlined;
     * arg1 lpOverlapped is a required pointer but was
     * never checked, then both outs written and 996
     * returned. Readable arg1 exact prior; NULL or
     * first word not fitting guest WSAEFAULT before any
     * write (gok rejects NULL and overflow). */
    if(!arg(c,1)||!gok(c,arg(c,1),4)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,0,5); return; }
    /* phase331: ac4_metal_wsa_overlapped_ready_ok
     * inlined; no wsa_ready check, so before
     * WSAStartup (or after last WSACleanup) both
     * outs were still written and 996 returned
     * instead of WSANOTINITIALISED (phases277/302
     * pointer checks above keep precedence).
     * Initialised exact prior; uninitialised
     * wsa_ready fails 10093, nothing written. */
    if(!wsa_ready(c)){ ret_s(c,0,5); return; }
    mem_w32(c,arg(c,2),0); /* cbTransferred */
    mem_w32(c,arg(c,4),0); /* flags */
    wsa_error=996; /* WSA_IO_INCOMPLETE */
    ret_s(c,0,5); }
static struct{uint32_t h; int signaled;} wsa_events[32];
static uint32_t wsa_event_next=0x90001;
void ac4_boot_WSACreateEvent(Cpu*c){
    /* phase325: ac4_metal_wsa_create_event_ready_ok
     * inlined; no wsa_ready check, so before WSAStartup
     * (or after last WSACleanup) an event handle was
     * still issued instead of WSANOTINITIALISED.
     * Initialised exact prior; uninitialised wsa_ready
     * fails 10093 and nothing is issued. */
    if(!wsa_ready(c)){ ret_s(c,0,0); return; }
    N24(ws_event);
    for(int i=0;i<32;i++) if(!wsa_events[i].h){
        wsa_events[i].h=wsa_event_next++;
        wsa_events[i].signaled=0;
        ret_s(c,wsa_events[i].h,0); return; }
    wsa_error=10055; ret_s(c,0,0); } /* WSAENOBUFS, INVALID_HANDLE */
static int wsa_event_find(uint32_t h){
    for(int i=0;i<32;i++) if(wsa_events[i].h==h&&h) return i;
    return -1; }
void ac4_boot_WSACloseEvent(Cpu*c){
    /* phase328: ac4_metal_wsa_close_event_ready_ok
     * inlined; no wsa_ready check, so before
     * WSAStartup (or after last WSACleanup) a live
     * event was still closed and TRUE returned (bad
     * handle WSAEINVAL) instead of
     * WSANOTINITIALISED. Initialised exact prior;
     * uninitialised wsa_ready fails 10093, nothing
     * closed. */
    if(!wsa_ready(c)){ ret_s(c,0,1); return; }
    int i=wsa_event_find(arg(c,0));
    if(i<0){ N24(ws_event_bad); wsa_error=10022;
        ret_s(c,0,1); return; }
    wsa_events[i].h=0; wsa_events[i].signaled=0;
    ret_s(c,1,1); }
void ac4_boot_WSAResetEvent(Cpu*c){
    /* phase329: ac4_metal_wsa_reset_event_ready_ok
     * inlined; no wsa_ready check, so before
     * WSAStartup (or after last WSACleanup) a live
     * event was still reset and TRUE returned (bad
     * handle WSAEINVAL) instead of
     * WSANOTINITIALISED. Initialised exact prior;
     * uninitialised wsa_ready fails 10093, nothing
     * reset. */
    if(!wsa_ready(c)){ ret_s(c,0,1); return; }
    int i=wsa_event_find(arg(c,0));
    if(i<0){ N24(ws_event_bad); wsa_error=10022;
        ret_s(c,0,1); return; }
    wsa_events[i].signaled=0;
    ret_s(c,1,1); }
void ac4_boot_WSAWaitForMultipleEvents(Cpu*c){
    /* phase330: ac4_metal_wsa_wait_events_ready_ok
     * inlined; no wsa_ready check, so before
     * WSAStartup (or after last WSACleanup) the
     * event array was still validated and
     * WAIT_TIMEOUT returned after sleeping (bad
     * array/handle WSAEINVAL) instead of
     * WSANOTINITIALISED. Initialised exact prior;
     * uninitialised wsa_ready fails 10093 without
     * waiting. */
    if(!wsa_ready(c)){ ret_s(c,0xffffffffu,5); return; }
    /* (count, events, waitAll, timeout, alertable): offline
     * events never signal; timeout 0/short = WAIT_TIMEOUT (258),
     * was WAIT_FAILED with no error set. Long/infinite waits are
     * capped at 100ms and reported as timeout so a guest thread
     * cannot park forever inside the shim. */
    N24(ws_event);
    uint32_t n=arg(c,0),ev=arg(c,1),timeout=arg(c,3);
    if(!n||n>64||!gok(c,ev,4*n)){ wsa_error=10022;
        ret_s(c,0xffffffffu,5); return; }
    for(uint32_t i=0;i<n;i++)
        if(wsa_event_find(mem_r32(c,ev+4*i))<0){
            N24(ws_event_bad); wsa_error=10022;
            ret_s(c,0xffffffffu,5); return; }
    if(timeout){ uint32_t ms=timeout>100?100:timeout;
        struct timespec ts; ts.tv_sec=ms/1000;
        ts.tv_nsec=(long)(ms%1000)*1000000l;
        nanosleep(&ts,NULL); }
    ret_s(c,258,5); } /* WAIT_TIMEOUT */
void ac4_boot_WSASocketA(Cpu*c){
    /* phase310: ac4_metal_wsa_socket_protoinfo_ok
     * inlined; (af,type,protocol,lpProtocolInfo,g,
     * dwFlags): arg3 lpProtocolInfo non-NULL unreadable
     * was never checked, then WSAENETDOWN returned.
     * NULL/readable exact prior; non-NULL unreadable
     * WSAEFAULT before any write. */
    if(arg(c,3)&&!gok(c,arg(c,3),4)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,6); return; }
    N24(ws_socket_fail);
    if(!wsa_ready(c)){ ret_s(c,SOCKET_ERROR,6); return; }
    wsa_error=10050; ret_s(c,SOCKET_ERROR,6); }
void ac4_boot_WSASendTo(Cpu*c){
    /* phase278: ac4_metal_wsa_sendto_bytes_ok inlined;
     * (s,lpBuffers,dwBufferCount,lpNumberOfBytesSent,
     * dwFlags,...): bytes-sent zero was written to arg4
     * dwFlags, arg3 never written, and a non-NULL
     * unreadable arg3 was skipped. NULL/readable exact
     * prior; non-NULL unreadable WSAEFAULT. */
    if(arg(c,3)&&!gok(c,arg(c,3),4)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,9); return; }
    /* phase299: ac4_metal_wsa_sendto_addr_ok inlined;
     * (s,lpBuffers,dwBufferCount,lpNumberOfBytesSent,
     * dwFlags,lpTo,iToLen,...): declared arg5/arg6 span
     * was never checked (only arg3, phase278), then
     * WSAENETDOWN returned. iToLen 0 / fully readable
     * span exact prior; nonzero span not fitting guest
     * WSAEFAULT before any write (gok rejects NULL ptr
     * and overflow). */
    if(arg(c,6)&&!gok(c,arg(c,5),arg(c,6))){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,9); return; }
    /* phase300: ac4_metal_wsa_sendto_buffers_ok inlined;
     * arg1/arg2 lpBuffers/dwBufferCount declared array
     * (8-byte WSABUF entries) was never checked, then
     * WSAENETDOWN returned. count 0 / fully readable
     * array exact prior; nonzero count whose array does
     * not fit guest (incl count*8 overflow) WSAEFAULT
     * before any write (gok rejects NULL and overflow). */
    if(arg(c,2)&&(arg(c,2)>0x1fffffffu||
                  !gok(c,arg(c,1),arg(c,2)*8u))){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,9); return; }
    /* phase308: ac4_metal_wsa_buf_entry_ok inlined;
     * each WSABUF entry's declared buf span (len +0,
     * buf +4) was never checked (only the array,
     * phase300), then WSAENETDOWN returned. Entry
     * len 0 / fully readable span exact prior; nonzero
     * span not fitting guest WSAEFAULT before any
     * write (gok rejects NULL ptr and overflow).
     * Same bound on WSARecvFrom below. */
    for(uint32_t i=0;i<arg(c,2);i++){
        uint32_t elen=mem_r32(c,arg(c,1)+8*i);
        if(elen&&!gok(c,mem_r32(c,arg(c,1)+8*i+4),elen)){
            wsa_error=10014; /* WSAEFAULT */
            ret_s(c,SOCKET_ERROR,9); return; } }
    /* phase309: same arg7 lpOverlapped bound as
     * WSAIoctl above, before any write. */
    if(arg(c,7)&&!gok(c,arg(c,7),4)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,9); return; }
    /* phase332: ac4_metal_wsa_sendrecv_ready_ok
     * inlined; bytes-sent zero was written before
     * wsa_ready, so uninitialised still wrote the
     * out then failed 10093 (pointer checks above
     * keep precedence). Initialised exact prior;
     * uninitialised fails 10093, nothing written.
     * Same bound on WSARecvFrom below. */
    if(!wsa_ready(c)){ ret_s(c,SOCKET_ERROR,9); return; }
    if(gok(c,arg(c,3),4)) mem_w32(c,arg(c,3),0); /* bytes sent */
    wsa_error=10050; ret_s(c,SOCKET_ERROR,9); }
void ac4_boot_WSARecvFrom(Cpu*c){
    /* phase279: ac4_metal_wsa_recvfrom_bytes_ok inlined;
     * (s,lpBuffers,dwBufferCount,lpNumberOfBytesRecvd,
     * lpFlags,...): bytes-recvd zero was written to arg4
     * lpFlags, arg3 never written, and a non-NULL
     * unreadable arg3 was skipped. NULL/readable exact
     * prior; non-NULL unreadable WSAEFAULT. */
    if(arg(c,3)&&!gok(c,arg(c,3),4)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,9); return; }
    /* phase287: ac4_metal_wsa_recvfrom_flags_ok
     * inlined; arg4 lpFlags non-NULL unreadable was
     * never checked, then WSAENETDOWN returned.
     * NULL/readable exact prior; non-NULL unreadable
     * WSAEFAULT before any write. */
    if(arg(c,4)&&!gok(c,arg(c,4),4)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,9); return; }
    /* phase286: ac4_metal_wsa_recvfrom_fromlen_ok
     * inlined; arg6 lpFromlen non-NULL unreadable was
     * never checked, then WSAENETDOWN returned.
     * NULL/readable exact prior; non-NULL unreadable
     * WSAEFAULT before any write. */
    if(arg(c,6)&&!gok(c,arg(c,6),4)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,9); return; }
    /* phase301: ac4_metal_wsa_recvfrom_buffers_ok
     * inlined; arg1/arg2 lpBuffers/dwBufferCount declared
     * array (8-byte WSABUF entries) was never checked,
     * then WSAENETDOWN returned. count 0 / fully readable
     * array exact prior; nonzero count whose array does
     * not fit guest (incl count*8 overflow) WSAEFAULT
     * before any write (gok rejects NULL and overflow). */
    if(arg(c,2)&&(arg(c,2)>0x1fffffffu||
                  !gok(c,arg(c,1),arg(c,2)*8u))){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,9); return; }
    /* phase308: same WSABUF entry buf-span bound as
     * WSASendTo above (array checked phase301). */
    for(uint32_t i=0;i<arg(c,2);i++){
        uint32_t elen=mem_r32(c,arg(c,1)+8*i);
        if(elen&&!gok(c,mem_r32(c,arg(c,1)+8*i+4),elen)){
            wsa_error=10014; /* WSAEFAULT */
            ret_s(c,SOCKET_ERROR,9); return; } }
    /* phase307: same recvfrom from-span bound as
     * WS2_32 ordinal17 above, on arg5 lpFrom /
     * arg6 lpFromlen, before any write. */
    if(arg(c,6)&&gok(c,arg(c,6),4)&&mem_r32(c,arg(c,6))&&
       !gok(c,arg(c,5),mem_r32(c,arg(c,6)))){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,9); return; }
    /* phase309: same arg7 lpOverlapped bound as
     * WSAIoctl above, before any write. */
    if(arg(c,7)&&!gok(c,arg(c,7),4)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,9); return; }
    /* phase332: same sendrecv-ready bound as
     * WSASendTo above, before any write. */
    if(!wsa_ready(c)){ ret_s(c,SOCKET_ERROR,9); return; }
    if(gok(c,arg(c,3),4)) mem_w32(c,arg(c,3),0); /* bytes recvd */
    wsa_error=10050; ret_s(c,SOCKET_ERROR,9); }
void ac4_boot_WSOCK32_Ordinal22(Cpu*c){ /* shutdown */
    if(!wsa_ready(c)){ ret_s(c,SOCKET_ERROR,2); return; }
    /* phase337: same shutdown how bound as WS2_32
     * ordinal22 above, before WSAENETDOWN. */
    if(!((int32_t)arg(c,1)>=0&&(int32_t)arg(c,1)<=2)){
        wsa_error=10022; /* WSAEINVAL */
        ret_s(c,SOCKET_ERROR,2); return; }
    wsa_error=10050; ret_s(c,SOCKET_ERROR,2); }
void ac4_boot_WSOCK32_Ordinal101(Cpu*c){ ret_s(c,0,0); }
void ac4_boot_WSOCK32_Ordinal5(Cpu*c){ /* getsockname */
    /* phase282: same getsockname namelen bound as
     * WS2_32 ordinal6 above. */
    if(arg(c,2)&&!gok(c,arg(c,2),4)){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,3); return; }
    /* phase306: same getsockname name-span bound as
     * WS2_32 ordinal6 above. */
    if(arg(c,2)&&gok(c,arg(c,2),4)&&mem_r32(c,arg(c,2))&&
       !gok(c,arg(c,1),mem_r32(c,arg(c,2)))){
        wsa_error=10014; /* WSAEFAULT */
        ret_s(c,SOCKET_ERROR,3); return; }
    if(!wsa_ready(c)){ ret_s(c,SOCKET_ERROR,3); return; }
    wsa_error=10050; ret_s(c,SOCKET_ERROR,3); }
void ac4_boot_WSOCK32_Ordinal112(Cpu*c){ /* WSASetLastError */
    wsa_error=arg(c,0); ret_s(c,0,1); }
void ac4_boot_GetAdaptersAddresses(Cpu*c){
    N24(ws_iphlp);
    /* phase276: ac4_metal_adapters_size_ok inlined; the
     * required SizePointer was silently skipped when it
     * did not fit guest memory, still ERROR_NO_DATA.
     * Readable size exact prior; NULL/unreadable 87. */
    if(!arg(c,4)||!gok(c,arg(c,4),4)){ ret_s(c,87,5); return; }
    mem_w32(c,arg(c,4),0);
    /* No adapters offline: ERROR_NO_DATA, not BUFFER_OVERFLOW
     * with size 0 (guest retry-with-0 loop). */
    ret_s(c,232,5); }
void ac4_boot_GetIfEntry(Cpu*c){
    N24(ws_iphlp);
    uint32_t row=arg(c,0);
    if(!gok(c,row,16)){ ret_s(c,87,1); return; }
    /* MIB_IFROW: wszName[256] then dwIndex at +512. Only the
     * loopback index exists; echo it, type IF_TYPE_SOFTWARE_LOOPBACK. */
    if(gok(c,row,860)){ uint32_t want=mem_r32(c,row+512);
        memset(c->mem+row,0,860);
        mem_w32(c,row+512,want?want:1);
        mem_w32(c,row+516,24);       /* dwType loopback */
        mem_w32(c,row+520,1500);     /* dwMtu */
        mem_w32(c,row+524,100000000);/* dwSpeed */
        mem_w32(c,row+544,1);        /* dwOperStatus up */
        ret_s(c,want&&want!=1?87:0,1); return; }
    ret_s(c,87,1); }
void ac4_boot_GetBestInterface(Cpu*c){
    N24(ws_iphlp);
    uint32_t dest=arg(c,0),out=arg(c,1);
    if(!gok(c,out,4)){ ret_s(c,87,2); return; }
    if((dest&0xff)==127){ mem_w32(c,out,1); ret_s(c,0,2); return; }
    mem_w32(c,out,0);
    ret_s(c,1231,2); } /* ERROR_NETWORK_UNREACHABLE offline */
