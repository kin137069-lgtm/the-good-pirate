/* Traced D3D11/DXGI COM (phase 6). See d3d11trace.h.
 * Object model: guest heap object {vtable} + host registry entry
 * {iface, refcount, stored desc (64 B), aux}. Vtable per interface,
 * method stub VAs encode iface/method: 0x7e100000+iface*0x1000+m*4,
 * registered as dynamic functions. Dispatch logs, applies plausible
 * semantics for enumeration/desc/creation/Map/Present, S_OK else. */
#include "d3d11trace.h"
#include "kernel32.h"
#include "runtime.h"
#include "metal_backend.h"
#include "bootshims.h" /* phase 36 watch input dump */
#include "astc_sidecar.h" /* phase 36 hook; phase 39 real upload */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>
#include <time.h>
#include <pthread.h>
#include <stdarg.h> /* phase45 pix45_cmd */

typedef struct { const char*name; int8_t nargs; int8_t out_arg; int8_t out_iface; } Ac4D3DMethod;
typedef struct { const char*name; int n; const Ac4D3DMethod*m; } Ac4D3DIface;
/* Round21: IDXGIDevice1 table was missing Set/GetMaximumFrame-
 * Latency (slots 12/13): a guest calling them hit OfferResources
 * (3 args) / ReclaimResources (3 args) and corrupted its stack;
 * EnqueueSetEvent is IDXGIDevice2 slot 16, not 14. Table now
 * carries the full Device2 layout under the Device1 name. */
static const Ac4D3DIface ifaces[]={
 {"IDXGIFactory1",14,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1},{"GetPrivateData",3,-1,-1},{"GetParent",2,1,-2},{"EnumAdapters",2,1,1},{"MakeWindowAssociation",2,-1,-1},{"GetWindowAssociation",1,0,-1},{"CreateSwapChain",3,2,3},{"CreateSoftwareAdapter",2,1,1},{"EnumAdapters1",2,1,1},{"IsCurrent",0,-1,-1}}},
 {"IDXGIAdapter1",11,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1},{"GetPrivateData",3,-1,-1},{"GetParent",2,1,-2},{"EnumOutputs",2,1,2},{"GetDesc",1,0,-1},{"CheckInterfaceSupport",2,-1,-1},{"GetDesc1",1,0,-1}}},
 {"IDXGIOutput",19,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1},{"GetPrivateData",3,-1,-1},{"GetParent",2,1,-2},{"GetDesc",1,0,-1},{"GetDisplayModeList",4,-1,-1},{"FindClosestMatchingMode",3,2,-1},{"WaitForVBlank",0,-1,-1},{"TakeOwnership",2,-1,-1},{"ReleaseOwnership",0,-1,-1},{"GetGammaControlCapabilities",1,0,-1},{"SetGammaControl",1,-1,-1},{"GetGammaControl",1,0,-1},{"SetDisplaySurface",2,-1,-1},{"GetDisplaySurfaceData",2,-1,-1},{"GetFrameStatistics",1,0,-1}}},
 {"IDXGISwapChain",18,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1},{"GetPrivateData",3,-1,-1},{"GetParent",2,1,-2},{"GetDevice",2,1,4},{"Present",2,-1,-1},{"GetBuffer",3,2,7},{"SetFullscreenState",2,-1,-1},{"GetFullscreenState",2,-1,-1},{"GetDesc",1,0,-1},{"ResizeBuffers",5,-1,-1},{"ResizeTarget",1,-1,-1},{"GetContainingOutput",1,0,2},{"GetFrameStatistics",1,0,-1},{"GetLastPresentCount",1,0,-1}}},
 {"ID3D11Device",43,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"CreateBuffer",3,2,6},{"CreateTexture1D",3,2,8},{"CreateTexture2D",3,2,7},{"CreateTexture3D",3,2,9},{"CreateShaderResourceView",3,2,10},{"CreateUnorderedAccessView",3,2,11},{"CreateRenderTargetView",3,2,12},{"CreateDepthStencilView",3,2,13},{"CreateInputLayout",5,4,14},{"CreateVertexShader",4,3,15},{"CreateGeometryShader",4,3,16},{"CreateGeometryShaderWithStreamOutput",7,6,16},{"CreatePixelShader",4,3,17},{"CreateHullShader",4,3,18},{"CreateDomainShader",4,3,19},{"CreateComputeShader",4,3,20},{"CreateClassLinkage",1,0,27},{"CreateBlendState",2,1,21},{"CreateDepthStencilState",2,1,22},{"CreateRasterizerState",2,1,23},{"CreateSamplerState",2,1,24},{"CreateQuery",2,1,25},{"CreatePredicate",2,1,26},{"CreateCounter",2,1,28},{"CreateDeferredContext",2,1,5},{"OpenSharedResource",3,2,6},{"CheckFormatSupport",2,1,-1},{"CheckMultisampleQualityLevels",3,2,-1},{"CheckCounterInfo",1,0,-1},{"CheckCounter",3,-1,-1},{"CheckFeatureSupport",3,-1,-1},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1},{"GetFeatureLevel",0,-1,-1},{"GetCreationFlags",0,-1,-1},{"GetDeviceRemovedReason",0,-1,-1},{"GetImmediateContext",1,0,5},{"SetExceptionMode",1,-1,-1},{"GetExceptionMode",0,-1,-1}}},
 {"ID3D11DeviceContext",115,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1},{"VSSetConstantBuffers",3,-1,-1},{"PSSetShaderResources",3,-1,-1},{"PSSetShader",3,-1,-1},{"PSSetSamplers",3,-1,-1},{"VSSetShader",3,-1,-1},{"DrawIndexed",3,-1,-1},{"Draw",2,-1,-1},{"Map",5,-1,-1},{"Unmap",2,-1,-1},{"PSSetConstantBuffers",3,-1,-1},{"IASetInputLayout",1,-1,-1},{"IASetVertexBuffers",5,-1,-1},{"IASetIndexBuffer",3,-1,-1},{"DrawIndexedInstanced",5,-1,-1},{"DrawInstanced",4,-1,-1},{"GSSetConstantBuffers",3,-1,-1},{"GSSetShader",3,-1,-1},{"IASetPrimitiveTopology",1,-1,-1},{"VSSetShaderResources",3,-1,-1},{"VSSetSamplers",3,-1,-1},{"Begin",1,-1,-1},{"End",1,-1,-1},{"GetData",4,-1,-1},{"SetPredication",2,-1,-1},{"GSSetShaderResources",3,-1,-1},{"GSSetSamplers",3,-1,-1},{"OMSetRenderTargets",3,-1,-1},{"OMSetRenderTargetsAndUnorderedAccessViews",6,-1,-1},{"OMSetBlendState",3,-1,-1},{"OMSetDepthStencilState",2,-1,-1},{"SOSetTargets",3,-1,-1},{"DrawAuto",0,-1,-1},{"DrawIndexedInstancedIndirect",2,-1,-1},{"DrawInstancedIndirect",2,-1,-1},{"Dispatch",3,-1,-1},{"DispatchIndirect",2,-1,-1},{"RSSetState",1,-1,-1},{"RSSetViewports",2,-1,-1},{"RSSetScissorRects",2,-1,-1},{"CopySubresourceRegion",8,-1,-1},{"CopyResource",2,-1,-1},{"UpdateSubresource",6,-1,-1},{"CopyStructureCount",3,-1,-1},{"ClearRenderTargetView",2,-1,-1},{"ClearUnorderedAccessViewUint",2,-1,-1},{"ClearUnorderedAccessViewFloat",2,-1,-1},{"ClearDepthStencilView",4,-1,-1},{"GenerateMips",1,-1,-1},{"SetResourceMinLOD",2,-1,-1},{"GetResourceMinLOD",1,-1,-1},{"ResolveSubresource",5,-1,-1},{"ExecuteCommandList",2,-1,-1},{"HSSetShaderResources",3,-1,-1},{"HSSetShader",3,-1,-1},{"HSSetSamplers",3,-1,-1},{"HSSetConstantBuffers",3,-1,-1},{"DSSetShaderResources",3,-1,-1},{"DSSetShader",3,-1,-1},{"DSSetSamplers",3,-1,-1},{"DSSetConstantBuffers",3,-1,-1},{"CSSetShaderResources",3,-1,-1},{"CSSetUnorderedAccessViews",4,-1,-1},{"CSSetShader",3,-1,-1},{"CSSetSamplers",3,-1,-1},{"CSSetConstantBuffers",3,-1,-1},{"VSGetConstantBuffers",3,-1,-1},{"PSGetShaderResources",3,-1,-1},{"PSGetShader",3,-1,-1},{"PSGetSamplers",3,-1,-1},{"VSGetShader",3,-1,-1},{"PSGetConstantBuffers",3,-1,-1},{"IAGetInputLayout",1,-1,-1},{"IAGetVertexBuffers",4,-1,-1},{"IAGetIndexBuffer",3,-1,-1},{"GSGetConstantBuffers",3,-1,-1},{"GSGetShader",3,-1,-1},{"IAGetPrimitiveTopology",1,-1,-1},{"VSGetShaderResources",3,-1,-1},{"VSGetSamplers",3,-1,-1},{"GetPredication",2,-1,-1},{"GSGetShaderResources",3,-1,-1},{"GSGetSamplers",3,-1,-1},{"OMGetRenderTargets",3,-1,-1},{"OMGetRenderTargetsAndUnorderedAccessViews",6,-1,-1},{"OMGetBlendState",3,-1,-1},{"OMGetDepthStencilState",2,-1,-1},{"SOGetTargets",3,-1,-1},{"RSGetState",1,-1,-1},{"RSGetViewports",2,-1,-1},{"RSGetScissorRects",2,-1,-1},{"HSGetShaderResources",3,-1,-1},{"HSGetShader",3,-1,-1},{"HSGetSamplers",3,-1,-1},{"HSGetConstantBuffers",3,-1,-1},{"DSGetShaderResources",3,-1,-1},{"DSGetShader",3,-1,-1},{"DSGetSamplers",3,-1,-1},{"DSGetConstantBuffers",3,-1,-1},{"CSGetShaderResources",3,-1,-1},{"CSGetUnorderedAccessViews",4,-1,-1},{"CSGetShader",3,-1,-1},{"CSGetSamplers",3,-1,-1},{"CSGetConstantBuffers",3,-1,-1},{"ClearState",0,-1,-1},{"Flush",0,-1,-1},{"GetType",0,-1,-1},{"GetContextFlags",0,-1,-1},{"FinishCommandList",2,1,31}}},
 {"ID3D11Buffer",11,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1},{"GetType",1,-1,-1},{"SetEvictionPriority",1,-1,-1},{"GetEvictionPriority",0,-1,-1},{"GetDesc",1,0,-1}}},
 {"ID3D11Texture2D",11,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1},{"GetType",1,-1,-1},{"SetEvictionPriority",1,-1,-1},{"GetEvictionPriority",0,-1,-1},{"GetDesc",1,0,-1}}},
 {"ID3D11Texture1D",11,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1},{"GetType",1,-1,-1},{"SetEvictionPriority",1,-1,-1},{"GetEvictionPriority",0,-1,-1},{"GetDesc",1,0,-1}}},
 {"ID3D11Texture3D",11,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1},{"GetType",1,-1,-1},{"SetEvictionPriority",1,-1,-1},{"GetEvictionPriority",0,-1,-1},{"GetDesc",1,0,-1}}},
 {"ID3D11ShaderResourceView",9,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1},{"GetResource",1,0,7},{"GetDesc",1,0,-1}}},
 {"ID3D11UnorderedAccessView",9,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1},{"GetResource",1,0,7},{"GetDesc",1,0,-1}}},
 {"ID3D11RenderTargetView",9,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1},{"GetResource",1,0,7},{"GetDesc",1,0,-1}}},
 {"ID3D11DepthStencilView",9,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1},{"GetResource",1,0,7},{"GetDesc",1,0,-1}}},
 {"ID3D11InputLayout",7,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1}}},
 {"ID3D11VertexShader",7,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1}}},
 {"ID3D11GeometryShader",7,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1}}},
 {"ID3D11PixelShader",7,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1}}},
 {"ID3D11HullShader",7,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1}}},
 {"ID3D11DomainShader",7,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1}}},
 {"ID3D11ComputeShader",7,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1}}},
 {"ID3D11BlendState",8,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1},{"GetDesc",1,0,-1}}},
 {"ID3D11DepthStencilState",8,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1},{"GetDesc",1,0,-1}}},
 {"ID3D11RasterizerState",8,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1},{"GetDesc",1,0,-1}}},
 {"ID3D11SamplerState",8,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1},{"GetDesc",1,0,-1}}},
 {"ID3D11Query",9,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1},{"GetDataSize",0,-1,-1},{"GetDesc",1,0,-1}}},
 {"ID3D11Predicate",9,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1},{"GetDataSize",0,-1,-1},{"GetDesc",1,0,-1}}},
 {"ID3D11ClassLinkage",7,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1}}},
 {"ID3D11Counter",9,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1},{"GetDataSize",0,-1,-1},{"GetDesc",1,0,-1}}},
 {"ID3D11DeviceChild",7,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1}}},
 {"IDXGIDevice1",17,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1},{"GetPrivateData",3,-1,-1},{"GetParent",2,1,-2},{"GetAdapter",1,0,1},{"CreateSurface",5,4,-1},{"QueryResourceResidency",3,-1,-1},{"SetGPUThreadPriority",1,-1,-1},{"GetGPUThreadPriority",1,0,-1},{"SetMaximumFrameLatency",1,-1,-1},{"GetMaximumFrameLatency",1,0,-1},{"OfferResources",3,-1,-1},{"ReclaimResources",3,-1,-1},{"EnqueueSetEvent",1,-1,-1}}},
 {"ID3D11CommandList",7,(const Ac4D3DMethod[]){{"QueryInterface",2,1,-2},{"AddRef",0,-1,-1},{"Release",0,-1,-1},{"GetDevice",1,0,4},{"GetPrivateData",3,-1,-1},{"SetPrivateData",3,-1,-1},{"SetPrivateDataInterface",2,-1,-1}}},
};
#define NIFACE ((int)(sizeof ifaces/sizeof ifaces[0]))
#define D3D_VA_BASE 0x7e100000u
/* Phase 34: chunked dynamic registry. Phase33/34 proof: legitimately
 * live objects reach 8192 at Intro completion (buffers 2374, tex 912,
 * SRV 972, shaders ~1561, queries 2065, RTV 136; CommandList churn
 * 22795 created/final-released, live 0, so slot reuse was working and
 * no type was shim-leaking). The old 8192 cap then returned untracked
 * objects: an untracked Texture2D's GetDesc was a no-op, leaving the
 * guest's stack desc uninitialized in fn 91d970, whose UAV loop bound
 * is that desc's mip count -- 33k CreateUnorderedAccessView calls in
 * ~7 Presents, overflowing the guest's 8-slot UAV array and corrupting
 * the heap (SIGSEGV in a0bbf0 / null vtable slot at 516024, varying
 * with the garbage). Real D3D11 has no 8192-object cap; grow in
 * never-moving 8192-object blocks so Obj* held across a Create call
 * (dispatch entry `o`) stays valid. Hard cap 524288 objects
 * (AC4_D3D_REGISTRY_CAP overrides, for A/B); hash sized for <=50%
 * load at that cap. Blocks calloc'd on demand only. */
#define OBJ_BLOCK 8192
#define OBJ_MAX_BLOCKS 64
#define MAX_OBJ (OBJ_BLOCK*OBJ_MAX_BLOCKS)
typedef struct { uint32_t va; int iface; int ref; uint32_t desc[16];
                 uint32_t aux; uint32_t map_va; int idx;
                 uint32_t map_pitch, map_cap; /* phase60 Map pitch/cap */
                 uint32_t resource; /* phase58: view->resource,
                     backbuffer->swapchain, list->deferred ctx */
                 float min_lod; /* round16 SetResourceMinLOD */ } Obj;
static Obj*obj_blocks[OBJ_MAX_BLOCKS]; static int nobjs;
static int obj_free_stack[MAX_OBJ]; static int nobj_free;
static Obj*obj_at(int idx){ return &obj_blocks[idx/OBJ_BLOCK][idx%OBJ_BLOCK]; }
static int obj_cap(void){ static int cap=-1;
    if(cap<0){ const char*e=getenv("AC4_D3D_REGISTRY_CAP");
        cap=e?atoi(e):MAX_OBJ;
        if(cap<1024) cap=1024; if(cap>MAX_OBJ) cap=MAX_OBJ; }
    return cap; }
static pthread_mutex_t obj_reg_lock=PTHREAD_MUTEX_INITIALIZER;
/* Phase 21: D3D dispatch arrives on several guest threads; the object
 * registry, refcounts and census were unsynchronized host state, and
 * Release never freed the guest heap object or registry slot, so
 * 101k CreateUnorderedAccessView calls leaked 101k heap blocks and
 * exhausted the 8192-slot registry (later objects untracked). Real
 * D3D11 is thread-safe for device creation and frees on final
 * Release; mirror that. */
static pthread_mutex_t d3d_lock=PTHREAD_MUTEX_INITIALIZER;
static uint32_t vtables[64]; static uint32_t device_va, context_va, creation_flags;
/* Round21 DXGI singletons: EnumAdapters/EnumOutputs/GetAdapter/
 * GetContainingOutput/GetParent made a fresh object per call
 * (identity churn, window-association lost on GetParent). One
 * factory/adapter/output, AddRef on reuse, exempt from free. */
static uint32_t factory_va, adapter_va, output_va;
static uint32_t max_frame_latency21=3; /* DXGI default */
static uint32_t last_present_count21;
static unsigned census[64][128];
/* Phase 34 registry census (AC4_TRACE_INTRO34, default OFF, sampled):
 * prove whether the 8192-slot registry fills with legitimately-live
 * objects or a shim-side leak, and what untracked objects then break
 * (GetDesc no-op, Map backing, Release no-op, find_obj linear scan).
 * Counters only; guest semantics unchanged when on or off. */
static int reg34_on=-1;
static int reg34_enabled(void){ if(reg34_on<0){ const char*e=getenv("AC4_TRACE_INTRO34");
    reg34_on=(e&&e[0]&&e[0]!='0')?1:0; } return reg34_on; }
static unsigned reg34_created[64],reg34_final[64],reg34_untracked[64];
static unsigned reg34_relcall[64],reg34_addref[64],reg34_untracked_calls[64];
static unsigned reg34_present,reg34_untracked_total,reg34_find_miss;
static unsigned reg34_first_full_present;
static void reg34_dump(const char*tag){
    if(!reg34_enabled()) return;
    fprintf(stderr,"[reg34] %s present=%u nobjs=%d nfree=%d live_tracked=%d "
        "untracked_total=%u first_full_present=%u find_miss=%u\n",tag,
        reg34_present,nobjs,nobj_free,nobjs-nobj_free,reg34_untracked_total,
        reg34_first_full_present,reg34_find_miss);
    for(int i=0;i<NIFACE;i++) if(reg34_created[i]||reg34_relcall[i])
        fprintf(stderr,"[reg34]   %s created=%u final_release=%u untracked=%u "
            "live_tracked_est=%d release_calls=%u addref_calls=%u untracked_calls=%u\n",
            ifaces[i].name,reg34_created[i],reg34_final[i],reg34_untracked[i],
            (int)reg34_created[i]-(int)reg34_untracked[i]-(int)reg34_final[i],
            reg34_relcall[i],reg34_addref[i],reg34_untracked_calls[i]);
}
/* Phase 36 guest-watch (AC4_TRACE_WATCH36, default OFF, sampled every
 * AC4_TRACE_WATCH36_EVERY Presents, default 1000): Present/DI/Draw/
 * Dispatch/tex/buffer census + per-sample deltas (rate + texture churn
 * plateau), registry live, and known guest globals from phase 17/18
 * TitleMenu tracing (tm/vm/pm/wm/so/prof + cfg bytes) read-only.
 * File + input dumps follow each sample. Logging only. */
static unsigned w36_census(const char*iface,const char*meth){
    for(int i=0;i<NIFACE;i++) if(!strcmp(ifaces[i].name,iface))
        for(int m=0;m<ifaces[i].n;m++)
            if(!strcmp(ifaces[i].m[m].name,meth)) return census[i][m];
    return 0; }
static uint32_t w36_rd(Cpu*c,uint32_t a){
    return (a>=0x400000u&&(uint64_t)a+4<=c->mem_size)?mem_r32(c,a):0; }
static void w36_sample(Cpu*c,unsigned present,const char*tag){
    if(!ac4_watch36_on()) return;
    static unsigned last_p,last_di,last_draw,last_disp,last_tex,last_buf;
    static unsigned long long last_ms;
    struct timespec ts; clock_gettime(
#ifdef AC4_IOS_SHIM
        6,
#else
        CLOCK_MONOTONIC,
#endif
        &ts);
    unsigned long long ms=(unsigned long long)ts.tv_sec*1000ull+
        (unsigned long long)(ts.tv_nsec/1000000);
    unsigned di=w36_census("ID3D11DeviceContext","DrawIndexed");
    unsigned draw=w36_census("ID3D11DeviceContext","Draw");
    unsigned disp=w36_census("ID3D11DeviceContext","Dispatch");
    unsigned tex=w36_census("ID3D11Device","CreateTexture2D");
    unsigned buf=w36_census("ID3D11Device","CreateBuffer");
    unsigned dp=present-last_p;
    fprintf(stderr,"[watch36] %s present=%u wall_ms=%llu dpresent=%u "
        "dwall_ms=%llu present_per_s=%.2f DI=%u dDI=%u DI_per_present=%.1f "
        "Draw=%u dDraw=%u Dispatch=%u dDispatch=%u tex2d=%u dtex=%u "
        "buffer=%u dbuffer=%u nobjs=%d live=%d untracked=%u\n",
        tag,present,ms,dp,ms-last_ms,
        (ms>last_ms&&dp)?dp*1000.0/(double)(ms-last_ms):0.0,
        di,di-last_di,dp?(double)(di-last_di)/dp:0.0,
        draw,draw-last_draw,disp,disp-last_disp,tex,tex-last_tex,
        buf,buf-last_buf,nobjs,nobjs-nobj_free,reg34_untracked_total);
    uint32_t tm=w36_rd(c,0x4ded358u),vm=w36_rd(c,0x2ac0ba8u);
    uint32_t pm=w36_rd(c,0x2ac3fb0u),wm=w36_rd(c,0x2ac2680u);
    uint32_t so=w36_rd(c,0x2abe4c0u),prof=w36_rd(c,0x2ac1e7cu);
    fprintf(stderr,"[watch36] guest present=%u tm=%x",present,tm);
    if(tm>=0x400000u&&(uint64_t)tm+0x180<=c->mem_size)
        fprintf(stderr," tmstate=%u tm128=%x tm120=%x tm171=%u",
            mem_r32(c,tm+0xdc),mem_r32(c,tm+0x128),mem_r32(c,tm+0x120),
            c->mem[tm+0x171]);
    fprintf(stderr," vm=%x",vm);
    if(vm>=0x400000u&&(uint64_t)vm+0x40<=c->mem_size)
        fprintf(stderr," vmidx=%x vmcnt36=%u vmdone23=%u vmskip24=%u vmcb3c=%x",
            mem_r32(c,vm+0x1c),(unsigned)mem_r16(c,vm+0x36),
            c->mem[vm+0x23],c->mem[vm+0x24],mem_r32(c,vm+0x3c));
    fprintf(stderr," pm=%x",pm);
    if(pm>=0x400000u&&(uint64_t)pm+0x28<=c->mem_size)
        fprintf(stderr," pm27=%u",c->mem[pm+0x27]);
    fprintf(stderr," wm=%x",wm);
    if(wm>=0x400000u&&(uint64_t)wm+0x20<=c->mem_size)
        fprintf(stderr," wmc=%x wm1c=%x",mem_r32(c,wm+0xc),mem_r32(c,wm+0x1c));
    fprintf(stderr," so=%x",so);
    if(so>=0x400000u&&(uint64_t)so+0xc<=c->mem_size)
        fprintf(stderr," stream8=%x stream4=%u",mem_r32(c,so+8),c->mem[so+4]);
    fprintf(stderr," prof=%x cfg_e0=%u e1=%u e2=%u e8=%u a4=%u\n",prof,
        c->mem[0x2ac07e0],c->mem[0x2ac07e1],c->mem[0x2ac07e2],
        c->mem[0x2ac07e8],c->mem[0x2ac07a4]);
    ac4_watch36_file_dump(tag);
    ac4_watch36_input_dump(tag);
    last_p=present; last_di=di; last_draw=draw; last_disp=disp;
    last_tex=tex; last_buf=buf; last_ms=ms; }
static int d3d_quiet(void){ static int q=-1; if(q<0) q=getenv("AC4_D3D_QUIET")?1:0; return q; }
static uint32_t arg(Cpu*c,int n){ return mem_r32(c,c->esp+4+4*(uint32_t)n); }
static int gok(Cpu*c,uint32_t a,uint64_t n){ /* phase139 64-bit span */
    return ac4_metal_guest_span_ok(a,n,c->mem_size); }
/* Phase 22 profile counters (always-on, under d3d_lock at call sites):
 * prove whether the linear registry scan is a real hotspot before
 * replacing it. */
static unsigned long long prof_find_calls, prof_find_scan;
/* Phase 22 va->slot hash (profile: 70.7M scan iters/556k calls).
 * Preserves phase-21 semantics: same objs table, free-stack slot
 * reuse, heap free on final Release, dispatch mutex unchanged.
 * Hash spinlock because ac4_d3d_new can run outside d3d_lock. */
#define OBJ_HASH_SIZE 1048576
static int obj_hash[OBJ_HASH_SIZE];
static volatile int obj_hash_lock;
static void obj_hash_lock_acq(void){
    while(__atomic_exchange_n(&obj_hash_lock,1,__ATOMIC_ACQUIRE)) { } }
static void obj_hash_unlock(void){
    __atomic_store_n(&obj_hash_lock,0,__ATOMIC_RELEASE); }
static void obj_hash_put(uint32_t va,int idx){
    obj_hash_lock_acq();
    unsigned h=(va*2654435761u)>>(32-20);
    int tomb=-1;
    for(unsigned k=0;k<OBJ_HASH_SIZE;k++){ unsigned i=(h+k)&(OBJ_HASH_SIZE-1);
        if(obj_hash[i]==0){ obj_hash[tomb>=0?tomb:(int)i]=idx+1; break; }
        if(obj_hash[i]==-1){ if(tomb<0) tomb=(int)i; continue; }
        if(obj_at(obj_hash[i]-1)->va==va){ obj_hash[i]=idx+1; break; } }
    obj_hash_unlock();
}
static void obj_hash_del(uint32_t va){
    obj_hash_lock_acq();
    unsigned h=(va*2654435761u)>>(32-20);
    for(unsigned k=0;k<OBJ_HASH_SIZE;k++){ unsigned i=(h+k)&(OBJ_HASH_SIZE-1);
        if(obj_hash[i]==0) break;
        if(obj_hash[i]>0&&obj_at(obj_hash[i]-1)->va==va){ obj_hash[i]=-1; break; } }
    obj_hash_unlock();
}
static Obj*find_obj(uint32_t va){ prof_find_calls++;
    if(!va) return NULL; /* freed slots have va=0; never match them */
    obj_hash_lock_acq();
    unsigned h=(va*2654435761u)>>(32-20);
    Obj*found=NULL;
    for(unsigned k=0;k<OBJ_HASH_SIZE;k++){ unsigned i=(h+k)&(OBJ_HASH_SIZE-1);
        prof_find_scan++;
        if(obj_hash[i]==0) break;
        if(obj_hash[i]>0&&obj_at(obj_hash[i]-1)->va==va){
            found=obj_at(obj_hash[i]-1); break; } }
    obj_hash_unlock();
    if(found) return found;
    for(int i=0;i<nobjs;i++){ prof_find_scan++;
        if(obj_blocks[i/OBJ_BLOCK]&&obj_at(i)->va==va) return obj_at(i); }
    if(reg34_on>0) __atomic_add_fetch(&reg34_find_miss,1,__ATOMIC_RELAXED);
    return NULL; }
/* Phase 37 camera/scene watch (AC4_TRACE_CAM37=1, default OFF;
 * AC4_TRACE_CAM37_EVERY=<presents,100> AC4_TRACE_CAM37_AFTER=<present,0>
 * AC4_TRACE_CAM37_TOP=<cbs/sample,6>). Logging only; guest semantics
 * unchanged on or off. Purpose: prove what the post-Intro self-running
 * scene is and whether W/mouse input moves a camera/player, which the
 * phase36 census/file/global watch could not discriminate.
 * Three host-side signals, sampled per interval of Presents:
 *  (1) frame/pass census: DI+index sum, Draw+verts, instanced,
 *      Dispatch+groups, ClearRTV distinct colours, ClearDSV,
 *      OMSetRenderTargets distinct RTVs/max views, RSSetViewports
 *      distinct sizes, Map/Unmap/UpdateSubresource, SetCB,
 *      ExecuteCommandList, per-frame DI min/max;
 *  (2) constant-buffer snapshots: on Unmap (guest wrote the persistent
 *      per-resource Map backing) and UpdateSubresource (guest src) for
 *      buffers with BIND_CONSTANT_BUFFER, keep first 1024B + counters
 *      keyed by buffer VA; at sample, dump the most-updated CBs with
 *      4x4 matrix candidates scored from the snapshot (affine row/col
 *      major + perspective patterns, row norms, both translation
 *      readings) and the first 512B as floats for offline trajectory
 *      analysis (tools/cam37_analyze.py);
 *  (3) CB slot bindings per stage/slot (last VA, binds, changes), so a
 *      camera CB can be tied to e.g. VS slot 0.
 * A matrix candidate is a hypothesis, not proof of camera identity:
 * proof is a trajectory that responds to input vs the no-input
 * control, or moves identically without input (self-running scene). */
#define CAM37_CB_SLOTS 8192
#define CAM37_SNAP 1024
typedef struct { uint32_t va,width,bind,usage; unsigned updates,maps,
    unmaps,updsub,interval,last_present,first_present,hash,snap_len;
    uint8_t snap[CAM37_SNAP]; } Cam37Cb;
static Cam37Cb cam37_cbs[CAM37_CB_SLOTS];
static unsigned cam37_cb_entries,cam37_cb_overflow,cam37_present;
static int cam37_on=-1;
static int cam37_enabled(void){ if(cam37_on<0){
    const char*e=getenv("AC4_TRACE_CAM37");
    cam37_on=(e&&e[0]&&e[0]!='0')?1:0; } return cam37_on; }
static unsigned cam37_env_u(const char*n,unsigned dflt){
    const char*e=getenv(n); unsigned v=e?(unsigned)atoi(e):0;
    return v?v:dflt; }
static Cam37Cb*cam37_cb(uint32_t va,int create){
    if(!va) return NULL;
    unsigned h=(va*2654435761u)>>(32-13);
    for(unsigned k=0;k<CAM37_CB_SLOTS;k++){
        Cam37Cb*e=&cam37_cbs[(h+k)&(CAM37_CB_SLOTS-1)];
        if(e->va==va) return e;
        if(!e->va){ if(!create) return NULL;
            if(cam37_cb_entries>=CAM37_CB_SLOTS*9/10){
                cam37_cb_overflow++; return NULL; }
            memset(e,0,sizeof*e); e->va=va;
            e->first_present=cam37_present; cam37_cb_entries++;
            return e; } }
    if(create) cam37_cb_overflow++;
    return NULL; }
static void cam37_snapshot(Cpu*c,Cam37Cb*e,const uint8_t*data,
                           uint32_t avail){
    uint32_t n=e->width; if(n>CAM37_SNAP)n=CAM37_SNAP;
    if(n>avail)n=avail;
    if(data&&n){ memcpy(e->snap,data,n); e->snap_len=n; }
    uint32_t hh=2166136261u^e->width;
    for(uint32_t i=0;i<e->snap_len;i++){ hh^=e->snap[i]; hh*=16777619u; }
    e->hash=hh; (void)c; }
/* interval aggregates, reset at each sample boundary */
static struct { unsigned di,draw,dii,drawi,dispatch,clear_rtv,clear_dsv,
    clear_uav,om_rt,om_rt_maxviews,viewport,map,unmap,updsub,setcb,
    execlist,map_cb,map_vb,map_ib,map_tex,map_other,frames,
    frame_di,frame_di_min,frame_di_max;
    unsigned long long idx_sum,vert_sum,groups_sum;
    uint32_t colors[16]; unsigned ncolors,colors_over;
    uint32_t rtvs[64]; unsigned nrtvs,rtvs_over;
    uint64_t vps[16]; unsigned nvps,vps_over;
    unsigned last_tex,last_buf,last_di_census; } cam37_agg;
static void cam37_distinct32(uint32_t*set,unsigned*n,unsigned cap,
                             unsigned*over,uint32_t v){
    for(unsigned i=0;i<*n;i++) if(set[i]==v) return;
    if(*n<cap) set[(*n)++]=v; else (*over)++; }
static struct { uint32_t va; unsigned binds,changes; }
    cam37_slots[6][14]; /* VS PS GS HS DS CS x slot0..13 */
static float cam37_f(const Cam37Cb*e,unsigned off){
    float f=0; if(off+4<=e->snap_len) memcpy(&f,e->snap+off,4); return f; }
/* Score 16-float windows as view/proj/world matrix candidates.
 * Returns score; fills norms + pattern flags via pointers. */
static float cam37_mat_score(const float m[16],float rn[3],int*pat){
    *pat=0;
    for(int i=0;i<16;i++){ float a=m[i]<0?-m[i]:m[i];
        if(!(a<1e7f)) return -1; } /* NaN/inf/huge */
    for(int r=0;r<3;r++){ float s=m[r*4]*m[r*4]+m[r*4+1]*m[r*4+1]+
        m[r*4+2]*m[r*4+2]; rn[r]=s>0?__builtin_sqrtf(s):0; }
    float cn[3];
    for(int col=0;col<3;col++){ float s=m[col]*m[col]+m[4+col]*m[4+col]+
        m[8+col]*m[8+col]; cn[col]=s>0?__builtin_sqrtf(s):0; }
    float score=0;
    /* orthonormal-ish 3x3 (row or column reading) */
    float dev_r=0,dev_c=0;
    for(int i=0;i<3;i++){ float d=rn[i]-1; dev_r+=d<0?-d:d;
        d=cn[i]-1; dev_c+=d<0?-d:d; }
    if(dev_r<0.6f){ score+=3-dev_r*3; *pat|=1; }
    if(dev_c<0.6f){ score+=3-dev_c*3; *pat|=2; }
    /* affine row-major: m3=m7=m11=0,m15=1; col-major: m12..14=0,m15=1 */
    float a1=m[3],a2=m[7],a3=m[11],a4=m[15]-1;
    if((a1<0?-a1:a1)<1e-4f&&(a2<0?-a2:a2)<1e-4f&&(a3<0?-a3:a3)<1e-4f&&
       (a4<0?-a4:a4)<1e-4f){ score+=3; *pat|=4; }
    a1=m[12];a2=m[13];a3=m[14];
    if((a1<0?-a1:a1)<1e-4f&&(a2<0?-a2:a2)<1e-4f&&(a3<0?-a3:a3)<1e-4f&&
       (a4<0?-a4:a4)<1e-4f){ score+=3; *pat|=8; }
    /* perspective: m11=+-1,m15=0,m0/m5 focal-ish */
    float p1=m[11],p2=m[15];
    if(((p1-1<0?1-p1:p1-1)<1e-3f||(p1+1<0?-1-p1:p1+1)<1e-3f)&&
       (p2<0?-p2:p2)<1e-4f){ score+=3; *pat|=16;
        if(m[0]>0.2f&&m[0]<4&&m[5]>0.2f&&m[5]<4) score+=2; }
    /* non-trivial translation in either reading */
    float tr=m[12]*m[12]+m[13]*m[13]+m[14]*m[14];
    float tc=m[3]*m[3]+m[7]*m[7]+m[11]*m[11];
    if(tr>1e-6f&&tr<1e12f) score+=1;
    if(tc>1e-6f&&tc<1e12f) score+=1;
    return score; }
static void cam37_dump_cb(const Cam37Cb*e,int rank,int with_floats){
    fprintf(stderr,"[cam37] cb rank=%d present=%u va=%x width=%u bind=%x "
        "usage=%u upd_interval=%u upd_total=%u maps=%u unmaps=%u "
        "updsub=%u first_present=%u last_present=%u hash=%08x snap=%u\n",
        rank,cam37_present,e->va,e->width,e->bind,e->usage,e->interval,
        e->updates,e->maps,e->unmaps,e->updsub,e->first_present,
        e->last_present,e->hash,e->snap_len);
    /* top-2 matrix candidates in snapshot */
    int best_off[2]={-1,-1}; float best_sc[2]={-1,-1};
    for(unsigned off=0;off+64<=e->snap_len;off+=16){
        float m[16],rn[3]; int pat;
        for(int i=0;i<16;i++) m[i]=cam37_f(e,off+4*i);
        float sc=cam37_mat_score(m,rn,&pat);
        if(sc>best_sc[0]){ best_sc[1]=best_sc[0];best_off[1]=best_off[0];
            best_sc[0]=sc;best_off[0]=(int)off; }
        else if(sc>best_sc[1]){ best_sc[1]=sc;best_off[1]=(int)off; } }
    for(int k=0;k<2;k++){ if(best_off[k]<0||best_sc[k]<=0) continue;
        float m[16],rn[3]; int pat;
        for(int i=0;i<16;i++) m[i]=cam37_f(e,best_off[k]+4*i);
        cam37_mat_score(m,rn,&pat);
        fprintf(stderr,"[cam37] mat rank=%d k=%d present=%u va=%x off=%d "
            "score=%.2f pat=%d rn=%.3f,%.3f,%.3f t_row=%.4f,%.4f,%.4f "
            "t_col=%.4f,%.4f,%.4f m0=%.4f m5=%.4f m10=%.4f m11=%.4f "
            "m15=%.4f\n",rank,k,cam37_present,e->va,best_off[k],
            best_sc[k],pat,rn[0],rn[1],rn[2],m[12],m[13],m[14],
            m[3],m[7],m[11],m[0],m[5],m[10],m[11],m[15]);
        if(k==0) fprintf(stderr,"[cam37] matfull rank=%d present=%u va=%x "
            "off=%d m=%.5g,%.5g,%.5g,%.5g,%.5g,%.5g,%.5g,%.5g,%.5g,%.5g,"
            "%.5g,%.5g,%.5g,%.5g,%.5g,%.5g\n",rank,cam37_present,e->va,
            best_off[k],m[0],m[1],m[2],m[3],m[4],m[5],m[6],m[7],m[8],
            m[9],m[10],m[11],m[12],m[13],m[14],m[15]); }
    if(with_floats&&e->snap_len>=16){
        unsigned nf=e->snap_len/4; if(nf>128)nf=128;
        fprintf(stderr,"[cam37] floats rank=%d present=%u va=%x n=%u f=",
            rank,cam37_present,e->va,nf);
        for(unsigned i=0;i<nf;i++)
            fprintf(stderr,"%s%.5g",i?",":"",cam37_f(e,4*i));
        fprintf(stderr,"\n"); } }
static void cam37_sample(const char*tag){
    unsigned tex=w36_census("ID3D11Device","CreateTexture2D");
    unsigned buf=w36_census("ID3D11Device","CreateBuffer");
    fprintf(stderr,"[cam37] %s present=%u frames=%u DI=%u idx_sum=%llu "
        "DI_per_frame=%.1f frame_di_min=%u frame_di_max=%u Draw=%u "
        "vert_sum=%llu DII=%u DrawI=%u Dispatch=%u groups=%llu "
        "clear_rtv=%u clear_colors=%u clear_dsv=%u clear_uav=%u "
        "om_rt=%u om_rt_distinct=%u om_rt_maxviews=%u viewport=%u "
        "vp_distinct=%u map=%u unmap=%u updsub=%u setcb=%u execlist=%u "
        "map_cb=%u map_vb=%u map_ib=%u map_tex=%u map_other=%u "
        "dtex=%u dbuffer=%u cb_entries=%u cb_overflow=%u\n",
        tag,cam37_present,cam37_agg.frames,cam37_agg.di,
        cam37_agg.idx_sum,
        cam37_agg.frames?(double)cam37_agg.di/cam37_agg.frames:0,
        cam37_agg.frame_di_min,cam37_agg.frame_di_max,cam37_agg.draw,
        cam37_agg.vert_sum,cam37_agg.dii,cam37_agg.drawi,
        cam37_agg.dispatch,cam37_agg.groups_sum,cam37_agg.clear_rtv,
        cam37_agg.ncolors,cam37_agg.clear_dsv,cam37_agg.clear_uav,
        cam37_agg.om_rt,cam37_agg.nrtvs,cam37_agg.om_rt_maxviews,
        cam37_agg.viewport,cam37_agg.nvps,cam37_agg.map,cam37_agg.unmap,
        cam37_agg.updsub,cam37_agg.setcb,cam37_agg.execlist,
        cam37_agg.map_cb,cam37_agg.map_vb,cam37_agg.map_ib,
        cam37_agg.map_tex,cam37_agg.map_other,
        tex-cam37_agg.last_tex,buf-cam37_agg.last_buf,
        cam37_cb_entries,cam37_cb_overflow);
    if(cam37_agg.ncolors){ fprintf(stderr,"[cam37] colors present=%u c=",
        cam37_present);
        for(unsigned i=0;i<cam37_agg.ncolors;i++)
            fprintf(stderr,"%s%08x",i?",":"",cam37_agg.colors[i]);
        fprintf(stderr," over=%u\n",cam37_agg.colors_over); }
    if(cam37_agg.nvps){ fprintf(stderr,"[cam37] viewports present=%u v=",
        cam37_present);
        for(unsigned i=0;i<cam37_agg.nvps;i++)
            fprintf(stderr,"%s%llux%llu",i?",":"",
                (unsigned long long)(cam37_agg.vps[i]>>32),
                (unsigned long long)(cam37_agg.vps[i]&0xffffffffu));
        fprintf(stderr," over=%u\n",cam37_agg.vps_over); }
    static const char*stg[6]={"VS","PS","GS","HS","DS","CS"};
    for(int s=0;s<6;s++) for(int sl=0;sl<14;sl++)
        if(cam37_slots[s][sl].binds)
            fprintf(stderr,"[cam37] slot present=%u stage=%s slot=%d "
                "va=%x binds=%u changes=%u\n",cam37_present,stg[s],sl,
                cam37_slots[s][sl].va,cam37_slots[s][sl].binds,
                cam37_slots[s][sl].changes);
    unsigned top=cam37_env_u("AC4_TRACE_CAM37_TOP",6);
    if(top>16)top=16;
    const Cam37Cb*picked[16]={0};
    for(unsigned rank=0;rank<top;rank++){
        const Cam37Cb*best=NULL;
        for(unsigned i=0;i<CAM37_CB_SLOTS;i++){
            const Cam37Cb*e=&cam37_cbs[i];
            if(!e->va||!e->interval) continue;
            int dup=0; for(unsigned j=0;j<rank;j++)
                if(picked[j]==e) dup=1;
            if(dup) continue;
            if(!best||e->interval>best->interval) best=e; }
        if(!best) break;
        picked[rank]=best;
        cam37_dump_cb(best,(int)rank,rank<4); }
    /* reset interval state */
    unsigned lt=tex,lb=buf;
    memset(&cam37_agg,0,sizeof cam37_agg);
    cam37_agg.last_tex=lt; cam37_agg.last_buf=lb;
    cam37_agg.frame_di_min=0xffffffffu;
    for(unsigned i=0;i<CAM37_CB_SLOTS;i++) cam37_cbs[i].interval=0;
    for(int s=0;s<6;s++) for(int sl=0;sl<14;sl++){
        cam37_slots[s][sl].binds=0; cam37_slots[s][sl].changes=0; } }
static void cam38_cb_update(uint32_t va,const uint8_t*d,uint32_t avail);
static void cam37_cb_touch(Cpu*c,uint32_t va,int kind,
                           const uint8_t*data,uint32_t avail){
    Obj*r=find_obj(va);
    if(!r||r->iface!=6) return; /* ID3D11Buffer */
    if(!(r->desc[2]&4)) return; /* BIND_CONSTANT_BUFFER only */
    Cam37Cb*e=cam37_cb(va,1); if(!e) return;
    e->width=r->desc[0]; e->bind=r->desc[2]; e->usage=r->desc[1];
    e->updates++; e->interval++; e->last_present=cam37_present;
    if(kind==0)e->unmaps++; else e->updsub++;
    cam37_snapshot(c,e,data,avail);
    cam38_cb_update(va,data,avail); }
/* Phase 38 fixed-pass camera capture + shared scene state
 * (AC4_TRACE_CAM38=1 / AC4_INJECT_STATE38=1, both default OFF).
 * Logging/state only; guest semantics unchanged on or off.
 * cam37 sampled the LAST $Globals update before Present (rewritten
 * ~900x/frame post-Intro, pass/entity varies -> jitter path105 vs
 * net11). cam38 captures the VS-slot-0 $Globals CB at FIXED update
 * ordinals within each frame (0,1,2,3,5,8,...610), at the frame's
 * largest DrawIndexed (snapshot current at that draw), and last.
 * Fields at RDEF-proven offsets: g_EyeWorldPosition@224,
 * g_InverseView@304 (t_row @352), g_WorldEntityPosition@480,
 * g_EyePosition@640, time-like float@96. Which ordinal (if any) is
 * the main camera is NOT assumed: offline path/net per ordinal
 * decides. Rolling FNV hash over per-frame ordinal-0 + maxDI eye
 * (quantized 1e-3) gives a deterministic-series fingerprint to
 * compare across runs at equal Present.
 * Shared state for state-driven menu confirm (bootshims): present,
 * last frame DI, menu streak (DI 20..90: menu signature DI46),
 * scene streak (DI>150: post-Intro signature), tex count, VS0
 * updates/frame, ordinal-0 eye. */
static int cam38_on=-1,state38_on=-1;
static int cam38_enabled(void){ if(cam38_on<0){
    const char*e=getenv("AC4_TRACE_CAM38");
    cam38_on=(e&&e[0]&&e[0]!='0')?1:0; } return cam38_on; }
static int state38_enabled(void){ if(state38_on<0){
    const char*e=getenv("AC4_INJECT_STATE38");
    state38_on=(e&&e[0]&&e[0]!='0')?1:0; } return state38_on; }
#define CAM38_NORD 16
static const unsigned cam38_ords[CAM38_NORD]=
    {0,1,2,3,5,8,13,21,34,55,89,144,233,377,610,987};
typedef struct { float eye[3],eyepos[3],ent[3],invt[3],tf;
    unsigned ord; int valid; } Cam38Cap;
static Cam38Cap cam38_caps[CAM38_NORD],cam38_maxdi,cam38_last;
static uint32_t cam38_vs0_va;
static unsigned cam38_frame_updates,cam38_last_updates;
static unsigned cam38_frame_max_idx,cam38_maxdi_ord_at;
static uint64_t cam38_hash=1469598103934665603ull;
static unsigned cam38_hash_frames;
static Ac4State38 cam38_state;
void ac4_state38(Ac4State38*out){ *out=cam38_state; }
static void cam38_fill(Cam38Cap*cap,const uint8_t*d,uint32_t avail,
                       unsigned ord){
    if(avail<652){ cap->valid=0; return; }
    memcpy(cap->eye,d+224,12); memcpy(cap->invt,d+352,12);
    memcpy(cap->ent,d+480,12); memcpy(cap->eyepos,d+640,12);
    memcpy(&cap->tf,d+96,4); cap->ord=ord; cap->valid=1; }
static void cam38_cb_update(uint32_t va,const uint8_t*d,uint32_t avail){
    if(!cam38_enabled()&&!state38_enabled()) return;
    if(!cam38_vs0_va||va!=cam38_vs0_va) return;
    unsigned ord=cam38_frame_updates++;
    cam38_fill(&cam38_last,d,avail,ord);
    for(int i=0;i<CAM38_NORD;i++)
        if(cam38_ords[i]==ord) cam38_fill(&cam38_caps[i],d,avail,ord); }
static void cam38_di(unsigned idx){
    if(!cam38_enabled()) return;
    if(idx>cam38_frame_max_idx){ cam38_frame_max_idx=idx;
        cam38_maxdi_ord_at=cam38_frame_updates;
        Cam37Cb*e=cam38_vs0_va?cam37_cb(cam38_vs0_va,0):NULL;
        if(e&&e->snap_len>=652)
            cam38_fill(&cam38_maxdi,e->snap,e->snap_len,
                       cam38_frame_updates);
        else cam38_maxdi.valid=0; } }
static void cam38_hash_eye(const float eye[3]){
    for(int i=0;i<3;i++){ int32_t q=(int32_t)(eye[i]*1000.0f+
        (eye[i]>=0?0.5f:-0.5f));
        for(int b=0;b<4;b++){ cam38_hash^=(uint8_t)(q>>(8*b));
            cam38_hash*=1099511628211ull; } } }
static void cam38_log_cap(const char*kind,const Cam38Cap*cap){
    if(!cap->valid) return;
    fprintf(stderr,"[cam38] %s present=%u ord=%u eye=%.4f,%.4f,%.4f "
        "eyepos=%.4f,%.4f,%.4f ent=%.4f,%.4f,%.4f "
        "invt=%.4f,%.4f,%.4f tf=%.4f\n",kind,cam37_present,cap->ord,
        cap->eye[0],cap->eye[1],cap->eye[2],
        cap->eyepos[0],cap->eyepos[1],cap->eyepos[2],
        cap->ent[0],cap->ent[1],cap->ent[2],
        cap->invt[0],cap->invt[1],cap->invt[2],cap->tf); }
static void cam38_present(void){
    /* called at Present before cam37 agg reset; frame_di is this
     * frame's DI count */
    unsigned di=cam37_agg.frame_di;
    cam38_state.present=cam37_present;
    cam38_state.last_di=di;
    cam38_state.menu_streak=(di>=20&&di<=90)?
        cam38_state.menu_streak+1:0;
    cam38_state.scene_streak=(di>150)?cam38_state.scene_streak+1:0;
    cam38_state.tex=w36_census("ID3D11Device","CreateTexture2D");
    cam38_state.vs0_updates=cam38_frame_updates;
    cam38_state.eye_valid=cam38_caps[0].valid;
    if(cam38_caps[0].valid)
        memcpy(cam38_state.eye,cam38_caps[0].eye,12);
    cam38_last_updates=cam38_frame_updates;
    if(cam38_enabled()){
        unsigned after=0; { const char*e=getenv("AC4_TRACE_CAM38_AFTER");
            after=e?(unsigned)atoi(e):0; }
        unsigned every=cam37_env_u("AC4_TRACE_CAM38_EVERY",25);
        if(cam37_present>=after&&cam38_caps[0].valid){
            cam38_hash_eye(cam38_caps[0].eye);
            if(cam38_maxdi.valid) cam38_hash_eye(cam38_maxdi.eye);
            cam38_hash_frames++; }
        if(cam37_present>=after&&cam37_present%every==0){
            fprintf(stderr,"[cam38] sample present=%u frame_di=%u "
                "vs0_va=%x vs0_updates=%u max_idx=%u maxdi_ord=%u "
                "menu_streak=%u scene_streak=%u tex=%u "
                "hash=%016llx hash_frames=%u\n",cam37_present,di,
                cam38_vs0_va,cam38_frame_updates,cam38_frame_max_idx,
                cam38_maxdi_ord_at,cam38_state.menu_streak,
                cam38_state.scene_streak,cam38_state.tex,
                (unsigned long long)cam38_hash,cam38_hash_frames);
            for(int i=0;i<CAM38_NORD;i++)
                cam38_log_cap("ord",&cam38_caps[i]);
            cam38_log_cap("maxdi",&cam38_maxdi);
            cam38_log_cap("last",&cam38_last); } }
    cam38_frame_updates=0; cam38_frame_max_idx=0;
    for(int i=0;i<CAM38_NORD;i++) cam38_caps[i].valid=0;
    cam38_maxdi.valid=0; cam38_last.valid=0; }
static void cam37_hook(Cpu*c,int iface,int method,Obj*o){
    if(iface==AC4_IF_SWAPCHAIN&&method==8){ /* Present */
        cam37_present=o?o->aux+1:cam37_present+1;
        cam37_agg.frames++;
        if(cam37_agg.frame_di<cam37_agg.frame_di_min)
            cam37_agg.frame_di_min=cam37_agg.frame_di;
        if(cam37_agg.frame_di>cam37_agg.frame_di_max)
            cam37_agg.frame_di_max=cam37_agg.frame_di;
        cam38_present(); /* before frame_di reset: reads this frame DI */
        cam37_agg.frame_di=0;
        unsigned every=cam37_env_u("AC4_TRACE_CAM37_EVERY",100);
        unsigned after=0; { const char*e=getenv("AC4_TRACE_CAM37_AFTER");
            after=e?(unsigned)atoi(e):0; }
        if(cam37_present%every==0){
            if(cam37_present>=after&&cam37_on>0) cam37_sample("sample");
            else { /* keep interval semantics, discard pre-AFTER agg */
                unsigned lt=w36_census("ID3D11Device","CreateTexture2D");
                unsigned lb=w36_census("ID3D11Device","CreateBuffer");
                memset(&cam37_agg,0,sizeof cam37_agg);
                cam37_agg.last_tex=lt; cam37_agg.last_buf=lb;
                cam37_agg.frame_di_min=0xffffffffu;
                for(unsigned i=0;i<CAM37_CB_SLOTS;i++)
                    cam37_cbs[i].interval=0;
                for(int s=0;s<6;s++) for(int sl=0;sl<14;sl++){
                    cam37_slots[s][sl].binds=0;
                    cam37_slots[s][sl].changes=0; } } }
        return; }
    if(iface!=AC4_IF_CONTEXT) return;
    switch(method){
    case 12: cam37_agg.di++; cam37_agg.frame_di++;
        cam37_agg.idx_sum+=arg(c,1); cam38_di(arg(c,1)); break;
    case 13: cam37_agg.draw++; cam37_agg.vert_sum+=arg(c,1); break;
    case 20: cam37_agg.dii++; cam37_agg.idx_sum+=
        (unsigned long long)arg(c,1)*arg(c,2); break;
    case 21: cam37_agg.drawi++; cam37_agg.vert_sum+=
        (unsigned long long)arg(c,1)*arg(c,2); break;
    case 41: cam37_agg.dispatch++; cam37_agg.groups_sum+=
        (unsigned long long)arg(c,1)*arg(c,2)*arg(c,3); break;
    case 50: { cam37_agg.clear_rtv++; /* ClearRenderTargetView */
        uint32_t col=0; if(gok(c,arg(c,2),16)){
            float f[4]; memcpy(f,c->mem+arg(c,2),16);
            for(int i=0;i<4;i++){ int v=(int)(f[i]*255.0f+0.5f);
                if(v<0)v=0; if(v>255)v=255;
                col=(col<<8)|(uint32_t)v; } }
        cam37_distinct32(cam37_agg.colors,&cam37_agg.ncolors,16,
            &cam37_agg.colors_over,col); } break;
    case 51: case 52: cam37_agg.clear_uav++; break;
    case 53: cam37_agg.clear_dsv++; break;
    case 33: case 34: { cam37_agg.om_rt++; /* OMSetRenderTargets */
        uint32_t n=arg(c,1); if(n>16)n=16;
        if(n>cam37_agg.om_rt_maxviews)cam37_agg.om_rt_maxviews=n;
        for(uint32_t i=0;i<n;i++) if(gok(c,arg(c,2),4ull*i+4)) /* phase151 */
            cam37_distinct32(cam37_agg.rtvs,&cam37_agg.nrtvs,64,
                &cam37_agg.rtvs_over,mem_r32(c,arg(c,2)+4*i)); } break;
    case 44: { cam37_agg.viewport++; /* RSSetViewports */
        uint32_t n=arg(c,1); if(n>8)n=8;
        for(uint32_t i=0;i<n;i++){ uint32_t vp=arg(c,2)+24*i;
            if(!gok(c,arg(c,2),24ull*i+24)) continue; /* phase151 span, vp no wrap */
            float w,h; memcpy(&w,c->mem+vp+8,4);
            memcpy(&h,c->mem+vp+12,4);
            uint64_t key=((uint64_t)(uint32_t)(w+0.5f)<<32)|
                (uint32_t)(h+0.5f);
            int seen=0; for(unsigned j=0;j<cam37_agg.nvps;j++)
                if(cam37_agg.vps[j]==key)seen=1;
            if(!seen){ if(cam37_agg.nvps<16)
                cam37_agg.vps[cam37_agg.nvps++]=key;
                else cam37_agg.vps_over++; } } } break;
    case 14: { cam37_agg.map++; /* Map: classify resource */
        Obj*r=find_obj(arg(c,1));
        if(r&&r->iface==6){ if(r->desc[2]&4){ cam37_agg.map_cb++;
                Cam37Cb*e=cam37_cb(arg(c,1),1);
                if(e){ e->width=r->desc[0];e->bind=r->desc[2];
                    e->usage=r->desc[1];e->maps++; } }
            else if(r->desc[2]&1)cam37_agg.map_vb++;
            else if(r->desc[2]&2)cam37_agg.map_ib++;
            else cam37_agg.map_other++; }
        else if(r&&r->iface==7)cam37_agg.map_tex++;
        else cam37_agg.map_other++; } break;
    case 15: { cam37_agg.unmap++; /* Unmap: snapshot CB backing */
        Obj*r=find_obj(arg(c,1));
        if(r&&r->iface==6&&(r->desc[2]&4)&&r->map_va&&
           gok(c,r->map_va,r->desc[0]<CAM37_SNAP?r->desc[0]:CAM37_SNAP))
            cam37_cb_touch(c,arg(c,1),0,c->mem+r->map_va,r->desc[0]);
        } break;
    case 48: { cam37_agg.updsub++; /* UpdateSubresource */
        Obj*r=find_obj(arg(c,1));
        if(r&&r->iface==6&&(r->desc[2]&4)&&gok(c,arg(c,4),
           r->desc[0]<CAM37_SNAP?r->desc[0]:CAM37_SNAP))
            cam37_cb_touch(c,arg(c,1),1,c->mem+arg(c,4),r->desc[0]);
        } break;
    case 7: case 16: case 22: case 62: case 66: case 71: {
        cam37_agg.setcb++; /* *SetConstantBuffers */
        int stg=method==7?0:method==16?1:method==22?2:
                method==62?3:method==66?4:5;
        uint32_t start=arg(c,1),n=arg(c,2); if(n>14)n=14;
        for(uint32_t i=0;i<n&&start+i<14;i++){
            uint32_t va=gok(c,arg(c,3),4ull*i+4) /* phase153 */?
                mem_r32(c,arg(c,3)+4*i):0;
            if(stg==0&&start+i==0&&va) cam38_vs0_va=va;
            if(cam37_slots[stg][start+i].va!=va){
                cam37_slots[stg][start+i].va=va;
                cam37_slots[stg][start+i].changes++; }
            cam37_slots[stg][start+i].binds++; } } break;
    case 58: cam37_agg.execlist++; break;
    default: break;
    } }
static void cam37_dump(const char*tag){
    if(!cam37_enabled()) return;
    cam37_sample(tag); }

static void d3d_dispatch(Cpu*c,int iface,int method);
#define STUB(i,m) static void stub_##i##_##m(Cpu*c){ d3d_dispatch(c,i,m); }
/* context has 113 methods; generate stubs for iface 0..29 x method 0..127
 * via macro rows (only table methods are registered). */
STUB(0,0) STUB(0,1) STUB(0,2) STUB(0,3) STUB(0,4) STUB(0,5) STUB(0,6) STUB(0,7) STUB(0,8) STUB(0,9) STUB(0,10) STUB(0,11) STUB(0,12) STUB(0,13) STUB(0,14) STUB(0,15)
STUB(0,16) STUB(0,17) STUB(0,18) STUB(0,19) STUB(0,20) STUB(0,21) STUB(0,22) STUB(0,23) STUB(0,24) STUB(0,25) STUB(0,26) STUB(0,27) STUB(0,28) STUB(0,29) STUB(0,30) STUB(0,31)
STUB(0,32) STUB(0,33) STUB(0,34) STUB(0,35) STUB(0,36) STUB(0,37) STUB(0,38) STUB(0,39) STUB(0,40) STUB(0,41) STUB(0,42) STUB(0,43) STUB(0,44) STUB(0,45) STUB(0,46) STUB(0,47)
STUB(0,48) STUB(0,49) STUB(0,50) STUB(0,51) STUB(0,52) STUB(0,53) STUB(0,54) STUB(0,55) STUB(0,56) STUB(0,57) STUB(0,58) STUB(0,59) STUB(0,60) STUB(0,61) STUB(0,62) STUB(0,63)
STUB(0,64) STUB(0,65) STUB(0,66) STUB(0,67) STUB(0,68) STUB(0,69) STUB(0,70) STUB(0,71) STUB(0,72) STUB(0,73) STUB(0,74) STUB(0,75) STUB(0,76) STUB(0,77) STUB(0,78) STUB(0,79)
STUB(0,80) STUB(0,81) STUB(0,82) STUB(0,83) STUB(0,84) STUB(0,85) STUB(0,86) STUB(0,87) STUB(0,88) STUB(0,89) STUB(0,90) STUB(0,91) STUB(0,92) STUB(0,93) STUB(0,94) STUB(0,95)
STUB(0,96) STUB(0,97) STUB(0,98) STUB(0,99) STUB(0,100) STUB(0,101) STUB(0,102) STUB(0,103) STUB(0,104) STUB(0,105) STUB(0,106) STUB(0,107) STUB(0,108) STUB(0,109) STUB(0,110) STUB(0,111)
STUB(0,112) STUB(0,113) STUB(0,114) STUB(0,115) STUB(0,116) STUB(0,117) STUB(0,118) STUB(0,119) STUB(0,120) STUB(0,121) STUB(0,122) STUB(0,123) STUB(0,124) STUB(0,125) STUB(0,126) STUB(0,127)
STUB(1,0) STUB(1,1) STUB(1,2) STUB(1,3) STUB(1,4) STUB(1,5) STUB(1,6) STUB(1,7) STUB(1,8) STUB(1,9) STUB(1,10) STUB(1,11) STUB(1,12) STUB(1,13) STUB(1,14) STUB(1,15)
STUB(1,16) STUB(1,17) STUB(1,18) STUB(1,19) STUB(1,20) STUB(1,21) STUB(1,22) STUB(1,23) STUB(1,24) STUB(1,25) STUB(1,26) STUB(1,27) STUB(1,28) STUB(1,29) STUB(1,30) STUB(1,31)
STUB(1,32) STUB(1,33) STUB(1,34) STUB(1,35) STUB(1,36) STUB(1,37) STUB(1,38) STUB(1,39) STUB(1,40) STUB(1,41) STUB(1,42) STUB(1,43) STUB(1,44) STUB(1,45) STUB(1,46) STUB(1,47)
STUB(1,48) STUB(1,49) STUB(1,50) STUB(1,51) STUB(1,52) STUB(1,53) STUB(1,54) STUB(1,55) STUB(1,56) STUB(1,57) STUB(1,58) STUB(1,59) STUB(1,60) STUB(1,61) STUB(1,62) STUB(1,63)
STUB(1,64) STUB(1,65) STUB(1,66) STUB(1,67) STUB(1,68) STUB(1,69) STUB(1,70) STUB(1,71) STUB(1,72) STUB(1,73) STUB(1,74) STUB(1,75) STUB(1,76) STUB(1,77) STUB(1,78) STUB(1,79)
STUB(1,80) STUB(1,81) STUB(1,82) STUB(1,83) STUB(1,84) STUB(1,85) STUB(1,86) STUB(1,87) STUB(1,88) STUB(1,89) STUB(1,90) STUB(1,91) STUB(1,92) STUB(1,93) STUB(1,94) STUB(1,95)
STUB(1,96) STUB(1,97) STUB(1,98) STUB(1,99) STUB(1,100) STUB(1,101) STUB(1,102) STUB(1,103) STUB(1,104) STUB(1,105) STUB(1,106) STUB(1,107) STUB(1,108) STUB(1,109) STUB(1,110) STUB(1,111)
STUB(1,112) STUB(1,113) STUB(1,114) STUB(1,115) STUB(1,116) STUB(1,117) STUB(1,118) STUB(1,119) STUB(1,120) STUB(1,121) STUB(1,122) STUB(1,123) STUB(1,124) STUB(1,125) STUB(1,126) STUB(1,127)
STUB(2,0) STUB(2,1) STUB(2,2) STUB(2,3) STUB(2,4) STUB(2,5) STUB(2,6) STUB(2,7) STUB(2,8) STUB(2,9) STUB(2,10) STUB(2,11) STUB(2,12) STUB(2,13) STUB(2,14) STUB(2,15)
STUB(2,16) STUB(2,17) STUB(2,18) STUB(2,19) STUB(2,20) STUB(2,21) STUB(2,22) STUB(2,23) STUB(2,24) STUB(2,25) STUB(2,26) STUB(2,27) STUB(2,28) STUB(2,29) STUB(2,30) STUB(2,31)
STUB(2,32) STUB(2,33) STUB(2,34) STUB(2,35) STUB(2,36) STUB(2,37) STUB(2,38) STUB(2,39) STUB(2,40) STUB(2,41) STUB(2,42) STUB(2,43) STUB(2,44) STUB(2,45) STUB(2,46) STUB(2,47)
STUB(2,48) STUB(2,49) STUB(2,50) STUB(2,51) STUB(2,52) STUB(2,53) STUB(2,54) STUB(2,55) STUB(2,56) STUB(2,57) STUB(2,58) STUB(2,59) STUB(2,60) STUB(2,61) STUB(2,62) STUB(2,63)
STUB(2,64) STUB(2,65) STUB(2,66) STUB(2,67) STUB(2,68) STUB(2,69) STUB(2,70) STUB(2,71) STUB(2,72) STUB(2,73) STUB(2,74) STUB(2,75) STUB(2,76) STUB(2,77) STUB(2,78) STUB(2,79)
STUB(2,80) STUB(2,81) STUB(2,82) STUB(2,83) STUB(2,84) STUB(2,85) STUB(2,86) STUB(2,87) STUB(2,88) STUB(2,89) STUB(2,90) STUB(2,91) STUB(2,92) STUB(2,93) STUB(2,94) STUB(2,95)
STUB(2,96) STUB(2,97) STUB(2,98) STUB(2,99) STUB(2,100) STUB(2,101) STUB(2,102) STUB(2,103) STUB(2,104) STUB(2,105) STUB(2,106) STUB(2,107) STUB(2,108) STUB(2,109) STUB(2,110) STUB(2,111)
STUB(2,112) STUB(2,113) STUB(2,114) STUB(2,115) STUB(2,116) STUB(2,117) STUB(2,118) STUB(2,119) STUB(2,120) STUB(2,121) STUB(2,122) STUB(2,123) STUB(2,124) STUB(2,125) STUB(2,126) STUB(2,127)
STUB(3,0) STUB(3,1) STUB(3,2) STUB(3,3) STUB(3,4) STUB(3,5) STUB(3,6) STUB(3,7) STUB(3,8) STUB(3,9) STUB(3,10) STUB(3,11) STUB(3,12) STUB(3,13) STUB(3,14) STUB(3,15)
STUB(3,16) STUB(3,17) STUB(3,18) STUB(3,19) STUB(3,20) STUB(3,21) STUB(3,22) STUB(3,23) STUB(3,24) STUB(3,25) STUB(3,26) STUB(3,27) STUB(3,28) STUB(3,29) STUB(3,30) STUB(3,31)
STUB(3,32) STUB(3,33) STUB(3,34) STUB(3,35) STUB(3,36) STUB(3,37) STUB(3,38) STUB(3,39) STUB(3,40) STUB(3,41) STUB(3,42) STUB(3,43) STUB(3,44) STUB(3,45) STUB(3,46) STUB(3,47)
STUB(3,48) STUB(3,49) STUB(3,50) STUB(3,51) STUB(3,52) STUB(3,53) STUB(3,54) STUB(3,55) STUB(3,56) STUB(3,57) STUB(3,58) STUB(3,59) STUB(3,60) STUB(3,61) STUB(3,62) STUB(3,63)
STUB(3,64) STUB(3,65) STUB(3,66) STUB(3,67) STUB(3,68) STUB(3,69) STUB(3,70) STUB(3,71) STUB(3,72) STUB(3,73) STUB(3,74) STUB(3,75) STUB(3,76) STUB(3,77) STUB(3,78) STUB(3,79)
STUB(3,80) STUB(3,81) STUB(3,82) STUB(3,83) STUB(3,84) STUB(3,85) STUB(3,86) STUB(3,87) STUB(3,88) STUB(3,89) STUB(3,90) STUB(3,91) STUB(3,92) STUB(3,93) STUB(3,94) STUB(3,95)
STUB(3,96) STUB(3,97) STUB(3,98) STUB(3,99) STUB(3,100) STUB(3,101) STUB(3,102) STUB(3,103) STUB(3,104) STUB(3,105) STUB(3,106) STUB(3,107) STUB(3,108) STUB(3,109) STUB(3,110) STUB(3,111)
STUB(3,112) STUB(3,113) STUB(3,114) STUB(3,115) STUB(3,116) STUB(3,117) STUB(3,118) STUB(3,119) STUB(3,120) STUB(3,121) STUB(3,122) STUB(3,123) STUB(3,124) STUB(3,125) STUB(3,126) STUB(3,127)
STUB(4,0) STUB(4,1) STUB(4,2) STUB(4,3) STUB(4,4) STUB(4,5) STUB(4,6) STUB(4,7) STUB(4,8) STUB(4,9) STUB(4,10) STUB(4,11) STUB(4,12) STUB(4,13) STUB(4,14) STUB(4,15)
STUB(4,16) STUB(4,17) STUB(4,18) STUB(4,19) STUB(4,20) STUB(4,21) STUB(4,22) STUB(4,23) STUB(4,24) STUB(4,25) STUB(4,26) STUB(4,27) STUB(4,28) STUB(4,29) STUB(4,30) STUB(4,31)
STUB(4,32) STUB(4,33) STUB(4,34) STUB(4,35) STUB(4,36) STUB(4,37) STUB(4,38) STUB(4,39) STUB(4,40) STUB(4,41) STUB(4,42) STUB(4,43) STUB(4,44) STUB(4,45) STUB(4,46) STUB(4,47)
STUB(4,48) STUB(4,49) STUB(4,50) STUB(4,51) STUB(4,52) STUB(4,53) STUB(4,54) STUB(4,55) STUB(4,56) STUB(4,57) STUB(4,58) STUB(4,59) STUB(4,60) STUB(4,61) STUB(4,62) STUB(4,63)
STUB(4,64) STUB(4,65) STUB(4,66) STUB(4,67) STUB(4,68) STUB(4,69) STUB(4,70) STUB(4,71) STUB(4,72) STUB(4,73) STUB(4,74) STUB(4,75) STUB(4,76) STUB(4,77) STUB(4,78) STUB(4,79)
STUB(4,80) STUB(4,81) STUB(4,82) STUB(4,83) STUB(4,84) STUB(4,85) STUB(4,86) STUB(4,87) STUB(4,88) STUB(4,89) STUB(4,90) STUB(4,91) STUB(4,92) STUB(4,93) STUB(4,94) STUB(4,95)
STUB(4,96) STUB(4,97) STUB(4,98) STUB(4,99) STUB(4,100) STUB(4,101) STUB(4,102) STUB(4,103) STUB(4,104) STUB(4,105) STUB(4,106) STUB(4,107) STUB(4,108) STUB(4,109) STUB(4,110) STUB(4,111)
STUB(4,112) STUB(4,113) STUB(4,114) STUB(4,115) STUB(4,116) STUB(4,117) STUB(4,118) STUB(4,119) STUB(4,120) STUB(4,121) STUB(4,122) STUB(4,123) STUB(4,124) STUB(4,125) STUB(4,126) STUB(4,127)
STUB(5,0) STUB(5,1) STUB(5,2) STUB(5,3) STUB(5,4) STUB(5,5) STUB(5,6) STUB(5,7) STUB(5,8) STUB(5,9) STUB(5,10) STUB(5,11) STUB(5,12) STUB(5,13) STUB(5,14) STUB(5,15)
STUB(5,16) STUB(5,17) STUB(5,18) STUB(5,19) STUB(5,20) STUB(5,21) STUB(5,22) STUB(5,23) STUB(5,24) STUB(5,25) STUB(5,26) STUB(5,27) STUB(5,28) STUB(5,29) STUB(5,30) STUB(5,31)
STUB(5,32) STUB(5,33) STUB(5,34) STUB(5,35) STUB(5,36) STUB(5,37) STUB(5,38) STUB(5,39) STUB(5,40) STUB(5,41) STUB(5,42) STUB(5,43) STUB(5,44) STUB(5,45) STUB(5,46) STUB(5,47)
STUB(5,48) STUB(5,49) STUB(5,50) STUB(5,51) STUB(5,52) STUB(5,53) STUB(5,54) STUB(5,55) STUB(5,56) STUB(5,57) STUB(5,58) STUB(5,59) STUB(5,60) STUB(5,61) STUB(5,62) STUB(5,63)
STUB(5,64) STUB(5,65) STUB(5,66) STUB(5,67) STUB(5,68) STUB(5,69) STUB(5,70) STUB(5,71) STUB(5,72) STUB(5,73) STUB(5,74) STUB(5,75) STUB(5,76) STUB(5,77) STUB(5,78) STUB(5,79)
STUB(5,80) STUB(5,81) STUB(5,82) STUB(5,83) STUB(5,84) STUB(5,85) STUB(5,86) STUB(5,87) STUB(5,88) STUB(5,89) STUB(5,90) STUB(5,91) STUB(5,92) STUB(5,93) STUB(5,94) STUB(5,95)
STUB(5,96) STUB(5,97) STUB(5,98) STUB(5,99) STUB(5,100) STUB(5,101) STUB(5,102) STUB(5,103) STUB(5,104) STUB(5,105) STUB(5,106) STUB(5,107) STUB(5,108) STUB(5,109) STUB(5,110) STUB(5,111)
STUB(5,112) STUB(5,113) STUB(5,114) STUB(5,115) STUB(5,116) STUB(5,117) STUB(5,118) STUB(5,119) STUB(5,120) STUB(5,121) STUB(5,122) STUB(5,123) STUB(5,124) STUB(5,125) STUB(5,126) STUB(5,127)
STUB(6,0) STUB(6,1) STUB(6,2) STUB(6,3) STUB(6,4) STUB(6,5) STUB(6,6) STUB(6,7) STUB(6,8) STUB(6,9) STUB(6,10) STUB(6,11) STUB(6,12) STUB(6,13) STUB(6,14) STUB(6,15)
STUB(6,16) STUB(6,17) STUB(6,18) STUB(6,19) STUB(6,20) STUB(6,21) STUB(6,22) STUB(6,23) STUB(6,24) STUB(6,25) STUB(6,26) STUB(6,27) STUB(6,28) STUB(6,29) STUB(6,30) STUB(6,31)
STUB(6,32) STUB(6,33) STUB(6,34) STUB(6,35) STUB(6,36) STUB(6,37) STUB(6,38) STUB(6,39) STUB(6,40) STUB(6,41) STUB(6,42) STUB(6,43) STUB(6,44) STUB(6,45) STUB(6,46) STUB(6,47)
STUB(6,48) STUB(6,49) STUB(6,50) STUB(6,51) STUB(6,52) STUB(6,53) STUB(6,54) STUB(6,55) STUB(6,56) STUB(6,57) STUB(6,58) STUB(6,59) STUB(6,60) STUB(6,61) STUB(6,62) STUB(6,63)
STUB(6,64) STUB(6,65) STUB(6,66) STUB(6,67) STUB(6,68) STUB(6,69) STUB(6,70) STUB(6,71) STUB(6,72) STUB(6,73) STUB(6,74) STUB(6,75) STUB(6,76) STUB(6,77) STUB(6,78) STUB(6,79)
STUB(6,80) STUB(6,81) STUB(6,82) STUB(6,83) STUB(6,84) STUB(6,85) STUB(6,86) STUB(6,87) STUB(6,88) STUB(6,89) STUB(6,90) STUB(6,91) STUB(6,92) STUB(6,93) STUB(6,94) STUB(6,95)
STUB(6,96) STUB(6,97) STUB(6,98) STUB(6,99) STUB(6,100) STUB(6,101) STUB(6,102) STUB(6,103) STUB(6,104) STUB(6,105) STUB(6,106) STUB(6,107) STUB(6,108) STUB(6,109) STUB(6,110) STUB(6,111)
STUB(6,112) STUB(6,113) STUB(6,114) STUB(6,115) STUB(6,116) STUB(6,117) STUB(6,118) STUB(6,119) STUB(6,120) STUB(6,121) STUB(6,122) STUB(6,123) STUB(6,124) STUB(6,125) STUB(6,126) STUB(6,127)
STUB(7,0) STUB(7,1) STUB(7,2) STUB(7,3) STUB(7,4) STUB(7,5) STUB(7,6) STUB(7,7) STUB(7,8) STUB(7,9) STUB(7,10) STUB(7,11) STUB(7,12) STUB(7,13) STUB(7,14) STUB(7,15)
STUB(7,16) STUB(7,17) STUB(7,18) STUB(7,19) STUB(7,20) STUB(7,21) STUB(7,22) STUB(7,23) STUB(7,24) STUB(7,25) STUB(7,26) STUB(7,27) STUB(7,28) STUB(7,29) STUB(7,30) STUB(7,31)
STUB(7,32) STUB(7,33) STUB(7,34) STUB(7,35) STUB(7,36) STUB(7,37) STUB(7,38) STUB(7,39) STUB(7,40) STUB(7,41) STUB(7,42) STUB(7,43) STUB(7,44) STUB(7,45) STUB(7,46) STUB(7,47)
STUB(7,48) STUB(7,49) STUB(7,50) STUB(7,51) STUB(7,52) STUB(7,53) STUB(7,54) STUB(7,55) STUB(7,56) STUB(7,57) STUB(7,58) STUB(7,59) STUB(7,60) STUB(7,61) STUB(7,62) STUB(7,63)
STUB(7,64) STUB(7,65) STUB(7,66) STUB(7,67) STUB(7,68) STUB(7,69) STUB(7,70) STUB(7,71) STUB(7,72) STUB(7,73) STUB(7,74) STUB(7,75) STUB(7,76) STUB(7,77) STUB(7,78) STUB(7,79)
STUB(7,80) STUB(7,81) STUB(7,82) STUB(7,83) STUB(7,84) STUB(7,85) STUB(7,86) STUB(7,87) STUB(7,88) STUB(7,89) STUB(7,90) STUB(7,91) STUB(7,92) STUB(7,93) STUB(7,94) STUB(7,95)
STUB(7,96) STUB(7,97) STUB(7,98) STUB(7,99) STUB(7,100) STUB(7,101) STUB(7,102) STUB(7,103) STUB(7,104) STUB(7,105) STUB(7,106) STUB(7,107) STUB(7,108) STUB(7,109) STUB(7,110) STUB(7,111)
STUB(7,112) STUB(7,113) STUB(7,114) STUB(7,115) STUB(7,116) STUB(7,117) STUB(7,118) STUB(7,119) STUB(7,120) STUB(7,121) STUB(7,122) STUB(7,123) STUB(7,124) STUB(7,125) STUB(7,126) STUB(7,127)
STUB(8,0) STUB(8,1) STUB(8,2) STUB(8,3) STUB(8,4) STUB(8,5) STUB(8,6) STUB(8,7) STUB(8,8) STUB(8,9) STUB(8,10) STUB(8,11) STUB(8,12) STUB(8,13) STUB(8,14) STUB(8,15)
STUB(8,16) STUB(8,17) STUB(8,18) STUB(8,19) STUB(8,20) STUB(8,21) STUB(8,22) STUB(8,23) STUB(8,24) STUB(8,25) STUB(8,26) STUB(8,27) STUB(8,28) STUB(8,29) STUB(8,30) STUB(8,31)
STUB(8,32) STUB(8,33) STUB(8,34) STUB(8,35) STUB(8,36) STUB(8,37) STUB(8,38) STUB(8,39) STUB(8,40) STUB(8,41) STUB(8,42) STUB(8,43) STUB(8,44) STUB(8,45) STUB(8,46) STUB(8,47)
STUB(8,48) STUB(8,49) STUB(8,50) STUB(8,51) STUB(8,52) STUB(8,53) STUB(8,54) STUB(8,55) STUB(8,56) STUB(8,57) STUB(8,58) STUB(8,59) STUB(8,60) STUB(8,61) STUB(8,62) STUB(8,63)
STUB(8,64) STUB(8,65) STUB(8,66) STUB(8,67) STUB(8,68) STUB(8,69) STUB(8,70) STUB(8,71) STUB(8,72) STUB(8,73) STUB(8,74) STUB(8,75) STUB(8,76) STUB(8,77) STUB(8,78) STUB(8,79)
STUB(8,80) STUB(8,81) STUB(8,82) STUB(8,83) STUB(8,84) STUB(8,85) STUB(8,86) STUB(8,87) STUB(8,88) STUB(8,89) STUB(8,90) STUB(8,91) STUB(8,92) STUB(8,93) STUB(8,94) STUB(8,95)
STUB(8,96) STUB(8,97) STUB(8,98) STUB(8,99) STUB(8,100) STUB(8,101) STUB(8,102) STUB(8,103) STUB(8,104) STUB(8,105) STUB(8,106) STUB(8,107) STUB(8,108) STUB(8,109) STUB(8,110) STUB(8,111)
STUB(8,112) STUB(8,113) STUB(8,114) STUB(8,115) STUB(8,116) STUB(8,117) STUB(8,118) STUB(8,119) STUB(8,120) STUB(8,121) STUB(8,122) STUB(8,123) STUB(8,124) STUB(8,125) STUB(8,126) STUB(8,127)
STUB(9,0) STUB(9,1) STUB(9,2) STUB(9,3) STUB(9,4) STUB(9,5) STUB(9,6) STUB(9,7) STUB(9,8) STUB(9,9) STUB(9,10) STUB(9,11) STUB(9,12) STUB(9,13) STUB(9,14) STUB(9,15)
STUB(9,16) STUB(9,17) STUB(9,18) STUB(9,19) STUB(9,20) STUB(9,21) STUB(9,22) STUB(9,23) STUB(9,24) STUB(9,25) STUB(9,26) STUB(9,27) STUB(9,28) STUB(9,29) STUB(9,30) STUB(9,31)
STUB(9,32) STUB(9,33) STUB(9,34) STUB(9,35) STUB(9,36) STUB(9,37) STUB(9,38) STUB(9,39) STUB(9,40) STUB(9,41) STUB(9,42) STUB(9,43) STUB(9,44) STUB(9,45) STUB(9,46) STUB(9,47)
STUB(9,48) STUB(9,49) STUB(9,50) STUB(9,51) STUB(9,52) STUB(9,53) STUB(9,54) STUB(9,55) STUB(9,56) STUB(9,57) STUB(9,58) STUB(9,59) STUB(9,60) STUB(9,61) STUB(9,62) STUB(9,63)
STUB(9,64) STUB(9,65) STUB(9,66) STUB(9,67) STUB(9,68) STUB(9,69) STUB(9,70) STUB(9,71) STUB(9,72) STUB(9,73) STUB(9,74) STUB(9,75) STUB(9,76) STUB(9,77) STUB(9,78) STUB(9,79)
STUB(9,80) STUB(9,81) STUB(9,82) STUB(9,83) STUB(9,84) STUB(9,85) STUB(9,86) STUB(9,87) STUB(9,88) STUB(9,89) STUB(9,90) STUB(9,91) STUB(9,92) STUB(9,93) STUB(9,94) STUB(9,95)
STUB(9,96) STUB(9,97) STUB(9,98) STUB(9,99) STUB(9,100) STUB(9,101) STUB(9,102) STUB(9,103) STUB(9,104) STUB(9,105) STUB(9,106) STUB(9,107) STUB(9,108) STUB(9,109) STUB(9,110) STUB(9,111)
STUB(9,112) STUB(9,113) STUB(9,114) STUB(9,115) STUB(9,116) STUB(9,117) STUB(9,118) STUB(9,119) STUB(9,120) STUB(9,121) STUB(9,122) STUB(9,123) STUB(9,124) STUB(9,125) STUB(9,126) STUB(9,127)
STUB(10,0) STUB(10,1) STUB(10,2) STUB(10,3) STUB(10,4) STUB(10,5) STUB(10,6) STUB(10,7) STUB(10,8) STUB(10,9) STUB(10,10) STUB(10,11) STUB(10,12) STUB(10,13) STUB(10,14) STUB(10,15)
STUB(10,16) STUB(10,17) STUB(10,18) STUB(10,19) STUB(10,20) STUB(10,21) STUB(10,22) STUB(10,23) STUB(10,24) STUB(10,25) STUB(10,26) STUB(10,27) STUB(10,28) STUB(10,29) STUB(10,30) STUB(10,31)
STUB(10,32) STUB(10,33) STUB(10,34) STUB(10,35) STUB(10,36) STUB(10,37) STUB(10,38) STUB(10,39) STUB(10,40) STUB(10,41) STUB(10,42) STUB(10,43) STUB(10,44) STUB(10,45) STUB(10,46) STUB(10,47)
STUB(10,48) STUB(10,49) STUB(10,50) STUB(10,51) STUB(10,52) STUB(10,53) STUB(10,54) STUB(10,55) STUB(10,56) STUB(10,57) STUB(10,58) STUB(10,59) STUB(10,60) STUB(10,61) STUB(10,62) STUB(10,63)
STUB(10,64) STUB(10,65) STUB(10,66) STUB(10,67) STUB(10,68) STUB(10,69) STUB(10,70) STUB(10,71) STUB(10,72) STUB(10,73) STUB(10,74) STUB(10,75) STUB(10,76) STUB(10,77) STUB(10,78) STUB(10,79)
STUB(10,80) STUB(10,81) STUB(10,82) STUB(10,83) STUB(10,84) STUB(10,85) STUB(10,86) STUB(10,87) STUB(10,88) STUB(10,89) STUB(10,90) STUB(10,91) STUB(10,92) STUB(10,93) STUB(10,94) STUB(10,95)
STUB(10,96) STUB(10,97) STUB(10,98) STUB(10,99) STUB(10,100) STUB(10,101) STUB(10,102) STUB(10,103) STUB(10,104) STUB(10,105) STUB(10,106) STUB(10,107) STUB(10,108) STUB(10,109) STUB(10,110) STUB(10,111)
STUB(10,112) STUB(10,113) STUB(10,114) STUB(10,115) STUB(10,116) STUB(10,117) STUB(10,118) STUB(10,119) STUB(10,120) STUB(10,121) STUB(10,122) STUB(10,123) STUB(10,124) STUB(10,125) STUB(10,126) STUB(10,127)
STUB(11,0) STUB(11,1) STUB(11,2) STUB(11,3) STUB(11,4) STUB(11,5) STUB(11,6) STUB(11,7) STUB(11,8) STUB(11,9) STUB(11,10) STUB(11,11) STUB(11,12) STUB(11,13) STUB(11,14) STUB(11,15)
STUB(11,16) STUB(11,17) STUB(11,18) STUB(11,19) STUB(11,20) STUB(11,21) STUB(11,22) STUB(11,23) STUB(11,24) STUB(11,25) STUB(11,26) STUB(11,27) STUB(11,28) STUB(11,29) STUB(11,30) STUB(11,31)
STUB(11,32) STUB(11,33) STUB(11,34) STUB(11,35) STUB(11,36) STUB(11,37) STUB(11,38) STUB(11,39) STUB(11,40) STUB(11,41) STUB(11,42) STUB(11,43) STUB(11,44) STUB(11,45) STUB(11,46) STUB(11,47)
STUB(11,48) STUB(11,49) STUB(11,50) STUB(11,51) STUB(11,52) STUB(11,53) STUB(11,54) STUB(11,55) STUB(11,56) STUB(11,57) STUB(11,58) STUB(11,59) STUB(11,60) STUB(11,61) STUB(11,62) STUB(11,63)
STUB(11,64) STUB(11,65) STUB(11,66) STUB(11,67) STUB(11,68) STUB(11,69) STUB(11,70) STUB(11,71) STUB(11,72) STUB(11,73) STUB(11,74) STUB(11,75) STUB(11,76) STUB(11,77) STUB(11,78) STUB(11,79)
STUB(11,80) STUB(11,81) STUB(11,82) STUB(11,83) STUB(11,84) STUB(11,85) STUB(11,86) STUB(11,87) STUB(11,88) STUB(11,89) STUB(11,90) STUB(11,91) STUB(11,92) STUB(11,93) STUB(11,94) STUB(11,95)
STUB(11,96) STUB(11,97) STUB(11,98) STUB(11,99) STUB(11,100) STUB(11,101) STUB(11,102) STUB(11,103) STUB(11,104) STUB(11,105) STUB(11,106) STUB(11,107) STUB(11,108) STUB(11,109) STUB(11,110) STUB(11,111)
STUB(11,112) STUB(11,113) STUB(11,114) STUB(11,115) STUB(11,116) STUB(11,117) STUB(11,118) STUB(11,119) STUB(11,120) STUB(11,121) STUB(11,122) STUB(11,123) STUB(11,124) STUB(11,125) STUB(11,126) STUB(11,127)
STUB(12,0) STUB(12,1) STUB(12,2) STUB(12,3) STUB(12,4) STUB(12,5) STUB(12,6) STUB(12,7) STUB(12,8) STUB(12,9) STUB(12,10) STUB(12,11) STUB(12,12) STUB(12,13) STUB(12,14) STUB(12,15)
STUB(12,16) STUB(12,17) STUB(12,18) STUB(12,19) STUB(12,20) STUB(12,21) STUB(12,22) STUB(12,23) STUB(12,24) STUB(12,25) STUB(12,26) STUB(12,27) STUB(12,28) STUB(12,29) STUB(12,30) STUB(12,31)
STUB(12,32) STUB(12,33) STUB(12,34) STUB(12,35) STUB(12,36) STUB(12,37) STUB(12,38) STUB(12,39) STUB(12,40) STUB(12,41) STUB(12,42) STUB(12,43) STUB(12,44) STUB(12,45) STUB(12,46) STUB(12,47)
STUB(12,48) STUB(12,49) STUB(12,50) STUB(12,51) STUB(12,52) STUB(12,53) STUB(12,54) STUB(12,55) STUB(12,56) STUB(12,57) STUB(12,58) STUB(12,59) STUB(12,60) STUB(12,61) STUB(12,62) STUB(12,63)
STUB(12,64) STUB(12,65) STUB(12,66) STUB(12,67) STUB(12,68) STUB(12,69) STUB(12,70) STUB(12,71) STUB(12,72) STUB(12,73) STUB(12,74) STUB(12,75) STUB(12,76) STUB(12,77) STUB(12,78) STUB(12,79)
STUB(12,80) STUB(12,81) STUB(12,82) STUB(12,83) STUB(12,84) STUB(12,85) STUB(12,86) STUB(12,87) STUB(12,88) STUB(12,89) STUB(12,90) STUB(12,91) STUB(12,92) STUB(12,93) STUB(12,94) STUB(12,95)
STUB(12,96) STUB(12,97) STUB(12,98) STUB(12,99) STUB(12,100) STUB(12,101) STUB(12,102) STUB(12,103) STUB(12,104) STUB(12,105) STUB(12,106) STUB(12,107) STUB(12,108) STUB(12,109) STUB(12,110) STUB(12,111)
STUB(12,112) STUB(12,113) STUB(12,114) STUB(12,115) STUB(12,116) STUB(12,117) STUB(12,118) STUB(12,119) STUB(12,120) STUB(12,121) STUB(12,122) STUB(12,123) STUB(12,124) STUB(12,125) STUB(12,126) STUB(12,127)
STUB(13,0) STUB(13,1) STUB(13,2) STUB(13,3) STUB(13,4) STUB(13,5) STUB(13,6) STUB(13,7) STUB(13,8) STUB(13,9) STUB(13,10) STUB(13,11) STUB(13,12) STUB(13,13) STUB(13,14) STUB(13,15)
STUB(13,16) STUB(13,17) STUB(13,18) STUB(13,19) STUB(13,20) STUB(13,21) STUB(13,22) STUB(13,23) STUB(13,24) STUB(13,25) STUB(13,26) STUB(13,27) STUB(13,28) STUB(13,29) STUB(13,30) STUB(13,31)
STUB(13,32) STUB(13,33) STUB(13,34) STUB(13,35) STUB(13,36) STUB(13,37) STUB(13,38) STUB(13,39) STUB(13,40) STUB(13,41) STUB(13,42) STUB(13,43) STUB(13,44) STUB(13,45) STUB(13,46) STUB(13,47)
STUB(13,48) STUB(13,49) STUB(13,50) STUB(13,51) STUB(13,52) STUB(13,53) STUB(13,54) STUB(13,55) STUB(13,56) STUB(13,57) STUB(13,58) STUB(13,59) STUB(13,60) STUB(13,61) STUB(13,62) STUB(13,63)
STUB(13,64) STUB(13,65) STUB(13,66) STUB(13,67) STUB(13,68) STUB(13,69) STUB(13,70) STUB(13,71) STUB(13,72) STUB(13,73) STUB(13,74) STUB(13,75) STUB(13,76) STUB(13,77) STUB(13,78) STUB(13,79)
STUB(13,80) STUB(13,81) STUB(13,82) STUB(13,83) STUB(13,84) STUB(13,85) STUB(13,86) STUB(13,87) STUB(13,88) STUB(13,89) STUB(13,90) STUB(13,91) STUB(13,92) STUB(13,93) STUB(13,94) STUB(13,95)
STUB(13,96) STUB(13,97) STUB(13,98) STUB(13,99) STUB(13,100) STUB(13,101) STUB(13,102) STUB(13,103) STUB(13,104) STUB(13,105) STUB(13,106) STUB(13,107) STUB(13,108) STUB(13,109) STUB(13,110) STUB(13,111)
STUB(13,112) STUB(13,113) STUB(13,114) STUB(13,115) STUB(13,116) STUB(13,117) STUB(13,118) STUB(13,119) STUB(13,120) STUB(13,121) STUB(13,122) STUB(13,123) STUB(13,124) STUB(13,125) STUB(13,126) STUB(13,127)
STUB(14,0) STUB(14,1) STUB(14,2) STUB(14,3) STUB(14,4) STUB(14,5) STUB(14,6) STUB(14,7) STUB(14,8) STUB(14,9) STUB(14,10) STUB(14,11) STUB(14,12) STUB(14,13) STUB(14,14) STUB(14,15)
STUB(14,16) STUB(14,17) STUB(14,18) STUB(14,19) STUB(14,20) STUB(14,21) STUB(14,22) STUB(14,23) STUB(14,24) STUB(14,25) STUB(14,26) STUB(14,27) STUB(14,28) STUB(14,29) STUB(14,30) STUB(14,31)
STUB(14,32) STUB(14,33) STUB(14,34) STUB(14,35) STUB(14,36) STUB(14,37) STUB(14,38) STUB(14,39) STUB(14,40) STUB(14,41) STUB(14,42) STUB(14,43) STUB(14,44) STUB(14,45) STUB(14,46) STUB(14,47)
STUB(14,48) STUB(14,49) STUB(14,50) STUB(14,51) STUB(14,52) STUB(14,53) STUB(14,54) STUB(14,55) STUB(14,56) STUB(14,57) STUB(14,58) STUB(14,59) STUB(14,60) STUB(14,61) STUB(14,62) STUB(14,63)
STUB(14,64) STUB(14,65) STUB(14,66) STUB(14,67) STUB(14,68) STUB(14,69) STUB(14,70) STUB(14,71) STUB(14,72) STUB(14,73) STUB(14,74) STUB(14,75) STUB(14,76) STUB(14,77) STUB(14,78) STUB(14,79)
STUB(14,80) STUB(14,81) STUB(14,82) STUB(14,83) STUB(14,84) STUB(14,85) STUB(14,86) STUB(14,87) STUB(14,88) STUB(14,89) STUB(14,90) STUB(14,91) STUB(14,92) STUB(14,93) STUB(14,94) STUB(14,95)
STUB(14,96) STUB(14,97) STUB(14,98) STUB(14,99) STUB(14,100) STUB(14,101) STUB(14,102) STUB(14,103) STUB(14,104) STUB(14,105) STUB(14,106) STUB(14,107) STUB(14,108) STUB(14,109) STUB(14,110) STUB(14,111)
STUB(14,112) STUB(14,113) STUB(14,114) STUB(14,115) STUB(14,116) STUB(14,117) STUB(14,118) STUB(14,119) STUB(14,120) STUB(14,121) STUB(14,122) STUB(14,123) STUB(14,124) STUB(14,125) STUB(14,126) STUB(14,127)
STUB(15,0) STUB(15,1) STUB(15,2) STUB(15,3) STUB(15,4) STUB(15,5) STUB(15,6) STUB(15,7) STUB(15,8) STUB(15,9) STUB(15,10) STUB(15,11) STUB(15,12) STUB(15,13) STUB(15,14) STUB(15,15)
STUB(15,16) STUB(15,17) STUB(15,18) STUB(15,19) STUB(15,20) STUB(15,21) STUB(15,22) STUB(15,23) STUB(15,24) STUB(15,25) STUB(15,26) STUB(15,27) STUB(15,28) STUB(15,29) STUB(15,30) STUB(15,31)
STUB(15,32) STUB(15,33) STUB(15,34) STUB(15,35) STUB(15,36) STUB(15,37) STUB(15,38) STUB(15,39) STUB(15,40) STUB(15,41) STUB(15,42) STUB(15,43) STUB(15,44) STUB(15,45) STUB(15,46) STUB(15,47)
STUB(15,48) STUB(15,49) STUB(15,50) STUB(15,51) STUB(15,52) STUB(15,53) STUB(15,54) STUB(15,55) STUB(15,56) STUB(15,57) STUB(15,58) STUB(15,59) STUB(15,60) STUB(15,61) STUB(15,62) STUB(15,63)
STUB(15,64) STUB(15,65) STUB(15,66) STUB(15,67) STUB(15,68) STUB(15,69) STUB(15,70) STUB(15,71) STUB(15,72) STUB(15,73) STUB(15,74) STUB(15,75) STUB(15,76) STUB(15,77) STUB(15,78) STUB(15,79)
STUB(15,80) STUB(15,81) STUB(15,82) STUB(15,83) STUB(15,84) STUB(15,85) STUB(15,86) STUB(15,87) STUB(15,88) STUB(15,89) STUB(15,90) STUB(15,91) STUB(15,92) STUB(15,93) STUB(15,94) STUB(15,95)
STUB(15,96) STUB(15,97) STUB(15,98) STUB(15,99) STUB(15,100) STUB(15,101) STUB(15,102) STUB(15,103) STUB(15,104) STUB(15,105) STUB(15,106) STUB(15,107) STUB(15,108) STUB(15,109) STUB(15,110) STUB(15,111)
STUB(15,112) STUB(15,113) STUB(15,114) STUB(15,115) STUB(15,116) STUB(15,117) STUB(15,118) STUB(15,119) STUB(15,120) STUB(15,121) STUB(15,122) STUB(15,123) STUB(15,124) STUB(15,125) STUB(15,126) STUB(15,127)
STUB(16,0) STUB(16,1) STUB(16,2) STUB(16,3) STUB(16,4) STUB(16,5) STUB(16,6) STUB(16,7) STUB(16,8) STUB(16,9) STUB(16,10) STUB(16,11) STUB(16,12) STUB(16,13) STUB(16,14) STUB(16,15)
STUB(16,16) STUB(16,17) STUB(16,18) STUB(16,19) STUB(16,20) STUB(16,21) STUB(16,22) STUB(16,23) STUB(16,24) STUB(16,25) STUB(16,26) STUB(16,27) STUB(16,28) STUB(16,29) STUB(16,30) STUB(16,31)
STUB(16,32) STUB(16,33) STUB(16,34) STUB(16,35) STUB(16,36) STUB(16,37) STUB(16,38) STUB(16,39) STUB(16,40) STUB(16,41) STUB(16,42) STUB(16,43) STUB(16,44) STUB(16,45) STUB(16,46) STUB(16,47)
STUB(16,48) STUB(16,49) STUB(16,50) STUB(16,51) STUB(16,52) STUB(16,53) STUB(16,54) STUB(16,55) STUB(16,56) STUB(16,57) STUB(16,58) STUB(16,59) STUB(16,60) STUB(16,61) STUB(16,62) STUB(16,63)
STUB(16,64) STUB(16,65) STUB(16,66) STUB(16,67) STUB(16,68) STUB(16,69) STUB(16,70) STUB(16,71) STUB(16,72) STUB(16,73) STUB(16,74) STUB(16,75) STUB(16,76) STUB(16,77) STUB(16,78) STUB(16,79)
STUB(16,80) STUB(16,81) STUB(16,82) STUB(16,83) STUB(16,84) STUB(16,85) STUB(16,86) STUB(16,87) STUB(16,88) STUB(16,89) STUB(16,90) STUB(16,91) STUB(16,92) STUB(16,93) STUB(16,94) STUB(16,95)
STUB(16,96) STUB(16,97) STUB(16,98) STUB(16,99) STUB(16,100) STUB(16,101) STUB(16,102) STUB(16,103) STUB(16,104) STUB(16,105) STUB(16,106) STUB(16,107) STUB(16,108) STUB(16,109) STUB(16,110) STUB(16,111)
STUB(16,112) STUB(16,113) STUB(16,114) STUB(16,115) STUB(16,116) STUB(16,117) STUB(16,118) STUB(16,119) STUB(16,120) STUB(16,121) STUB(16,122) STUB(16,123) STUB(16,124) STUB(16,125) STUB(16,126) STUB(16,127)
STUB(17,0) STUB(17,1) STUB(17,2) STUB(17,3) STUB(17,4) STUB(17,5) STUB(17,6) STUB(17,7) STUB(17,8) STUB(17,9) STUB(17,10) STUB(17,11) STUB(17,12) STUB(17,13) STUB(17,14) STUB(17,15)
STUB(17,16) STUB(17,17) STUB(17,18) STUB(17,19) STUB(17,20) STUB(17,21) STUB(17,22) STUB(17,23) STUB(17,24) STUB(17,25) STUB(17,26) STUB(17,27) STUB(17,28) STUB(17,29) STUB(17,30) STUB(17,31)
STUB(17,32) STUB(17,33) STUB(17,34) STUB(17,35) STUB(17,36) STUB(17,37) STUB(17,38) STUB(17,39) STUB(17,40) STUB(17,41) STUB(17,42) STUB(17,43) STUB(17,44) STUB(17,45) STUB(17,46) STUB(17,47)
STUB(17,48) STUB(17,49) STUB(17,50) STUB(17,51) STUB(17,52) STUB(17,53) STUB(17,54) STUB(17,55) STUB(17,56) STUB(17,57) STUB(17,58) STUB(17,59) STUB(17,60) STUB(17,61) STUB(17,62) STUB(17,63)
STUB(17,64) STUB(17,65) STUB(17,66) STUB(17,67) STUB(17,68) STUB(17,69) STUB(17,70) STUB(17,71) STUB(17,72) STUB(17,73) STUB(17,74) STUB(17,75) STUB(17,76) STUB(17,77) STUB(17,78) STUB(17,79)
STUB(17,80) STUB(17,81) STUB(17,82) STUB(17,83) STUB(17,84) STUB(17,85) STUB(17,86) STUB(17,87) STUB(17,88) STUB(17,89) STUB(17,90) STUB(17,91) STUB(17,92) STUB(17,93) STUB(17,94) STUB(17,95)
STUB(17,96) STUB(17,97) STUB(17,98) STUB(17,99) STUB(17,100) STUB(17,101) STUB(17,102) STUB(17,103) STUB(17,104) STUB(17,105) STUB(17,106) STUB(17,107) STUB(17,108) STUB(17,109) STUB(17,110) STUB(17,111)
STUB(17,112) STUB(17,113) STUB(17,114) STUB(17,115) STUB(17,116) STUB(17,117) STUB(17,118) STUB(17,119) STUB(17,120) STUB(17,121) STUB(17,122) STUB(17,123) STUB(17,124) STUB(17,125) STUB(17,126) STUB(17,127)
STUB(18,0) STUB(18,1) STUB(18,2) STUB(18,3) STUB(18,4) STUB(18,5) STUB(18,6) STUB(18,7) STUB(18,8) STUB(18,9) STUB(18,10) STUB(18,11) STUB(18,12) STUB(18,13) STUB(18,14) STUB(18,15)
STUB(18,16) STUB(18,17) STUB(18,18) STUB(18,19) STUB(18,20) STUB(18,21) STUB(18,22) STUB(18,23) STUB(18,24) STUB(18,25) STUB(18,26) STUB(18,27) STUB(18,28) STUB(18,29) STUB(18,30) STUB(18,31)
STUB(18,32) STUB(18,33) STUB(18,34) STUB(18,35) STUB(18,36) STUB(18,37) STUB(18,38) STUB(18,39) STUB(18,40) STUB(18,41) STUB(18,42) STUB(18,43) STUB(18,44) STUB(18,45) STUB(18,46) STUB(18,47)
STUB(18,48) STUB(18,49) STUB(18,50) STUB(18,51) STUB(18,52) STUB(18,53) STUB(18,54) STUB(18,55) STUB(18,56) STUB(18,57) STUB(18,58) STUB(18,59) STUB(18,60) STUB(18,61) STUB(18,62) STUB(18,63)
STUB(18,64) STUB(18,65) STUB(18,66) STUB(18,67) STUB(18,68) STUB(18,69) STUB(18,70) STUB(18,71) STUB(18,72) STUB(18,73) STUB(18,74) STUB(18,75) STUB(18,76) STUB(18,77) STUB(18,78) STUB(18,79)
STUB(18,80) STUB(18,81) STUB(18,82) STUB(18,83) STUB(18,84) STUB(18,85) STUB(18,86) STUB(18,87) STUB(18,88) STUB(18,89) STUB(18,90) STUB(18,91) STUB(18,92) STUB(18,93) STUB(18,94) STUB(18,95)
STUB(18,96) STUB(18,97) STUB(18,98) STUB(18,99) STUB(18,100) STUB(18,101) STUB(18,102) STUB(18,103) STUB(18,104) STUB(18,105) STUB(18,106) STUB(18,107) STUB(18,108) STUB(18,109) STUB(18,110) STUB(18,111)
STUB(18,112) STUB(18,113) STUB(18,114) STUB(18,115) STUB(18,116) STUB(18,117) STUB(18,118) STUB(18,119) STUB(18,120) STUB(18,121) STUB(18,122) STUB(18,123) STUB(18,124) STUB(18,125) STUB(18,126) STUB(18,127)
STUB(19,0) STUB(19,1) STUB(19,2) STUB(19,3) STUB(19,4) STUB(19,5) STUB(19,6) STUB(19,7) STUB(19,8) STUB(19,9) STUB(19,10) STUB(19,11) STUB(19,12) STUB(19,13) STUB(19,14) STUB(19,15)
STUB(19,16) STUB(19,17) STUB(19,18) STUB(19,19) STUB(19,20) STUB(19,21) STUB(19,22) STUB(19,23) STUB(19,24) STUB(19,25) STUB(19,26) STUB(19,27) STUB(19,28) STUB(19,29) STUB(19,30) STUB(19,31)
STUB(19,32) STUB(19,33) STUB(19,34) STUB(19,35) STUB(19,36) STUB(19,37) STUB(19,38) STUB(19,39) STUB(19,40) STUB(19,41) STUB(19,42) STUB(19,43) STUB(19,44) STUB(19,45) STUB(19,46) STUB(19,47)
STUB(19,48) STUB(19,49) STUB(19,50) STUB(19,51) STUB(19,52) STUB(19,53) STUB(19,54) STUB(19,55) STUB(19,56) STUB(19,57) STUB(19,58) STUB(19,59) STUB(19,60) STUB(19,61) STUB(19,62) STUB(19,63)
STUB(19,64) STUB(19,65) STUB(19,66) STUB(19,67) STUB(19,68) STUB(19,69) STUB(19,70) STUB(19,71) STUB(19,72) STUB(19,73) STUB(19,74) STUB(19,75) STUB(19,76) STUB(19,77) STUB(19,78) STUB(19,79)
STUB(19,80) STUB(19,81) STUB(19,82) STUB(19,83) STUB(19,84) STUB(19,85) STUB(19,86) STUB(19,87) STUB(19,88) STUB(19,89) STUB(19,90) STUB(19,91) STUB(19,92) STUB(19,93) STUB(19,94) STUB(19,95)
STUB(19,96) STUB(19,97) STUB(19,98) STUB(19,99) STUB(19,100) STUB(19,101) STUB(19,102) STUB(19,103) STUB(19,104) STUB(19,105) STUB(19,106) STUB(19,107) STUB(19,108) STUB(19,109) STUB(19,110) STUB(19,111)
STUB(19,112) STUB(19,113) STUB(19,114) STUB(19,115) STUB(19,116) STUB(19,117) STUB(19,118) STUB(19,119) STUB(19,120) STUB(19,121) STUB(19,122) STUB(19,123) STUB(19,124) STUB(19,125) STUB(19,126) STUB(19,127)
STUB(20,0) STUB(20,1) STUB(20,2) STUB(20,3) STUB(20,4) STUB(20,5) STUB(20,6) STUB(20,7) STUB(20,8) STUB(20,9) STUB(20,10) STUB(20,11) STUB(20,12) STUB(20,13) STUB(20,14) STUB(20,15)
STUB(20,16) STUB(20,17) STUB(20,18) STUB(20,19) STUB(20,20) STUB(20,21) STUB(20,22) STUB(20,23) STUB(20,24) STUB(20,25) STUB(20,26) STUB(20,27) STUB(20,28) STUB(20,29) STUB(20,30) STUB(20,31)
STUB(20,32) STUB(20,33) STUB(20,34) STUB(20,35) STUB(20,36) STUB(20,37) STUB(20,38) STUB(20,39) STUB(20,40) STUB(20,41) STUB(20,42) STUB(20,43) STUB(20,44) STUB(20,45) STUB(20,46) STUB(20,47)
STUB(20,48) STUB(20,49) STUB(20,50) STUB(20,51) STUB(20,52) STUB(20,53) STUB(20,54) STUB(20,55) STUB(20,56) STUB(20,57) STUB(20,58) STUB(20,59) STUB(20,60) STUB(20,61) STUB(20,62) STUB(20,63)
STUB(20,64) STUB(20,65) STUB(20,66) STUB(20,67) STUB(20,68) STUB(20,69) STUB(20,70) STUB(20,71) STUB(20,72) STUB(20,73) STUB(20,74) STUB(20,75) STUB(20,76) STUB(20,77) STUB(20,78) STUB(20,79)
STUB(20,80) STUB(20,81) STUB(20,82) STUB(20,83) STUB(20,84) STUB(20,85) STUB(20,86) STUB(20,87) STUB(20,88) STUB(20,89) STUB(20,90) STUB(20,91) STUB(20,92) STUB(20,93) STUB(20,94) STUB(20,95)
STUB(20,96) STUB(20,97) STUB(20,98) STUB(20,99) STUB(20,100) STUB(20,101) STUB(20,102) STUB(20,103) STUB(20,104) STUB(20,105) STUB(20,106) STUB(20,107) STUB(20,108) STUB(20,109) STUB(20,110) STUB(20,111)
STUB(20,112) STUB(20,113) STUB(20,114) STUB(20,115) STUB(20,116) STUB(20,117) STUB(20,118) STUB(20,119) STUB(20,120) STUB(20,121) STUB(20,122) STUB(20,123) STUB(20,124) STUB(20,125) STUB(20,126) STUB(20,127)
STUB(21,0) STUB(21,1) STUB(21,2) STUB(21,3) STUB(21,4) STUB(21,5) STUB(21,6) STUB(21,7) STUB(21,8) STUB(21,9) STUB(21,10) STUB(21,11) STUB(21,12) STUB(21,13) STUB(21,14) STUB(21,15)
STUB(21,16) STUB(21,17) STUB(21,18) STUB(21,19) STUB(21,20) STUB(21,21) STUB(21,22) STUB(21,23) STUB(21,24) STUB(21,25) STUB(21,26) STUB(21,27) STUB(21,28) STUB(21,29) STUB(21,30) STUB(21,31)
STUB(21,32) STUB(21,33) STUB(21,34) STUB(21,35) STUB(21,36) STUB(21,37) STUB(21,38) STUB(21,39) STUB(21,40) STUB(21,41) STUB(21,42) STUB(21,43) STUB(21,44) STUB(21,45) STUB(21,46) STUB(21,47)
STUB(21,48) STUB(21,49) STUB(21,50) STUB(21,51) STUB(21,52) STUB(21,53) STUB(21,54) STUB(21,55) STUB(21,56) STUB(21,57) STUB(21,58) STUB(21,59) STUB(21,60) STUB(21,61) STUB(21,62) STUB(21,63)
STUB(21,64) STUB(21,65) STUB(21,66) STUB(21,67) STUB(21,68) STUB(21,69) STUB(21,70) STUB(21,71) STUB(21,72) STUB(21,73) STUB(21,74) STUB(21,75) STUB(21,76) STUB(21,77) STUB(21,78) STUB(21,79)
STUB(21,80) STUB(21,81) STUB(21,82) STUB(21,83) STUB(21,84) STUB(21,85) STUB(21,86) STUB(21,87) STUB(21,88) STUB(21,89) STUB(21,90) STUB(21,91) STUB(21,92) STUB(21,93) STUB(21,94) STUB(21,95)
STUB(21,96) STUB(21,97) STUB(21,98) STUB(21,99) STUB(21,100) STUB(21,101) STUB(21,102) STUB(21,103) STUB(21,104) STUB(21,105) STUB(21,106) STUB(21,107) STUB(21,108) STUB(21,109) STUB(21,110) STUB(21,111)
STUB(21,112) STUB(21,113) STUB(21,114) STUB(21,115) STUB(21,116) STUB(21,117) STUB(21,118) STUB(21,119) STUB(21,120) STUB(21,121) STUB(21,122) STUB(21,123) STUB(21,124) STUB(21,125) STUB(21,126) STUB(21,127)
STUB(22,0) STUB(22,1) STUB(22,2) STUB(22,3) STUB(22,4) STUB(22,5) STUB(22,6) STUB(22,7) STUB(22,8) STUB(22,9) STUB(22,10) STUB(22,11) STUB(22,12) STUB(22,13) STUB(22,14) STUB(22,15)
STUB(22,16) STUB(22,17) STUB(22,18) STUB(22,19) STUB(22,20) STUB(22,21) STUB(22,22) STUB(22,23) STUB(22,24) STUB(22,25) STUB(22,26) STUB(22,27) STUB(22,28) STUB(22,29) STUB(22,30) STUB(22,31)
STUB(22,32) STUB(22,33) STUB(22,34) STUB(22,35) STUB(22,36) STUB(22,37) STUB(22,38) STUB(22,39) STUB(22,40) STUB(22,41) STUB(22,42) STUB(22,43) STUB(22,44) STUB(22,45) STUB(22,46) STUB(22,47)
STUB(22,48) STUB(22,49) STUB(22,50) STUB(22,51) STUB(22,52) STUB(22,53) STUB(22,54) STUB(22,55) STUB(22,56) STUB(22,57) STUB(22,58) STUB(22,59) STUB(22,60) STUB(22,61) STUB(22,62) STUB(22,63)
STUB(22,64) STUB(22,65) STUB(22,66) STUB(22,67) STUB(22,68) STUB(22,69) STUB(22,70) STUB(22,71) STUB(22,72) STUB(22,73) STUB(22,74) STUB(22,75) STUB(22,76) STUB(22,77) STUB(22,78) STUB(22,79)
STUB(22,80) STUB(22,81) STUB(22,82) STUB(22,83) STUB(22,84) STUB(22,85) STUB(22,86) STUB(22,87) STUB(22,88) STUB(22,89) STUB(22,90) STUB(22,91) STUB(22,92) STUB(22,93) STUB(22,94) STUB(22,95)
STUB(22,96) STUB(22,97) STUB(22,98) STUB(22,99) STUB(22,100) STUB(22,101) STUB(22,102) STUB(22,103) STUB(22,104) STUB(22,105) STUB(22,106) STUB(22,107) STUB(22,108) STUB(22,109) STUB(22,110) STUB(22,111)
STUB(22,112) STUB(22,113) STUB(22,114) STUB(22,115) STUB(22,116) STUB(22,117) STUB(22,118) STUB(22,119) STUB(22,120) STUB(22,121) STUB(22,122) STUB(22,123) STUB(22,124) STUB(22,125) STUB(22,126) STUB(22,127)
STUB(23,0) STUB(23,1) STUB(23,2) STUB(23,3) STUB(23,4) STUB(23,5) STUB(23,6) STUB(23,7) STUB(23,8) STUB(23,9) STUB(23,10) STUB(23,11) STUB(23,12) STUB(23,13) STUB(23,14) STUB(23,15)
STUB(23,16) STUB(23,17) STUB(23,18) STUB(23,19) STUB(23,20) STUB(23,21) STUB(23,22) STUB(23,23) STUB(23,24) STUB(23,25) STUB(23,26) STUB(23,27) STUB(23,28) STUB(23,29) STUB(23,30) STUB(23,31)
STUB(23,32) STUB(23,33) STUB(23,34) STUB(23,35) STUB(23,36) STUB(23,37) STUB(23,38) STUB(23,39) STUB(23,40) STUB(23,41) STUB(23,42) STUB(23,43) STUB(23,44) STUB(23,45) STUB(23,46) STUB(23,47)
STUB(23,48) STUB(23,49) STUB(23,50) STUB(23,51) STUB(23,52) STUB(23,53) STUB(23,54) STUB(23,55) STUB(23,56) STUB(23,57) STUB(23,58) STUB(23,59) STUB(23,60) STUB(23,61) STUB(23,62) STUB(23,63)
STUB(23,64) STUB(23,65) STUB(23,66) STUB(23,67) STUB(23,68) STUB(23,69) STUB(23,70) STUB(23,71) STUB(23,72) STUB(23,73) STUB(23,74) STUB(23,75) STUB(23,76) STUB(23,77) STUB(23,78) STUB(23,79)
STUB(23,80) STUB(23,81) STUB(23,82) STUB(23,83) STUB(23,84) STUB(23,85) STUB(23,86) STUB(23,87) STUB(23,88) STUB(23,89) STUB(23,90) STUB(23,91) STUB(23,92) STUB(23,93) STUB(23,94) STUB(23,95)
STUB(23,96) STUB(23,97) STUB(23,98) STUB(23,99) STUB(23,100) STUB(23,101) STUB(23,102) STUB(23,103) STUB(23,104) STUB(23,105) STUB(23,106) STUB(23,107) STUB(23,108) STUB(23,109) STUB(23,110) STUB(23,111)
STUB(23,112) STUB(23,113) STUB(23,114) STUB(23,115) STUB(23,116) STUB(23,117) STUB(23,118) STUB(23,119) STUB(23,120) STUB(23,121) STUB(23,122) STUB(23,123) STUB(23,124) STUB(23,125) STUB(23,126) STUB(23,127)
STUB(24,0) STUB(24,1) STUB(24,2) STUB(24,3) STUB(24,4) STUB(24,5) STUB(24,6) STUB(24,7) STUB(24,8) STUB(24,9) STUB(24,10) STUB(24,11) STUB(24,12) STUB(24,13) STUB(24,14) STUB(24,15)
STUB(24,16) STUB(24,17) STUB(24,18) STUB(24,19) STUB(24,20) STUB(24,21) STUB(24,22) STUB(24,23) STUB(24,24) STUB(24,25) STUB(24,26) STUB(24,27) STUB(24,28) STUB(24,29) STUB(24,30) STUB(24,31)
STUB(24,32) STUB(24,33) STUB(24,34) STUB(24,35) STUB(24,36) STUB(24,37) STUB(24,38) STUB(24,39) STUB(24,40) STUB(24,41) STUB(24,42) STUB(24,43) STUB(24,44) STUB(24,45) STUB(24,46) STUB(24,47)
STUB(24,48) STUB(24,49) STUB(24,50) STUB(24,51) STUB(24,52) STUB(24,53) STUB(24,54) STUB(24,55) STUB(24,56) STUB(24,57) STUB(24,58) STUB(24,59) STUB(24,60) STUB(24,61) STUB(24,62) STUB(24,63)
STUB(24,64) STUB(24,65) STUB(24,66) STUB(24,67) STUB(24,68) STUB(24,69) STUB(24,70) STUB(24,71) STUB(24,72) STUB(24,73) STUB(24,74) STUB(24,75) STUB(24,76) STUB(24,77) STUB(24,78) STUB(24,79)
STUB(24,80) STUB(24,81) STUB(24,82) STUB(24,83) STUB(24,84) STUB(24,85) STUB(24,86) STUB(24,87) STUB(24,88) STUB(24,89) STUB(24,90) STUB(24,91) STUB(24,92) STUB(24,93) STUB(24,94) STUB(24,95)
STUB(24,96) STUB(24,97) STUB(24,98) STUB(24,99) STUB(24,100) STUB(24,101) STUB(24,102) STUB(24,103) STUB(24,104) STUB(24,105) STUB(24,106) STUB(24,107) STUB(24,108) STUB(24,109) STUB(24,110) STUB(24,111)
STUB(24,112) STUB(24,113) STUB(24,114) STUB(24,115) STUB(24,116) STUB(24,117) STUB(24,118) STUB(24,119) STUB(24,120) STUB(24,121) STUB(24,122) STUB(24,123) STUB(24,124) STUB(24,125) STUB(24,126) STUB(24,127)
STUB(25,0) STUB(25,1) STUB(25,2) STUB(25,3) STUB(25,4) STUB(25,5) STUB(25,6) STUB(25,7) STUB(25,8) STUB(25,9) STUB(25,10) STUB(25,11) STUB(25,12) STUB(25,13) STUB(25,14) STUB(25,15)
STUB(25,16) STUB(25,17) STUB(25,18) STUB(25,19) STUB(25,20) STUB(25,21) STUB(25,22) STUB(25,23) STUB(25,24) STUB(25,25) STUB(25,26) STUB(25,27) STUB(25,28) STUB(25,29) STUB(25,30) STUB(25,31)
STUB(25,32) STUB(25,33) STUB(25,34) STUB(25,35) STUB(25,36) STUB(25,37) STUB(25,38) STUB(25,39) STUB(25,40) STUB(25,41) STUB(25,42) STUB(25,43) STUB(25,44) STUB(25,45) STUB(25,46) STUB(25,47)
STUB(25,48) STUB(25,49) STUB(25,50) STUB(25,51) STUB(25,52) STUB(25,53) STUB(25,54) STUB(25,55) STUB(25,56) STUB(25,57) STUB(25,58) STUB(25,59) STUB(25,60) STUB(25,61) STUB(25,62) STUB(25,63)
STUB(25,64) STUB(25,65) STUB(25,66) STUB(25,67) STUB(25,68) STUB(25,69) STUB(25,70) STUB(25,71) STUB(25,72) STUB(25,73) STUB(25,74) STUB(25,75) STUB(25,76) STUB(25,77) STUB(25,78) STUB(25,79)
STUB(25,80) STUB(25,81) STUB(25,82) STUB(25,83) STUB(25,84) STUB(25,85) STUB(25,86) STUB(25,87) STUB(25,88) STUB(25,89) STUB(25,90) STUB(25,91) STUB(25,92) STUB(25,93) STUB(25,94) STUB(25,95)
STUB(25,96) STUB(25,97) STUB(25,98) STUB(25,99) STUB(25,100) STUB(25,101) STUB(25,102) STUB(25,103) STUB(25,104) STUB(25,105) STUB(25,106) STUB(25,107) STUB(25,108) STUB(25,109) STUB(25,110) STUB(25,111)
STUB(25,112) STUB(25,113) STUB(25,114) STUB(25,115) STUB(25,116) STUB(25,117) STUB(25,118) STUB(25,119) STUB(25,120) STUB(25,121) STUB(25,122) STUB(25,123) STUB(25,124) STUB(25,125) STUB(25,126) STUB(25,127)
STUB(26,0) STUB(26,1) STUB(26,2) STUB(26,3) STUB(26,4) STUB(26,5) STUB(26,6) STUB(26,7) STUB(26,8) STUB(26,9) STUB(26,10) STUB(26,11) STUB(26,12) STUB(26,13) STUB(26,14) STUB(26,15)
STUB(26,16) STUB(26,17) STUB(26,18) STUB(26,19) STUB(26,20) STUB(26,21) STUB(26,22) STUB(26,23) STUB(26,24) STUB(26,25) STUB(26,26) STUB(26,27) STUB(26,28) STUB(26,29) STUB(26,30) STUB(26,31)
STUB(26,32) STUB(26,33) STUB(26,34) STUB(26,35) STUB(26,36) STUB(26,37) STUB(26,38) STUB(26,39) STUB(26,40) STUB(26,41) STUB(26,42) STUB(26,43) STUB(26,44) STUB(26,45) STUB(26,46) STUB(26,47)
STUB(26,48) STUB(26,49) STUB(26,50) STUB(26,51) STUB(26,52) STUB(26,53) STUB(26,54) STUB(26,55) STUB(26,56) STUB(26,57) STUB(26,58) STUB(26,59) STUB(26,60) STUB(26,61) STUB(26,62) STUB(26,63)
STUB(26,64) STUB(26,65) STUB(26,66) STUB(26,67) STUB(26,68) STUB(26,69) STUB(26,70) STUB(26,71) STUB(26,72) STUB(26,73) STUB(26,74) STUB(26,75) STUB(26,76) STUB(26,77) STUB(26,78) STUB(26,79)
STUB(26,80) STUB(26,81) STUB(26,82) STUB(26,83) STUB(26,84) STUB(26,85) STUB(26,86) STUB(26,87) STUB(26,88) STUB(26,89) STUB(26,90) STUB(26,91) STUB(26,92) STUB(26,93) STUB(26,94) STUB(26,95)
STUB(26,96) STUB(26,97) STUB(26,98) STUB(26,99) STUB(26,100) STUB(26,101) STUB(26,102) STUB(26,103) STUB(26,104) STUB(26,105) STUB(26,106) STUB(26,107) STUB(26,108) STUB(26,109) STUB(26,110) STUB(26,111)
STUB(26,112) STUB(26,113) STUB(26,114) STUB(26,115) STUB(26,116) STUB(26,117) STUB(26,118) STUB(26,119) STUB(26,120) STUB(26,121) STUB(26,122) STUB(26,123) STUB(26,124) STUB(26,125) STUB(26,126) STUB(26,127)
STUB(27,0) STUB(27,1) STUB(27,2) STUB(27,3) STUB(27,4) STUB(27,5) STUB(27,6) STUB(27,7) STUB(27,8) STUB(27,9) STUB(27,10) STUB(27,11) STUB(27,12) STUB(27,13) STUB(27,14) STUB(27,15)
STUB(27,16) STUB(27,17) STUB(27,18) STUB(27,19) STUB(27,20) STUB(27,21) STUB(27,22) STUB(27,23) STUB(27,24) STUB(27,25) STUB(27,26) STUB(27,27) STUB(27,28) STUB(27,29) STUB(27,30) STUB(27,31)
STUB(27,32) STUB(27,33) STUB(27,34) STUB(27,35) STUB(27,36) STUB(27,37) STUB(27,38) STUB(27,39) STUB(27,40) STUB(27,41) STUB(27,42) STUB(27,43) STUB(27,44) STUB(27,45) STUB(27,46) STUB(27,47)
STUB(27,48) STUB(27,49) STUB(27,50) STUB(27,51) STUB(27,52) STUB(27,53) STUB(27,54) STUB(27,55) STUB(27,56) STUB(27,57) STUB(27,58) STUB(27,59) STUB(27,60) STUB(27,61) STUB(27,62) STUB(27,63)
STUB(27,64) STUB(27,65) STUB(27,66) STUB(27,67) STUB(27,68) STUB(27,69) STUB(27,70) STUB(27,71) STUB(27,72) STUB(27,73) STUB(27,74) STUB(27,75) STUB(27,76) STUB(27,77) STUB(27,78) STUB(27,79)
STUB(27,80) STUB(27,81) STUB(27,82) STUB(27,83) STUB(27,84) STUB(27,85) STUB(27,86) STUB(27,87) STUB(27,88) STUB(27,89) STUB(27,90) STUB(27,91) STUB(27,92) STUB(27,93) STUB(27,94) STUB(27,95)
STUB(27,96) STUB(27,97) STUB(27,98) STUB(27,99) STUB(27,100) STUB(27,101) STUB(27,102) STUB(27,103) STUB(27,104) STUB(27,105) STUB(27,106) STUB(27,107) STUB(27,108) STUB(27,109) STUB(27,110) STUB(27,111)
STUB(27,112) STUB(27,113) STUB(27,114) STUB(27,115) STUB(27,116) STUB(27,117) STUB(27,118) STUB(27,119) STUB(27,120) STUB(27,121) STUB(27,122) STUB(27,123) STUB(27,124) STUB(27,125) STUB(27,126) STUB(27,127)
STUB(28,0) STUB(28,1) STUB(28,2) STUB(28,3) STUB(28,4) STUB(28,5) STUB(28,6) STUB(28,7) STUB(28,8) STUB(28,9) STUB(28,10) STUB(28,11) STUB(28,12) STUB(28,13) STUB(28,14) STUB(28,15)
STUB(28,16) STUB(28,17) STUB(28,18) STUB(28,19) STUB(28,20) STUB(28,21) STUB(28,22) STUB(28,23) STUB(28,24) STUB(28,25) STUB(28,26) STUB(28,27) STUB(28,28) STUB(28,29) STUB(28,30) STUB(28,31)
STUB(28,32) STUB(28,33) STUB(28,34) STUB(28,35) STUB(28,36) STUB(28,37) STUB(28,38) STUB(28,39) STUB(28,40) STUB(28,41) STUB(28,42) STUB(28,43) STUB(28,44) STUB(28,45) STUB(28,46) STUB(28,47)
STUB(28,48) STUB(28,49) STUB(28,50) STUB(28,51) STUB(28,52) STUB(28,53) STUB(28,54) STUB(28,55) STUB(28,56) STUB(28,57) STUB(28,58) STUB(28,59) STUB(28,60) STUB(28,61) STUB(28,62) STUB(28,63)
STUB(28,64) STUB(28,65) STUB(28,66) STUB(28,67) STUB(28,68) STUB(28,69) STUB(28,70) STUB(28,71) STUB(28,72) STUB(28,73) STUB(28,74) STUB(28,75) STUB(28,76) STUB(28,77) STUB(28,78) STUB(28,79)
STUB(28,80) STUB(28,81) STUB(28,82) STUB(28,83) STUB(28,84) STUB(28,85) STUB(28,86) STUB(28,87) STUB(28,88) STUB(28,89) STUB(28,90) STUB(28,91) STUB(28,92) STUB(28,93) STUB(28,94) STUB(28,95)
STUB(28,96) STUB(28,97) STUB(28,98) STUB(28,99) STUB(28,100) STUB(28,101) STUB(28,102) STUB(28,103) STUB(28,104) STUB(28,105) STUB(28,106) STUB(28,107) STUB(28,108) STUB(28,109) STUB(28,110) STUB(28,111)
STUB(28,112) STUB(28,113) STUB(28,114) STUB(28,115) STUB(28,116) STUB(28,117) STUB(28,118) STUB(28,119) STUB(28,120) STUB(28,121) STUB(28,122) STUB(28,123) STUB(28,124) STUB(28,125) STUB(28,126) STUB(28,127)
STUB(29,0) STUB(29,1) STUB(29,2) STUB(29,3) STUB(29,4) STUB(29,5) STUB(29,6) STUB(29,7) STUB(29,8) STUB(29,9) STUB(29,10) STUB(29,11) STUB(29,12) STUB(29,13) STUB(29,14) STUB(29,15)
STUB(29,16) STUB(29,17) STUB(29,18) STUB(29,19) STUB(29,20) STUB(29,21) STUB(29,22) STUB(29,23) STUB(29,24) STUB(29,25) STUB(29,26) STUB(29,27) STUB(29,28) STUB(29,29) STUB(29,30) STUB(29,31)
STUB(29,32) STUB(29,33) STUB(29,34) STUB(29,35) STUB(29,36) STUB(29,37) STUB(29,38) STUB(29,39) STUB(29,40) STUB(29,41) STUB(29,42) STUB(29,43) STUB(29,44) STUB(29,45) STUB(29,46) STUB(29,47)
STUB(29,48) STUB(29,49) STUB(29,50) STUB(29,51) STUB(29,52) STUB(29,53) STUB(29,54) STUB(29,55) STUB(29,56) STUB(29,57) STUB(29,58) STUB(29,59) STUB(29,60) STUB(29,61) STUB(29,62) STUB(29,63)
STUB(29,64) STUB(29,65) STUB(29,66) STUB(29,67) STUB(29,68) STUB(29,69) STUB(29,70) STUB(29,71) STUB(29,72) STUB(29,73) STUB(29,74) STUB(29,75) STUB(29,76) STUB(29,77) STUB(29,78) STUB(29,79)
STUB(29,80) STUB(29,81) STUB(29,82) STUB(29,83) STUB(29,84) STUB(29,85) STUB(29,86) STUB(29,87) STUB(29,88) STUB(29,89) STUB(29,90) STUB(29,91) STUB(29,92) STUB(29,93) STUB(29,94) STUB(29,95)
STUB(29,96) STUB(29,97) STUB(29,98) STUB(29,99) STUB(29,100) STUB(29,101) STUB(29,102) STUB(29,103) STUB(29,104) STUB(29,105) STUB(29,106) STUB(29,107) STUB(29,108) STUB(29,109) STUB(29,110) STUB(29,111)
STUB(29,112) STUB(29,113) STUB(29,114) STUB(29,115) STUB(29,116) STUB(29,117) STUB(29,118) STUB(29,119) STUB(29,120) STUB(29,121) STUB(29,122) STUB(29,123) STUB(29,124) STUB(29,125) STUB(29,126) STUB(29,127)
STUB(30,0) STUB(30,1) STUB(30,2) STUB(30,3) STUB(30,4) STUB(30,5) STUB(30,6) STUB(30,7) STUB(30,8) STUB(30,9) STUB(30,10) STUB(30,11) STUB(30,12) STUB(30,13) STUB(30,14) STUB(30,15) STUB(30,16)
STUB(31,0) STUB(31,1) STUB(31,2) STUB(31,3) STUB(31,4) STUB(31,5) STUB(31,6)
static Ac4Fn stub_tab[32][128]={
 {stub_0_0,stub_0_1,stub_0_2,stub_0_3,stub_0_4,stub_0_5,stub_0_6,stub_0_7,stub_0_8,stub_0_9,stub_0_10,stub_0_11,stub_0_12,stub_0_13,stub_0_14,stub_0_15,stub_0_16,stub_0_17,stub_0_18,stub_0_19,stub_0_20,stub_0_21,stub_0_22,stub_0_23,stub_0_24,stub_0_25,stub_0_26,stub_0_27,stub_0_28,stub_0_29,stub_0_30,stub_0_31,stub_0_32,stub_0_33,stub_0_34,stub_0_35,stub_0_36,stub_0_37,stub_0_38,stub_0_39,stub_0_40,stub_0_41,stub_0_42,stub_0_43,stub_0_44,stub_0_45,stub_0_46,stub_0_47,stub_0_48,stub_0_49,stub_0_50,stub_0_51,stub_0_52,stub_0_53,stub_0_54,stub_0_55,stub_0_56,stub_0_57,stub_0_58,stub_0_59,stub_0_60,stub_0_61,stub_0_62,stub_0_63,stub_0_64,stub_0_65,stub_0_66,stub_0_67,stub_0_68,stub_0_69,stub_0_70,stub_0_71,stub_0_72,stub_0_73,stub_0_74,stub_0_75,stub_0_76,stub_0_77,stub_0_78,stub_0_79,stub_0_80,stub_0_81,stub_0_82,stub_0_83,stub_0_84,stub_0_85,stub_0_86,stub_0_87,stub_0_88,stub_0_89,stub_0_90,stub_0_91,stub_0_92,stub_0_93,stub_0_94,stub_0_95,stub_0_96,stub_0_97,stub_0_98,stub_0_99,stub_0_100,stub_0_101,stub_0_102,stub_0_103,stub_0_104,stub_0_105,stub_0_106,stub_0_107,stub_0_108,stub_0_109,stub_0_110,stub_0_111,stub_0_112,stub_0_113,stub_0_114,stub_0_115,stub_0_116,stub_0_117,stub_0_118,stub_0_119,stub_0_120,stub_0_121,stub_0_122,stub_0_123,stub_0_124,stub_0_125,stub_0_126,stub_0_127},
 {stub_1_0,stub_1_1,stub_1_2,stub_1_3,stub_1_4,stub_1_5,stub_1_6,stub_1_7,stub_1_8,stub_1_9,stub_1_10,stub_1_11,stub_1_12,stub_1_13,stub_1_14,stub_1_15,stub_1_16,stub_1_17,stub_1_18,stub_1_19,stub_1_20,stub_1_21,stub_1_22,stub_1_23,stub_1_24,stub_1_25,stub_1_26,stub_1_27,stub_1_28,stub_1_29,stub_1_30,stub_1_31,stub_1_32,stub_1_33,stub_1_34,stub_1_35,stub_1_36,stub_1_37,stub_1_38,stub_1_39,stub_1_40,stub_1_41,stub_1_42,stub_1_43,stub_1_44,stub_1_45,stub_1_46,stub_1_47,stub_1_48,stub_1_49,stub_1_50,stub_1_51,stub_1_52,stub_1_53,stub_1_54,stub_1_55,stub_1_56,stub_1_57,stub_1_58,stub_1_59,stub_1_60,stub_1_61,stub_1_62,stub_1_63,stub_1_64,stub_1_65,stub_1_66,stub_1_67,stub_1_68,stub_1_69,stub_1_70,stub_1_71,stub_1_72,stub_1_73,stub_1_74,stub_1_75,stub_1_76,stub_1_77,stub_1_78,stub_1_79,stub_1_80,stub_1_81,stub_1_82,stub_1_83,stub_1_84,stub_1_85,stub_1_86,stub_1_87,stub_1_88,stub_1_89,stub_1_90,stub_1_91,stub_1_92,stub_1_93,stub_1_94,stub_1_95,stub_1_96,stub_1_97,stub_1_98,stub_1_99,stub_1_100,stub_1_101,stub_1_102,stub_1_103,stub_1_104,stub_1_105,stub_1_106,stub_1_107,stub_1_108,stub_1_109,stub_1_110,stub_1_111,stub_1_112,stub_1_113,stub_1_114,stub_1_115,stub_1_116,stub_1_117,stub_1_118,stub_1_119,stub_1_120,stub_1_121,stub_1_122,stub_1_123,stub_1_124,stub_1_125,stub_1_126,stub_1_127},
 {stub_2_0,stub_2_1,stub_2_2,stub_2_3,stub_2_4,stub_2_5,stub_2_6,stub_2_7,stub_2_8,stub_2_9,stub_2_10,stub_2_11,stub_2_12,stub_2_13,stub_2_14,stub_2_15,stub_2_16,stub_2_17,stub_2_18,stub_2_19,stub_2_20,stub_2_21,stub_2_22,stub_2_23,stub_2_24,stub_2_25,stub_2_26,stub_2_27,stub_2_28,stub_2_29,stub_2_30,stub_2_31,stub_2_32,stub_2_33,stub_2_34,stub_2_35,stub_2_36,stub_2_37,stub_2_38,stub_2_39,stub_2_40,stub_2_41,stub_2_42,stub_2_43,stub_2_44,stub_2_45,stub_2_46,stub_2_47,stub_2_48,stub_2_49,stub_2_50,stub_2_51,stub_2_52,stub_2_53,stub_2_54,stub_2_55,stub_2_56,stub_2_57,stub_2_58,stub_2_59,stub_2_60,stub_2_61,stub_2_62,stub_2_63,stub_2_64,stub_2_65,stub_2_66,stub_2_67,stub_2_68,stub_2_69,stub_2_70,stub_2_71,stub_2_72,stub_2_73,stub_2_74,stub_2_75,stub_2_76,stub_2_77,stub_2_78,stub_2_79,stub_2_80,stub_2_81,stub_2_82,stub_2_83,stub_2_84,stub_2_85,stub_2_86,stub_2_87,stub_2_88,stub_2_89,stub_2_90,stub_2_91,stub_2_92,stub_2_93,stub_2_94,stub_2_95,stub_2_96,stub_2_97,stub_2_98,stub_2_99,stub_2_100,stub_2_101,stub_2_102,stub_2_103,stub_2_104,stub_2_105,stub_2_106,stub_2_107,stub_2_108,stub_2_109,stub_2_110,stub_2_111,stub_2_112,stub_2_113,stub_2_114,stub_2_115,stub_2_116,stub_2_117,stub_2_118,stub_2_119,stub_2_120,stub_2_121,stub_2_122,stub_2_123,stub_2_124,stub_2_125,stub_2_126,stub_2_127},
 {stub_3_0,stub_3_1,stub_3_2,stub_3_3,stub_3_4,stub_3_5,stub_3_6,stub_3_7,stub_3_8,stub_3_9,stub_3_10,stub_3_11,stub_3_12,stub_3_13,stub_3_14,stub_3_15,stub_3_16,stub_3_17,stub_3_18,stub_3_19,stub_3_20,stub_3_21,stub_3_22,stub_3_23,stub_3_24,stub_3_25,stub_3_26,stub_3_27,stub_3_28,stub_3_29,stub_3_30,stub_3_31,stub_3_32,stub_3_33,stub_3_34,stub_3_35,stub_3_36,stub_3_37,stub_3_38,stub_3_39,stub_3_40,stub_3_41,stub_3_42,stub_3_43,stub_3_44,stub_3_45,stub_3_46,stub_3_47,stub_3_48,stub_3_49,stub_3_50,stub_3_51,stub_3_52,stub_3_53,stub_3_54,stub_3_55,stub_3_56,stub_3_57,stub_3_58,stub_3_59,stub_3_60,stub_3_61,stub_3_62,stub_3_63,stub_3_64,stub_3_65,stub_3_66,stub_3_67,stub_3_68,stub_3_69,stub_3_70,stub_3_71,stub_3_72,stub_3_73,stub_3_74,stub_3_75,stub_3_76,stub_3_77,stub_3_78,stub_3_79,stub_3_80,stub_3_81,stub_3_82,stub_3_83,stub_3_84,stub_3_85,stub_3_86,stub_3_87,stub_3_88,stub_3_89,stub_3_90,stub_3_91,stub_3_92,stub_3_93,stub_3_94,stub_3_95,stub_3_96,stub_3_97,stub_3_98,stub_3_99,stub_3_100,stub_3_101,stub_3_102,stub_3_103,stub_3_104,stub_3_105,stub_3_106,stub_3_107,stub_3_108,stub_3_109,stub_3_110,stub_3_111,stub_3_112,stub_3_113,stub_3_114,stub_3_115,stub_3_116,stub_3_117,stub_3_118,stub_3_119,stub_3_120,stub_3_121,stub_3_122,stub_3_123,stub_3_124,stub_3_125,stub_3_126,stub_3_127},
 {stub_4_0,stub_4_1,stub_4_2,stub_4_3,stub_4_4,stub_4_5,stub_4_6,stub_4_7,stub_4_8,stub_4_9,stub_4_10,stub_4_11,stub_4_12,stub_4_13,stub_4_14,stub_4_15,stub_4_16,stub_4_17,stub_4_18,stub_4_19,stub_4_20,stub_4_21,stub_4_22,stub_4_23,stub_4_24,stub_4_25,stub_4_26,stub_4_27,stub_4_28,stub_4_29,stub_4_30,stub_4_31,stub_4_32,stub_4_33,stub_4_34,stub_4_35,stub_4_36,stub_4_37,stub_4_38,stub_4_39,stub_4_40,stub_4_41,stub_4_42,stub_4_43,stub_4_44,stub_4_45,stub_4_46,stub_4_47,stub_4_48,stub_4_49,stub_4_50,stub_4_51,stub_4_52,stub_4_53,stub_4_54,stub_4_55,stub_4_56,stub_4_57,stub_4_58,stub_4_59,stub_4_60,stub_4_61,stub_4_62,stub_4_63,stub_4_64,stub_4_65,stub_4_66,stub_4_67,stub_4_68,stub_4_69,stub_4_70,stub_4_71,stub_4_72,stub_4_73,stub_4_74,stub_4_75,stub_4_76,stub_4_77,stub_4_78,stub_4_79,stub_4_80,stub_4_81,stub_4_82,stub_4_83,stub_4_84,stub_4_85,stub_4_86,stub_4_87,stub_4_88,stub_4_89,stub_4_90,stub_4_91,stub_4_92,stub_4_93,stub_4_94,stub_4_95,stub_4_96,stub_4_97,stub_4_98,stub_4_99,stub_4_100,stub_4_101,stub_4_102,stub_4_103,stub_4_104,stub_4_105,stub_4_106,stub_4_107,stub_4_108,stub_4_109,stub_4_110,stub_4_111,stub_4_112,stub_4_113,stub_4_114,stub_4_115,stub_4_116,stub_4_117,stub_4_118,stub_4_119,stub_4_120,stub_4_121,stub_4_122,stub_4_123,stub_4_124,stub_4_125,stub_4_126,stub_4_127},
 {stub_5_0,stub_5_1,stub_5_2,stub_5_3,stub_5_4,stub_5_5,stub_5_6,stub_5_7,stub_5_8,stub_5_9,stub_5_10,stub_5_11,stub_5_12,stub_5_13,stub_5_14,stub_5_15,stub_5_16,stub_5_17,stub_5_18,stub_5_19,stub_5_20,stub_5_21,stub_5_22,stub_5_23,stub_5_24,stub_5_25,stub_5_26,stub_5_27,stub_5_28,stub_5_29,stub_5_30,stub_5_31,stub_5_32,stub_5_33,stub_5_34,stub_5_35,stub_5_36,stub_5_37,stub_5_38,stub_5_39,stub_5_40,stub_5_41,stub_5_42,stub_5_43,stub_5_44,stub_5_45,stub_5_46,stub_5_47,stub_5_48,stub_5_49,stub_5_50,stub_5_51,stub_5_52,stub_5_53,stub_5_54,stub_5_55,stub_5_56,stub_5_57,stub_5_58,stub_5_59,stub_5_60,stub_5_61,stub_5_62,stub_5_63,stub_5_64,stub_5_65,stub_5_66,stub_5_67,stub_5_68,stub_5_69,stub_5_70,stub_5_71,stub_5_72,stub_5_73,stub_5_74,stub_5_75,stub_5_76,stub_5_77,stub_5_78,stub_5_79,stub_5_80,stub_5_81,stub_5_82,stub_5_83,stub_5_84,stub_5_85,stub_5_86,stub_5_87,stub_5_88,stub_5_89,stub_5_90,stub_5_91,stub_5_92,stub_5_93,stub_5_94,stub_5_95,stub_5_96,stub_5_97,stub_5_98,stub_5_99,stub_5_100,stub_5_101,stub_5_102,stub_5_103,stub_5_104,stub_5_105,stub_5_106,stub_5_107,stub_5_108,stub_5_109,stub_5_110,stub_5_111,stub_5_112,stub_5_113,stub_5_114,stub_5_115,stub_5_116,stub_5_117,stub_5_118,stub_5_119,stub_5_120,stub_5_121,stub_5_122,stub_5_123,stub_5_124,stub_5_125,stub_5_126,stub_5_127},
 {stub_6_0,stub_6_1,stub_6_2,stub_6_3,stub_6_4,stub_6_5,stub_6_6,stub_6_7,stub_6_8,stub_6_9,stub_6_10,stub_6_11,stub_6_12,stub_6_13,stub_6_14,stub_6_15,stub_6_16,stub_6_17,stub_6_18,stub_6_19,stub_6_20,stub_6_21,stub_6_22,stub_6_23,stub_6_24,stub_6_25,stub_6_26,stub_6_27,stub_6_28,stub_6_29,stub_6_30,stub_6_31,stub_6_32,stub_6_33,stub_6_34,stub_6_35,stub_6_36,stub_6_37,stub_6_38,stub_6_39,stub_6_40,stub_6_41,stub_6_42,stub_6_43,stub_6_44,stub_6_45,stub_6_46,stub_6_47,stub_6_48,stub_6_49,stub_6_50,stub_6_51,stub_6_52,stub_6_53,stub_6_54,stub_6_55,stub_6_56,stub_6_57,stub_6_58,stub_6_59,stub_6_60,stub_6_61,stub_6_62,stub_6_63,stub_6_64,stub_6_65,stub_6_66,stub_6_67,stub_6_68,stub_6_69,stub_6_70,stub_6_71,stub_6_72,stub_6_73,stub_6_74,stub_6_75,stub_6_76,stub_6_77,stub_6_78,stub_6_79,stub_6_80,stub_6_81,stub_6_82,stub_6_83,stub_6_84,stub_6_85,stub_6_86,stub_6_87,stub_6_88,stub_6_89,stub_6_90,stub_6_91,stub_6_92,stub_6_93,stub_6_94,stub_6_95,stub_6_96,stub_6_97,stub_6_98,stub_6_99,stub_6_100,stub_6_101,stub_6_102,stub_6_103,stub_6_104,stub_6_105,stub_6_106,stub_6_107,stub_6_108,stub_6_109,stub_6_110,stub_6_111,stub_6_112,stub_6_113,stub_6_114,stub_6_115,stub_6_116,stub_6_117,stub_6_118,stub_6_119,stub_6_120,stub_6_121,stub_6_122,stub_6_123,stub_6_124,stub_6_125,stub_6_126,stub_6_127},
 {stub_7_0,stub_7_1,stub_7_2,stub_7_3,stub_7_4,stub_7_5,stub_7_6,stub_7_7,stub_7_8,stub_7_9,stub_7_10,stub_7_11,stub_7_12,stub_7_13,stub_7_14,stub_7_15,stub_7_16,stub_7_17,stub_7_18,stub_7_19,stub_7_20,stub_7_21,stub_7_22,stub_7_23,stub_7_24,stub_7_25,stub_7_26,stub_7_27,stub_7_28,stub_7_29,stub_7_30,stub_7_31,stub_7_32,stub_7_33,stub_7_34,stub_7_35,stub_7_36,stub_7_37,stub_7_38,stub_7_39,stub_7_40,stub_7_41,stub_7_42,stub_7_43,stub_7_44,stub_7_45,stub_7_46,stub_7_47,stub_7_48,stub_7_49,stub_7_50,stub_7_51,stub_7_52,stub_7_53,stub_7_54,stub_7_55,stub_7_56,stub_7_57,stub_7_58,stub_7_59,stub_7_60,stub_7_61,stub_7_62,stub_7_63,stub_7_64,stub_7_65,stub_7_66,stub_7_67,stub_7_68,stub_7_69,stub_7_70,stub_7_71,stub_7_72,stub_7_73,stub_7_74,stub_7_75,stub_7_76,stub_7_77,stub_7_78,stub_7_79,stub_7_80,stub_7_81,stub_7_82,stub_7_83,stub_7_84,stub_7_85,stub_7_86,stub_7_87,stub_7_88,stub_7_89,stub_7_90,stub_7_91,stub_7_92,stub_7_93,stub_7_94,stub_7_95,stub_7_96,stub_7_97,stub_7_98,stub_7_99,stub_7_100,stub_7_101,stub_7_102,stub_7_103,stub_7_104,stub_7_105,stub_7_106,stub_7_107,stub_7_108,stub_7_109,stub_7_110,stub_7_111,stub_7_112,stub_7_113,stub_7_114,stub_7_115,stub_7_116,stub_7_117,stub_7_118,stub_7_119,stub_7_120,stub_7_121,stub_7_122,stub_7_123,stub_7_124,stub_7_125,stub_7_126,stub_7_127},
 {stub_8_0,stub_8_1,stub_8_2,stub_8_3,stub_8_4,stub_8_5,stub_8_6,stub_8_7,stub_8_8,stub_8_9,stub_8_10,stub_8_11,stub_8_12,stub_8_13,stub_8_14,stub_8_15,stub_8_16,stub_8_17,stub_8_18,stub_8_19,stub_8_20,stub_8_21,stub_8_22,stub_8_23,stub_8_24,stub_8_25,stub_8_26,stub_8_27,stub_8_28,stub_8_29,stub_8_30,stub_8_31,stub_8_32,stub_8_33,stub_8_34,stub_8_35,stub_8_36,stub_8_37,stub_8_38,stub_8_39,stub_8_40,stub_8_41,stub_8_42,stub_8_43,stub_8_44,stub_8_45,stub_8_46,stub_8_47,stub_8_48,stub_8_49,stub_8_50,stub_8_51,stub_8_52,stub_8_53,stub_8_54,stub_8_55,stub_8_56,stub_8_57,stub_8_58,stub_8_59,stub_8_60,stub_8_61,stub_8_62,stub_8_63,stub_8_64,stub_8_65,stub_8_66,stub_8_67,stub_8_68,stub_8_69,stub_8_70,stub_8_71,stub_8_72,stub_8_73,stub_8_74,stub_8_75,stub_8_76,stub_8_77,stub_8_78,stub_8_79,stub_8_80,stub_8_81,stub_8_82,stub_8_83,stub_8_84,stub_8_85,stub_8_86,stub_8_87,stub_8_88,stub_8_89,stub_8_90,stub_8_91,stub_8_92,stub_8_93,stub_8_94,stub_8_95,stub_8_96,stub_8_97,stub_8_98,stub_8_99,stub_8_100,stub_8_101,stub_8_102,stub_8_103,stub_8_104,stub_8_105,stub_8_106,stub_8_107,stub_8_108,stub_8_109,stub_8_110,stub_8_111,stub_8_112,stub_8_113,stub_8_114,stub_8_115,stub_8_116,stub_8_117,stub_8_118,stub_8_119,stub_8_120,stub_8_121,stub_8_122,stub_8_123,stub_8_124,stub_8_125,stub_8_126,stub_8_127},
 {stub_9_0,stub_9_1,stub_9_2,stub_9_3,stub_9_4,stub_9_5,stub_9_6,stub_9_7,stub_9_8,stub_9_9,stub_9_10,stub_9_11,stub_9_12,stub_9_13,stub_9_14,stub_9_15,stub_9_16,stub_9_17,stub_9_18,stub_9_19,stub_9_20,stub_9_21,stub_9_22,stub_9_23,stub_9_24,stub_9_25,stub_9_26,stub_9_27,stub_9_28,stub_9_29,stub_9_30,stub_9_31,stub_9_32,stub_9_33,stub_9_34,stub_9_35,stub_9_36,stub_9_37,stub_9_38,stub_9_39,stub_9_40,stub_9_41,stub_9_42,stub_9_43,stub_9_44,stub_9_45,stub_9_46,stub_9_47,stub_9_48,stub_9_49,stub_9_50,stub_9_51,stub_9_52,stub_9_53,stub_9_54,stub_9_55,stub_9_56,stub_9_57,stub_9_58,stub_9_59,stub_9_60,stub_9_61,stub_9_62,stub_9_63,stub_9_64,stub_9_65,stub_9_66,stub_9_67,stub_9_68,stub_9_69,stub_9_70,stub_9_71,stub_9_72,stub_9_73,stub_9_74,stub_9_75,stub_9_76,stub_9_77,stub_9_78,stub_9_79,stub_9_80,stub_9_81,stub_9_82,stub_9_83,stub_9_84,stub_9_85,stub_9_86,stub_9_87,stub_9_88,stub_9_89,stub_9_90,stub_9_91,stub_9_92,stub_9_93,stub_9_94,stub_9_95,stub_9_96,stub_9_97,stub_9_98,stub_9_99,stub_9_100,stub_9_101,stub_9_102,stub_9_103,stub_9_104,stub_9_105,stub_9_106,stub_9_107,stub_9_108,stub_9_109,stub_9_110,stub_9_111,stub_9_112,stub_9_113,stub_9_114,stub_9_115,stub_9_116,stub_9_117,stub_9_118,stub_9_119,stub_9_120,stub_9_121,stub_9_122,stub_9_123,stub_9_124,stub_9_125,stub_9_126,stub_9_127},
 {stub_10_0,stub_10_1,stub_10_2,stub_10_3,stub_10_4,stub_10_5,stub_10_6,stub_10_7,stub_10_8,stub_10_9,stub_10_10,stub_10_11,stub_10_12,stub_10_13,stub_10_14,stub_10_15,stub_10_16,stub_10_17,stub_10_18,stub_10_19,stub_10_20,stub_10_21,stub_10_22,stub_10_23,stub_10_24,stub_10_25,stub_10_26,stub_10_27,stub_10_28,stub_10_29,stub_10_30,stub_10_31,stub_10_32,stub_10_33,stub_10_34,stub_10_35,stub_10_36,stub_10_37,stub_10_38,stub_10_39,stub_10_40,stub_10_41,stub_10_42,stub_10_43,stub_10_44,stub_10_45,stub_10_46,stub_10_47,stub_10_48,stub_10_49,stub_10_50,stub_10_51,stub_10_52,stub_10_53,stub_10_54,stub_10_55,stub_10_56,stub_10_57,stub_10_58,stub_10_59,stub_10_60,stub_10_61,stub_10_62,stub_10_63,stub_10_64,stub_10_65,stub_10_66,stub_10_67,stub_10_68,stub_10_69,stub_10_70,stub_10_71,stub_10_72,stub_10_73,stub_10_74,stub_10_75,stub_10_76,stub_10_77,stub_10_78,stub_10_79,stub_10_80,stub_10_81,stub_10_82,stub_10_83,stub_10_84,stub_10_85,stub_10_86,stub_10_87,stub_10_88,stub_10_89,stub_10_90,stub_10_91,stub_10_92,stub_10_93,stub_10_94,stub_10_95,stub_10_96,stub_10_97,stub_10_98,stub_10_99,stub_10_100,stub_10_101,stub_10_102,stub_10_103,stub_10_104,stub_10_105,stub_10_106,stub_10_107,stub_10_108,stub_10_109,stub_10_110,stub_10_111,stub_10_112,stub_10_113,stub_10_114,stub_10_115,stub_10_116,stub_10_117,stub_10_118,stub_10_119,stub_10_120,stub_10_121,stub_10_122,stub_10_123,stub_10_124,stub_10_125,stub_10_126,stub_10_127},
 {stub_11_0,stub_11_1,stub_11_2,stub_11_3,stub_11_4,stub_11_5,stub_11_6,stub_11_7,stub_11_8,stub_11_9,stub_11_10,stub_11_11,stub_11_12,stub_11_13,stub_11_14,stub_11_15,stub_11_16,stub_11_17,stub_11_18,stub_11_19,stub_11_20,stub_11_21,stub_11_22,stub_11_23,stub_11_24,stub_11_25,stub_11_26,stub_11_27,stub_11_28,stub_11_29,stub_11_30,stub_11_31,stub_11_32,stub_11_33,stub_11_34,stub_11_35,stub_11_36,stub_11_37,stub_11_38,stub_11_39,stub_11_40,stub_11_41,stub_11_42,stub_11_43,stub_11_44,stub_11_45,stub_11_46,stub_11_47,stub_11_48,stub_11_49,stub_11_50,stub_11_51,stub_11_52,stub_11_53,stub_11_54,stub_11_55,stub_11_56,stub_11_57,stub_11_58,stub_11_59,stub_11_60,stub_11_61,stub_11_62,stub_11_63,stub_11_64,stub_11_65,stub_11_66,stub_11_67,stub_11_68,stub_11_69,stub_11_70,stub_11_71,stub_11_72,stub_11_73,stub_11_74,stub_11_75,stub_11_76,stub_11_77,stub_11_78,stub_11_79,stub_11_80,stub_11_81,stub_11_82,stub_11_83,stub_11_84,stub_11_85,stub_11_86,stub_11_87,stub_11_88,stub_11_89,stub_11_90,stub_11_91,stub_11_92,stub_11_93,stub_11_94,stub_11_95,stub_11_96,stub_11_97,stub_11_98,stub_11_99,stub_11_100,stub_11_101,stub_11_102,stub_11_103,stub_11_104,stub_11_105,stub_11_106,stub_11_107,stub_11_108,stub_11_109,stub_11_110,stub_11_111,stub_11_112,stub_11_113,stub_11_114,stub_11_115,stub_11_116,stub_11_117,stub_11_118,stub_11_119,stub_11_120,stub_11_121,stub_11_122,stub_11_123,stub_11_124,stub_11_125,stub_11_126,stub_11_127},
 {stub_12_0,stub_12_1,stub_12_2,stub_12_3,stub_12_4,stub_12_5,stub_12_6,stub_12_7,stub_12_8,stub_12_9,stub_12_10,stub_12_11,stub_12_12,stub_12_13,stub_12_14,stub_12_15,stub_12_16,stub_12_17,stub_12_18,stub_12_19,stub_12_20,stub_12_21,stub_12_22,stub_12_23,stub_12_24,stub_12_25,stub_12_26,stub_12_27,stub_12_28,stub_12_29,stub_12_30,stub_12_31,stub_12_32,stub_12_33,stub_12_34,stub_12_35,stub_12_36,stub_12_37,stub_12_38,stub_12_39,stub_12_40,stub_12_41,stub_12_42,stub_12_43,stub_12_44,stub_12_45,stub_12_46,stub_12_47,stub_12_48,stub_12_49,stub_12_50,stub_12_51,stub_12_52,stub_12_53,stub_12_54,stub_12_55,stub_12_56,stub_12_57,stub_12_58,stub_12_59,stub_12_60,stub_12_61,stub_12_62,stub_12_63,stub_12_64,stub_12_65,stub_12_66,stub_12_67,stub_12_68,stub_12_69,stub_12_70,stub_12_71,stub_12_72,stub_12_73,stub_12_74,stub_12_75,stub_12_76,stub_12_77,stub_12_78,stub_12_79,stub_12_80,stub_12_81,stub_12_82,stub_12_83,stub_12_84,stub_12_85,stub_12_86,stub_12_87,stub_12_88,stub_12_89,stub_12_90,stub_12_91,stub_12_92,stub_12_93,stub_12_94,stub_12_95,stub_12_96,stub_12_97,stub_12_98,stub_12_99,stub_12_100,stub_12_101,stub_12_102,stub_12_103,stub_12_104,stub_12_105,stub_12_106,stub_12_107,stub_12_108,stub_12_109,stub_12_110,stub_12_111,stub_12_112,stub_12_113,stub_12_114,stub_12_115,stub_12_116,stub_12_117,stub_12_118,stub_12_119,stub_12_120,stub_12_121,stub_12_122,stub_12_123,stub_12_124,stub_12_125,stub_12_126,stub_12_127},
 {stub_13_0,stub_13_1,stub_13_2,stub_13_3,stub_13_4,stub_13_5,stub_13_6,stub_13_7,stub_13_8,stub_13_9,stub_13_10,stub_13_11,stub_13_12,stub_13_13,stub_13_14,stub_13_15,stub_13_16,stub_13_17,stub_13_18,stub_13_19,stub_13_20,stub_13_21,stub_13_22,stub_13_23,stub_13_24,stub_13_25,stub_13_26,stub_13_27,stub_13_28,stub_13_29,stub_13_30,stub_13_31,stub_13_32,stub_13_33,stub_13_34,stub_13_35,stub_13_36,stub_13_37,stub_13_38,stub_13_39,stub_13_40,stub_13_41,stub_13_42,stub_13_43,stub_13_44,stub_13_45,stub_13_46,stub_13_47,stub_13_48,stub_13_49,stub_13_50,stub_13_51,stub_13_52,stub_13_53,stub_13_54,stub_13_55,stub_13_56,stub_13_57,stub_13_58,stub_13_59,stub_13_60,stub_13_61,stub_13_62,stub_13_63,stub_13_64,stub_13_65,stub_13_66,stub_13_67,stub_13_68,stub_13_69,stub_13_70,stub_13_71,stub_13_72,stub_13_73,stub_13_74,stub_13_75,stub_13_76,stub_13_77,stub_13_78,stub_13_79,stub_13_80,stub_13_81,stub_13_82,stub_13_83,stub_13_84,stub_13_85,stub_13_86,stub_13_87,stub_13_88,stub_13_89,stub_13_90,stub_13_91,stub_13_92,stub_13_93,stub_13_94,stub_13_95,stub_13_96,stub_13_97,stub_13_98,stub_13_99,stub_13_100,stub_13_101,stub_13_102,stub_13_103,stub_13_104,stub_13_105,stub_13_106,stub_13_107,stub_13_108,stub_13_109,stub_13_110,stub_13_111,stub_13_112,stub_13_113,stub_13_114,stub_13_115,stub_13_116,stub_13_117,stub_13_118,stub_13_119,stub_13_120,stub_13_121,stub_13_122,stub_13_123,stub_13_124,stub_13_125,stub_13_126,stub_13_127},
 {stub_14_0,stub_14_1,stub_14_2,stub_14_3,stub_14_4,stub_14_5,stub_14_6,stub_14_7,stub_14_8,stub_14_9,stub_14_10,stub_14_11,stub_14_12,stub_14_13,stub_14_14,stub_14_15,stub_14_16,stub_14_17,stub_14_18,stub_14_19,stub_14_20,stub_14_21,stub_14_22,stub_14_23,stub_14_24,stub_14_25,stub_14_26,stub_14_27,stub_14_28,stub_14_29,stub_14_30,stub_14_31,stub_14_32,stub_14_33,stub_14_34,stub_14_35,stub_14_36,stub_14_37,stub_14_38,stub_14_39,stub_14_40,stub_14_41,stub_14_42,stub_14_43,stub_14_44,stub_14_45,stub_14_46,stub_14_47,stub_14_48,stub_14_49,stub_14_50,stub_14_51,stub_14_52,stub_14_53,stub_14_54,stub_14_55,stub_14_56,stub_14_57,stub_14_58,stub_14_59,stub_14_60,stub_14_61,stub_14_62,stub_14_63,stub_14_64,stub_14_65,stub_14_66,stub_14_67,stub_14_68,stub_14_69,stub_14_70,stub_14_71,stub_14_72,stub_14_73,stub_14_74,stub_14_75,stub_14_76,stub_14_77,stub_14_78,stub_14_79,stub_14_80,stub_14_81,stub_14_82,stub_14_83,stub_14_84,stub_14_85,stub_14_86,stub_14_87,stub_14_88,stub_14_89,stub_14_90,stub_14_91,stub_14_92,stub_14_93,stub_14_94,stub_14_95,stub_14_96,stub_14_97,stub_14_98,stub_14_99,stub_14_100,stub_14_101,stub_14_102,stub_14_103,stub_14_104,stub_14_105,stub_14_106,stub_14_107,stub_14_108,stub_14_109,stub_14_110,stub_14_111,stub_14_112,stub_14_113,stub_14_114,stub_14_115,stub_14_116,stub_14_117,stub_14_118,stub_14_119,stub_14_120,stub_14_121,stub_14_122,stub_14_123,stub_14_124,stub_14_125,stub_14_126,stub_14_127},
 {stub_15_0,stub_15_1,stub_15_2,stub_15_3,stub_15_4,stub_15_5,stub_15_6,stub_15_7,stub_15_8,stub_15_9,stub_15_10,stub_15_11,stub_15_12,stub_15_13,stub_15_14,stub_15_15,stub_15_16,stub_15_17,stub_15_18,stub_15_19,stub_15_20,stub_15_21,stub_15_22,stub_15_23,stub_15_24,stub_15_25,stub_15_26,stub_15_27,stub_15_28,stub_15_29,stub_15_30,stub_15_31,stub_15_32,stub_15_33,stub_15_34,stub_15_35,stub_15_36,stub_15_37,stub_15_38,stub_15_39,stub_15_40,stub_15_41,stub_15_42,stub_15_43,stub_15_44,stub_15_45,stub_15_46,stub_15_47,stub_15_48,stub_15_49,stub_15_50,stub_15_51,stub_15_52,stub_15_53,stub_15_54,stub_15_55,stub_15_56,stub_15_57,stub_15_58,stub_15_59,stub_15_60,stub_15_61,stub_15_62,stub_15_63,stub_15_64,stub_15_65,stub_15_66,stub_15_67,stub_15_68,stub_15_69,stub_15_70,stub_15_71,stub_15_72,stub_15_73,stub_15_74,stub_15_75,stub_15_76,stub_15_77,stub_15_78,stub_15_79,stub_15_80,stub_15_81,stub_15_82,stub_15_83,stub_15_84,stub_15_85,stub_15_86,stub_15_87,stub_15_88,stub_15_89,stub_15_90,stub_15_91,stub_15_92,stub_15_93,stub_15_94,stub_15_95,stub_15_96,stub_15_97,stub_15_98,stub_15_99,stub_15_100,stub_15_101,stub_15_102,stub_15_103,stub_15_104,stub_15_105,stub_15_106,stub_15_107,stub_15_108,stub_15_109,stub_15_110,stub_15_111,stub_15_112,stub_15_113,stub_15_114,stub_15_115,stub_15_116,stub_15_117,stub_15_118,stub_15_119,stub_15_120,stub_15_121,stub_15_122,stub_15_123,stub_15_124,stub_15_125,stub_15_126,stub_15_127},
 {stub_16_0,stub_16_1,stub_16_2,stub_16_3,stub_16_4,stub_16_5,stub_16_6,stub_16_7,stub_16_8,stub_16_9,stub_16_10,stub_16_11,stub_16_12,stub_16_13,stub_16_14,stub_16_15,stub_16_16,stub_16_17,stub_16_18,stub_16_19,stub_16_20,stub_16_21,stub_16_22,stub_16_23,stub_16_24,stub_16_25,stub_16_26,stub_16_27,stub_16_28,stub_16_29,stub_16_30,stub_16_31,stub_16_32,stub_16_33,stub_16_34,stub_16_35,stub_16_36,stub_16_37,stub_16_38,stub_16_39,stub_16_40,stub_16_41,stub_16_42,stub_16_43,stub_16_44,stub_16_45,stub_16_46,stub_16_47,stub_16_48,stub_16_49,stub_16_50,stub_16_51,stub_16_52,stub_16_53,stub_16_54,stub_16_55,stub_16_56,stub_16_57,stub_16_58,stub_16_59,stub_16_60,stub_16_61,stub_16_62,stub_16_63,stub_16_64,stub_16_65,stub_16_66,stub_16_67,stub_16_68,stub_16_69,stub_16_70,stub_16_71,stub_16_72,stub_16_73,stub_16_74,stub_16_75,stub_16_76,stub_16_77,stub_16_78,stub_16_79,stub_16_80,stub_16_81,stub_16_82,stub_16_83,stub_16_84,stub_16_85,stub_16_86,stub_16_87,stub_16_88,stub_16_89,stub_16_90,stub_16_91,stub_16_92,stub_16_93,stub_16_94,stub_16_95,stub_16_96,stub_16_97,stub_16_98,stub_16_99,stub_16_100,stub_16_101,stub_16_102,stub_16_103,stub_16_104,stub_16_105,stub_16_106,stub_16_107,stub_16_108,stub_16_109,stub_16_110,stub_16_111,stub_16_112,stub_16_113,stub_16_114,stub_16_115,stub_16_116,stub_16_117,stub_16_118,stub_16_119,stub_16_120,stub_16_121,stub_16_122,stub_16_123,stub_16_124,stub_16_125,stub_16_126,stub_16_127},
 {stub_17_0,stub_17_1,stub_17_2,stub_17_3,stub_17_4,stub_17_5,stub_17_6,stub_17_7,stub_17_8,stub_17_9,stub_17_10,stub_17_11,stub_17_12,stub_17_13,stub_17_14,stub_17_15,stub_17_16,stub_17_17,stub_17_18,stub_17_19,stub_17_20,stub_17_21,stub_17_22,stub_17_23,stub_17_24,stub_17_25,stub_17_26,stub_17_27,stub_17_28,stub_17_29,stub_17_30,stub_17_31,stub_17_32,stub_17_33,stub_17_34,stub_17_35,stub_17_36,stub_17_37,stub_17_38,stub_17_39,stub_17_40,stub_17_41,stub_17_42,stub_17_43,stub_17_44,stub_17_45,stub_17_46,stub_17_47,stub_17_48,stub_17_49,stub_17_50,stub_17_51,stub_17_52,stub_17_53,stub_17_54,stub_17_55,stub_17_56,stub_17_57,stub_17_58,stub_17_59,stub_17_60,stub_17_61,stub_17_62,stub_17_63,stub_17_64,stub_17_65,stub_17_66,stub_17_67,stub_17_68,stub_17_69,stub_17_70,stub_17_71,stub_17_72,stub_17_73,stub_17_74,stub_17_75,stub_17_76,stub_17_77,stub_17_78,stub_17_79,stub_17_80,stub_17_81,stub_17_82,stub_17_83,stub_17_84,stub_17_85,stub_17_86,stub_17_87,stub_17_88,stub_17_89,stub_17_90,stub_17_91,stub_17_92,stub_17_93,stub_17_94,stub_17_95,stub_17_96,stub_17_97,stub_17_98,stub_17_99,stub_17_100,stub_17_101,stub_17_102,stub_17_103,stub_17_104,stub_17_105,stub_17_106,stub_17_107,stub_17_108,stub_17_109,stub_17_110,stub_17_111,stub_17_112,stub_17_113,stub_17_114,stub_17_115,stub_17_116,stub_17_117,stub_17_118,stub_17_119,stub_17_120,stub_17_121,stub_17_122,stub_17_123,stub_17_124,stub_17_125,stub_17_126,stub_17_127},
 {stub_18_0,stub_18_1,stub_18_2,stub_18_3,stub_18_4,stub_18_5,stub_18_6,stub_18_7,stub_18_8,stub_18_9,stub_18_10,stub_18_11,stub_18_12,stub_18_13,stub_18_14,stub_18_15,stub_18_16,stub_18_17,stub_18_18,stub_18_19,stub_18_20,stub_18_21,stub_18_22,stub_18_23,stub_18_24,stub_18_25,stub_18_26,stub_18_27,stub_18_28,stub_18_29,stub_18_30,stub_18_31,stub_18_32,stub_18_33,stub_18_34,stub_18_35,stub_18_36,stub_18_37,stub_18_38,stub_18_39,stub_18_40,stub_18_41,stub_18_42,stub_18_43,stub_18_44,stub_18_45,stub_18_46,stub_18_47,stub_18_48,stub_18_49,stub_18_50,stub_18_51,stub_18_52,stub_18_53,stub_18_54,stub_18_55,stub_18_56,stub_18_57,stub_18_58,stub_18_59,stub_18_60,stub_18_61,stub_18_62,stub_18_63,stub_18_64,stub_18_65,stub_18_66,stub_18_67,stub_18_68,stub_18_69,stub_18_70,stub_18_71,stub_18_72,stub_18_73,stub_18_74,stub_18_75,stub_18_76,stub_18_77,stub_18_78,stub_18_79,stub_18_80,stub_18_81,stub_18_82,stub_18_83,stub_18_84,stub_18_85,stub_18_86,stub_18_87,stub_18_88,stub_18_89,stub_18_90,stub_18_91,stub_18_92,stub_18_93,stub_18_94,stub_18_95,stub_18_96,stub_18_97,stub_18_98,stub_18_99,stub_18_100,stub_18_101,stub_18_102,stub_18_103,stub_18_104,stub_18_105,stub_18_106,stub_18_107,stub_18_108,stub_18_109,stub_18_110,stub_18_111,stub_18_112,stub_18_113,stub_18_114,stub_18_115,stub_18_116,stub_18_117,stub_18_118,stub_18_119,stub_18_120,stub_18_121,stub_18_122,stub_18_123,stub_18_124,stub_18_125,stub_18_126,stub_18_127},
 {stub_19_0,stub_19_1,stub_19_2,stub_19_3,stub_19_4,stub_19_5,stub_19_6,stub_19_7,stub_19_8,stub_19_9,stub_19_10,stub_19_11,stub_19_12,stub_19_13,stub_19_14,stub_19_15,stub_19_16,stub_19_17,stub_19_18,stub_19_19,stub_19_20,stub_19_21,stub_19_22,stub_19_23,stub_19_24,stub_19_25,stub_19_26,stub_19_27,stub_19_28,stub_19_29,stub_19_30,stub_19_31,stub_19_32,stub_19_33,stub_19_34,stub_19_35,stub_19_36,stub_19_37,stub_19_38,stub_19_39,stub_19_40,stub_19_41,stub_19_42,stub_19_43,stub_19_44,stub_19_45,stub_19_46,stub_19_47,stub_19_48,stub_19_49,stub_19_50,stub_19_51,stub_19_52,stub_19_53,stub_19_54,stub_19_55,stub_19_56,stub_19_57,stub_19_58,stub_19_59,stub_19_60,stub_19_61,stub_19_62,stub_19_63,stub_19_64,stub_19_65,stub_19_66,stub_19_67,stub_19_68,stub_19_69,stub_19_70,stub_19_71,stub_19_72,stub_19_73,stub_19_74,stub_19_75,stub_19_76,stub_19_77,stub_19_78,stub_19_79,stub_19_80,stub_19_81,stub_19_82,stub_19_83,stub_19_84,stub_19_85,stub_19_86,stub_19_87,stub_19_88,stub_19_89,stub_19_90,stub_19_91,stub_19_92,stub_19_93,stub_19_94,stub_19_95,stub_19_96,stub_19_97,stub_19_98,stub_19_99,stub_19_100,stub_19_101,stub_19_102,stub_19_103,stub_19_104,stub_19_105,stub_19_106,stub_19_107,stub_19_108,stub_19_109,stub_19_110,stub_19_111,stub_19_112,stub_19_113,stub_19_114,stub_19_115,stub_19_116,stub_19_117,stub_19_118,stub_19_119,stub_19_120,stub_19_121,stub_19_122,stub_19_123,stub_19_124,stub_19_125,stub_19_126,stub_19_127},
 {stub_20_0,stub_20_1,stub_20_2,stub_20_3,stub_20_4,stub_20_5,stub_20_6,stub_20_7,stub_20_8,stub_20_9,stub_20_10,stub_20_11,stub_20_12,stub_20_13,stub_20_14,stub_20_15,stub_20_16,stub_20_17,stub_20_18,stub_20_19,stub_20_20,stub_20_21,stub_20_22,stub_20_23,stub_20_24,stub_20_25,stub_20_26,stub_20_27,stub_20_28,stub_20_29,stub_20_30,stub_20_31,stub_20_32,stub_20_33,stub_20_34,stub_20_35,stub_20_36,stub_20_37,stub_20_38,stub_20_39,stub_20_40,stub_20_41,stub_20_42,stub_20_43,stub_20_44,stub_20_45,stub_20_46,stub_20_47,stub_20_48,stub_20_49,stub_20_50,stub_20_51,stub_20_52,stub_20_53,stub_20_54,stub_20_55,stub_20_56,stub_20_57,stub_20_58,stub_20_59,stub_20_60,stub_20_61,stub_20_62,stub_20_63,stub_20_64,stub_20_65,stub_20_66,stub_20_67,stub_20_68,stub_20_69,stub_20_70,stub_20_71,stub_20_72,stub_20_73,stub_20_74,stub_20_75,stub_20_76,stub_20_77,stub_20_78,stub_20_79,stub_20_80,stub_20_81,stub_20_82,stub_20_83,stub_20_84,stub_20_85,stub_20_86,stub_20_87,stub_20_88,stub_20_89,stub_20_90,stub_20_91,stub_20_92,stub_20_93,stub_20_94,stub_20_95,stub_20_96,stub_20_97,stub_20_98,stub_20_99,stub_20_100,stub_20_101,stub_20_102,stub_20_103,stub_20_104,stub_20_105,stub_20_106,stub_20_107,stub_20_108,stub_20_109,stub_20_110,stub_20_111,stub_20_112,stub_20_113,stub_20_114,stub_20_115,stub_20_116,stub_20_117,stub_20_118,stub_20_119,stub_20_120,stub_20_121,stub_20_122,stub_20_123,stub_20_124,stub_20_125,stub_20_126,stub_20_127},
 {stub_21_0,stub_21_1,stub_21_2,stub_21_3,stub_21_4,stub_21_5,stub_21_6,stub_21_7,stub_21_8,stub_21_9,stub_21_10,stub_21_11,stub_21_12,stub_21_13,stub_21_14,stub_21_15,stub_21_16,stub_21_17,stub_21_18,stub_21_19,stub_21_20,stub_21_21,stub_21_22,stub_21_23,stub_21_24,stub_21_25,stub_21_26,stub_21_27,stub_21_28,stub_21_29,stub_21_30,stub_21_31,stub_21_32,stub_21_33,stub_21_34,stub_21_35,stub_21_36,stub_21_37,stub_21_38,stub_21_39,stub_21_40,stub_21_41,stub_21_42,stub_21_43,stub_21_44,stub_21_45,stub_21_46,stub_21_47,stub_21_48,stub_21_49,stub_21_50,stub_21_51,stub_21_52,stub_21_53,stub_21_54,stub_21_55,stub_21_56,stub_21_57,stub_21_58,stub_21_59,stub_21_60,stub_21_61,stub_21_62,stub_21_63,stub_21_64,stub_21_65,stub_21_66,stub_21_67,stub_21_68,stub_21_69,stub_21_70,stub_21_71,stub_21_72,stub_21_73,stub_21_74,stub_21_75,stub_21_76,stub_21_77,stub_21_78,stub_21_79,stub_21_80,stub_21_81,stub_21_82,stub_21_83,stub_21_84,stub_21_85,stub_21_86,stub_21_87,stub_21_88,stub_21_89,stub_21_90,stub_21_91,stub_21_92,stub_21_93,stub_21_94,stub_21_95,stub_21_96,stub_21_97,stub_21_98,stub_21_99,stub_21_100,stub_21_101,stub_21_102,stub_21_103,stub_21_104,stub_21_105,stub_21_106,stub_21_107,stub_21_108,stub_21_109,stub_21_110,stub_21_111,stub_21_112,stub_21_113,stub_21_114,stub_21_115,stub_21_116,stub_21_117,stub_21_118,stub_21_119,stub_21_120,stub_21_121,stub_21_122,stub_21_123,stub_21_124,stub_21_125,stub_21_126,stub_21_127},
 {stub_22_0,stub_22_1,stub_22_2,stub_22_3,stub_22_4,stub_22_5,stub_22_6,stub_22_7,stub_22_8,stub_22_9,stub_22_10,stub_22_11,stub_22_12,stub_22_13,stub_22_14,stub_22_15,stub_22_16,stub_22_17,stub_22_18,stub_22_19,stub_22_20,stub_22_21,stub_22_22,stub_22_23,stub_22_24,stub_22_25,stub_22_26,stub_22_27,stub_22_28,stub_22_29,stub_22_30,stub_22_31,stub_22_32,stub_22_33,stub_22_34,stub_22_35,stub_22_36,stub_22_37,stub_22_38,stub_22_39,stub_22_40,stub_22_41,stub_22_42,stub_22_43,stub_22_44,stub_22_45,stub_22_46,stub_22_47,stub_22_48,stub_22_49,stub_22_50,stub_22_51,stub_22_52,stub_22_53,stub_22_54,stub_22_55,stub_22_56,stub_22_57,stub_22_58,stub_22_59,stub_22_60,stub_22_61,stub_22_62,stub_22_63,stub_22_64,stub_22_65,stub_22_66,stub_22_67,stub_22_68,stub_22_69,stub_22_70,stub_22_71,stub_22_72,stub_22_73,stub_22_74,stub_22_75,stub_22_76,stub_22_77,stub_22_78,stub_22_79,stub_22_80,stub_22_81,stub_22_82,stub_22_83,stub_22_84,stub_22_85,stub_22_86,stub_22_87,stub_22_88,stub_22_89,stub_22_90,stub_22_91,stub_22_92,stub_22_93,stub_22_94,stub_22_95,stub_22_96,stub_22_97,stub_22_98,stub_22_99,stub_22_100,stub_22_101,stub_22_102,stub_22_103,stub_22_104,stub_22_105,stub_22_106,stub_22_107,stub_22_108,stub_22_109,stub_22_110,stub_22_111,stub_22_112,stub_22_113,stub_22_114,stub_22_115,stub_22_116,stub_22_117,stub_22_118,stub_22_119,stub_22_120,stub_22_121,stub_22_122,stub_22_123,stub_22_124,stub_22_125,stub_22_126,stub_22_127},
 {stub_23_0,stub_23_1,stub_23_2,stub_23_3,stub_23_4,stub_23_5,stub_23_6,stub_23_7,stub_23_8,stub_23_9,stub_23_10,stub_23_11,stub_23_12,stub_23_13,stub_23_14,stub_23_15,stub_23_16,stub_23_17,stub_23_18,stub_23_19,stub_23_20,stub_23_21,stub_23_22,stub_23_23,stub_23_24,stub_23_25,stub_23_26,stub_23_27,stub_23_28,stub_23_29,stub_23_30,stub_23_31,stub_23_32,stub_23_33,stub_23_34,stub_23_35,stub_23_36,stub_23_37,stub_23_38,stub_23_39,stub_23_40,stub_23_41,stub_23_42,stub_23_43,stub_23_44,stub_23_45,stub_23_46,stub_23_47,stub_23_48,stub_23_49,stub_23_50,stub_23_51,stub_23_52,stub_23_53,stub_23_54,stub_23_55,stub_23_56,stub_23_57,stub_23_58,stub_23_59,stub_23_60,stub_23_61,stub_23_62,stub_23_63,stub_23_64,stub_23_65,stub_23_66,stub_23_67,stub_23_68,stub_23_69,stub_23_70,stub_23_71,stub_23_72,stub_23_73,stub_23_74,stub_23_75,stub_23_76,stub_23_77,stub_23_78,stub_23_79,stub_23_80,stub_23_81,stub_23_82,stub_23_83,stub_23_84,stub_23_85,stub_23_86,stub_23_87,stub_23_88,stub_23_89,stub_23_90,stub_23_91,stub_23_92,stub_23_93,stub_23_94,stub_23_95,stub_23_96,stub_23_97,stub_23_98,stub_23_99,stub_23_100,stub_23_101,stub_23_102,stub_23_103,stub_23_104,stub_23_105,stub_23_106,stub_23_107,stub_23_108,stub_23_109,stub_23_110,stub_23_111,stub_23_112,stub_23_113,stub_23_114,stub_23_115,stub_23_116,stub_23_117,stub_23_118,stub_23_119,stub_23_120,stub_23_121,stub_23_122,stub_23_123,stub_23_124,stub_23_125,stub_23_126,stub_23_127},
 {stub_24_0,stub_24_1,stub_24_2,stub_24_3,stub_24_4,stub_24_5,stub_24_6,stub_24_7,stub_24_8,stub_24_9,stub_24_10,stub_24_11,stub_24_12,stub_24_13,stub_24_14,stub_24_15,stub_24_16,stub_24_17,stub_24_18,stub_24_19,stub_24_20,stub_24_21,stub_24_22,stub_24_23,stub_24_24,stub_24_25,stub_24_26,stub_24_27,stub_24_28,stub_24_29,stub_24_30,stub_24_31,stub_24_32,stub_24_33,stub_24_34,stub_24_35,stub_24_36,stub_24_37,stub_24_38,stub_24_39,stub_24_40,stub_24_41,stub_24_42,stub_24_43,stub_24_44,stub_24_45,stub_24_46,stub_24_47,stub_24_48,stub_24_49,stub_24_50,stub_24_51,stub_24_52,stub_24_53,stub_24_54,stub_24_55,stub_24_56,stub_24_57,stub_24_58,stub_24_59,stub_24_60,stub_24_61,stub_24_62,stub_24_63,stub_24_64,stub_24_65,stub_24_66,stub_24_67,stub_24_68,stub_24_69,stub_24_70,stub_24_71,stub_24_72,stub_24_73,stub_24_74,stub_24_75,stub_24_76,stub_24_77,stub_24_78,stub_24_79,stub_24_80,stub_24_81,stub_24_82,stub_24_83,stub_24_84,stub_24_85,stub_24_86,stub_24_87,stub_24_88,stub_24_89,stub_24_90,stub_24_91,stub_24_92,stub_24_93,stub_24_94,stub_24_95,stub_24_96,stub_24_97,stub_24_98,stub_24_99,stub_24_100,stub_24_101,stub_24_102,stub_24_103,stub_24_104,stub_24_105,stub_24_106,stub_24_107,stub_24_108,stub_24_109,stub_24_110,stub_24_111,stub_24_112,stub_24_113,stub_24_114,stub_24_115,stub_24_116,stub_24_117,stub_24_118,stub_24_119,stub_24_120,stub_24_121,stub_24_122,stub_24_123,stub_24_124,stub_24_125,stub_24_126,stub_24_127},
 {stub_25_0,stub_25_1,stub_25_2,stub_25_3,stub_25_4,stub_25_5,stub_25_6,stub_25_7,stub_25_8,stub_25_9,stub_25_10,stub_25_11,stub_25_12,stub_25_13,stub_25_14,stub_25_15,stub_25_16,stub_25_17,stub_25_18,stub_25_19,stub_25_20,stub_25_21,stub_25_22,stub_25_23,stub_25_24,stub_25_25,stub_25_26,stub_25_27,stub_25_28,stub_25_29,stub_25_30,stub_25_31,stub_25_32,stub_25_33,stub_25_34,stub_25_35,stub_25_36,stub_25_37,stub_25_38,stub_25_39,stub_25_40,stub_25_41,stub_25_42,stub_25_43,stub_25_44,stub_25_45,stub_25_46,stub_25_47,stub_25_48,stub_25_49,stub_25_50,stub_25_51,stub_25_52,stub_25_53,stub_25_54,stub_25_55,stub_25_56,stub_25_57,stub_25_58,stub_25_59,stub_25_60,stub_25_61,stub_25_62,stub_25_63,stub_25_64,stub_25_65,stub_25_66,stub_25_67,stub_25_68,stub_25_69,stub_25_70,stub_25_71,stub_25_72,stub_25_73,stub_25_74,stub_25_75,stub_25_76,stub_25_77,stub_25_78,stub_25_79,stub_25_80,stub_25_81,stub_25_82,stub_25_83,stub_25_84,stub_25_85,stub_25_86,stub_25_87,stub_25_88,stub_25_89,stub_25_90,stub_25_91,stub_25_92,stub_25_93,stub_25_94,stub_25_95,stub_25_96,stub_25_97,stub_25_98,stub_25_99,stub_25_100,stub_25_101,stub_25_102,stub_25_103,stub_25_104,stub_25_105,stub_25_106,stub_25_107,stub_25_108,stub_25_109,stub_25_110,stub_25_111,stub_25_112,stub_25_113,stub_25_114,stub_25_115,stub_25_116,stub_25_117,stub_25_118,stub_25_119,stub_25_120,stub_25_121,stub_25_122,stub_25_123,stub_25_124,stub_25_125,stub_25_126,stub_25_127},
 {stub_26_0,stub_26_1,stub_26_2,stub_26_3,stub_26_4,stub_26_5,stub_26_6,stub_26_7,stub_26_8,stub_26_9,stub_26_10,stub_26_11,stub_26_12,stub_26_13,stub_26_14,stub_26_15,stub_26_16,stub_26_17,stub_26_18,stub_26_19,stub_26_20,stub_26_21,stub_26_22,stub_26_23,stub_26_24,stub_26_25,stub_26_26,stub_26_27,stub_26_28,stub_26_29,stub_26_30,stub_26_31,stub_26_32,stub_26_33,stub_26_34,stub_26_35,stub_26_36,stub_26_37,stub_26_38,stub_26_39,stub_26_40,stub_26_41,stub_26_42,stub_26_43,stub_26_44,stub_26_45,stub_26_46,stub_26_47,stub_26_48,stub_26_49,stub_26_50,stub_26_51,stub_26_52,stub_26_53,stub_26_54,stub_26_55,stub_26_56,stub_26_57,stub_26_58,stub_26_59,stub_26_60,stub_26_61,stub_26_62,stub_26_63,stub_26_64,stub_26_65,stub_26_66,stub_26_67,stub_26_68,stub_26_69,stub_26_70,stub_26_71,stub_26_72,stub_26_73,stub_26_74,stub_26_75,stub_26_76,stub_26_77,stub_26_78,stub_26_79,stub_26_80,stub_26_81,stub_26_82,stub_26_83,stub_26_84,stub_26_85,stub_26_86,stub_26_87,stub_26_88,stub_26_89,stub_26_90,stub_26_91,stub_26_92,stub_26_93,stub_26_94,stub_26_95,stub_26_96,stub_26_97,stub_26_98,stub_26_99,stub_26_100,stub_26_101,stub_26_102,stub_26_103,stub_26_104,stub_26_105,stub_26_106,stub_26_107,stub_26_108,stub_26_109,stub_26_110,stub_26_111,stub_26_112,stub_26_113,stub_26_114,stub_26_115,stub_26_116,stub_26_117,stub_26_118,stub_26_119,stub_26_120,stub_26_121,stub_26_122,stub_26_123,stub_26_124,stub_26_125,stub_26_126,stub_26_127},
 {stub_27_0,stub_27_1,stub_27_2,stub_27_3,stub_27_4,stub_27_5,stub_27_6,stub_27_7,stub_27_8,stub_27_9,stub_27_10,stub_27_11,stub_27_12,stub_27_13,stub_27_14,stub_27_15,stub_27_16,stub_27_17,stub_27_18,stub_27_19,stub_27_20,stub_27_21,stub_27_22,stub_27_23,stub_27_24,stub_27_25,stub_27_26,stub_27_27,stub_27_28,stub_27_29,stub_27_30,stub_27_31,stub_27_32,stub_27_33,stub_27_34,stub_27_35,stub_27_36,stub_27_37,stub_27_38,stub_27_39,stub_27_40,stub_27_41,stub_27_42,stub_27_43,stub_27_44,stub_27_45,stub_27_46,stub_27_47,stub_27_48,stub_27_49,stub_27_50,stub_27_51,stub_27_52,stub_27_53,stub_27_54,stub_27_55,stub_27_56,stub_27_57,stub_27_58,stub_27_59,stub_27_60,stub_27_61,stub_27_62,stub_27_63,stub_27_64,stub_27_65,stub_27_66,stub_27_67,stub_27_68,stub_27_69,stub_27_70,stub_27_71,stub_27_72,stub_27_73,stub_27_74,stub_27_75,stub_27_76,stub_27_77,stub_27_78,stub_27_79,stub_27_80,stub_27_81,stub_27_82,stub_27_83,stub_27_84,stub_27_85,stub_27_86,stub_27_87,stub_27_88,stub_27_89,stub_27_90,stub_27_91,stub_27_92,stub_27_93,stub_27_94,stub_27_95,stub_27_96,stub_27_97,stub_27_98,stub_27_99,stub_27_100,stub_27_101,stub_27_102,stub_27_103,stub_27_104,stub_27_105,stub_27_106,stub_27_107,stub_27_108,stub_27_109,stub_27_110,stub_27_111,stub_27_112,stub_27_113,stub_27_114,stub_27_115,stub_27_116,stub_27_117,stub_27_118,stub_27_119,stub_27_120,stub_27_121,stub_27_122,stub_27_123,stub_27_124,stub_27_125,stub_27_126,stub_27_127},
 {stub_28_0,stub_28_1,stub_28_2,stub_28_3,stub_28_4,stub_28_5,stub_28_6,stub_28_7,stub_28_8,stub_28_9,stub_28_10,stub_28_11,stub_28_12,stub_28_13,stub_28_14,stub_28_15,stub_28_16,stub_28_17,stub_28_18,stub_28_19,stub_28_20,stub_28_21,stub_28_22,stub_28_23,stub_28_24,stub_28_25,stub_28_26,stub_28_27,stub_28_28,stub_28_29,stub_28_30,stub_28_31,stub_28_32,stub_28_33,stub_28_34,stub_28_35,stub_28_36,stub_28_37,stub_28_38,stub_28_39,stub_28_40,stub_28_41,stub_28_42,stub_28_43,stub_28_44,stub_28_45,stub_28_46,stub_28_47,stub_28_48,stub_28_49,stub_28_50,stub_28_51,stub_28_52,stub_28_53,stub_28_54,stub_28_55,stub_28_56,stub_28_57,stub_28_58,stub_28_59,stub_28_60,stub_28_61,stub_28_62,stub_28_63,stub_28_64,stub_28_65,stub_28_66,stub_28_67,stub_28_68,stub_28_69,stub_28_70,stub_28_71,stub_28_72,stub_28_73,stub_28_74,stub_28_75,stub_28_76,stub_28_77,stub_28_78,stub_28_79,stub_28_80,stub_28_81,stub_28_82,stub_28_83,stub_28_84,stub_28_85,stub_28_86,stub_28_87,stub_28_88,stub_28_89,stub_28_90,stub_28_91,stub_28_92,stub_28_93,stub_28_94,stub_28_95,stub_28_96,stub_28_97,stub_28_98,stub_28_99,stub_28_100,stub_28_101,stub_28_102,stub_28_103,stub_28_104,stub_28_105,stub_28_106,stub_28_107,stub_28_108,stub_28_109,stub_28_110,stub_28_111,stub_28_112,stub_28_113,stub_28_114,stub_28_115,stub_28_116,stub_28_117,stub_28_118,stub_28_119,stub_28_120,stub_28_121,stub_28_122,stub_28_123,stub_28_124,stub_28_125,stub_28_126,stub_28_127},
 {stub_29_0,stub_29_1,stub_29_2,stub_29_3,stub_29_4,stub_29_5,stub_29_6,stub_29_7,stub_29_8,stub_29_9,stub_29_10,stub_29_11,stub_29_12,stub_29_13,stub_29_14,stub_29_15,stub_29_16,stub_29_17,stub_29_18,stub_29_19,stub_29_20,stub_29_21,stub_29_22,stub_29_23,stub_29_24,stub_29_25,stub_29_26,stub_29_27,stub_29_28,stub_29_29,stub_29_30,stub_29_31,stub_29_32,stub_29_33,stub_29_34,stub_29_35,stub_29_36,stub_29_37,stub_29_38,stub_29_39,stub_29_40,stub_29_41,stub_29_42,stub_29_43,stub_29_44,stub_29_45,stub_29_46,stub_29_47,stub_29_48,stub_29_49,stub_29_50,stub_29_51,stub_29_52,stub_29_53,stub_29_54,stub_29_55,stub_29_56,stub_29_57,stub_29_58,stub_29_59,stub_29_60,stub_29_61,stub_29_62,stub_29_63,stub_29_64,stub_29_65,stub_29_66,stub_29_67,stub_29_68,stub_29_69,stub_29_70,stub_29_71,stub_29_72,stub_29_73,stub_29_74,stub_29_75,stub_29_76,stub_29_77,stub_29_78,stub_29_79,stub_29_80,stub_29_81,stub_29_82,stub_29_83,stub_29_84,stub_29_85,stub_29_86,stub_29_87,stub_29_88,stub_29_89,stub_29_90,stub_29_91,stub_29_92,stub_29_93,stub_29_94,stub_29_95,stub_29_96,stub_29_97,stub_29_98,stub_29_99,stub_29_100,stub_29_101,stub_29_102,stub_29_103,stub_29_104,stub_29_105,stub_29_106,stub_29_107,stub_29_108,stub_29_109,stub_29_110,stub_29_111,stub_29_112,stub_29_113,stub_29_114,stub_29_115,stub_29_116,stub_29_117,stub_29_118,stub_29_119,stub_29_120,stub_29_121,stub_29_122,stub_29_123,stub_29_124,stub_29_125,stub_29_126,stub_29_127},
 {stub_30_0,stub_30_1,stub_30_2,stub_30_3,stub_30_4,stub_30_5,stub_30_6,stub_30_7,stub_30_8,stub_30_9,stub_30_10,stub_30_11,stub_30_12,stub_30_13,stub_30_14,stub_30_15,stub_30_16,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},
 {stub_31_0,stub_31_1,stub_31_2,stub_31_3,stub_31_4,stub_31_5,stub_31_6},
};

uint32_t ac4_d3d_new(Cpu*c,int iface){
    if(iface<0||iface>=NIFACE) iface=NIFACE-1;
    if(!vtables[iface]){
        vtables[iface]=ac4_heap_alloc(c,128*4,1);
        if(!vtables[iface]) return 0; /* phase155 */
        for(int m=0;m<ifaces[iface].n;m++){
            uint32_t va=D3D_VA_BASE+(uint32_t)iface*0x1000u+4u*(uint32_t)m;
            mem_w32(c,vtables[iface]+4u*(uint32_t)m,va);
            ac4_register_fn_dynamic(va,stub_tab[iface][m]);
        }
    }
    uint32_t va=ac4_heap_alloc(c,64,1);
    if(!va) return 0;
    mem_w32(c,va,vtables[iface]);
    Obj*o=NULL; int oidx=-1;
    pthread_mutex_lock(&obj_reg_lock);
    if(nobj_free>0) oidx=obj_free_stack[--nobj_free];
    else if(nobjs<obj_cap()){
        int blk=nobjs/OBJ_BLOCK;
        if(!obj_blocks[blk])
            obj_blocks[blk]=(Obj*)calloc(OBJ_BLOCK,sizeof(Obj));
        if(obj_blocks[blk]) oidx=nobjs++; }
    if(oidx>=0){ o=obj_at(oidx); memset(o,0,sizeof*o);
        o->va=va; o->iface=iface; o->ref=1; o->idx=oidx; }
    pthread_mutex_unlock(&obj_reg_lock);
    if(o) obj_hash_put(va,oidx);
    if(reg34_enabled()){
        __atomic_add_fetch(&reg34_created[iface],1,__ATOMIC_RELAXED);
        if(!o){ unsigned n=__atomic_add_fetch(&reg34_untracked_total,1,__ATOMIC_RELAXED);
            __atomic_add_fetch(&reg34_untracked[iface],1,__ATOMIC_RELAXED);
            if(n==1){ reg34_first_full_present=reg34_present;
                fprintf(stderr,"[reg34] FIRST UNTRACKED present=%u iface=%s va=0x%x nobjs=%d nfree=%d\n",
                    reg34_present,ifaces[iface].name,va,nobjs,nobj_free);
                reg34_dump("first-untracked"); }
            else if(n%10000==0) fprintf(stderr,
                "[reg34] untracked #%u present=%u iface=%s va=0x%x nobjs=%d nfree=%d\n",
                n,reg34_present,ifaces[iface].name,va,nobjs,nobj_free); } }
    if(!d3d_quiet()) fprintf(stderr,"[d3d] new %s at 0x%x\n",ifaces[iface].name,va);
    return va;
}
uint32_t ac4_d3d_device(Cpu*c){ if(!device_va) device_va=ac4_d3d_new(c,AC4_IF_DEVICE); return device_va; }
uint32_t ac4_d3d_context(Cpu*c){ if(!context_va) context_va=ac4_d3d_new(c,AC4_IF_CONTEXT); return context_va; }
uint32_t ac4_d3d_factory(Cpu*c){ /* AddRef on reuse: every
    * CreateDXGIFactory1/GetParent return owns a reference */
    if(!factory_va) factory_va=ac4_d3d_new(c,AC4_IF_FACTORY);
    else { Obj*o=find_obj(factory_va); if(o) o->ref++; }
    return factory_va; }
void ac4_d3d_set_creation_flags(uint32_t f){ creation_flags=f; }
void ac4_d3d_census_dump(void){
    reg34_dump("census");
    ac4_watch36_file_dump("census");
    ac4_watch36_input_dump("census");
    if(getenv("AC4_METAL_BACKEND")) ac4_metal_stats_dump();
    ac4_astc_sidecar_stats_dump(); /* silent unless env requested */
    cam37_dump("census"); /* silent unless AC4_TRACE_CAM37 */
    ac4_prof22_dump();
    fprintf(stderr,"[prof22] find_obj calls=%llu scan=%llu avg=%.1f nobjs=%d nfree=%d\n",
        prof_find_calls,prof_find_scan,
        prof_find_calls?(double)prof_find_scan/(double)prof_find_calls:0.0,
        nobjs,nobj_free);
    fprintf(stderr,"[d3d] census:\n");
    for(int i=0;i<NIFACE;i++) for(int m=0;m<ifaces[i].n;m++)
        if(census[i][m]) fprintf(stderr,"[d3d]   %s::%s x%u\n",
            ifaces[i].name,ifaces[i].m[m].name,census[i][m]);
}
static void put_wstr(Cpu*c,uint32_t a,const char*s,uint32_t cap){
    if(!gok(c,a,2)) return; uint32_t i=0;
    while(s[i]&&i+1<cap&&gok(c,a,2*i+2)){ mem_w16(c,a+2*i,(uint8_t)s[i]); i++; }
    if(gok(c,a,2*i+2)) mem_w16(c,a+2*i,0);
}
static void fill_adapter_desc(Cpu*c,uint32_t d,int desc1){
    if(!gok(c,d,296)) return; memset(c->mem+d,0,296);
    put_wstr(c,d,"AC4 Metal Adapter (A13)",128);
    mem_w32(c,d+256,0x106b);            /* VendorId Apple-ish */
    mem_w32(c,d+260,0x0001);            /* DeviceId */
    mem_w32(c,d+264,0); mem_w32(c,d+268,0);
    mem_w32(c,d+272,1536u<<20);         /* DedicatedVideoMemory 1.5 GB */
    mem_w32(c,d+276,0);
    mem_w32(c,d+280,1536u<<20);         /* SharedSystemMemory */
    mem_w32(c,d+284,1); mem_w32(c,d+288,0); /* Luid */
    if(desc1) mem_w32(c,d+292,0);       /* Flags: not software */
}
static void fill_output_desc(Cpu*c,uint32_t d){
    if(!gok(c,d,92)) return; memset(c->mem+d,0,92);
    put_wstr(c,d,"\\\\.\\DISPLAY1",32);
    mem_w32(c,d+72,ac4_display_w()); mem_w32(c,d+76,ac4_display_h()); /* DesktopCoordinates br */
    mem_w32(c,d+80,1);                  /* AttachedToDesktop */
    mem_w32(c,d+88,0x50001);            /* Monitor */
}
static void fill_mode(Cpu*c,uint32_t d,uint32_t fmt){
    if(!gok(c,d,28)) return; memset(c->mem+d,0,28);
    mem_w32(c,d,ac4_display_w()); mem_w32(c,d+4,ac4_display_h());
    mem_w32(c,d+8,60); mem_w32(c,d+12,1);       /* 60/1 Hz */
    mem_w32(c,d+16,fmt?fmt:28);                 /* Format (28=RGBA8_UNORM) */
}
static void fill_swap_desc(Cpu*c,Obj*o,uint32_t d){
    if(!gok(c,d,64)) return; memset(c->mem+d,0,64);
    if(o&&o->desc[0]){ memcpy(c->mem+d,o->desc,64); return; }
    fill_mode(c,d,28);
    mem_w32(c,d+28,1);                  /* SampleDesc.Count */
    mem_w32(c,d+36,0x20);               /* BufferUsage RT_OUTPUT */
    mem_w32(c,d+40,1);                  /* BufferCount */
    mem_w32(c,d+48,1);                  /* Windowed */
}
/* Round21 DXGI_FRAME_STATISTICS (32B): was never filled, guest
 * read uninitialized stack. PresentCount = successful presents;
 * SyncQPCTime in QPC units (freq 1MHz, kernel32 mono_us). */
static void fill_frame_stats(Cpu*c,uint32_t d,uint32_t presents){
    if(!gok(c,d,32)) return; memset(c->mem+d,0,32);
    mem_w32(c,d,presents); mem_w32(c,d+4,presents);
    mem_w32(c,d+8,presents);
    uint64_t us=ac4_k32_qpc_us(); /* round22 QPC epoch */
    mem_w32(c,d+16,(uint32_t)us); mem_w32(c,d+20,(uint32_t)(us>>32));
    mem_w32(c,d+24,(uint32_t)us); mem_w32(c,d+28,(uint32_t)(us>>32)); }
static int metal_on(void);
static void note21(uint32_t kind){ if(metal_on())
    ac4_metal_note21(kind,0); }
#define S_OK 0u
#define E_NOTIMPL 0x80004001u
#define DXGI_ERROR_NOT_FOUND 0x887a0002u

/* Phase 27: native Metal backend behind switch. Default OFF = traced
 * path byte-identical for rollback/A-B. AC4_METAL_BACKEND=1 forwards
 * creation/context/present to metal_backend (recording on Linux host,
 * real Metal on Apple) while census + guest semantics stay here. */
static int metal_on(void){ static int v=-1;
    if(v<0){ v=getenv("AC4_METAL_BACKEND")?1:0;
        if(v) ac4_metal_init(NULL); } return v; }
static uint32_t fnv_guest(Cpu*c,uint32_t a,uint32_t n){
    uint32_t h=2166136261u; if(gok(c,a,n)) for(uint32_t i=0;i<n;i++){
        h^=c->mem[a+i]; h*=16777619u; } return h; }
static void metal_handles(Cpu*c,uint32_t a,uint32_t n,Ac4MetalHandle*out){
    for(uint32_t i=0;i<n&&i<32;i++) out[i]=gok(c,a,4*i+4)?mem_r32(c,a+4*i):0; }

/* Phase 30: tight row bytes/rows for a mip of fmt (BC block or bpp).
 * Returns 0 when format geometry unknown. */
static int tex_mip_geom(uint32_t fmt,uint32_t mw,uint32_t mh,
                        uint32_t*row,uint32_t*rows){
    /* Round18: shared table (BC typeless + BGRA sRGB family
     * were missing: those initial subs were dropped). */
    return ac4_metal_dxgi_mip_geom(fmt,mw,mh,row,rows); }
/* Phase 60: Map/Unmap geometry for a resource subresource.
 * RowPitch must be the tight format row (R8 plane = width, not
 * width*4): guest video upload copies plane rows at the Map
 * pitch into map_va, and Unmap hands that span to Metal. The
 * old width*4 pitch made guest and Metal disagree on every
 * non-RGBA8 texture. Returns span bytes; *pitch = row pitch. */
static uint32_t map_geom(Obj*r,uint32_t sub,uint32_t*pitch){
    uint32_t row=0,rows=0;
    if(r&&r->iface==6){ *pitch=r->desc[0]; return r->desc[0]; }
    if(r&&r->iface==7){
        uint32_t mips=r->desc[2]?r->desc[2]:1, mip=sub%mips;
        uint32_t mw=r->desc[0]>>mip?r->desc[0]>>mip:1;
        uint32_t mh=r->desc[1]>>mip?r->desc[1]>>mip:1;
        if(tex_mip_geom(r->desc[4],mw,mh,&row,&rows)){
            *pitch=row; return row*rows; } }
    if(r&&r->iface==8){ /* Texture1D: desc w,mips,array,fmt */
        if(tex_mip_geom(r->desc[3],r->desc[0],1,&row,&rows)){
            *pitch=row; return row; } }
    if(r&&r->iface==9){ /* Texture3D: desc w,h,depth,mips,fmt */
        if(tex_mip_geom(r->desc[4],r->desc[0],r->desc[1],&row,&rows)){
            *pitch=row; return row*rows*(r->desc[2]?r->desc[2]:1); } }
    *pitch=8192; return 65536; }
/* Phase 40: guest handles recorded as ASTC-uploaded textures
 * (phase 39 HIT_UPLOAD only, i.e. sidecar path +
 * AC4_ASTC_UPLOAD=1 + validated hit), so view creation can set
 * Ac4ViewDesc.astc_mtl_format_override for exactly those
 * resources. Default/dry-run: table stays empty, override never
 * set, exact prior path. Cleared on final Release and on any
 * metal-forwarded create reusing the handle; backends still
 * re-validate against their own uploaded flag, so a stale entry
 * can only produce a counted reject, never a wrong format.
 * All access under d3d_lock (dispatch). Open addressing,
 * 0=empty, 0xffffffff=tombstone (never a guest heap VA). */
#define ASTC_VIEW_TRACK_N 8192
static struct { uint32_t va, mtl, dxgi; }
    astc_view_track[ASTC_VIEW_TRACK_N];
static uint32_t astc_view_track_slot(uint32_t va){
    return (va*2654435761u)>>(32-13); } /* N=8192 */
static void astc_view_track_set(uint32_t va,uint32_t mtl,uint32_t dxgi){
    if(!va||va==0xffffffffu) return;
    uint32_t i=astc_view_track_slot(va), tomb=ASTC_VIEW_TRACK_N;
    for(uint32_t n=0;n<ASTC_VIEW_TRACK_N;n++){
        uint32_t j=(i+n)&(ASTC_VIEW_TRACK_N-1);
        if(astc_view_track[j].va==va){
            astc_view_track[j].mtl=mtl; astc_view_track[j].dxgi=dxgi;
            return; }
        if(astc_view_track[j].va==0xffffffffu&&tomb==ASTC_VIEW_TRACK_N)
            tomb=j;
        if(!astc_view_track[j].va){
            uint32_t k=tomb<ASTC_VIEW_TRACK_N?tomb:j;
            astc_view_track[k].va=va; astc_view_track[k].mtl=mtl;
            astc_view_track[k].dxgi=dxgi; return; } }
    /* full: view falls back (backend counts it), never wrong */
}
static void astc_view_track_clear(uint32_t va){
    if(!va) return;
    uint32_t i=astc_view_track_slot(va);
    for(uint32_t n=0;n<ASTC_VIEW_TRACK_N;n++){
        uint32_t j=(i+n)&(ASTC_VIEW_TRACK_N-1);
        if(astc_view_track[j].va==va){
            astc_view_track[j].va=0xffffffffu;
            astc_view_track[j].mtl=0; astc_view_track[j].dxgi=0;
            return; }
        if(!astc_view_track[j].va) return; }
}
static int astc_view_track_get(uint32_t va,uint32_t*mtl,uint32_t*dxgi){
    if(!va) return 0;
    uint32_t i=astc_view_track_slot(va);
    for(uint32_t n=0;n<ASTC_VIEW_TRACK_N;n++){
        uint32_t j=(i+n)&(ASTC_VIEW_TRACK_N-1);
        if(astc_view_track[j].va==va){
            if(mtl)*mtl=astc_view_track[j].mtl;
            if(dxgi)*dxgi=astc_view_track[j].dxgi;
            return 1; }
        if(!astc_view_track[j].va) return 0; }
    return 0;
}
static void metal_forward_create(Cpu*c,int iface,int method,uint32_t nv){
    if(!metal_on()||!nv) return;
    astc_view_track_clear(nv); /* phase 40: handle reuse, see above */
    uint32_t d=arg(c,1);
    if(iface==AC4_IF_SWAPCHAIN&&method==9){
        /* Phase 58 THE pixel bug: GetBuffer's new handle was never
         * registered, so RTV(backbuffer) resolved to no texture and
         * every draw to it dropped; Present blitted a blank swap. */
        ac4_metal_alias_resource(nv,arg(c,0)); return; }
    if(iface==AC4_IF_FACTORY&&method==10&&gok(c,arg(c,2),64)){
        uint32_t q=arg(c,2);
        /* Round21: 0 width/height = output-window size (was
         * clamped to 1x1 in the backend); 0 sample/buffer
         * count normalize to 1. */
        Ac4SwapDesc sd={ac4_metal_swap_dim(mem_r32(c,q),ac4_display_w()),
          ac4_metal_swap_dim(mem_r32(c,q+4),ac4_display_h()),
          mem_r32(c,q+16),mem_r32(c,q+8),mem_r32(c,q+12),
          mem_r32(c,q+28)?mem_r32(c,q+28):1,
          mem_r32(c,q+40)?mem_r32(c,q+40):1,mem_r32(c,q+48),
          mem_r32(c,q+52),mem_r32(c,q+56)};
        ac4_metal_create_swapchain(nv,&sd); return; }
    if(iface!=AC4_IF_DEVICE) return;
    if(method==3&&gok(c,d,24)){ Ac4BufferDesc bd={mem_r32(c,d),mem_r32(c,d+4),
        mem_r32(c,d+8),mem_r32(c,d+12),mem_r32(c,d+16),mem_r32(c,d+20)};
        const void*init=NULL; size_t in=0; uint32_t sd2=arg(c,2);
        if(gok(c,sd2,4)&&gok(c,mem_r32(c,sd2),bd.byte_width)){
            init=c->mem+mem_r32(c,sd2); in=bd.byte_width; }
        ac4_metal_create_buffer(nv,&bd,init,in);
    } else if(method==5&&gok(c,d,44)){ Ac4Tex2DDesc td={mem_r32(c,d),
        mem_r32(c,d+4),mem_r32(c,d+8),mem_r32(c,d+12),mem_r32(c,d+16),
        mem_r32(c,d+20),mem_r32(c,d+24),mem_r32(c,d+28),mem_r32(c,d+32),
        mem_r32(c,d+36),mem_r32(c,d+40)};
        /* Phase 30: forward ALL initial subresources (mip chain x
         * array slices), not NULL. Guest pointers validated per sub;
         * bytes = tight payload, pitches = guest SysMem pitches. */
        Ac4TexSubInit subs[256]; uint32_t nsubs=0;
        uint32_t init=arg(c,2);
        uint32_t mips=td.mip_levels?td.mip_levels:1; if(mips>16)mips=16;
        uint32_t arr=td.array_size?td.array_size:1; if(arr>64)arr=64;
        if(init) for(uint32_t a=0;a<arr&&nsubs<256;a++)
          for(uint32_t m=0;m<mips&&nsubs<256;m++){
            uint32_t sub=a*mips+m, sp=init+sub*12;
            /* phase149: span form, sp itself wraps uint32 */
            if(!gok(c,init,(uint64_t)sub*12+12)) continue;
            uint32_t sys=mem_r32(c,sp),pitch=mem_r32(c,sp+4),
                     slice=mem_r32(c,sp+8);
            uint32_t mw=td.width>>m?td.width>>m:1,
                     mh=td.height>>m?td.height>>m:1,row=0,rows=0;
            if(!sys||!tex_mip_geom(td.format,mw,mh,&row,&rows)) continue;
            if(pitch<row) pitch=row;
            uint64_t span=ac4_metal_pitch_span(pitch,row,rows);
            if(!span||!gok(c,sys,span)) continue; /* phase149 */
            subs[nsubs].data=c->mem+sys;
            /* Phase 60: bytes must cover the guest-pitch span,
             * not just tight payload: Apple upload computes
             * need=pitch*(rows-1)+tight_row and skipped padded
             * subs as "too small" (3x in Hamza 0.58 log). ASTC
             * prepare only requires bytes>=tight, so span is
             * safe there too. */
            subs[nsubs].bytes=(size_t)span;
            subs[nsubs].row_pitch=pitch;
            subs[nsubs].slice_pitch=slice;
            nsubs++; }
        /* Phase 36/39 ASTC sidecar hook, env-gated DEFAULT OFF
         * (AC4_ASTC_SIDECAR=1 counting, =<path> manifest dry-run;
         * real upload only with AC4_ASTC_UPLOAD=1 + loaded
         * manifest). BC1/2/3 only: hash the gathered tight BC
         * chain, look it up, log + count. Validated hit in upload
         * mode: create with the ASTC subs + LDR format override,
         * then free the blob. Every other outcome (off, dry-run,
         * miss, dim mismatch, reject, no/incomplete subs) is the
         * exact prior path: guest subs, override 0, BC
         * placeholder counted by the backend. */
        Ac4AstcUpload up; memset(&up,0,sizeof up);
        int up_rc=AC4_ASTC_DECIDE_DISABLED;
        /* Round18: typeless/sRGB BC resources carry the same
         * BC payload; manifest is keyed by the linear format,
         * override carries the resource colour space. */
        { uint32_t lin=ac4_metal_bc_linear_of(td.format);
          if(lin==71||lin==74||lin==77)
            up_rc=ac4_astc_sidecar_prepare_create(lin,td.width,
                td.height,mips,arr,subs,nsubs,&up); }
        if(up_rc==AC4_ASTC_DECIDE_HIT_UPLOAD){
            td.astc_mtl_format_override=
                ac4_metal_dxgi_is_srgb(td.format)
                ?ac4_metal_astc_srgb_of(up.mtl_format)
                :up.mtl_format;
            td.astc_fnv=up.fnv; /* phase116 cache adoption */
            ac4_metal_create_texture2d_subs(nv,&td,up.subs,up.nsubs);
            /* Phase 40: record for view-format override. Only
             * reachable under the phase 39 upload gate. */
            astc_view_track_set(nv,td.astc_mtl_format_override,
                                td.format);
            ac4_astc_sidecar_free_upload(&up);
        } else
            ac4_metal_create_texture2d_subs(nv,&td,subs,nsubs);
    } else if(method==4&&gok(c,d,32)){ /* Texture1D desc 32B */
        Ac4Tex2DDesc td={mem_r32(c,d),1,mem_r32(c,d+4),mem_r32(c,d+8),
            mem_r32(c,d+12),1,0,mem_r32(c,d+16),mem_r32(c,d+20),
            mem_r32(c,d+24),mem_r32(c,d+28),0};
        ac4_metal_create_texture1d(nv,&td);
    } else if(method==6&&gok(c,d,36)){ /* Texture3D desc 36B */
        Ac4Tex2DDesc td={mem_r32(c,d),mem_r32(c,d+4),mem_r32(c,d+12),
            mem_r32(c,d+8),mem_r32(c,d+16),1,0,mem_r32(c,d+20),
            mem_r32(c,d+24),mem_r32(c,d+28),mem_r32(c,d+32),0};
        ac4_metal_create_texture3d(nv,&td);
    } else if(method==27){ /* CreateDeferredContext */
        ac4_metal_ctx_set_deferred(nv,1);
    } else if(method>=7&&method<=10){ Ac4ViewDesc vd={0,0,0,0,0,0};
        uint32_t q=arg(c,2); if(gok(c,q,20)){ vd.format=mem_r32(c,q);
          vd.dimension=mem_r32(c,q+4); vd.a=mem_r32(c,q+8);
          vd.b=mem_r32(c,q+12); vd.c=mem_r32(c,q+16);
          /* Round8: 4th word = SRV arraySize/numCubes. */
          if(gok(c,q,24)) vd.d=mem_r32(c,q+20); }
        /* Phase 40: SRV/UAV/RTV/DSV of an ASTC-uploaded texture
         * carries the ASTC MTL format instead of the BC-mapped
         * placeholder, when the guest view format is the
         * texture's own DXGI (71/74/77) or 0 (NULL desc/inherit).
         * Any other view format (sRGB/typeless/other family)
         * keeps the exact prior path; the backend counts it as
         * fallback. Dry-run/default: table empty, never set. */
        { uint32_t mtl=0,dxgi=0;
          /* Round18: any BC1/2/3 family variant view
           * (typeless/UNORM/sRGB) carries the override;
           * backend resolves the view colour space. */
          if(astc_view_track_get(arg(c,1),&mtl,&dxgi)&&
             (vd.format==0||
              (ac4_metal_bc_family(vd.format)>=1&&
               ac4_metal_bc_family(vd.format)<=3&&
               ac4_metal_bc_family(vd.format)==
                   ac4_metal_bc_family(dxgi))))
              vd.astc_mtl_format_override=mtl; }
        ac4_metal_create_view(nv,arg(c,1),&vd,method-7);
    } else if(method>=12&&method<=18){
        static const int stages[]={0,1,1,2,3,4,5};
        ac4_metal_create_shader(nv,stages[method-12],
            fnv_guest(c,arg(c,1),arg(c,2)),arg(c,2));
    } else if(method==11){
        /* Phase 58: elements are 28B, not 32B; forward the real
         * format/slot/offset/class/step instead of count+fnv only. */
        uint32_t n=arg(c,2); if(n>31)n=31;
        Ac4InputElem elems[31]; memset(elems,0,sizeof elems);
        if(gok(c,arg(c,1),n*28)) for(uint32_t i=0;i<n;i++){
            uint32_t e=arg(c,1)+28*i;
            elems[i].format=mem_r32(c,e+8);
            elems[i].slot=mem_r32(c,e+12);
            elems[i].offset=mem_r32(c,e+16);
            elems[i].slot_class=mem_r32(c,e+20);
            elems[i].step_rate=mem_r32(c,e+24); }
        ac4_metal_create_input_layout_elems(nv,elems,n,
            fnv_guest(c,arg(c,1),n*28));
    } else if(method>=20&&method<=23){
        /* Phase 58: device 20=blend 21=depth 22=raster 23=sampler.
         * Was forwarded 21..24 as kinds 0..3: blend never reached
         * Metal, depth parsed as blend, raster as depth, sampler
         * as raster, query as sampler. */
        static const uint32_t sz[]={72,52,40,52}; uint32_t w[18]={0};
        if(gok(c,d,sz[method-20])) memcpy(w,c->mem+d,sz[method-20]);
        ac4_metal_create_state(nv,method-20,w,sz[method-20]/4);
    }
}
static void metal_forward_ctx(Cpu*c,int iface,int method,Obj*o){
    if(!metal_on()) return;
    uint32_t self=arg(c,0);
    if(method==2&&o&&o->ref==0){ ac4_metal_release(self); return; }
    if(iface==AC4_IF_SWAPCHAIN&&method==13){ /* ResizeBuffers:
        * dispatch already resolved 0 dims + stored count/format/
        * flags into the desc; forward the truthful desc. */
        if(o) ac4_metal_swapchain_resize2(self,o->desc[0],o->desc[1],
                o->desc[4],o->desc[10],o->desc[14]);
        else ac4_metal_swapchain_resize(self,arg(c,2),arg(c,3));
        return; }
    if(iface!=AC4_IF_CONTEXT) return;
    Ac4MetalHandle hs[32]={0}; uint32_t n; /* phase59: log-safe */
    switch(method){
    case 7: case 16: case 22: case 62: case 66: case 71: { /* SetCB */
        int stg=method==7?0:method==16?2:method==22?1:method==62?3:method==66?4:5;
        n=arg(c,2); metal_handles(c,arg(c,3),n,hs);
        ac4_metal_ctx_set_cbuffers(self,stg,arg(c,1),hs,n); } break;
    case 8: case 25: case 31: case 59: case 63: case 67: { /* SetSRV */
        int stg=method==25?0:method==8?2:method==31?1:method==59?3:method==63?4:5;
        n=arg(c,2); metal_handles(c,arg(c,3),n,hs);
        ac4_metal_ctx_set_srvs(self,stg,arg(c,1),hs,n); } break;
    case 10: case 26: case 32: case 61: case 65: case 70: { /* SetSampler */
        int stg=method==26?0:method==10?2:method==32?1:method==61?3:method==65?4:5;
        n=arg(c,2); metal_handles(c,arg(c,3),n,hs);
        ac4_metal_ctx_set_samplers(self,stg,arg(c,1),hs,n); } break;
    case 9: ac4_metal_ctx_set_shader(self,2,arg(c,1)); break;
    case 11: ac4_metal_ctx_set_shader(self,0,arg(c,1)); break;
    case 23: ac4_metal_ctx_set_shader(self,1,arg(c,1)); break;
    case 60: ac4_metal_ctx_set_shader(self,3,arg(c,1)); break;
    case 64: ac4_metal_ctx_set_shader(self,4,arg(c,1)); break;
    case 69: ac4_metal_ctx_set_shader(self,5,arg(c,1)); break;
    case 12: ac4_metal_ctx_draw_indexed(self,arg(c,1),arg(c,2),
             (int32_t)arg(c,3)); break;
    case 13: ac4_metal_ctx_draw(self,arg(c,1),arg(c,2)); break;
    case 14: { uint32_t pitch=0;
        ac4_metal_map(self,arg(c,1),arg(c,2),arg(c,3),arg(c,4),&pitch);
        /* Phase 58: guest reads/writes through its own map_va, not
         * the Metal host pointer (discarded before). For READ maps
         * (type 1/3) pull Metal contents into guest memory. */
        Obj*r=find_obj(arg(c,1));
        if(r&&r->map_va&&(arg(c,3)==1||arg(c,3)==3)){
            uint32_t bytes=map_geom(r,arg(c,2),&pitch);
            if(bytes>(64u<<20))bytes=64u<<20;
            if(gok(c,r->map_va,bytes))
                ac4_metal_readback_data(arg(c,1),arg(c,2),
                    c->mem+r->map_va,bytes,&pitch);
        } } break;
    case 15: { /* Unmap: hand guest-written bytes to Metal.
                   Phase 60: span/pitch are the ones Map returned
                   (tight format row), so strided guest writes
                   upload with the same pitch they were written. */
        Obj*r=find_obj(arg(c,1));
        if(r&&r->map_va){
            uint32_t pitch=0;
            uint32_t bytes=map_geom(r,arg(c,2),&pitch);
            if(r->map_pitch) pitch=r->map_pitch;
            if(bytes>(64u<<20))bytes=64u<<20;
            if(bytes&&gok(c,r->map_va,bytes)){
                ac4_metal_unmap_data(self,arg(c,1),arg(c,2),
                    c->mem+r->map_va,bytes,pitch);
                break;
            }
        }
        ac4_metal_unmap(self,arg(c,1),arg(c,2)); } break;
    case 17: ac4_metal_ctx_set_input_layout(self,arg(c,1)); break;
    case 18: { uint32_t strides[32]={0},offs[32]={0}; n=arg(c,2);
        metal_handles(c,arg(c,3),n,hs);
        for(uint32_t i=0;i<n&&i<32;i++){
            strides[i]=gok(c,arg(c,4),4ull*i+4) /* phase153 */?mem_r32(c,arg(c,4)+4*i):0;
            offs[i]=gok(c,arg(c,5),4ull*i+4) /* phase153 */?mem_r32(c,arg(c,5)+4*i):0; }
        ac4_metal_ctx_set_vertex_buffers(self,arg(c,1),hs,strides,offs,n);
        } break;
    case 19: ac4_metal_ctx_set_index_buffer(self,arg(c,1),arg(c,2),
             arg(c,3)); break;
    case 20: ac4_metal_ctx_draw_indexed_instanced(self,arg(c,1),arg(c,2),
             arg(c,3),(int32_t)arg(c,4),arg(c,5)); break;
    case 21: ac4_metal_ctx_draw_instanced(self,arg(c,1),arg(c,2),
             arg(c,3),arg(c,4)); break;
    case 24: ac4_metal_ctx_set_topology(self,arg(c,1)); break;
    case 33: n=arg(c,1); metal_handles(c,arg(c,2),n,hs);
        { static unsigned om59_n; unsigned k=++om59_n;
          if(k<=8||k%1000==0) fprintf(stderr,
            "[d3d] OMSetRenderTargets #%u n=%u rtv=%x %x %x %x %x %x %x %x dsv=%x\n",
            k,n,hs[0],n>1?hs[1]:0,n>2?hs[2]:0,n>3?hs[3]:0,
            n>4?hs[4]:0,n>5?hs[5]:0,n>6?hs[6]:0,n>7?hs[7]:0,arg(c,3)); }
        ac4_metal_ctx_set_render_targets(self,hs,n,arg(c,3)); break;
    case 34: { /* OMSetRenderTargetsAndUnorderedAccessViews */
        Ac4MetalHandle uhs[32]; uint32_t nu=arg(c,5);
        if(nu==0xffffffffu)nu=0; /* KEEP_UNORDERED_ACCESS_VIEWS */
        n=arg(c,1);
        if(n!=0xffffffffu) metal_handles(c,arg(c,2),n,hs);
        metal_handles(c,arg(c,6),nu,uhs);
        ac4_metal_ctx_set_render_targets_uavs(self,hs,n,arg(c,3),
            arg(c,4),uhs,nu); } break;
    case 35: { float f[4]={0,0,0,0}; if(gok(c,arg(c,2),16))
            memcpy(f,c->mem+arg(c,2),16);
        ac4_metal_ctx_set_blend(self,arg(c,1),f,arg(c,3)); } break;
    case 36: ac4_metal_ctx_set_depth_state(self,arg(c,1),arg(c,2)); break;
    case 41: ac4_metal_ctx_dispatch(self,arg(c,1),arg(c,2),arg(c,3)); break;
    case 43: ac4_metal_ctx_set_rasterizer(self,arg(c,1)); break;
    case 44: ac4_metal_ctx_set_viewports(self,
        gok(c,arg(c,2),ac4_metal_span_bytes(arg(c,1),24))?(float*)(c->mem+arg(c,2)):NULL,arg(c,1)); /* phase139 */
        break;
    case 45: ac4_metal_ctx_set_scissors(self,
        gok(c,arg(c,2),ac4_metal_span_bytes(arg(c,1),16))?(int32_t*)(c->mem+arg(c,2)):NULL,arg(c,1)); /* phase139 */
        break;
    case 46: { /* CopySubresourceRegion: host census x26458, was
                  never forwarded -- final copy into backbuffer
                  simply did not happen. */
        uint32_t box[6]={0,0,0,0,0,0}; const uint32_t*bp=NULL;
        if(arg(c,8)&&gok(c,arg(c,8),24)){
            memcpy(box,c->mem+arg(c,8),24); bp=box; }
        ac4_metal_ctx_copy_subresource_region(self,arg(c,1),arg(c,2),
            arg(c,3),arg(c,4),arg(c,5),arg(c,6),arg(c,7),bp);
        } break;
    case 47: ac4_metal_ctx_copy_resource(self,arg(c,1),arg(c,2)); break;
    case 48: { /* UpdateSubresource: arg5 is SrcRowPitch, was passed
                  as byte count. Compute real span from desc. */
        Obj*r=find_obj(arg(c,1)); uint32_t bytes=0;
        if(r&&r->iface==6) bytes=r->desc[0];
        else if(r&&r->iface==7){
            uint32_t mips=r->desc[2]?r->desc[2]:1;
            uint32_t mip=arg(c,2)%mips;
            uint32_t mw=r->desc[0]>>mip?r->desc[0]>>mip:1;
            uint32_t mh=r->desc[1]>>mip?r->desc[1]>>mip:1;
            uint32_t row=0,rows=0;
            if(tex_mip_geom(r->desc[4],mw,mh,&row,&rows)){
                uint32_t pitch=arg(c,5)>=row?arg(c,5):row;
                bytes=pitch*(rows-1)+row; }
        } else if(r&&(r->iface==8||r->iface==9))
            bytes=arg(c,5)?arg(c,5)*64:65536;
        if(bytes>(64u<<20))bytes=64u<<20;
        ac4_metal_ctx_update_subresource(self,arg(c,1),arg(c,2),
            bytes&&gok(c,arg(c,4),bytes)?c->mem+arg(c,4):NULL,
            bytes,arg(c,5));
        } break;
    case 51: case 52: { /* ClearUAV Uint/Float */
        uint32_t v[4]={0,0,0,0};
        if(gok(c,arg(c,2),16)) memcpy(v,c->mem+arg(c,2),16);
        ac4_metal_ctx_clear_uav(self,arg(c,1),v,method==52);
        } break;
    case 50: { float col[4]={0,0,0,0}; if(gok(c,arg(c,2),16))
            memcpy(col,c->mem+arg(c,2),16);
        ac4_metal_ctx_clear_rtv(self,arg(c,1),col); } break;
    case 53: { float dep; uint32_t bits=arg(c,3); memcpy(&dep,&bits,4);
        ac4_metal_ctx_clear_dsv(self,arg(c,1),arg(c,2),dep,arg(c,4)); } break;
    case 54: ac4_metal_ctx_generate_mips(self,arg(c,1)); break;
    /* Round16: never-forwarded scene/LOD surface. MinLOD
     * stored truthfully (Obj + backend); indirect/SO/
     * predication/copy-structure counted as exposure --
     * encoding them guessed would break guarded draws. */
    case 30: ac4_metal_ctx_note_unforwarded(self,
        AC4_UNFWD_SET_PREDICATION); break;
    case 37: ac4_metal_ctx_note_unforwarded(self,
        AC4_UNFWD_SO_TARGETS); break;
    case 38: ac4_metal_ctx_note_unforwarded(self,
        AC4_UNFWD_DRAW_AUTO); break;
    case 39: case 40: ac4_metal_ctx_note_unforwarded(self,
        AC4_UNFWD_DRAW_INDIRECT); break;
    case 42: ac4_metal_ctx_note_unforwarded(self,
        AC4_UNFWD_DISPATCH_INDIRECT); break;
    case 49: ac4_metal_ctx_note_unforwarded(self,
        AC4_UNFWD_COPY_STRUCTURE_COUNT); break;
    case 55: { float f; uint32_t bits=arg(c,2);
        memcpy(&f,&bits,4);
        Obj*r=find_obj(arg(c,1)); if(r) r->min_lod=f;
        ac4_metal_ctx_set_resource_min_lod(self,arg(c,1),f);
        } break;
    case 56: (void)ac4_metal_ctx_get_resource_min_lod(self,
        arg(c,1)); break; /* counter; value in dispatch */
    case 57: ac4_metal_ctx_resolve_subresource(self,arg(c,1),arg(c,2),
        arg(c,3),arg(c,4),arg(c,5)); break;
    case 58: ac4_metal_ctx_execute_command_list_restore(self,arg(c,1),
        arg(c,2)?1:0); break;
    case 68: n=arg(c,2); metal_handles(c,arg(c,3),n,hs);
        ac4_metal_ctx_set_uavs(self,arg(c,1),hs,n);
        /* Round17: arg4 = UINT initial counts (-1 = keep);
         * was dropped. Append/consume census 0, so exposure
         * count only. */
        { uint32_t ic=arg(c,4),nonneg=0;
          if(ic) for(uint32_t i=0;i<n&&i<64;i++)
              if(gok(c,ic,i*4+4)&&mem_r32(c,ic+i*4)!=0xffffffffu)
                  nonneg++;
          if(nonneg) ac4_metal_ctx_note_uav_init_counts(self,nonneg); }
        break;
    case 110: ac4_metal_ctx_clear_state(self); break;
    case 111: ac4_metal_ctx_flush(self); break;
    case 114: /* FinishCommandList(BOOL, ID3D11CommandList**):
                 list is arg2 out-ptr. Was read from arg1 (the BOOL),
                 so every list stored under handle 0 and Execute
                 never found it. */
        ac4_metal_ctx_finish_command_list(self,
            gok(c,arg(c,2),4)?mem_r32(c,arg(c,2)):0); break;
    default: break;
    }
}

/* Phase 29 texcorr: BC texture create initial-data correlation logging
 * (AC4_TRACE_TEXCORR, off default). Tight-payload FNV over mip rows so
 * tools/texture_correlate.py can match payload bytes inside forge
 * entries. Diagnostic only; guest semantics unchanged. */
static void texcorr_log_create(Cpu*c){
    if(!ac4_texcorr_on()||!arg(c,2)||!gok(c,arg(c,1),44)) return;
    uint32_t d=arg(c,1),init=arg(c,2);
    uint32_t w=mem_r32(c,d),h=mem_r32(c,d+4),mips=mem_r32(c,d+8);
    uint32_t array=mem_r32(c,d+12),fmt=mem_r32(c,d+16),usage=mem_r32(c,d+28);
    uint32_t block=(fmt==71||fmt==72||fmt==80||fmt==81)?8:
        (fmt==74||fmt==75||fmt==77||fmt==78||fmt==83||fmt==84||
         fmt==95||fmt==96||fmt==98||fmt==99)?16:0; /* BC block bytes */
    uint32_t mips_eff=mips?mips:1; if(mips_eff>16)mips_eff=16;
    uint32_t arr=array?array:1; if(arr>6)arr=6;
    uint64_t fnv=1469598103934665603ull; uint32_t payload=0; int pitch_bad=0;
    unsigned long long seq=ac4_texcorr_seq();
    /* Phase 30 per-subresource records: mip0 FNV/head pins whether the
     * forge payload is mip-split (mip0 contiguous) vs interleaved. */
    struct { uint32_t sub,mip,slice,sys,pitch,row,rows,payload;
             uint64_t fnv; char head[33]; } subs_rec[64]; int nrec=0;
    uint32_t sub0=0,sub0_pitch=0,sub0_slice=0;
    for(uint32_t a=0;a<arr;a++) for(uint32_t m=0;m<mips_eff;m++){
        uint32_t sub=a*mips_eff+m; if(sub>=64) break;
        uint32_t sp=init+sub*12; if(!gok(c,sp,12)) continue;
        uint32_t sys=mem_r32(c,sp),pitch=mem_r32(c,sp+4),slice=mem_r32(c,sp+8);
        if(sub==0){sub0=sys;sub0_pitch=pitch;sub0_slice=slice;}
        if(!block||!sys) continue;
        uint32_t mw=w>>m? w>>m:1, mh=h>>m? h>>m:1;
        uint32_t row=((mw+3)/4)*block, rows=(mh+3)/4;
        if(pitch<row){pitch_bad=1; continue;}
        payload+=row*rows;
        uint64_t sfnv=1469598103934665603ull;
        for(uint32_t r=0;r<rows;r++){
            uint32_t va=sys+r*pitch; if(!gok(c,va,row)) break;
            for(uint32_t i=0;i<row;i++){fnv^=c->mem[va+i];
                fnv*=1099511628211ull; sfnv^=c->mem[va+i];
                sfnv*=1099511628211ull;} }
        if(nrec<64){ subs_rec[nrec].sub=sub; subs_rec[nrec].mip=m;
            subs_rec[nrec].slice=a; subs_rec[nrec].sys=sys;
            subs_rec[nrec].pitch=pitch; subs_rec[nrec].row=row;
            subs_rec[nrec].rows=rows; subs_rec[nrec].payload=row*rows;
            subs_rec[nrec].fnv=sfnv; subs_rec[nrec].head[0]=0;
            if(gok(c,sys,16)) for(int i=0;i<16;i++)
                snprintf(subs_rec[nrec].head+i*2,3,"%02x",c->mem[sys+i]);
            nrec++; }
    }
    char head[33]; int hn=0;
    if(sub0&&gok(c,sub0,16)){ hn=16;
        for(int i=0;i<16;i++) snprintf(head+i*2,3,"%02x",c->mem[sub0+i]); }
    head[hn*2]=0;
    fprintf(stderr,"[texcorr] create seq=%llu tid=%u ret=0x%x %ux%u "
        "mips=%u array=%u fmt=%u usage=%u init=0x%x sub0_sysmem=0x%x "
        "sub0_pitch=%u sub0_slice=%u payload=%u fnv=%016llx head=%s "
        "pitch_bad=%d\n",
        seq,ac4_teb_r32(c,0x24),mem_r32(c,c->esp),w,h,mips,
        array,fmt,usage,init,sub0,sub0_pitch,sub0_slice,payload,
        (unsigned long long)(block?fnv:0),head,pitch_bad);
    for(int i=0;i<nrec;i++)
        fprintf(stderr,"[texcorr] sub seq=%llu sub=%u mip=%u slice=%u "
            "sysmem=0x%x pitch=%u row=%u rows=%u payload=%u fnv=%016llx "
            "head=%s\n",seq,subs_rec[i].sub,subs_rec[i].mip,
            subs_rec[i].slice,subs_rec[i].sys,subs_rec[i].pitch,
            subs_rec[i].row,subs_rec[i].rows,subs_rec[i].payload,
            (unsigned long long)subs_rec[i].fnv,subs_rec[i].head);
}

/* Phase 45 host pixels/readback capture (AC4_PIX45=1, default OFF =
 * exact prior semantics; only a cached-env branch per dispatch).
 * Why: menu/page identity (Start DI21 / submenu+deep DI23 / Back
 * DI22) cannot be named from census; no framebuffer exists host-side
 * (portable metal backend counts, texture payloads counted not
 * copied, CB/SRV/VB/IB/viewport/clear bindings are count-only
 * SETTERs there). But at dispatch time ALL inputs are reachable:
 * Create init data (VB/IB/CB/texture mip chain), Map backing
 * (persistent guest heap per resource, map_va), UpdateSubresource
 * src (census: zero calls -- all data is Create-init + Map),
 * descs, shader DXBC (dumped by fnv; MSL in build/data/msl),
 * layout elements, state descs, bindings, viewport/scissor/clear.
 * This capture tracks per-context state (immediate + deferred;
 * census 5 deferred, Finish/Execute ~4/frame in scene) and resource
 * payloads (budgeted copies, oldest-evicted), arms on a Present
 * whose frame DrawIndexed count matches AC4_PIX45_DI, then snapshots
 * the NEXT frame per draw (VB/IB/CB bytes at draw time, bindings,
 * RTV/DSV/viewport/blend/depth/raster, clears/copies/dispatch/
 * execute markers) and dumps frame.txt + blobs + bound texture
 * mip0 payloads under AC4_PIX45_DIR for offline CPU rasterization
 * (tools/pix45_raster.py). RT contents are NOT captured (they are
 * rendered by the rasterizer pass-by-pass; CS/Dispatch effects and
 * CopySubresourceRegion into sampled textures are recorded as
 * markers, not pixel-applied in C). Logging/capture only: guest
 * semantics, census and return values unchanged on or off. Dump
 * file IO runs under d3d_lock (other guest threads stall for the
 * dump of one small menu frame; accepted, capture-only). */
#ifdef AC4_IOS_SHIM
int vsnprintf(char*,size_t,const char*,va_list); /* shim stdio gap */
#endif
static int pix45_on=-1;
static int pix45_enabled(void){ if(pix45_on<0){
    const char*e=getenv("AC4_PIX45");
    pix45_on=(e&&e[0]&&e[0]!='0')?1:0; } return pix45_on; }
static int pix45_dbg=-1;
static int pix45_debug(void){ if(pix45_dbg<0){
    const char*e=getenv("AC4_PIX45_DEBUG");
    pix45_dbg=(e&&e[0]&&e[0]!='0')?1:0; } return pix45_dbg; }
static unsigned pix45_env_u(const char*n,unsigned dflt){
    const char*e=getenv(n); return e?(unsigned)atoi(e):dflt; }
typedef struct PixRes { uint32_t va; int iface; uint32_t desc[20];
    uint32_t resource,fnv,bytes,map_va; int layout_n;
    char (*layout)[96]; uint8_t*store; uint32_t store_len;
    int store_kind; /*1 buffer init, 2 texture mip0*/
    uint32_t tex_row,tex_rows; unsigned seq; int evicted;
    struct PixRes*next; } PixRes;
#define PIX45_HASH 16384
static PixRes*pix45_res[PIX45_HASH];
static unsigned pix45_seq;
static uint64_t pix45_tex_store_bytes,pix45_buf_store_bytes;
static PixRes*pix45_fifo_tex[65536],*pix45_fifo_buf[65536];
static unsigned pix45_fifo_tex_n,pix45_fifo_buf_n;
static PixRes*pix45_find(uint32_t va){ if(!va) return NULL;
    for(PixRes*r=pix45_res[(va*2654435761u)>>(32-14)];r;r=r->next)
        if(r->va==va) return r; return NULL; }
static void pix45_free_res(PixRes*r,int leak_store){
    if(!leak_store){ free(r->store); free(r->layout); }
    if(r->store){ if(r->store_kind==2)
            pix45_tex_store_bytes-=r->store_len;
        else if(r->store_kind==1)
            pix45_buf_store_bytes-=r->store_len; }
    free(r); }
static PixRes*pix45_new(uint32_t va,int iface){
    if(!va) return NULL;
    unsigned h=(va*2654435761u)>>(32-14);
    PixRes**pp=&pix45_res[h];
    while(*pp){ if((*pp)->va==va){ PixRes*old=*pp; *pp=old->next;
            pix45_free_res(old,0); break; } pp=&(*pp)->next; }
    PixRes*r=(PixRes*)calloc(1,sizeof*r); if(!r) return NULL;
    r->va=va; r->iface=iface; r->seq=++pix45_seq;
    r->next=pix45_res[h]; pix45_res[h]=r; return r; }
static void pix45_evict(int kind,uint64_t budget){
    PixRes**fifo=kind==2?pix45_fifo_tex:pix45_fifo_buf;
    unsigned n=kind==2?pix45_fifo_tex_n:pix45_fifo_buf_n;
    uint64_t*tot=kind==2?&pix45_tex_store_bytes:&pix45_buf_store_bytes;
    for(unsigned i=0;i<n&&*tot>budget;i++){ PixRes*r=fifo[i];
        /* protect small UI assets (font atlas A8 512KB, icons):
         * scene texture churn must not evict menu identity data */
        if(r&&kind==2&&r->store_len<=(1u<<20)) continue;
        if(r&&r->store&&r->store_kind==kind&&pix45_find(r->va)==r){
            *tot-=r->store_len; free(r->store); r->store=NULL;
            r->store_len=0; r->evicted=1; fifo[i]=NULL; } } }
static void pix45_store(PixRes*r,const uint8_t*data,uint32_t len,int kind){
    if(!r||!data||!len) return;
    r->store=(uint8_t*)malloc(len); if(!r->store){ r->evicted=1; return; }
    memcpy(r->store,data,len); r->store_len=len; r->store_kind=kind;
    if(kind==2){ pix45_tex_store_bytes+=len;
        if(pix45_fifo_tex_n<65536)
            pix45_fifo_tex[pix45_fifo_tex_n++]=r;
        pix45_evict(2,(uint64_t)pix45_env_u("AC4_PIX45_TEXMB",256)<<20);
    } else { pix45_buf_store_bytes+=len;
        if(pix45_fifo_buf_n<65536)
            pix45_fifo_buf[pix45_fifo_buf_n++]=r;
        pix45_evict(1,(uint64_t)pix45_env_u("AC4_PIX45_BUFMB",128)<<20); } }
typedef struct { uint32_t va; uint32_t sh[6],cb[6][14],srv[6][32],
    samp[6][16],uav[8],layout,vb[16],vb_stride[16],vb_off[16];
    uint32_t ib,ib_fmt,ib_off,topo,rtv[8],dsv,blend,depth,raster;
    int nrtv,nvp,nsc; float blend_factor[4],vp[8][6];
    uint32_t blend_mask,stencil_ref; int32_t sc[8][4]; } PixCtx;
static PixCtx pix45_ctxs[16];
static PixCtx*pix45_ctx(uint32_t va){
    for(int i=0;i<16;i++) if(pix45_ctxs[i].va==va) return &pix45_ctxs[i];
    for(int i=0;i<16;i++) if(!pix45_ctxs[i].va){
        memset(&pix45_ctxs[i],0,sizeof(PixCtx));
        pix45_ctxs[i].va=va; pix45_ctxs[i].topo=4;
        pix45_ctxs[i].blend_mask=0xffffffffu; return &pix45_ctxs[i]; }
    return &pix45_ctxs[0]; }
/* frame stats (always, pix on) + armed-frame capture buffers */
static unsigned pix45_present_no,pix45_captures,pix45_last_capture;
static int pix45_armed;
static struct { unsigned di,draw,clear_rtv,clear_dsv,dispatch,
    execute,finish,copy,copy_sub,map; unsigned long long idx,verts; }
    pix45_fs;
static char*pix45_cmds; static size_t pix45_cmds_len,pix45_cmds_cap;
static void pix45_cmd(const char*fmt,...){
    char buf[8192]; va_list ap; va_start(ap,fmt);
    int n=vsnprintf(buf,sizeof buf,fmt,ap); va_end(ap);
    if(n<0) return; if(n>=(int)sizeof buf) n=sizeof buf-1;
    if(pix45_cmds_len+n+1>pix45_cmds_cap){
        size_t nc=(pix45_cmds_len+n+1)*2+65536;
        char*nb=(char*)realloc(pix45_cmds,nc); if(!nb) return;
        pix45_cmds=nb; pix45_cmds_cap=nc; }
    memcpy(pix45_cmds+pix45_cmds_len,buf,n);
    pix45_cmds_len+=n; pix45_cmds[pix45_cmds_len]=0; }
typedef struct { uint8_t*data; uint32_t len,fnv; } PixBlob;
static PixBlob pix45_blobs[4096]; static int pix45_nblobs;
static uint64_t pix45_blob_bytes;
static int pix45_blob(const uint8_t*data,uint32_t len,int dedupe){
    if(!data||!len||pix45_nblobs>=4096) return -1;
    if(pix45_blob_bytes+len>(64ull<<20)) return -1;
    uint32_t h=2166136261u;
    for(uint32_t i=0;i<len;i++){ h^=data[i]; h*=16777619u; }
    if(dedupe) for(int i=0;i<pix45_nblobs;i++)
        if(pix45_blobs[i].len==len&&pix45_blobs[i].fnv==h&&
           !memcmp(pix45_blobs[i].data,data,len)) return i;
    uint8_t*d=(uint8_t*)malloc(len); if(!d) return -1;
    memcpy(d,data,len);
    pix45_blobs[pix45_nblobs].data=d;
    pix45_blobs[pix45_nblobs].len=len;
    pix45_blobs[pix45_nblobs].fnv=h;
    pix45_blob_bytes+=len; return pix45_nblobs++; }
typedef struct { uint32_t va; int iface,known; uint32_t desc[20];
    uint32_t resource,fnv,bytes,map_va; int layout_n;
    char (*layout)[96]; uint8_t*store; uint32_t store_len;
    int store_kind,evicted; uint32_t tex_row,tex_rows; } PixFrameRes;
static PixFrameRes pix45_fres[1024]; static int pix45_nfres;
static void pix45_ref(uint32_t va){
    if(!va||pix45_nfres>=1024) return;
    for(int i=0;i<pix45_nfres;i++) if(pix45_fres[i].va==va) return;
    PixFrameRes*f=&pix45_fres[pix45_nfres++];
    memset(f,0,sizeof*f); f->va=va; f->iface=-1;
    PixRes*r=pix45_find(va); if(!r) return;
    f->known=1; f->iface=r->iface; memcpy(f->desc,r->desc,80);
    f->resource=r->resource; f->fnv=r->fnv; f->bytes=r->bytes;
    f->map_va=r->map_va; f->layout_n=r->layout_n; f->layout=r->layout;
    f->store=r->store; f->store_len=r->store_len;
    f->store_kind=r->store_kind; f->evicted=r->evicted;
    f->tex_row=r->tex_row; f->tex_rows=r->tex_rows;
    if(r->resource) pix45_ref(r->resource); }
static const uint8_t*pix45_buf_data(Cpu*c,uint32_t va,uint32_t*len){
    PixRes*r=pix45_find(va); *len=0; if(!r) return NULL;
    if(r->map_va&&gok(c,r->map_va,1)){ *len=r->desc[0];
        if(*len>(64u<<20))*len=64u<<20;
        if(!gok(c,r->map_va,*len)) *len=0;
        else return c->mem+r->map_va; }
    if(r->store&&r->store_kind==1){ *len=r->store_len; return r->store; }
    return NULL; }
static void pix45_mkdir_p(char*path){
    for(char*q=path+1;*q;q++) if(*q=='/'){ *q=0; mkdir(path,0777);
        *q='/'; } mkdir(path,0777); }
static void pix45_dump(Cpu*c,unsigned present){
    const char*dir=getenv("AC4_PIX45_DIR");
    if(!dir||!dir[0]) dir="build/boot/phase45_pixels/cap";
    char dbuf[512],path[768];
    snprintf(dbuf,sizeof dbuf,"%s/frame_%u_di%u",dir,present,pix45_fs.di);
    pix45_mkdir_p(dbuf);
    snprintf(path,sizeof path,"%s/frame.txt",dbuf);
    FILE*f=fopen(path,"w"); if(!f){
        fprintf(stderr,"[pix45] dump FAILED %s errno=%d\n",path,errno);
        return; }
    fprintf(f,"frame present=%u di=%u draw=%u idx=%llu verts=%llu "
        "clear_rtv=%u clear_dsv=%u dispatch=%u execute=%u finish=%u "
        "copy=%u copy_sub=%u map=%u blobs=%d blob_bytes=%llu "
        "tex_store_mb=%llu buf_store_mb=%llu\n",present,pix45_fs.di,
        pix45_fs.draw,pix45_fs.idx,pix45_fs.verts,pix45_fs.clear_rtv,
        pix45_fs.clear_dsv,pix45_fs.dispatch,pix45_fs.execute,
        pix45_fs.finish,pix45_fs.copy,pix45_fs.copy_sub,pix45_fs.map,
        pix45_nblobs,(unsigned long long)pix45_blob_bytes,
        (unsigned long long)(pix45_tex_store_bytes>>20),
        (unsigned long long)(pix45_buf_store_bytes>>20));
    for(int i=0;i<pix45_nblobs;i++){
        fprintf(f,"blob id=%d len=%u fnv=%08x file=blob_%d.bin\n",
            i,pix45_blobs[i].len,pix45_blobs[i].fnv,i);
        char bp[768]; snprintf(bp,sizeof bp,"%s/blob_%d.bin",dbuf,i);
        FILE*bf=fopen(bp,"wb");
        if(bf){ fwrite(pix45_blobs[i].data,1,pix45_blobs[i].len,bf);
            fclose(bf); } }
    for(int i=0;i<pix45_nfres;i++){ PixFrameRes*r=&pix45_fres[i];
        fprintf(f,"res va=%x iface=%d known=%d resource=%x fnv=%08x "
            "bytes=%u map_va=%x store_kind=%d store_len=%u evicted=%d "
            "tex_row=%u tex_rows=%u desc=",r->va,r->iface,r->known,
            r->resource,r->fnv,r->bytes,r->map_va,r->store_kind,
            r->store_len,r->evicted,r->tex_row,r->tex_rows);
        for(int k=0;k<20;k++) fprintf(f,"%s%u",k?",":"",r->desc[k]);
        fprintf(f,"\n");
        for(int k=0;k<r->layout_n&&r->layout;k++)
            fprintf(f,"layout va=%x elem=%d %s\n",r->va,k,r->layout[k]);
        if(r->iface==7&&r->known){ /* texture2d payload */
            const uint8_t*d=NULL; uint32_t len=0; const char*src="none";
            if(r->store&&r->store_kind==2){ d=r->store;
                len=r->store_len; src="init_mip0"; }
            else if(r->map_va&&r->desc[0]&&r->desc[1]&&
                    (uint64_t)r->desc[0]*r->desc[1]*4<=(64ull<<20)&&
                    gok(c,r->map_va,r->desc[0]*r->desc[1]*4)){
                d=c->mem+r->map_va; len=r->desc[0]*r->desc[1]*4;
                src="map_backing_w4"; }
            fprintf(f,"tex va=%x src=%s len=%u file=%s\n",r->va,src,len,
                len?"tex.bin":"none");
            if(d&&len){ char tp[768];
                snprintf(tp,sizeof tp,"%s/tex_%x.bin",dbuf,r->va);
                FILE*tf=fopen(tp,"wb");
                if(tf){ fwrite(d,1,len,tf); fclose(tf); } } } }
    if(pix45_cmds) fwrite(pix45_cmds,1,pix45_cmds_len,f);
    fclose(f);
    fprintf(stderr,"[pix45] CAPTURE present=%u di=%u draw=%u idx=%llu "
        "blobs=%d blob_bytes=%llu fres=%d dir=%s\n",present,
        pix45_fs.di,pix45_fs.draw,pix45_fs.idx,pix45_nblobs,
        (unsigned long long)pix45_blob_bytes,pix45_nfres,dbuf); }
static void pix45_frame_reset(void){
    memset(&pix45_fs,0,sizeof pix45_fs);
    pix45_cmds_len=0; if(pix45_cmds)pix45_cmds[0]=0;
    for(int i=0;i<pix45_nblobs;i++) free(pix45_blobs[i].data);
    pix45_nblobs=0; pix45_blob_bytes=0; pix45_nfres=0; }
static int pix45_di_target(unsigned di){
    const char*e=getenv("AC4_PIX45_DI"); if(!e||!e[0]) e="21,22,23,46";
    char buf[128]; snprintf(buf,sizeof buf,"%s",e);
    for(char*t=strtok(buf,",");t;t=strtok(NULL,","))
        if((unsigned)atoi(t)==di) return 1;
    return 0; }
static void pix45_snapshot_draw(Cpu*c,PixCtx*x,int kind,
        uint32_t count,uint32_t start,int32_t base,uint32_t instances){
    /* kind 0 DrawIndexed 1 Draw 2 DrawIndexedInstanced 3 DrawInstanced */
    static const char*kn[]={"draw_indexed","draw",
        "draw_indexed_instanced","draw_instanced"};
    uint32_t need_verts=0; int ib_blob=-1;
    if(kind==0||kind==2){
        uint32_t ilen=0; const uint8_t*id=pix45_buf_data(c,x->ib,&ilen);
        uint32_t isz=x->ib_fmt==42?4:2;
        if(id){ uint32_t off=x->ib_off+start*isz, bytes=count*isz;
            if(off<ilen){ if(bytes>ilen-off)bytes=ilen-off;
                ib_blob=pix45_blob(id+off,bytes,0);
                uint32_t mx=0;
                for(uint32_t i=0;i+isz<=bytes;i+=isz){
                    uint32_t v=isz==4?*(const uint32_t*)(id+off+i)
                        :*(const uint16_t*)(id+off+i);
                    if(v!=0xffffffffu&&v!=0xffffu&&v>mx)mx=v; }
                need_verts=mx+1+(base>0?(uint32_t)base:0); } } }
    else need_verts=start+count;
    pix45_ref(x->layout); pix45_ref(x->ib);
    for(int s=0;s<6;s++) pix45_ref(x->sh[s]);
    pix45_ref(x->blend); pix45_ref(x->depth); pix45_ref(x->raster);
    pix45_ref(x->dsv);
    for(int i=0;i<x->nrtv;i++) pix45_ref(x->rtv[i]);
    pix45_cmd("cmd type=%s ctx=%x count=%u start=%u base=%d "
        "instances=%u topo=%u layout=%x vs=%x ps=%x gs=%x hs=%x ds=%x "
        "cs=%x blend=%x blend_factor=%.6g,%.6g,%.6g,%.6g "
        "blend_mask=%x depth=%x stencil_ref=%u raster=%x ib=%x "
        "ib_fmt=%u ib_off=%u ib_blob=%d need_verts=%u nrtv=%d dsv=%x",
        kn[kind],x->va,count,start,base,instances,x->topo,x->layout,
        x->sh[0],x->sh[2],x->sh[1],x->sh[3],x->sh[4],x->sh[5],
        x->blend,x->blend_factor[0],x->blend_factor[1],
        x->blend_factor[2],x->blend_factor[3],x->blend_mask,
        x->depth,x->stencil_ref,x->raster,x->ib,x->ib_fmt,x->ib_off,
        ib_blob,need_verts,x->nrtv,x->dsv);
    for(int i=0;i<x->nrtv;i++)
        pix45_cmd(" rtv%d=%x",i,x->rtv[i]);
    for(int i=0;i<x->nvp&&i<8;i++)
        pix45_cmd(" vp%d=%.6g,%.6g,%.6g,%.6g,%.6g,%.6g",i,
            x->vp[i][0],x->vp[i][1],x->vp[i][2],x->vp[i][3],
            x->vp[i][4],x->vp[i][5]);
    for(int i=0;i<x->nsc&&i<8;i++)
        pix45_cmd(" sc%d=%d,%d,%d,%d",i,x->sc[i][0],x->sc[i][1],
            x->sc[i][2],x->sc[i][3]);
    for(int slot=0;slot<16;slot++) if(x->vb[slot]){
        pix45_ref(x->vb[slot]);
        uint32_t vlen=0; const uint8_t*vd=
            pix45_buf_data(c,x->vb[slot],&vlen);
        int vb_blob=-1;
        if(vd&&x->vb_stride[slot]){
            uint64_t want=(uint64_t)x->vb_off[slot]+
                (uint64_t)need_verts*x->vb_stride[slot];
            uint32_t bytes=want>vlen?vlen:(uint32_t)want;
            if(bytes) vb_blob=pix45_blob(vd,bytes,0); }
        pix45_cmd(" vb%d=%x,%u,%u,%d",slot,x->vb[slot],
            x->vb_stride[slot],x->vb_off[slot],vb_blob); }
    static const char*stg[6]={"vs","gs","ps","hs","ds","cs"};
    for(int s=0;s<6;s++) for(int slot=0;slot<14;slot++)
        if(x->cb[s][slot]){ pix45_ref(x->cb[s][slot]);
            uint32_t clen=0; const uint8_t*cd=
                pix45_buf_data(c,x->cb[s][slot],&clen);
            if(clen>65536)clen=65536;
            int cb_blob=cd?pix45_blob(cd,clen,1):-1;
            pix45_cmd(" cb_%s%d=%x,%d",stg[s],slot,x->cb[s][slot],
                cb_blob); }
    for(int s=0;s<6;s++) for(int slot=0;slot<32;slot++)
        if(x->srv[s][slot]){ pix45_ref(x->srv[s][slot]);
            pix45_cmd(" srv_%s%d=%x",stg[s],slot,x->srv[s][slot]); }
    for(int s=0;s<6;s++) for(int slot=0;slot<16;slot++)
        if(x->samp[s][slot]){ pix45_ref(x->samp[s][slot]);
            pix45_cmd(" samp_%s%d=%x",stg[s],slot,x->samp[s][slot]); }
    for(int slot=0;slot<8;slot++) if(x->uav[slot]){
        pix45_ref(x->uav[slot]);
        pix45_cmd(" uav%d=%x",slot,x->uav[slot]); }
    pix45_cmd("\n"); }
static void pix45_pre(Cpu*c,int iface,int method,Obj*o){
    if(iface==AC4_IF_SWAPCHAIN&&method==8){ /* Present: frame ended */
        unsigned present=o?o->aux+1:pix45_present_no+1;
        pix45_present_no=present;
        static unsigned last_log_di=0xffffffffu;
        if(pix45_fs.di!=last_log_di||present%1000==0){
            fprintf(stderr,"[pix45] frame present=%u di=%u draw=%u "
                "idx=%llu clear_rtv=%u dispatch=%u execute=%u "
                "copy=%u copy_sub=%u armed=%d captures=%u\n",present,
                pix45_fs.di,pix45_fs.draw,pix45_fs.idx,
                pix45_fs.clear_rtv,pix45_fs.dispatch,pix45_fs.execute,
                pix45_fs.copy,pix45_fs.copy_sub,pix45_armed,
                pix45_captures);
            last_log_di=pix45_fs.di; }
        if(pix45_armed){ pix45_dump(c,present);
            pix45_armed=0; pix45_captures++;
            pix45_last_capture=present; }
        else if(pix45_captures<pix45_env_u("AC4_PIX45_MAX",8)&&
                present>=pix45_env_u("AC4_PIX45_AFTER",0)&&
                present-pix45_last_capture>=
                    pix45_env_u("AC4_PIX45_GAP",85)&&
                pix45_di_target(pix45_fs.di)){
            pix45_armed=1;
            fprintf(stderr,"[pix45] ARM next frame after present=%u "
                "di=%u captures=%u\n",present,pix45_fs.di,
                pix45_captures); }
        pix45_frame_reset(); return; }
    if(iface!=AC4_IF_CONTEXT) return;
    PixCtx*x=pix45_ctx(arg(c,0));
    switch(method){
    case 7: case 16: case 22: case 62: case 66: case 71: {
        int s=method==7?0:method==22?1:method==16?2:
              method==62?3:method==66?4:5;
        uint32_t start=arg(c,1),n=arg(c,2); if(n>14)n=14;
        for(uint32_t i=0;i<n&&start+i<14;i++)
            x->cb[s][start+i]=gok(c,arg(c,3),4ull*i+4) /* phase153 */?
                mem_r32(c,arg(c,3)+4*i):0; } break;
    case 8: case 25: case 31: case 59: case 63: case 67: {
        int s=method==25?0:method==31?1:method==8?2:
              method==59?3:method==63?4:5;
        uint32_t start=arg(c,1),n=arg(c,2); if(n>32)n=32;
        for(uint32_t i=0;i<n&&start+i<32;i++)
            x->srv[s][start+i]=gok(c,arg(c,3),4ull*i+4) /* phase153 */?
                mem_r32(c,arg(c,3)+4*i):0; } break;
    case 10: case 26: case 32: case 61: case 65: case 70: {
        int s=method==26?0:method==32?1:method==10?2:
              method==61?3:method==65?4:5;
        uint32_t start=arg(c,1),n=arg(c,2); if(n>16)n=16;
        for(uint32_t i=0;i<n&&start+i<16;i++)
            x->samp[s][start+i]=gok(c,arg(c,3),4ull*i+4) /* phase153 */?
                mem_r32(c,arg(c,3)+4*i):0; } break;
    case 68: { uint32_t start=arg(c,1),n=arg(c,2); if(n>8)n=8;
        for(uint32_t i=0;i<n&&start+i<8;i++)
            x->uav[start+i]=gok(c,arg(c,3),4ull*i+4) /* phase153 */?
                mem_r32(c,arg(c,3)+4*i):0; } break;
    case 11: x->sh[0]=arg(c,1); break;
    case 23: x->sh[1]=arg(c,1); break;
    case 9: x->sh[2]=arg(c,1); break;
    case 60: x->sh[3]=arg(c,1); break;
    case 64: x->sh[4]=arg(c,1); break;
    case 69: x->sh[5]=arg(c,1); break;
    case 17: x->layout=arg(c,1); break;
    case 18: { uint32_t start=arg(c,1),n=arg(c,2); if(n>16)n=16;
        for(uint32_t i=0;i<n&&start+i<16;i++){
            x->vb[start+i]=gok(c,arg(c,3),4ull*i+4) /* phase153 */?
                mem_r32(c,arg(c,3)+4*i):0;
            x->vb_stride[start+i]=gok(c,arg(c,4),4ull*i+4) /* phase153 */?
                mem_r32(c,arg(c,4)+4*i):0;
            x->vb_off[start+i]=gok(c,arg(c,5),4ull*i+4) /* phase153 */?
                mem_r32(c,arg(c,5)+4*i):0; } } break;
    case 19: x->ib=arg(c,1); x->ib_fmt=arg(c,2); x->ib_off=arg(c,3);
        break;
    case 24: x->topo=arg(c,1); break;
    case 33: case 34: { uint32_t n=arg(c,1); if(n>8)n=8;
        x->nrtv=(int)n;
        for(int i=0;i<8;i++) x->rtv[i]=(i<(int)n&&
            gok(c,arg(c,2),4ull*i+4) /* phase153 */)?mem_r32(c,arg(c,2)+4*i):0;
        x->dsv=arg(c,3);
        if(method==34){ uint32_t us=arg(c,4),un=arg(c,5);
            if(un>8)un=8;
            for(uint32_t i=0;i<un&&us+i<8;i++)
                x->uav[us+i]=gok(c,arg(c,6),4ull*i+4) /* phase153 */?
                    mem_r32(c,arg(c,6)+4*i):0; } } break;
    case 35: x->blend=arg(c,1);
        if(gok(c,arg(c,2),16)) memcpy(x->blend_factor,
            c->mem+arg(c,2),16);
        x->blend_mask=arg(c,3); break;
    case 36: x->depth=arg(c,1); x->stencil_ref=arg(c,2); break;
    case 43: x->raster=arg(c,1); break;
    case 44: { uint32_t n=arg(c,1); if(n>8)n=8; x->nvp=(int)n;
        for(uint32_t i=0;i<n;i++) if(gok(c,arg(c,2),24ull*i+24) /* phase153 */)
            memcpy(x->vp[i],c->mem+arg(c,2)+24*i,24); } break;
    case 45: { uint32_t n=arg(c,1); if(n>8)n=8; x->nsc=(int)n;
        for(uint32_t i=0;i<n;i++) if(gok(c,arg(c,2),16ull*i+16) /* phase153 */)
            memcpy(x->sc[i],c->mem+arg(c,2)+16*i,16); } break;
    case 110: { uint32_t va=x->va; memset(x,0,sizeof*x);
        x->va=va; x->topo=4; x->blend_mask=0xffffffffu; } break;
    case 12: pix45_fs.di++; pix45_fs.idx+=arg(c,1);
        if(pix45_armed) pix45_snapshot_draw(c,x,0,arg(c,1),arg(c,2),
            (int32_t)arg(c,3),1); break;
    case 13: pix45_fs.draw++; pix45_fs.verts+=arg(c,1);
        if(pix45_armed) pix45_snapshot_draw(c,x,1,arg(c,1),arg(c,2),
            0,1); break;
    case 20: pix45_fs.di++; pix45_fs.idx+=
            (unsigned long long)arg(c,1)*arg(c,2);
        if(pix45_armed) pix45_snapshot_draw(c,x,2,arg(c,1),arg(c,3),
            (int32_t)arg(c,4),arg(c,2)); break;
    case 21: pix45_fs.draw++; pix45_fs.verts+=
            (unsigned long long)arg(c,1)*arg(c,2);
        if(pix45_armed) pix45_snapshot_draw(c,x,3,arg(c,1),arg(c,3),
            0,arg(c,2)); break;
    case 14: pix45_fs.map++; break;
    case 41: pix45_fs.dispatch++;
        if(pix45_armed){ pix45_ref(x->sh[5]);
            pix45_cmd("cmd type=dispatch ctx=%x x=%u y=%u z=%u cs=%x\n",
                x->va,arg(c,1),arg(c,2),arg(c,3),x->sh[5]); } break;
    case 50: pix45_fs.clear_rtv++;
        if(pix45_armed){ float col[4]={0,0,0,0};
            if(gok(c,arg(c,2),16)) memcpy(col,c->mem+arg(c,2),16);
            pix45_ref(arg(c,1));
            pix45_cmd("cmd type=clear_rtv ctx=%x rtv=%x "
                "color=%.6g,%.6g,%.6g,%.6g\n",x->va,arg(c,1),
                col[0],col[1],col[2],col[3]); } break;
    case 53: pix45_fs.clear_dsv++;
        if(pix45_armed){ float dep; uint32_t bits=arg(c,3);
            memcpy(&dep,&bits,4); pix45_ref(arg(c,1));
            pix45_cmd("cmd type=clear_dsv ctx=%x dsv=%x flags=%u "
                "depth=%.6g stencil=%u\n",x->va,arg(c,1),arg(c,2),
                dep,arg(c,4)); } break;
    case 47: pix45_fs.copy++;
        if(pix45_armed){ pix45_ref(arg(c,1)); pix45_ref(arg(c,2));
            pix45_cmd("cmd type=copy ctx=%x dst=%x src=%x\n",
                x->va,arg(c,1),arg(c,2)); } break;
    case 46: pix45_fs.copy_sub++;
        if(pix45_armed){ pix45_ref(arg(c,1)); pix45_ref(arg(c,6));
            uint32_t bx=arg(c,8); int32_t box[6]={0,0,0,0,0,0};
            if(bx&&gok(c,bx,24)) memcpy(box,c->mem+bx,24);
            pix45_cmd("cmd type=copy_sub ctx=%x dst=%x dst_sub=%u "
                "dst_xyz=%u,%u,%u src=%x src_sub=%u "
                "box=%d,%d,%d,%d,%d,%d has_box=%d\n",x->va,arg(c,1),
                arg(c,2),arg(c,3),arg(c,4),arg(c,5),arg(c,6),
                arg(c,7),box[0],box[1],box[2],box[3],box[4],box[5],
                bx?1:0); } break;
    case 58: pix45_fs.execute++;
        if(pix45_armed){ PixRes*lr=pix45_find(arg(c,1));
            pix45_cmd("cmd type=execute ctx=%x list=%x list_ctx=%x "
                "restore=%u\n",x->va,arg(c,1),
                lr?lr->resource:0,arg(c,2)); } break;
    case 114: pix45_fs.finish++;
        if(pix45_armed)
            pix45_cmd("cmd type=finish ctx=%x restore=%u\n",
                x->va,arg(c,1)); break;
    default: break;
    } }
static void pix45_post(Cpu*c,int iface,int method,Obj*o){
    (void)o;
    if(pix45_debug()) fprintf(stderr,
        "[pix45dbg] inpost iface=%d method=%d a=%x %x %x %x %x\n",
        iface,method,arg(c,1),arg(c,2),arg(c,3),arg(c,4),arg(c,5));
    if(method==2&&iface>=6){ /* Release: drop payload store.
        * While armed, leak store/layout: frame_res borrows them
        * until dump at Present (bounded, one frame). */
        uint32_t va=arg(c,0); unsigned h=(va*2654435761u)>>(32-14);
        PixRes**pp=&pix45_res[h];
        while(*pp){ if((*pp)->va==va){ PixRes*old=*pp;
                *pp=old->next; pix45_free_res(old,pix45_armed);
                break; } pp=&(*pp)->next; }
        return; }
    if(iface==AC4_IF_CONTEXT&&method==14){ /* Map */
        PixRes*r=pix45_find(arg(c,1)); Obj*ro=find_obj(arg(c,1));
        if(!r&&ro){ r=pix45_new(arg(c,1),ro->iface);
            if(r) memcpy(r->desc,ro->desc,64); }
        if(r&&ro) r->map_va=ro->map_va;
        return; }
    if(iface==AC4_IF_CONTEXT&&method==114){ /* FinishCommandList */
        uint32_t list=gok(c,arg(c,2),4)?mem_r32(c,arg(c,2)):0;
        PixRes*r=pix45_new(list,31);
        if(r) r->resource=arg(c,0);
        return; }
    if(iface==AC4_IF_SWAPCHAIN&&method==9){ /* GetBuffer */
        uint32_t bb=gok(c,arg(c,3),4)?mem_r32(c,arg(c,3)):0;
        Obj*bo=find_obj(bb); PixRes*r=pix45_new(bb,7);
        if(r&&bo) memcpy(r->desc,bo->desc,64);
        return; }
    if(iface==AC4_IF_FACTORY&&method==10){ /* CreateSwapChain */
        uint32_t nv=gok(c,arg(c,3),4)?mem_r32(c,arg(c,3)):0;
        PixRes*r=pix45_new(nv,3);
        if(r&&gok(c,arg(c,2),64)) memcpy(r->desc,c->mem+arg(c,2),64);
        return; }
    if(iface!=AC4_IF_DEVICE) return;
    /* out-arg position per method (table): creates arg3 except
     * layout arg5, shaders arg4, states arg2, deferred arg2 */
    int out_arg=(method==11)?5:(method==14)?7:
        (method>=12&&method<=18)?4:(method==19)?1:
        (method>=20&&method<=27)?2:3;
    if(method<3||method>27) return;
    uint32_t nv=gok(c,arg(c,out_arg),4)?mem_r32(c,arg(c,out_arg)):0;
    if(!nv) return;
    static const int out_iface[]={0,0,0,6,8,7,9,10,11,12,13,14,15,
        16,16,17,18,19,20,27,21,22,23,24,25,26,28,5};
    PixRes*r=pix45_new(nv,out_iface[method]); if(!r) return;
    uint32_t d=arg(c,1);
    if(method==3){ /* CreateBuffer */
        if(gok(c,d,24)) memcpy(r->desc,c->mem+d,24);
        uint32_t init=arg(c,2),sys=gok(c,init,4)?mem_r32(c,init):0;
        if(sys&&r->desc[0]&&r->desc[0]<=(8u<<20)&&
           gok(c,sys,r->desc[0]))
            pix45_store(r,c->mem+sys,r->desc[0],1);
    } else if(method==5){ /* CreateTexture2D: store mip0 tight */
        if(gok(c,d,44)) memcpy(r->desc,c->mem+d,44);
        uint32_t init=arg(c,2);
        if(init&&gok(c,init,12)){ uint32_t sys=mem_r32(c,init),
                pitch=mem_r32(c,init+4),row=0,rows=0;
            if(sys&&tex_mip_geom(r->desc[4],r->desc[0],r->desc[1],
                    &row,&rows)&&pitch>=row){
                uint64_t span=ac4_metal_pitch_span(pitch,row,rows);
                if(span&&row*rows<=(16u<<20)&&gok(c,sys,span)){
                    uint8_t*tmp=(uint8_t*)malloc((size_t)row*rows);
                    if(tmp){ for(uint32_t i=0;i<rows;i++)
                            memcpy(tmp+(size_t)i*row,
                                c->mem+sys+(size_t)i*pitch,row);
                        r->tex_row=row; r->tex_rows=rows;
                        pix45_store(r,tmp,row*rows,2); free(tmp); } } } }
    } else if(method==4||method==6){ /* Tex1D/3D desc only */
        if(gok(c,d,44)) memcpy(r->desc,c->mem+d,44);
    } else if(method>=7&&method<=10){ /* views */
        r->resource=arg(c,1);
        if(arg(c,2)&&gok(c,arg(c,2),32))
            memcpy(r->desc,c->mem+arg(c,2),32);
    } else if(method==11){ /* CreateInputLayout */
        uint32_t n=arg(c,2); if(n>32)n=32; r->layout_n=(int)n;
        r->fnv=fnv_guest(c,arg(c,1),arg(c,2)*28); /* elem=28B */
        if(n){ r->layout=(char(*)[96])calloc(n,96);
            for(uint32_t i=0;i<n&&r->layout;i++){
                uint32_t e=arg(c,1)+28*i; char name[32]={0};
                if(pix45_debug()) fprintf(stderr,
                    "[pix45dbg] layout elem %u e=%x nameptr=%x\n",i,e,
                    gok(c,arg(c,1),28*i+4)?mem_r32(c,e):0);
                if(gok(c,arg(c,1),28*i+28)){ uint32_t np=mem_r32(c,e);
                    if(np>=0x400000u&&gok(c,np,1)) for(int k=0;k<31&&
                            gok(c,np,k+1)&&c->mem[np+k];k++)
                        name[k]=(char)c->mem[np+k];
                    snprintf(r->layout[i],96,
                        "semantic=%s index=%u format=%u slot=%u "
                        "offset=%u class=%u step=%u",name,
                        mem_r32(c,e+4),mem_r32(c,e+8),mem_r32(c,e+12),
                        mem_r32(c,e+16),mem_r32(c,e+20),
                        mem_r32(c,e+24)); } } }
    } else if(method>=12&&method<=18){ /* shaders */
        r->bytes=arg(c,2);
        r->fnv=fnv_guest(c,arg(c,1),arg(c,2));
        r->desc[0]=method;
    } else if(method>=20&&method<=23){ /* states: full desc */
        static const uint32_t sz[]={72,52,40,52};
        if(gok(c,d,sz[method-20])) memcpy(r->desc,c->mem+d,
            sz[method-20]);
    } else if(gok(c,d,64)) memcpy(r->desc,c->mem+d,64);
}

static void d3d_dispatch(Cpu*c,int iface,int method){
    pthread_mutex_lock(&d3d_lock);
    const Ac4D3DIface*I=&ifaces[iface];
    const Ac4D3DMethod*M=&I->m[method];
    uint32_t self=arg(c,0); Obj*o=find_obj(self);
    census[iface][method]++;
    if(cam37_enabled()||cam38_enabled()||state38_enabled())
        cam37_hook(c,iface,method,o);
    if(pix45_enabled()){ if(pix45_debug())
        fprintf(stderr,"[pix45dbg] pre %s::%s this=%x a=%x %x %x %x %x %x\n",
            I->name,M->name,self,arg(c,1),arg(c,2),arg(c,3),arg(c,4),
            arg(c,5),arg(c,6));
        pix45_pre(c,iface,method,o); }
    if(reg34_enabled()){
        if(method==1) reg34_addref[iface]++;
        if(method==2) reg34_relcall[iface]++;
        if(iface==AC4_IF_DEVICE&&(method==8||method==25)){
            static unsigned cr34[64]; unsigned n=++cr34[method];
            if(n<=5||n%10000==0) fprintf(stderr,
                "[reg34] create-sample %s #%u present=%u resource=0x%x desc=%08x %08x %08x ret=0x%x tid=%u nobjs=%d nfree=%d\n",
                M->name,n,reg34_present,arg(c,1),
                gok(c,arg(c,2),12)?mem_r32(c,arg(c,2)):0,
                gok(c,arg(c,2),12)?mem_r32(c,arg(c,2)+4):0,
                gok(c,arg(c,2),12)?mem_r32(c,arg(c,2)+8):0,
                mem_r32(c,c->esp),ac4_teb_r32(c,0x24),nobjs,nobj_free); }
        if(!o&&self){ unsigned n=++reg34_untracked_calls[iface];
            if(n<=10||n%10000==0) fprintf(stderr,
                "[reg34] untracked-call #%u present=%u %s::%s this=0x%x arg1=0x%x ret=0x%x tid=%u\n",
                n,reg34_present,I->name,M->name,self,arg(c,1),
                mem_r32(c,c->esp),ac4_teb_r32(c,0x24)); } }
    { static unsigned com_n[16][128]; unsigned cn=0;
      if(iface<16&&method<128) cn=++com_n[iface][method];
      /* phase66 log cap: sample COM spam, census counts all */
      if(!d3d_quiet()&&(cn<=4||cn%500==0))
        fprintf(stderr,"[d3d] %s::%s #%u this=0x%x args=%08x %08x %08x %08x %08x %08x\n",
        I->name,M->name,cn,self,arg(c,1),arg(c,2),arg(c,3),arg(c,4),arg(c,5),arg(c,6)); }
    uint32_t ret=S_OK;
    /* generic out-object creation (Create/Enum/GetBuffer/GetDevice) */
    int enum_oob=((iface==AC4_IF_FACTORY&&(method==7||method==12))||(iface==AC4_IF_ADAPTER&&method==7))&&arg(c,1)>0;
    /* Round21 GetBuffer validation: index past BufferCount or
     * an riid that is not Texture2D/Resource/Surface/IUnknown
     * used to mint a fresh backbuffer alias anyway. */
    int getbuffer_bad=0,getbuffer_bad_riid=0;
    if(iface==AC4_IF_SWAPCHAIN&&method==9){
        uint32_t bc=(o&&o->desc[10])?o->desc[10]:1;
        if(arg(c,1)>=bc) getbuffer_bad=1;
        uint32_t g=arg(c,2);
        if(gok(c,g,8)){ uint32_t a=mem_r32(c,g),b=mem_r32(c,g+4);
            if(!((a==0x6f15aaf2u&&b==0x4e89d208u)||   /* Texture2D */
                  (a==0xdc8e63f3u&&b==0x4952d12bu)||   /* Resource */
                  (a==0xcafcb56cu&&b==0x48896ac3u)||   /* DXGISurface */
                  (a==0x035f3ab4u&&b==0x4e50482eu)||   /* DXGIResource */
                  (a==0&&b==0)))                     /* IUnknown */
                getbuffer_bad=getbuffer_bad_riid=1;
        } else getbuffer_bad=getbuffer_bad_riid=1;
    }
    int soft_adapter=(iface==AC4_IF_FACTORY&&method==11);
    if(M->out_arg>=0&&M->out_iface>=0&&!enum_oob&&
       !getbuffer_bad&&!soft_adapter){
        uint32_t out=arg(c,1+M->out_arg);
        int deferred=(iface==AC4_IF_DEVICE&&method==27);
        /* Round20 COM refcounts: GetDevice/GetImmediateContext
         * return the singleton WITHOUT AddRef, so each guest
         * Release walked its ref toward 0 (then Release
         * returned 0 forever on a live device). Existing
         * singleton returns AddRef; first creation's ref=1
         * is the returned reference. */
        int dev_existed=device_va!=0, ctx_existed=context_va!=0;
        int ad_existed=adapter_va!=0, out_existed=output_va!=0;
        uint32_t nv=(M->out_iface==AC4_IF_DEVICE)?ac4_d3d_device(c)
                  :(M->out_iface==AC4_IF_CONTEXT&&!deferred)?ac4_d3d_context(c)
                  :(M->out_iface==AC4_IF_ADAPTER)?
                      (adapter_va?adapter_va:
                       (adapter_va=ac4_d3d_new(c,AC4_IF_ADAPTER)))
                  :(M->out_iface==AC4_IF_OUTPUT)?
                      (output_va?output_va:
                       (output_va=ac4_d3d_new(c,AC4_IF_OUTPUT)))
                  :ac4_d3d_new(c,M->out_iface);
        if(gok(c,out,4)) mem_w32(c,out,nv);
        Obj*no=find_obj(nv); if(no&&deferred) no->aux=1; /* deferred ctx */
        if(no&&M->out_iface==AC4_IF_DEVICE&&dev_existed){
            no->ref++; if(metal_on())
                ac4_metal_note20(AC4_NOTE20_COM_DEV,0); }
        if(no&&M->out_iface==AC4_IF_CONTEXT&&!deferred&&ctx_existed){
            no->ref++; if(metal_on())
                ac4_metal_note20(AC4_NOTE20_COM_CTX,0); }
        if(no&&((M->out_iface==AC4_IF_ADAPTER&&ad_existed)||
                (M->out_iface==AC4_IF_OUTPUT&&out_existed))){
            no->ref++; note21(AC4_NOTE21_SINGLETON); }
        if(no){ /* phase58 resource links for GetResource/alias */
            if(iface==AC4_IF_DEVICE&&method>=7&&method<=10)
                no->resource=arg(c,1);
            else if(iface==AC4_IF_SWAPCHAIN&&method==9)
                no->resource=self;
            else if(iface==AC4_IF_CONTEXT&&method==114)
                no->resource=self;
        }
        /* store desc copy for Create* (desc is arg1 for most creates) */
        if(no&&iface==AC4_IF_DEVICE&&gok(c,arg(c,1),64))
            memcpy(no->desc,c->mem+arg(c,1),64);
        if(no&&iface==AC4_IF_FACTORY&&method==10&&gok(c,arg(c,2),64)){
            memcpy(no->desc,c->mem+arg(c,2),64); /* swapchain desc */
            /* Round21 census + truthful stored desc: 0 dims =
             * window size, 0 sample/buffer count = 1 (GetDesc/
             * GetBuffer read this copy). */
            note21(AC4_NOTE21_SWAP_CREATE);
            if(!no->desc[0]||!no->desc[1]) note21(AC4_NOTE21_SWAP_ZERO);
            if(no->desc[7]>1) note21(AC4_NOTE21_SWAP_MSAA);
            if(no->desc[13]==3||no->desc[13]==4)
                note21(AC4_NOTE21_SWAP_FLIP);
            if(no->desc[14]&0x800u) note21(AC4_NOTE21_SWAP_TEARING);
            if(no->desc[14]&0x2u) note21(AC4_NOTE21_SWAP_MODESWITCH);
            switch(ac4_metal_swap_fmt_bucket(no->desc[4])){
            case 0: note21(AC4_NOTE21_FMT_RGBA); break;
            case 1: note21(AC4_NOTE21_FMT_BGRA); break;
            case 2: note21(AC4_NOTE21_FMT_SRGB); break;
            default: note21(AC4_NOTE21_FMT_OTHER); break; }
            no->desc[0]=ac4_metal_swap_dim(no->desc[0],ac4_display_w());
            no->desc[1]=ac4_metal_swap_dim(no->desc[1],ac4_display_h());
            if(!no->desc[7]) no->desc[7]=1;
            if(!no->desc[10]) no->desc[10]=1; }
        if(iface==AC4_IF_FACTORY&&method==10&&gok(c,arg(c,2),64)){
            uint32_t d=arg(c,2);
            if(!d3d_quiet()) fprintf(stderr,"[d3d] swapchain desc %ux%u fmt=%u refresh=%u/%u samples=%u quality=%u usage=0x%x buffers=%u hwnd=0x%x windowed=%u swapEffect=%u flags=0x%x\n",
              mem_r32(c,d),mem_r32(c,d+4),mem_r32(c,d+16),mem_r32(c,d+8),mem_r32(c,d+12),
              mem_r32(c,d+28),mem_r32(c,d+32),mem_r32(c,d+36),mem_r32(c,d+40),
              mem_r32(c,d+44),mem_r32(c,d+48),mem_r32(c,d+52),mem_r32(c,d+56)); }
        if(iface==AC4_IF_DEVICE&&gok(c,arg(c,1),64)){
            uint32_t d=arg(c,1);
            if(method==3) if(!d3d_quiet()) fprintf(stderr,"[d3d] buffer desc bytes=%u usage=%u bind=0x%x cpu=0x%x misc=0x%x stride=%u\n",
              mem_r32(c,d),mem_r32(c,d+4),mem_r32(c,d+8),mem_r32(c,d+12),mem_r32(c,d+16),mem_r32(c,d+20));
            if(method==5) if(!d3d_quiet()) fprintf(stderr,"[d3d] tex2d desc %ux%u mips=%u array=%u fmt=%u samples=%u usage=%u bind=0x%x cpu=0x%x misc=0x%x\n",
              mem_r32(c,d),mem_r32(c,d+4),mem_r32(c,d+8),mem_r32(c,d+12),mem_r32(c,d+16),
              mem_r32(c,d+20),mem_r32(c,d+28),mem_r32(c,d+32),mem_r32(c,d+36),mem_r32(c,d+40)); }
            if(iface==AC4_IF_DEVICE&&method>=7&&method<=10&&arg(c,2)>=0x10000&&gok(c,arg(c,2),20)){ uint32_t vd=arg(c,2);
              if(!d3d_quiet()) fprintf(stderr,"[d3d] view desc method=%d resource=0x%x fmt=%u dim=%u a=%u b=%u c=%u\n",
              method,arg(c,1),mem_r32(c,vd),mem_r32(c,vd+4),mem_r32(c,vd+8),mem_r32(c,vd+12),mem_r32(c,vd+16));
              if(no&&gok(c,vd,32)) memcpy(no->desc,c->mem+vd,32); } /* phase149: was gok 20, copy 32 */
            if(iface==AC4_IF_DEVICE&&method>=12&&method<=18){ /* Create*Shader: arg1=DXBC,arg2=size */
              uint32_t bp=arg(c,1),bs=arg(c,2); uint32_t h=2166136261u;
              if(gok(c,bp,bs)) for(uint32_t i=0;i<bs;i++){h^=c->mem[bp+i];h*=16777619u;}
              if(!d3d_quiet()) fprintf(stderr,"[d3d] shader create method=%d dxbc=%u bytes fnv=%08x magic=%08x\n",
                method,bs,h,gok(c,bp,4)?mem_r32(c,bp):0);
              /* Phase 10 Track B: dump each distinct DXBC once per run to
               * $AC4_SHADER_DUMP_DIR (default build/shaders) as
               * <fnv>_<stage>_<size>.dxbc for offline DXBC->MSL. Local only. */
              static uint32_t seen_h[8192]; static uint32_t seen_s[8192]; static int nseen;
              int dup=0; for(int i=0;i<nseen;i++) if(seen_h[i]==h&&seen_s[i]==bs) dup=1;
              if(!dup&&gok(c,bp,bs)&&bs>0&&bs<(64u<<20)){
                if(nseen<8192){ seen_h[nseen]=h; seen_s[nseen]=bs; nseen++; }
                const char*dir=getenv("AC4_SHADER_DUMP_DIR");
                if(!dir||!dir[0]) goto shader_dump_done; /* iOS: no dump spam */
                /* mkdir -p for up to a few path components (relative or abs) */
                char dbuf[512]; snprintf(dbuf,sizeof dbuf,"%s",dir);
                for(char*q=dbuf+1;*q;q++) if(*q=='/'){ *q=0; mkdir(dbuf,0777); *q='/'; }
                mkdir(dbuf,0777);
                static const char*stages[]={"vs","gs","gs","ps","hs","ds","cs"};
                char path[768]; snprintf(path,sizeof path,"%s/%08x_%s_%u.dxbc",
                    dir,h,stages[method-12],bs);
                FILE*f=fopen(path,"wb");
                if(f){ fwrite(c->mem+bp,1,bs,f); fclose(f); }
                else fprintf(stderr,"[d3d] shader dump FAILED %s errno=%d\n",path,errno);
              } shader_dump_done:; }
    }
    if(iface==AC4_IF_DEVICE&&method==5) texcorr_log_create(c);
    if(iface==AC4_IF_CONTEXT&&method==48&&ac4_texcorr_on())
        fprintf(stderr,"[texcorr] update seq=%llu tid=%u dst=0x%x sub=%u "
            "src=0x%x pitch=%u depthpitch=%u\n",ac4_texcorr_seq(),
            ac4_teb_r32(c,0x24),arg(c,1),arg(c,2),arg(c,4),arg(c,5),arg(c,6));
    if(M->out_arg>=0&&M->out_iface>=0&&!enum_oob&&
       !getbuffer_bad&&!soft_adapter&&
       gok(c,arg(c,1+M->out_arg),4))
        metal_forward_create(c,iface,method,mem_r32(c,arg(c,1+M->out_arg)));
    if(method==0||(method==6&&(iface<=3||iface==30))){ /* QI / IDXGIObject::GetParent */
        uint32_t g=arg(c,1),out=arg(c,2); int target=-1;
        if(gok(c,g,16)){ uint32_t a=mem_r32(c,g),b=mem_r32(c,g+4);
            if(a==0x77db970fu&&b==0x48ba6276u) target=30;      /* IDXGIDevice1 */
            else if(a==0x05008617u&&b==0x4051fbfdu) target=30; /* IDXGIDevice2 */
            else if(a==0x29038f61u&&b==0x46263839u) target=1;  /* IDXGIAdapter1 */
            else if(a==0x54ec77fau&&b==0x44e61377u) target=30; /* IDXGIDevice */
            else if(a==0x2411e7e1u&&b==0x4ccf12acu) target=1;  /* IDXGIAdapter */
            else if(a==0x770aae78u&&b==0x4dbaf26fu) target=0;  /* IDXGIFactory1 */
            else if(a==0x7b7166ecu&&b==0x44ae21c7u) target=0;  /* IDXGIFactory */
            else if(a==0xdb6f6ddbu&&b==0x4e88ac77u) target=4;  /* ID3D11Device */
            else if(a==0&&b==0) target=iface;                  /* IUnknown */
            fprintf(stderr,"[d3d] %s guid=%08x-%08x target_iface=%d\n",
                method==0?"QueryInterface":"GetParent",a,b,target); }
        if(target>=0){
            int sing_existed=(target==0&&factory_va)||
                (target==1&&adapter_va)||(target==2&&output_va);
            uint32_t nv=(target==iface)?self:
                target==0?ac4_d3d_factory(c):
                target==1?(adapter_va?adapter_va:
                    (adapter_va=ac4_d3d_new(c,1))):
                target==2?(output_va?output_va:
                    (output_va=ac4_d3d_new(c,2))):
                ac4_d3d_new(c,target);
            if(gok(c,out,4)) mem_w32(c,out,nv);
            if(target==iface&&o) o->ref++;
            else if(sing_existed){ /* factory getter AddRef'd */
                if(target!=0){ Obj*so=find_obj(nv);
                    if(so) so->ref++; }
                note21(AC4_NOTE21_SINGLETON); }
            if(nv!=self){ Obj*no=find_obj(nv);
                if(no&&o&&!sing_existed){ memcpy(no->desc,o->desc,64);
                    no->resource=o->resource; no->aux=o->aux; }
                /* phase58: QI handle must alias same Metal object,
                 * else bindings split across two backend entries */
                if(metal_on()){
                    if(iface==AC4_IF_CONTEXT)
                        ac4_metal_alias_context(nv,self);
                    else if(iface>=3)
                        ac4_metal_alias_resource(nv,self);
                } } }
        else { if(gok(c,out,4)) mem_w32(c,out,0); ret=0x80004002u; } /* E_NOINTERFACE */
    } else if(method==1){ ret=o?(uint32_t)++o->ref:2; }
    else if(method==2){ ret=(o&&o->ref>0)?(uint32_t)--o->ref:0;
        if(o&&o->ref==0&&self!=device_va&&self!=context_va&&
           self!=factory_va&&self!=adapter_va&&self!=output_va){
            astc_view_track_clear(self); /* phase 40, empty unless upload */
            if(o->map_va) ac4_heap_free(c,o->map_va);
            ac4_heap_free(c,self);
            if(reg34_enabled()) reg34_final[iface]++;
            int idx=o->idx; obj_hash_del(self); memset(o,0,sizeof*o);
            pthread_mutex_lock(&obj_reg_lock);
            if(nobj_free<MAX_OBJ) obj_free_stack[nobj_free++]=idx;
            pthread_mutex_unlock(&obj_reg_lock);
            o=NULL; } }
    else if(iface==AC4_IF_FACTORY&&(method==7||method==12)){ /* EnumAdapters(1) */
        if(arg(c,1)>0){ if(gok(c,arg(c,2),4)) mem_w32(c,arg(c,2),0);
            ret=DXGI_ERROR_NOT_FOUND; }
    } else if(iface==AC4_IF_ADAPTER&&method==7){ /* EnumOutputs */
        if(arg(c,1)>0){ if(gok(c,arg(c,2),4)) mem_w32(c,arg(c,2),0);
            ret=DXGI_ERROR_NOT_FOUND; }
    } else if(iface==AC4_IF_ADAPTER&&(method==8||method==10)){
        fill_adapter_desc(c,arg(c,1),method==10);
    } else if(iface==AC4_IF_OUTPUT&&method==7){ fill_output_desc(c,arg(c,1));
    } else if(iface==AC4_IF_OUTPUT&&method==8){ /* GetDisplayModeList:
        * Round21 respect *pNumModes capacity (was: wrote a mode
        * even with capacity 0 = guest buffer overflow). */
        uint32_t num=arg(c,3),desc=arg(c,4); note21(AC4_NOTE21_MODE_LIST);
        if(gok(c,num,4)){ if(!desc) mem_w32(c,num,1);
            else if(mem_r32(c,num)>=1){ fill_mode(c,desc,arg(c,1));
                mem_w32(c,num,1); }
            else { mem_w32(c,num,0); note21(AC4_NOTE21_MODE_CAP); } }
    } else if(iface==AC4_IF_OUTPUT&&method==9){ /* FindClosestMatchingMode */
        note21(AC4_NOTE21_CLOSEST);
        fill_mode(c,arg(c,2),gok(c,arg(c,1),28)?mem_r32(c,arg(c,1)+16):28);
    } else if(iface==AC4_IF_SWAPCHAIN&&method==8){ /* Present:
        * Round21 sync/flags census; DXGI_PRESENT_TEST must not
        * present (was: full present + count, so an occlusion
        * probe advanced the frame). TEST returns
        * DXGI_STATUS_OCCLUDED while backgrounded, S_OK else.
        * Sync pacing stays displaySync + guarded bound2. */
        uint32_t sync21=arg(c,1),pflags21=arg(c,2);
        switch(ac4_metal_present_sync_bucket(sync21)){
        case 0: note21(AC4_NOTE21_SYNC0); break;
        case 1: note21(AC4_NOTE21_SYNC1); break;
        case 2: note21(AC4_NOTE21_SYNC_GT1); break;
        default: note21(AC4_NOTE21_SYNC_INVALID); break; }
        if(pflags21&0x1u) note21(AC4_NOTE21_FLAG_TEST);
        if(pflags21&0x8u) note21(AC4_NOTE21_FLAG_DONOTWAIT);
        if(pflags21&0x200u){ note21(AC4_NOTE21_FLAG_TEARING);
            if(sync21!=0||!(o&&(o->desc[14]&0x800u)))
                note21(AC4_NOTE21_TEARING_INVALID); }
        if(ac4_metal_present_unknown_flags(pflags21))
            note21(AC4_NOTE21_FLAG_UNKNOWN);
        int present_test21=(pflags21&0x1u)!=0;
        if(present_test21&&metal_on()&&ac4_metal_is_background()){
            ret=0x087a0001u; /* DXGI_STATUS_OCCLUDED */
            note21(AC4_NOTE21_TEST_OCCLUDED); }
        if(reg34_enabled()){ reg34_present++;
            if(reg34_present%1000==0) reg34_dump("present-sample"); }
        if(ac4_watch36_on()&&o){ static unsigned w36_every;
            if(!w36_every){ const char*e=getenv("AC4_TRACE_WATCH36_EVERY");
                w36_every=e?(unsigned)atoi(e):1000; if(!w36_every)w36_every=1000; }
            if((o->aux+1)%w36_every==0) w36_sample(c,o->aux+1,"sample"); }
        if(!present_test21){
            if(metal_on()) ac4_metal_present_ex(self,sync21,pflags21);
            if(o){ o->aux++; last_present_count21=o->aux; } }
        if(!o||o->aux<=5||o->aux%30==0)
          fprintf(stderr,"[d3d] Present #%u sync=%u flags=0x%x\n",
            o?o->aux:0,arg(c,1),arg(c,2));
        { static int mt=-1; if(mt<0) mt=getenv("AC4_TRACE_MOVIE")?1:0;
          if(mt&&o&&(o->aux<=3||o->aux%500==0)){ struct timespec ts;
            clock_gettime(
#ifdef AC4_IOS_SHIM
              6,
#else
              CLOCK_MONOTONIC,
#endif
              &ts);
            fprintf(stderr,"[mv16] present #%u sync=%u wall_ms=%llu\n",
              o->aux,arg(c,1),
              (unsigned long long)ts.tv_sec*1000ull+ts.tv_nsec/1000000); } }
        { const char*pc=getenv("AC4_PRESENT_CAP");
          if(pc&&o&&!present_test21&&o->aux>=(uint32_t)atoi(pc)&&atoi(pc)>0){
            fprintf(stderr,"[d3d] PRESENT CAP %s reached, census dump + clean exit\n",pc);
            if(ac4_watch36_on()&&o) w36_sample(c,o->aux,"cap-final");
            ac4_arena_stats_dump(); ac4_d3d_census_dump(); fflush(stderr); exit(42); } }
    } else if(iface==AC4_IF_SWAPCHAIN&&method==9){ /* GetBuffer */
        note21(AC4_NOTE21_GETBUFFER);
        if(getbuffer_bad){ note21(AC4_NOTE21_GETBUFFER_BAD);
            if(gok(c,arg(c,3),4)) mem_w32(c,arg(c,3),0);
            ret=getbuffer_bad_riid?0x80004002u:0x887a0001u;
        }
        Obj*bb=getbuffer_bad?NULL:
            find_obj(gok(c,arg(c,3),4)?mem_r32(c,arg(c,3)):0);
        if(bb&&o&&o->desc[0]){ memset(bb->desc,0,64);
            bb->desc[0]=o->desc[0]; bb->desc[1]=o->desc[1]; /* w,h */
            bb->desc[2]=1; bb->desc[3]=1; bb->desc[4]=o->desc[4]; /* mips,array,fmt */
            /* Round21: sample quality was dropped and 0x20 was
             * written into Usage (word7) leaving BindFlags
             * (word8) 0 -- guest read a non-renderable
             * backbuffer desc. Bind from swapchain usage. */
            bb->desc[5]=o->desc[7]; bb->desc[6]=o->desc[8];
            bb->desc[7]=0; /* D3D11_USAGE_DEFAULT */
            bb->desc[8]=ac4_metal_backbuffer_bind(o->desc[9]); }
        fprintf(stderr,"[d3d] backbuffer %ux%u fmt=%u\n",
            bb?bb->desc[0]:0,bb?bb->desc[1]:0,bb?bb->desc[4]:0);
    } else if(iface==AC4_IF_SWAPCHAIN&&method==12){ fill_swap_desc(c,o,arg(c,1));
    } else if(iface==AC4_IF_SWAPCHAIN&&method==10){
        /* SetFullscreenState: was generic S_OK, state lost;
         * GetFullscreenState always reported windowed. Store
         * in desc Windowed + resource=target output. */
        note21(AC4_NOTE21_FS_SET);
        if(o){ o->desc[12]=arg(c,1)?0:1;
            o->resource=arg(c,1)?arg(c,2):0; }
    } else if(iface==AC4_IF_SWAPCHAIN&&method==11){ /* GetFullscreenState */
        note21(AC4_NOTE21_FS_GET);
        if(gok(c,arg(c,1),4))
            mem_w32(c,arg(c,1),(o&&o->desc[12]==0)?1:0);
        if(gok(c,arg(c,2),4)){ uint32_t outp=(o&&o->desc[12]==0)?
                o->resource:0;
            mem_w32(c,arg(c,2),outp);
            Obj*oo=outp?find_obj(outp):NULL; if(oo) oo->ref++; }
    } else if(iface==AC4_IF_SWAPCHAIN&&method==13){
        /* ResizeBuffers(count,w,h,format,flags): desc was
         * never updated (GetDesc/GetBuffer kept old size/fmt)
         * and 0 dims clamped to 1x1 in the backend. Resolve
         * 0=window size, 0 count/format=keep, store all. */
        note21(AC4_NOTE21_RESIZE);
        if(!arg(c,2)||!arg(c,3)) note21(AC4_NOTE21_RESIZE_ZERO);
        if(arg(c,4)&&(o&&arg(c,4)!=o->desc[4]))
            note21(AC4_NOTE21_RESIZE_FMT);
        if(arg(c,1)&&(o&&arg(c,1)!=o->desc[10]))
            note21(AC4_NOTE21_RESIZE_BUFCOUNT);
        if(o&&arg(c,5)!=o->desc[14]) note21(AC4_NOTE21_RESIZE_FLAGS);
        if(o){ if(arg(c,1)) o->desc[10]=arg(c,1);
            o->desc[0]=ac4_metal_swap_dim(arg(c,2),ac4_display_w());
            o->desc[1]=ac4_metal_swap_dim(arg(c,3),ac4_display_h());
            if(arg(c,4)) o->desc[4]=arg(c,4);
            o->desc[14]=arg(c,5); }
    } else if(iface==AC4_IF_SWAPCHAIN&&method==14){
        /* ResizeTarget(mode): update target mode in desc;
         * buffers change on the following ResizeBuffers. */
        note21(AC4_NOTE21_RESIZE_TARGET);
        if(o&&gok(c,arg(c,1),28)){ uint32_t m=arg(c,1);
            if(mem_r32(c,m)) o->desc[0]=mem_r32(c,m);
            if(mem_r32(c,m+4)) o->desc[1]=mem_r32(c,m+4);
            o->desc[2]=mem_r32(c,m+8); o->desc[3]=mem_r32(c,m+12);
            if(mem_r32(c,m+16)) o->desc[4]=mem_r32(c,m+16); }
    } else if(iface==AC4_IF_SWAPCHAIN&&method==15){
        note21(AC4_NOTE21_CONTAINING); /* generic singleton out */
    } else if(iface==AC4_IF_SWAPCHAIN&&method==16){
        note21(AC4_NOTE21_FRAMESTATS);
        fill_frame_stats(c,arg(c,1),o?o->aux:last_present_count21);
    } else if(iface==AC4_IF_OUTPUT&&method==18){
        note21(AC4_NOTE21_FRAMESTATS);
        fill_frame_stats(c,arg(c,1),last_present_count21);
    } else if(iface==AC4_IF_FACTORY&&method==8){
        /* MakeWindowAssociation(hwnd,flags): store on factory
         * desc; GetWindowAssociation read uninitialized out. */
        note21(AC4_NOTE21_ASSOC_SET);
        if(o){ o->desc[0]=arg(c,1); o->desc[1]=arg(c,2); }
    } else if(iface==AC4_IF_FACTORY&&method==9){
        note21(AC4_NOTE21_ASSOC_GET);
        if(gok(c,arg(c,1),4)) mem_w32(c,arg(c,1),o?o->desc[0]:0);
    } else if(iface==AC4_IF_FACTORY&&method==11){
        /* CreateSoftwareAdapter: no software rasterizer here;
         * was minting the hardware adapter singleton. */
        note21(AC4_NOTE21_DXGI_OTHER);
        if(gok(c,arg(c,2),4)) mem_w32(c,arg(c,2),0);
        ret=0x887a0004u; /* DXGI_ERROR_UNSUPPORTED */
    } else if(iface==AC4_IF_FACTORY&&method==13){
        note21(AC4_NOTE21_ISCURRENT); ret=1; /* BOOL TRUE, was 0 */
    } else if(iface==AC4_IF_ADAPTER&&method==9){
        /* CheckInterfaceSupport(riid,pUMDVersion): version out
         * was never written. */
        if(gok(c,arg(c,2),8)){ mem_w32(c,arg(c,2),0);
            mem_w32(c,arg(c,2)+4,0); }
    } else if(iface==30&&method==8){
        /* CreateSurface: no DXGI surface iface; null + NOTIMPL
         * instead of S_OK with uninitialized out pointer. */
        note21(AC4_NOTE21_DXGI_OTHER);
        if(gok(c,arg(c,5),4)) mem_w32(c,arg(c,5),0);
        ret=0x80004001u; /* E_NOTIMPL */
    } else if(iface==30&&method==9){
        /* QueryResourceResidency(res,status,num): fill FULLY
         * RESIDENT (was uninitialized status array). */
        uint32_t n=arg(c,3); if(n>1024)n=1024;
        for(uint32_t i=0;i<n;i++)
            if(gok(c,arg(c,2),4ull*i+4) /* phase153 */) mem_w32(c,arg(c,2)+4*i,1);
    } else if(iface==30&&method==10){ /* SetGPUThreadPriority */
        int32_t pr=(int32_t)arg(c,1);
        if(pr<-7)pr=-7; if(pr>7)pr=7;
        if(o) o->desc[0]=(uint32_t)pr;
    } else if(iface==30&&method==11){ /* GetGPUThreadPriority */
        if(gok(c,arg(c,1),4)) mem_w32(c,arg(c,1),o?o->desc[0]:0);
    } else if(iface==30&&method==12){ /* SetMaximumFrameLatency:
        * store truthfully (0=default 3, clamp 16); present
        * bound2 guarded, not re-paced from this value. */
        max_frame_latency21=ac4_metal_latency_clamp(arg(c,1));
        note21(AC4_NOTE21_LATENCY_SET);
        if(metal_on()) ac4_metal_note21(
            AC4_NOTE21_LATENCY_VALUE,max_frame_latency21);
    } else if(iface==30&&method==13){ /* GetMaximumFrameLatency */
        note21(AC4_NOTE21_LATENCY_GET);
        if(gok(c,arg(c,1),4)) mem_w32(c,arg(c,1),max_frame_latency21);
    } else if(iface==30&&method==14){ note21(AC4_NOTE21_OFFER);
    } else if(iface==30&&method==15){ /* ReclaimResources:
        * pDiscarded BOOLs = FALSE (nothing was offered away) */
        note21(AC4_NOTE21_RECLAIM);
        uint32_t n=arg(c,1); if(n>1024)n=1024;
        for(uint32_t i=0;i<n;i++)
            if(gok(c,arg(c,3),4ull*i+4) /* phase153 */) mem_w32(c,arg(c,3)+4*i,0);
    } else if((iface<=3||iface==30)&&method==5){
        /* GetPrivateData: nothing stored; NOT_FOUND + size 0
         * (was S_OK with uninitialized size/data). */
        note21(AC4_NOTE21_DXGI_OTHER);
        if(gok(c,arg(c,2),4)) mem_w32(c,arg(c,2),0);
        ret=DXGI_ERROR_NOT_FOUND;
    } else if((iface<=3||iface==30)&&(method==3||method==4)){
        note21(AC4_NOTE21_DXGI_OTHER); /* SetPrivateData not stored */
    } else if(iface==AC4_IF_OUTPUT&&method>=11&&method<=17){
        note21(AC4_NOTE21_DXGI_OTHER); /* ownership/gamma/surface */
    } else if(iface==AC4_IF_SWAPCHAIN&&method==17){ /* GetLastPresentCount */
        if(gok(c,arg(c,1),4)) mem_w32(c,arg(c,1),o?o->aux:0);
    } else if(iface==AC4_IF_DEVICE&&method==29){ /* CheckFormatSupport */
        /* Round18 truthful class table (was all-bits for
         * every format incl BC RT/blend/depth/autogen). */
        if(gok(c,arg(c,2),4))
            mem_w32(c,arg(c,2),
                    ac4_metal_dxgi_format_support(arg(c,1)));
    } else if(iface==AC4_IF_DEVICE&&method==30){ /* CheckMultisampleQualityLevels */
        if(gok(c,arg(c,3),4)) mem_w32(c,arg(c,3),arg(c,2)<=1?1:0);
    } else if(iface==AC4_IF_DEVICE&&method==33){ /* CheckFeatureSupport */
        if(gok(c,arg(c,2),arg(c,3))) memset(c->mem+arg(c,2),0,arg(c,3));
    } else if(iface==AC4_IF_DEVICE&&method==37){ ret=0xb000; /* FL 11_0 */
    } else if(iface==AC4_IF_DEVICE&&method==38){ ret=creation_flags;
    } else if(iface==AC4_IF_CONTEXT&&method==14){ /* Map: per-resource backing,
        sized from desc (16MB-per-Map leaked the heap arena to exhaustion) */
        uint32_t m=arg(c,5); Obj*r=find_obj(arg(c,1));
        if(reg34_enabled()&&!r&&arg(c,1)){ static unsigned map34_n; unsigned n=++map34_n;
            if(n<=10||n%10000==0) fprintf(stderr,
                "[reg34] Map untracked-resource #%u present=%u resource=0x%x ret=0x%x\n",
                n,reg34_present,arg(c,1),mem_r32(c,c->esp)); }
        if(gok(c,m,12)){ uint32_t row=8192;
            /* Phase 60: tight format pitch (was width*4 for every
             * texture: R8 video planes got pitch 5120, guest
             * copied rows strided, Metal read them tight).
             * Backing grows to the real span (RGBA16F/32F spans
             * exceed the old width*4 allocation). */
            uint32_t bytes=map_geom(r,arg(c,2),&row);
            if(bytes<65536) bytes=65536; if(bytes>(64u<<20)) bytes=64u<<20;
            if(r){
                if(!r->map_va||r->map_cap<bytes){
                    if(r->map_va) ac4_heap_free(c,r->map_va);
                    r->map_va=ac4_heap_alloc(c,bytes,1);
                    r->map_cap=r->map_va?bytes:0; }
                r->map_pitch=row; }
            uint32_t buf=r?r->map_va:ac4_heap_alloc(c,bytes,1);
            if(buf){ mem_w32(c,m,buf); mem_w32(c,m+4,row);
                mem_w32(c,m+8,bytes); }
            else { /* phase158: alloc fail was S_OK+pData=0 */
                mem_w32(c,m,0); mem_w32(c,m+4,0); mem_w32(c,m+8,0);
                ret=0x8007000eu; } /* E_OUTOFMEMORY */ }
    } else if(iface==AC4_IF_DEVICE&&method>=24&&method<=26){
        /* Round20 query/predicate/counter create census:
         * desc word0 = D3D11_QUERY enum (counter: other). */
        if(metal_on()) ac4_metal_note20(AC4_NOTE20_Q_CREATE,
            method==26?0xffffffffu:
            (gok(c,arg(c,1),4)?mem_r32(c,arg(c,1)):0));
    } else if(iface==AC4_IF_CONTEXT&&(method==27||method==28)){
        /* Round20 Begin/End: track query state in aux
         * (0 idle,1 begun,2 ended) for GetData readiness. */
        Obj*q=find_obj(arg(c,1));
        if(q) q->aux=(method==27)?1:2;
        if(metal_on()) ac4_metal_note20(
            method==27?AC4_NOTE20_Q_BEGIN:AC4_NOTE20_Q_END,0);
    } else if(iface==AC4_IF_CONTEXT&&method==29){
        /* Round20 GetData by query type (was ready+zeroed
         * for all: occlusion read 0 samples = fully
         * occluded, event BOOL false with S_OK, timestamp
         * disjoint frequency 0). Not ended = S_FALSE. */
        Obj*q=find_obj(arg(c,1));
        uint32_t qt=q?q->desc[0]:0;
        if(metal_on()){ ac4_metal_note20(AC4_NOTE20_Q_GETDATA,0);
            if(arg(c,4)&1) ac4_metal_note20(
                AC4_NOTE20_Q_NOFLUSH,0); }
        if(!q||q->aux!=2){ ret=1; /* S_FALSE not ready */
            if(metal_on()) ac4_metal_note20(
                AC4_NOTE20_Q_NOTREADY,0);
        } else if(gok(c,arg(c,2),arg(c,3))){
            uint32_t n=arg(c,3);
            memset(c->mem+arg(c,2),0,n);
            int bv=ac4_metal_query_bool_value(qt);
            if(bv>=0&&n>=4) mem_w32(c,arg(c,2),(uint32_t)bv);
            else if(qt==1&&n>=8){ /* occlusion: visible */
                mem_w32(c,arg(c,2),1u<<24);
                mem_w32(c,arg(c,2)+4,0); }
            else if(qt==2&&n>=8){ /* timestamp ns */
                struct timespec ts;
                clock_gettime(
#ifdef AC4_IOS_SHIM
                    6,
#else
                    CLOCK_MONOTONIC,
#endif
                    &ts);
                uint64_t ns=(uint64_t)ts.tv_sec*1000000000ull+
                    (uint64_t)ts.tv_nsec;
                mem_w32(c,arg(c,2),(uint32_t)ns);
                mem_w32(c,arg(c,2)+4,(uint32_t)(ns>>32)); }
            else if(qt==3&&n>=16){ /* disjoint: 1GHz, ok */
                mem_w32(c,arg(c,2),1000000000u);
                mem_w32(c,arg(c,2)+4,0);
                mem_w32(c,arg(c,2)+8,0); }
            /* pipe/SO statistics: zeroed above */
        }
    } else if((iface==25||iface==26||iface==28)&&method==7){
        /* Round20 GetDataSize (was generic S_OK = size 0). */
        if(metal_on()) ac4_metal_note20(AC4_NOTE20_Q_DATASIZE,0);
        ret=(iface==28)?8:ac4_metal_query_data_size(
            o?o->desc[0]:0);
    } else if(iface==30&&method==16){
        /* Round20 EnqueueSetEvent (round21 slot 16, Device2): flush queued work, then
         * signal the guest event (was never signalled). */
        if(metal_on()){ ac4_metal_note20(
                AC4_NOTE20_FENCE_ENQ,0);
            ac4_metal_ctx_flush(context_va); }
        if(ac4_k32_signal_event_handle(arg(c,1))){
            if(metal_on()) ac4_metal_note20(
                AC4_NOTE20_FENCE_SIG,0);
        } else { ret=0x80070057u; /* E_INVALIDARG */
            if(metal_on()) ac4_metal_note20(
                AC4_NOTE20_FENCE_INV,0); }
    } else if(iface==AC4_IF_OUTPUT&&method==10){
        /* WaitForVBlank: immediate (present pacing owns
         * vsync); counted round20. */
        if(metal_on()) ac4_metal_note20(
            AC4_NOTE20_WAIT_VBLANK,0);
    } else if(iface>=10&&iface<=13&&method==7&&o){ /* view GetResource:
        return the real resource handle, not a fresh untracked object */
        uint32_t res=o->resource;
        uint32_t made=gok(c,arg(c,1),4)?mem_r32(c,arg(c,1)):0;
        if(res){
            if(gok(c,arg(c,1),4)) mem_w32(c,arg(c,1),res);
            Obj*ro=find_obj(res); if(ro) ro->ref++;
            /* generic creation made `made`; alias it in Metal too in
             * case guest kept a copy, and copy desc for GetDesc */
            Obj*mo=find_obj(made);
            if(mo&&ro){ memcpy(mo->desc,ro->desc,64);
                mo->resource=res; }
            if(metal_on()&&made&&made!=res)
                ac4_metal_alias_resource(made,res);
        }
    } else if(iface>=6&&method==10&&o){ /* resource/view/state GetDesc: exact desc sizes,
        64B copy clobbered caller locals past D3D11_TEXTURE2D_DESC (44B) */
        static const uint8_t dsz[]={24,44,32,40,32,32,32,32,0,0,0,0,0,0,0,72,52,40,52,8,8,0,12,0};
        uint32_t n=(iface-6<24&&dsz[iface-6])?dsz[iface-6]:32;
        if(gok(c,arg(c,1),n)) memcpy(c->mem+arg(c,1),o->desc,n);
    } else if(iface==AC4_IF_CONTEXT&&method==55){
        /* Round16 SetResourceMinLOD: store even with Metal
         * off (traced path truthful too). */
        Obj*r=find_obj(arg(c,1)); float f; uint32_t bits=arg(c,2);
        memcpy(&f,&bits,4); if(r) r->min_lod=f;
    } else if(iface==AC4_IF_CONTEXT&&method==56){
        /* GetResourceMinLOD returns FLOAT: x86 stdcall float
         * return is x87 st(0); eax bits set too. Was generic
         * ret=0 with no st(0) push (stack imbalance for any
         * guest caller expecting the float). */
        Obj*r=find_obj(arg(c,1));
        float f=r?r->min_lod:0.0f;
        memcpy(&ret,&f,4); ac4_fpush(c,(double)f);
    } else if(iface==AC4_IF_CONTEXT&&method==112){ /* GetType */
        ret=(o&&o->aux)?1u:0u; /* DEFERRED / IMMEDIATE */
    } else if(iface==AC4_IF_CONTEXT&&method==113){ /* GetContextFlags */
        ret=0;
    } else if(iface>=6&&iface<=9&&method==7){ /* GetType */
        if(gok(c,arg(c,1),4)) mem_w32(c,arg(c,1),
            iface==6?1u:iface==8?2u:iface==7?3u:4u); /* BUFFER/1D/2D/3D */
    }
    if(pix45_enabled()){ pix45_post(c,iface,method,o);
        if(pix45_debug())
        fprintf(stderr,"[pix45dbg] post %s::%s ret=%x\n",I->name,M->name,ret); }
    metal_forward_ctx(c,iface,method,o);
    /* stdcall: this + nargs explicit args */
    pthread_mutex_unlock(&d3d_lock);
    c->eax=ret; c->eip=mem_r32(c,c->esp);
    c->esp+=4+4*(1u+(uint32_t)M->nargs);
}
