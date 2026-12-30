/* AC4 iOS native Metal backend (phase 27) — real Metal implementation of
 * the exact C ABI in metal_backend.h. D3D11 -> native Metal ONLY.
 * No Vulkan/DXVK/MoltenVK. Apple platforms only; on non-Apple this TU is
 * empty (the portable recording backend metal_backend.c serves Linux).
 * ac4_metal_format_map is provided by the portable TU and only used here.
 * See APPLE_BUILD.md for build, binding conventions and known gaps. */
#if defined(__APPLE__)
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <QuartzCore/QuartzCore.h>
#include "metal_backend.h"
#include "astc_sidecar.h" /* phase115 whole-game texture prewarm */
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdarg>
#include <unistd.h>
#include <sys/stat.h> /* phase597 build ident stat */
#include <time.h> /* phase85 pacing clock (already in TBD) */
#include <cstring>
#include <fstream>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <unordered_map>
#include <list>
#include <unordered_set>
#include <utility>
#include <vector>

/* Phase 39: pinned ASTC LDR ids must match the SDK enum exactly.
 * Sidecar payloads are linear (-cl) for UNORM BC, so LDR not sRGB. */
static_assert(AC4_MTL_ASTC_4x4 == MTLPixelFormatASTC_4x4_LDR,
              "ASTC 4x4 LDR id drift");
static_assert(AC4_MTL_ASTC_5x5 == MTLPixelFormatASTC_5x5_LDR,
              "ASTC 5x5 LDR id drift");
static_assert(AC4_MTL_ASTC_6x6 == MTLPixelFormatASTC_6x6_LDR,
              "ASTC 6x6 LDR id drift");
static_assert(AC4_MTL_ASTC_8x8 == MTLPixelFormatASTC_8x8_LDR,
              "ASTC 8x8 LDR id drift");
static_assert(AC4_MTL_A8_UNORM == MTLPixelFormatA8Unorm, "A8 id drift");
/* Phase 69: every swept id asserted vs SDK; CI fails on drift. */
static_assert(AC4_MTL_R8_SNORM == MTLPixelFormatR8Snorm, "id drift");
static_assert(AC4_MTL_R8_UINT == MTLPixelFormatR8Uint, "id drift");
static_assert(AC4_MTL_R8_SINT == MTLPixelFormatR8Sint, "id drift");
static_assert(AC4_MTL_R16_SNORM == MTLPixelFormatR16Snorm, "id drift");
static_assert(AC4_MTL_R16_UINT == MTLPixelFormatR16Uint, "id drift");
static_assert(AC4_MTL_R16_SINT == MTLPixelFormatR16Sint, "id drift");
static_assert(AC4_MTL_RG8_SNORM == MTLPixelFormatRG8Snorm, "id drift");
static_assert(AC4_MTL_RG8_UINT == MTLPixelFormatRG8Uint, "id drift");
static_assert(AC4_MTL_RG8_SINT == MTLPixelFormatRG8Sint, "id drift");
static_assert(AC4_MTL_RG16_UNORM == MTLPixelFormatRG16Unorm, "id drift");
static_assert(AC4_MTL_RG16_SNORM == MTLPixelFormatRG16Snorm, "id drift");
static_assert(AC4_MTL_RG16_UINT == MTLPixelFormatRG16Uint, "id drift");
static_assert(AC4_MTL_RG16_SINT == MTLPixelFormatRG16Sint, "id drift");
static_assert(AC4_MTL_RGBA8_SNORM == MTLPixelFormatRGBA8Snorm, "id drift");
static_assert(AC4_MTL_RGBA8_UINT == MTLPixelFormatRGBA8Uint, "id drift");
static_assert(AC4_MTL_RGBA8_SINT == MTLPixelFormatRGBA8Sint, "id drift");
static_assert(AC4_MTL_RGB10A2_UNORM == MTLPixelFormatRGB10A2Unorm, "id drift");
static_assert(AC4_MTL_RGB10A2_UINT == MTLPixelFormatRGB10A2Uint, "id drift");
static_assert(AC4_MTL_RG11B10_FLOAT == MTLPixelFormatRG11B10Float, "id drift");
static_assert(AC4_MTL_RGB9E5_FLOAT == MTLPixelFormatRGB9E5Float, "id drift");
static_assert(AC4_MTL_RG32_UINT == MTLPixelFormatRG32Uint, "id drift");
static_assert(AC4_MTL_RG32_SINT == MTLPixelFormatRG32Sint, "id drift");
static_assert(AC4_MTL_RG32_FLOAT == MTLPixelFormatRG32Float, "id drift");
static_assert(AC4_MTL_RGBA16_UNORM == MTLPixelFormatRGBA16Unorm, "id drift");
static_assert(AC4_MTL_RGBA16_SNORM == MTLPixelFormatRGBA16Snorm, "id drift");
static_assert(AC4_MTL_RGBA16_UINT == MTLPixelFormatRGBA16Uint, "id drift");
static_assert(AC4_MTL_RGBA16_SINT == MTLPixelFormatRGBA16Sint, "id drift");
static_assert(AC4_MTL_RGBA32_UINT == MTLPixelFormatRGBA32Uint, "id drift");
static_assert(AC4_MTL_RGBA32_SINT == MTLPixelFormatRGBA32Sint, "id drift");
static_assert(AC4_MTL_DEPTH16_UNORM == MTLPixelFormatDepth16Unorm, "id drift");
/* Round18: ASTC sRGB + packed colour ids vs SDK. */
static_assert(AC4_MTL_ASTC_4x4_SRGB == MTLPixelFormatASTC_4x4_sRGB, "id drift");
static_assert(AC4_MTL_ASTC_5x5_SRGB == MTLPixelFormatASTC_5x5_sRGB, "id drift");
static_assert(AC4_MTL_ASTC_6x6_SRGB == MTLPixelFormatASTC_6x6_sRGB, "id drift");
static_assert(AC4_MTL_ASTC_8x8_SRGB == MTLPixelFormatASTC_8x8_sRGB, "id drift");
static_assert(AC4_MTL_B5G6R5_UNORM == MTLPixelFormatB5G6R5Unorm, "id drift");
static_assert(AC4_MTL_B5G5R5A1_UNORM == MTLPixelFormatBGR5A1Unorm, "id drift");

extern "C" void AC4Marker(const char *format, ...); /* AC4Log.m */
namespace {

std::recursive_mutex g_mu; /* dispatch mutex: every public entry locks it */
/* Round6: time mutex acquisition (load_ms split). Recursive
 * re-entry is immediate; cross-thread waits are the stall. */
static std::atomic<uint64_t> g_lock_wait_us{0}, g_lock_wait_max_us{0};
static inline uint64_t mono_us_now() {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000ull +
           (uint64_t)(ts.tv_nsec / 1000);
}
static inline void stat_time_add(uint64_t &total, uint64_t &mx,
                                 uint64_t dt) {
    total += dt; if (dt > mx) mx = dt;
}
struct TimedLock {
    std::unique_lock<std::recursive_mutex> lk;
    explicit TimedLock(std::recursive_mutex &m) {
        /* 0.95: ~20k clock reads/frame at ~10k entries. Fast
         * path: recursive re-entry or uncontended try_lock
         * takes no clock reads; wait stats only on contention. */
        static thread_local int depth = 0;
        if (depth > 0 || m.try_lock()) {
            lk = std::unique_lock<std::recursive_mutex>(m, std::adopt_lock);
            depth++; depth_guard = &depth; return;
        }
        uint64_t t0 = mono_us_now();
        lk = std::unique_lock<std::recursive_mutex>(m);
        depth++; depth_guard = &depth;
        uint64_t dt = mono_us_now() - t0;
        if (dt) {
            g_lock_wait_us.fetch_add(dt);
            uint64_t cur = g_lock_wait_max_us.load();
            while (dt > cur &&
                   !g_lock_wait_max_us.compare_exchange_weak(cur, dt)) {}
        }
    }
    int *depth_guard = nullptr;
    ~TimedLock() { if (depth_guard) (*depth_guard)--; }
};
#define AC4_LOCK() TimedLock _lock(g_mu)

struct BlendParsed {
    bool enable = false, alpha_to_coverage = false, independent = false;
    struct RT { bool enable=false; uint32_t src=2,dst=1,op=1,src_a=2,dst_a=1,op_a=1,mask=0xf; };
    RT rt[8];
};
struct RasterParsed {
    uint32_t fill=3, cull=3; bool front_ccw=false, scissor=false, depth_clip=true;
    int32_t depth_bias=0; float depth_bias_clamp=0, slope_bias=0;
    bool multisample=false, aa_line=false; /* round19 census */
};

enum ResKind { RK_BUFFER, RK_TEXTURE, RK_VIEW, RK_SHADER, RK_LAYOUT, RK_STATE, RK_SWAP };
struct Res {
    ResKind kind = RK_BUFFER;
    id<MTLBuffer> buf = nil;
    id<MTLTexture> tex = nil;
    Ac4BufferDesc bdesc{}; Ac4Tex2DDesc tdesc{}; Ac4SwapDesc sdesc{};
    uint32_t mtl_format = 0; bool astc_placeholder = false;
    bool astc_uploaded = false; /* phase 40: validated ASTC upload
                                 * created the texture (not placeholder) */
    /* view */
    Ac4MetalHandle resource = 0; int view_kind = 0; Ac4ViewDesc vdesc{};
    /* shader */
    int stage = 0; uint32_t fnv = 0; id<MTLFunction> fn = nil;
    uint32_t tg[3] = {64,1,1}; bool placeholder = false;
    /* phase63: shader-declared depth texture / comparison sampler
     * slots parsed from MSL; sampler state comparison flag */
    std::vector<int> depth_tex_slots, cmp_sampler_slots, tex3d_tex_slots; /* phase76 */
    std::vector<int> ms_tex_slots, cube_tex_slots, array_tex_slots; /* phase77 */
    bool buf_lens = false; /* phase77: declares ac4_buf_lens [[buffer(15)]] */
    /* Phase93: declared binding slots from MSL signature;
     * slots_parsed=false keeps exact prior full-scan binds. */
    uint32_t slot_buf_mask = 0, slot_tex_mask = 0, slot_samp_mask = 0;
    bool slots_parsed = false;
    /* Round16 scene census: RDEF class flags + PS color
     * outputs parsed from MSL header; MinLOD store. */
    uint32_t class_flags = 0, color_outputs = 0;
    float min_lod = 0;
    bool bufinfo_count = false; /* phase64: declares uN_count [[buffer(30)]] */
    int bufinfo_slot = -1; /* round17: N in uN_count */
    bool sampler_comparison = false;
    bool meta_restored_once = false; /* 0.94 */
    /* input layout */
    uint32_t elem_count = 0, desc_fnv = 0;
    std::vector<Ac4InputElem> elems; /* phase 58 real elements */
    bool layout_has_inst = false; uint32_t layout_step_max = 0; /* round19 */
    /* state */
    int state_kind = 0; std::vector<uint32_t> words;
    BlendParsed blend; RasterParsed raster;
    /* Phase372 derived pipeline-key cache: words/elems
     * are assigned once at create on this fresh Res and
     * never mutated after publish (grep-proven), so the
     * cached derivations die with the Res; a replace
     * creates a new Res with valid=false. No release/
     * replace sweep needed or wanted. */
    uint32_t blend_words_hash = 0;
    bool blend_words_hash_valid = false;
    uint32_t layout_need[16] = {};
    bool layout_need_valid = false;
    /* Phase374 guard/used derived cache (same class):
     * need_v/need_i/step_i + used-mask from elems. */
    uint32_t guard_need_v[16] = {}, guard_need_i[16] = {},
             guard_step_i[16] = {}, guard_used_mask = 0;
    bool guard_valid = false;
    /* Phase376 class-slot mask cache (372 class):
     * depth/cmp/tex3d/ms/cube/array slot masks derived
     * from the class vectors; invalidated at the only
     * two vector-mutation sites (parse clear, meta
     * restore assign), dies with the Res. */
    uint32_t class_slot_mask[6] = {};
    bool class_mask_valid = false;
    /* Phase378 per-PS census slot cache: pointers to the
     * G.ps_indices/ps_pixels nodes for this fnv + the
     * census gen they were taken in (see header). */
    uint64_t *ps_indices_slot = nullptr;
    uint64_t *ps_pixels_slot = nullptr;
    uint32_t ps_census_fnv = 0;
    uint64_t ps_census_gen = 0;
    id<MTLDepthStencilState> depth_state = nil;
    id<MTLSamplerState> sampler_state = nil;
    /* constant-buffer ring binding recorded at Unmap */
    id<MTLBuffer> ring_buf = nil; uint32_t ring_offset = 0; bool ring_valid = false;
    uint64_t last_map_epoch = 0, last_map_commit = 0; /* phase118 */
    /* texture Map staging */
    std::vector<uint8_t> map_staging; uint32_t map_row_pitch = 0;
    uint64_t content_gen = 1, uid = 0; /* phase105 IB span cache */
    uint64_t tex_bytes = 0;
    uint64_t alloc_bytes = 0; /* round7 buffer alloc incl 64KB pad */
};
using ResPtr = std::shared_ptr<Res>;

struct CbBind { Ac4MetalHandle h=0; id<MTLBuffer> ring=nil; uint32_t ring_off=0; bool ring_valid=false;
    ResPtr res; /* round14: latest-slice lookup without hash */ };
struct VbBind { Ac4MetalHandle h=0; uint32_t stride=0, offset=0;
    ResPtr res; /* round14 */ };

struct Cmd { /* recorded context command (deferred replay) */
    int type = 0; int stage = 0; uint32_t slot = 0;
    std::array<uint32_t,4> a{}; std::array<float,16> f{};
    std::vector<Ac4MetalHandle> hs; std::vector<uint32_t> words;
    std::vector<uint8_t> bytes; int32_t i0 = 0;
};

static std::atomic<uint64_t> g_next_ctx_uid{1};
struct Ctx {
    /* phase382: unique per Ctx object (clear-state /
     * deferred reset assign a fresh Ctx{} = fresh uid);
     * bind_input_gen bumps only on actual VS/PS SRV/
     * sampler or OM UAV handle change in replay. */
    uint64_t ctx_uid = g_next_ctx_uid.fetch_add(1);
    uint64_t bind_input_gen = 0;
    /* phase393: bumps only on actual CS SRV / CS UAV
     * handle change in replay (sole assignment sites).
     * phase418: also bumps on any CS CB/SRV/sampler/UAV
     * re-resolve write or CS CB ring-snapshot change
     * in replay, naming every CS-plan compare input. */
    uint64_t cs_input_gen = 0;
    /* phase395: bumps on every CT_VB re-resolve (sole
     * VB h/res assignment site; phase386 skip = no
     * change, release/replace covered by res_gen). */
    uint64_t vb_input_gen = 0;
    /* phase403: bumps only on an actual fixed-state
     * input change in replay (sole CT_BLEND/CT_DEPTH/
     * CT_RASTER/CT_VP/CT_SC assignment sites). */
    uint64_t fx_input_gen = 0;
    /* phase407: bumps only on an actual rtv/nrtv/dsv
     * change in replay (sole CT_RT/CT_RT_UAV sites). */
    uint64_t rt_input_gen = 0;
    /* phase416: bumps only on an actual VS/PS CbBind
     * change in replay CT_CB (sole assignment site;
     * identical re-set with identical ring snapshot
     * does not bump). */
    uint64_t cb_input_gen = 0;
    Ac4MetalHandle shader[6] = {};
    CbBind cb[6][14];
    Ac4MetalHandle srv[6][64] = {}, sampler[6][16] = {};
    /* Phase84: D3D11 OM (PS) UAV state and CS UAV state are
     * separate (OMGet.../CSGetUnorderedAccessViews). One shared
     * array let every OMSetRenderTargetsAndUAVs overwrite the
     * CS fog UAV: 0.81 dispatch#15/16 uav empty, placeholder
     * bound, GPU hang, tout/present, black. Split them. */
    Ac4MetalHandle om_uav[64] = {}, cs_uav[64] = {};
    /* Phase365 sampler Res cache: filled at CT_SAMPLER
     * set, cleared on release/replace (round14 class). */
    ResPtr sampler_res[6][16];
    Ac4MetalHandle sampler_res_h[6][16] = {};
    /* Phase366 SRV Res+owner cache: filled at CT_SRV
     * set, cleared on release/replace (round14 class). */
    ResPtr srv_res[6][64], srv_owner[6][64];
    Ac4MetalHandle srv_res_h[6][64] = {};
    /* Phase368 CS UAV Res+owner cache: filled at CT_UAV
     * set, cleared on release/replace (round14 class). */
    ResPtr cs_uav_res[64], cs_uav_owner[64];
    Ac4MetalHandle cs_uav_res_h[64] = {};
    /* Phase370 RT/DSV Res+owner cache: 8 RTV + DSV slot8,
     * lazy-filled in effective_rt, cleared release/replace
     * (round14 class). Tex derived fresh from Res. */
    ResPtr rt_res[9], rt_owner[9];
    Ac4MetalHandle rt_res_h[9] = {};
    Ac4MetalHandle layout = 0, blend = 0, depth = 0, raster = 0;
    VbBind vb[16]; Ac4MetalHandle ib = 0; uint32_t ib_format = 42, ib_offset = 0;
    uint32_t topology = 4;
    Ac4MetalHandle rtv[8] = {}; uint32_t nrtv = 0; Ac4MetalHandle dsv = 0;
    float blend_factor[4] = {1,1,1,1}; uint32_t sample_mask = 0xffffffffu;
    uint32_t stencil_ref = 0;
    float vp[16][6] = {}; uint32_t nvp = 0;
    int32_t sc[16][4] = {}; uint32_t nsc = 0;
    bool deferred = false; /* phase 58: record only, encode at Execute */
    std::vector<Cmd> log;
    /* Round14 per-draw Res caches (handle-checked, cleared on
     * release of the handle so reuse cannot serve stale Res;
     * same invalidation class as ib_cache). */
    ResPtr shader_res[6]; Ac4MetalHandle shader_res_h[6] = {};
    ResPtr layout_res, blend_res, depth_res, raster_res, ib_res;
    Ac4MetalHandle layout_res_h=0, blend_res_h=0, depth_res_h=0,
                   raster_res_h=0, ib_res_h=0;
    /* Phase373 eff-stride state_fnv cache: held ResPtr
     * identity + exact strides, census deltas replayed
     * on hit so stride census totals stay identical. */
    ResPtr eff_blend_res, eff_layout_res;
    uint32_t eff_strides[16] = {};
    uint32_t eff_state_fnv = 0;
    uint64_t eff_census[3] = {};
    bool eff_valid = false;
};

struct PipeEntry {
    id<MTLRenderPipelineState> rps = nil;
    id<MTLComputePipelineState> cps = nil;
    uint64_t last_use = 0;
};

struct Global {
    bool inited = false;
    std::atomic<int> background{0}; /* phase60 lifecycle */
    std::atomic<uint64_t> cb_inflight{0}, cb_completed{0}, cb_errors{0}, cb_timeouts{0};
    dispatch_semaphore_t cb_sem = dispatch_semaphore_create(2); /* 0.98 UNDO 0.97 segment commits exactly: sem24+commit every 16 passes made disc1499/tout553/fps1.81/ram2077 vs 0.96 disc374/tout265/fps2.40; restore proven sem2 whole-frame; was sem2 whole-frame UNDO phase86 pacing: 0.87 sem3+300ms present wait+1s commit wait floored scene fps1 (pace 57x~293ms, tout34, blits frozen 3774, frame_p95 1465ms) vs 0.83 fps5; restore proven sem2 */
    /* Phase85 pacing: last <=120 present intervals (ms). */
    uint32_t frame_ms[120] = {}; uint32_t frame_n = 0, frame_head = 0;
    double last_present_t = 0; /* phase61 bound; phase72: 2 not 3, one less queued frame of input lag at 30fps */
    Ac4MetalConfig cfg{};
    std::string archive_path, msl_dir, recipes_seed_path; /* phase88 */
    id<MTLDevice> device = nil;
    id<MTLCommandQueue> queue = nil;
    id<MTLCommandBuffer> cb = nil;
    id<MTLRenderCommandEncoder> renc = nil;
    id<MTLComputeCommandEncoder> cenc = nil;
    id<MTLBlitCommandEncoder> benc = nil;
    Ac4MetalHandle pass_rtv[8] = {}; uint32_t pass_nrtv = 0; Ac4MetalHandle pass_dsv = 0;
    id<MTLTexture> pass_tex[8] = {}; id<MTLTexture> pass_ds_tex = nil; /* 0.96 */
    Ac4MetalHandle swapchain_h = 0; /* phase59 fallback attachment */
    id<MTLBuffer> placeholder_buf = nil; /* phase59 unbound-slot guard */
    id<MTLTexture> placeholder_tex = nil;
    id<MTLTexture> placeholder_depth_tex = nil; /* phase63 */
    id<MTLTexture> placeholder_tex3d = nil; /* phase76 fog volume class */
    id<MTLTexture> placeholder_ms_tex = nil, placeholder_cube_tex = nil,
                   placeholder_array_tex = nil; /* phase77 classes */
    id<MTLSamplerState> placeholder_cmp_sampler = nil; /* phase63 */
    /* Phase 72 bind cache: apply_render_state re-bound every
     * placeholder/CB/SRV/sampler/VB slot on every draw (~124+
     * ObjC encoder calls/draw, ~8k/frame at menu rates) although
     * consecutive draws share most bindings. Cache last-bound
     * identity+offset per slot for the live render encoder and
     * only encode changes; invalidated whenever the encoder ends
     * (Metal bindings do not carry to a new encoder). Exact same
     * final binding state per draw. */
    id<MTLBuffer> bc_vbuf[31] = {}; NSUInteger bc_vbuf_off[31] = {};
    id<MTLBuffer> bc_fbuf[31] = {}; NSUInteger bc_fbuf_off[31] = {};
    id<MTLTexture> bc_vtex[31] = {}; id<MTLTexture> bc_ftex[31] = {};
    id<MTLSamplerState> bc_vsamp[16] = {}; id<MTLSamplerState> bc_fsamp[16] = {};
    bool bc_valid = false;
    /* Phase86 encoder state cache (same invalidation as binds). */
    id<MTLRenderPipelineState> bc_pso = nil;
    id<MTLDepthStencilState> bc_depth = nil;
    uint32_t bc_stencil_ref = 0xffffffffu;
    int bc_cull = -1, bc_winding = -1, bc_fill = -1;
    float bc_dbias = 1e30f, bc_slope = 1e30f, bc_dclamp = 1e30f;
    float bc_blend[4] = {1e30f,1e30f,1e30f,1e30f};
    double bc_vp[6] = {1e30,1e30,1e30,1e30,1e30,1e30};
    int64_t bc_sc[4] = {-1,-1,-1,-1};
    uint32_t bc_lens[2][31] = {}; bool bc_lens_valid[2] = {}; /* round3 */
    /* Phase360 compute-encoder bind cache: impl_dispatch
     * re-encoded every CB/SRV/sampler/UAV/placeholder bind
     * on every dispatch although G.cenc persists across
     * dispatches and Metal compute bindings persist with
     * it (render got this cache in phase72/86, compute
     * never did). Desired-state identity+offset per slot,
     * invalidated in end_encoders with bc_valid. Exact
     * same final binding state per dispatch. */
    id<MTLBuffer> cc_buf[31] = {}; NSUInteger cc_buf_off[31] = {};
    id<MTLTexture> cc_tex[31] = {};
    id<MTLSamplerState> cc_samp[16] = {};
    id<MTLComputePipelineState> cc_pso = nil;
    uint32_t cc_lens[31] = {}; bool cc_lens_valid = false;
    uint32_t cc_bufinfo = 0; bool cc_bufinfo_valid = false;
    bool cc_valid = false;
    std::atomic<uint64_t> gpu_ms_sum{0}, gpu_cb_n{0}, gpu_ms_max{0};
    std::unordered_set<uint64_t> recipe_hashes; /* exact v1 only */
    std::unordered_set<uint64_t> recipe_seed_hashes; /* phase87 v2 */
    bool recipes_loaded = false;
    std::unordered_map<uint32_t, bool> fn_is_placeholder; /* phase63 */
    std::unordered_map<uint32_t, std::vector<int>> depth_slots_by_fnv;
    std::unordered_map<uint32_t, std::vector<int>> cmp_slots_by_fnv;
    std::unordered_map<uint32_t, std::vector<int>> tex3d_slots_by_fnv; /* phase76 */
    std::unordered_map<uint32_t, std::vector<int>> ms_slots_by_fnv,
        cube_slots_by_fnv, array_slots_by_fnv; /* phase77 */
    std::unordered_map<uint32_t, bool> lens_by_fnv; /* phase77 */
    std::unordered_map<uint32_t, std::array<uint32_t,4>> slot_masks_by_fnv; /* phase93 buf/tex/samp/parsed */
    std::unordered_map<uint32_t, uint32_t> class_by_fnv; /* round16 flags|outputs<<8 */
    uint64_t pass_draws = 0; /* phase93 draws in live render pass */
    /* Round13 live-pass census state (counters only): set at
     * encoder creation, judged at end_encoders. */
    uint32_t pass_ncolor = 0, pass_w = 0, pass_h = 0;
    bool pass_has_ds = false, pass_any_load = false,
         pass_any_clear = false, pass_ds_atlas = false,
         pass_first_seen = false, pass_first_vp_full = false,
         pass_first_sc_full = false;
    uint32_t pass_first_verts = 0;
    uint64_t pass_indices = 0, pass_load_bytes = 0;
    uint32_t pass_max_verts = 0, pass_max_inst = 0;
    uint32_t bc_sample_mask = 0xffffffffu; /* round13 census */
    bool bc_sample_mask_valid = false;
    /* Round13 index-buffer resolution cache: exact handle ->
     * buffer; invalidated on release of handle/resource,
     * alias repoint, shutdown. Same invalidation class as
     * find_ctx cache; encoded draw identical either way. */
    Ac4MetalHandle ib_cache_h = 0, ib_cache_res = 0;
    id<MTLBuffer> ib_cache_buf = nil;
    NSUInteger ib_cache_guest_len = 0; /* phase126 */
    bool present_dirty = false; /* phase93 swapchain awaits blit */
    /* phase391 present-source logging state (identity of
     * the last presented texture + log rate limit). */
    Ac4MetalHandle pres_src_h = 0;
    uint64_t pres_src_uid = 0, pres_src_fmt = 0;
    uint64_t pres_src_w = 0, pres_src_hgt = 0;
    const void *pres_src_tex = nullptr;
    uint64_t pres_src_last_log = 0, pres_src_first_err = 0;
    bool pres_src_logged = false;
    /* Phase93 bound 1, round6 bound 2 (cadence model in
     * metal_backend_test): bound 1 caps screen updates at
     * ~1/(2*frame_gpu) because each blit queues behind 2
     * inflight frame CBs and the next blit cannot queue
     * until it completes (D=100ms: 3.3 updates/s; bound 2:
     * 6.7/s; D=300: 1.7 -> 3.4/s). Bound 2 still leaves one
     * drawable of the default 3-pool spare so nextDrawable
     * cannot block the guest behind seconds-long CBs. */
    std::atomic<int> present_cb_inflight{0};
    /* Phase93 per-CB composition snapshot at CB creation. */
    uint64_t cb_snap_passes=0, cb_snap_draws=0, cb_snap_indices=0,
             cb_snap_dispatch=0, cb_snap_copy=0, cb_snap_attach=0,
             cb_snap_binds=0;
    uint64_t cb_snap_maps=0, cb_snap_ring=0, cb_snap_passpix=0; /* phase231 */
    std::unordered_map<uint32_t, int> count_by_fnv; /* phase64; round17 slot */
    std::vector<uint32_t> cs_prev_uav_res; /* round17 hazard */
    CAMetalLayer *layer = nil; /* retained by app shell; assign here */
    id<MTLBinaryArchive> archive = nil;
    id<MTLDepthStencilState> default_depth = nil;
    id<MTLSamplerState> default_sampler = nil;
    std::unordered_map<Ac4MetalHandle, ResPtr> res;
    std::unordered_map<Ac4MetalHandle, std::shared_ptr<Ctx>> ctxs;
    /* Round20: shared_ptr lists -- Execute deep-copied the
     * whole vector<Cmd> (every hs/words/bytes vector) per
     * execute; now it grabs the shared list and replays in
     * place. Release during execute stays safe. */
    std::unordered_map<Ac4MetalHandle,
        std::shared_ptr<std::vector<Cmd>>> lists;
    /* Round20 depth/sampler MTL state cache, exact desc
     * words key (kind in hash + stored words compared). */
    struct StateCacheEnt { int kind; std::vector<uint32_t> words;
        id<MTLDepthStencilState> depth = nil;
        id<MTLSamplerState> sampler = nil; };
    std::unordered_map<uint64_t, std::vector<StateCacheEnt>>
        state_cache;
    std::unordered_map<uint32_t, id<MTLFunction>> fn_by_fnv; /* bake lookup */
    std::unordered_map<uint32_t, std::array<uint32_t,3>> tg_by_fnv;
    std::unordered_map<uint32_t, BlendParsed> blend_by_state_fnv;
    std::unordered_map<uint64_t, PipeEntry> pipelines;
    /* 0.93 prebuild/cache: reusable pass descriptor template
     * (reset every use; encoder creation copies it) + vertex
     * descriptor cache keyed by exact layout inputs. */
    MTLRenderPassDescriptor *pass_desc_template = nil;
    std::unordered_map<std::string, MTLVertexDescriptor*> vtx_desc_cache;
    /* Phase 74: async pipeline compile + queue-poison recovery.
     * Device 0.72: first CS/GS scene frame (presents=2499) GPU
     * page-faulted, then every later cb was SubmissionsIgnored
     * (err 270) = black forever; and 100+ pipelines compiled
     * synchronously on the guest thread mid-load (fps 6.5-13). */
    std::unordered_set<uint64_t> pipe_pending, pipe_failed;
    dispatch_queue_t pipe_queue = dispatch_queue_create(
        "ac4.pipe-compile", DISPATCH_QUEUE_CONCURRENT);
    std::atomic<int> queue_poisoned{0};
    /* 0.97: queue generation (stale poison), segment commits,
     * op ring + fault isolation/quarantine (atomic: completion
     * handler must never take g_mu, commit waits holding it). */
    std::atomic<uint64_t> queue_gen{1};
    uint32_t seg_passes = 0;
    std::atomic<uint32_t> seg_limit{16};
    std::atomic<uint64_t> seg_limit_until{0};
    struct OpEnt { uint32_t kind=0,a=0,b=0,n=0,vbmin=0; }; /* phase121 n=draw size vbmin=smallest bound VB guest bytes */
    OpEnt op_ring[1024]; uint32_t op_n = 0, op_head = 0; /* 0.99 whole frame; phase106 circular, no memmove per op */
    /* 0.99 frame-skip + DontCare-learn + PS pixel census */
    bool skip_encode = false; uint32_t skip_streak = 0;
    int frame_commit_state = 0; /* phase113 0 skip/none 1 committed 2 discarded */
    uint64_t swap415_frame_passes = 0; /* phase415 */
    uint64_t swap910_frame_clears = 0; /* phase910 */
    uint64_t swap910_holds = 0;
    std::atomic<int> swap910_tainted{0};
    int swap415_last_dc = 0;
    std::atomic<uint64_t> swap415_last_fault_pres{0};
    uint64_t swap415_frame_loads = 0; /*1205 logging only*/
    uint64_t swap415_frame_dcs = 0;
    int diag1205_after_nw = 0;
    int diag1205_after_cap = 0;
    char diag1209_prev_outcome = 0; /*1209 logging only*/
    int diag1209_prev_nw = 0;
    int diag1209_prev_cap = 0;
    uint64_t diag1211_last_nw = 0; /*1211 logging only*/
    uint64_t diag1211_last_cap = 0;
    uint64_t diag1208_taint_age = 0; /*1208 logging only*/
    uint64_t diag1207_prev_passes = 0; /*1207 logging only*/
    uint64_t diag1207_prev_clears = 0;
    uint64_t diag1207_prev_loads = 0;
    uint64_t diag1207_prev_dcs = 0;
    int diag1207_prev_fcs = 9;
    int diag1207_prev_taint = 0;
    id<MTLTexture> swap_tex_cached = nil;
    bool skip_hold = false; uint32_t skip_held = 0; /* phase109 */
    std::atomic<uint64_t> gpu_ms_last{0};
    std::atomic<uint64_t> gpu_ms_frame_last{0}; /* phase111 */
    std::unordered_set<uint64_t> dc_sigs;
    std::unordered_set<uint64_t> dc_blacklist; /* phase229 */
    uint64_t dc_gen = 1; /* phase448 verdict cache */
    struct DcVerdict { bool valid=false, apply=false,
        stencil=false, depth=false;
        uint64_t sig=0, gen=0; };
    DcVerdict dc_vcache[256];
    struct ClrKeyEnt { bool valid=false, has_res=false;
        Ac4MetalHandle h=0, res=0;
        uint64_t gen=0, key=0; }; /* phase449 */
    ClrKeyEnt clr_key_cache[512];
    uint64_t pass_sig = 0; bool pass_dc_applied = false;
    bool pass_first_blend_off = false, pass_first_depth_off = false;
    uint32_t pass_first_ps = 0;
    std::unordered_map<uint32_t, uint64_t> ps_pixels;
    std::unordered_map<uint32_t, uint64_t> ps_indices; /* phase104 */
    uint64_t ps_census_gen = 1; /* phase378: bumped on clear */
    /* Phase105 IB span cache: exact key fields stored and
     * compared (a hash collision must never serve a wrong
     * span to the OOB guard). Owner identity + content
     * generation (bumped on Map/Unmap write, unmap_data,
     * UpdateSubresource, copy/copy-region dst, clearUAV)
     * + guest offset/count/index size/strip. */
    struct IbSpan { uint64_t uid=0, gen=0;
        uint64_t guest_off=0; uint32_t indices=0, isz=0;
        bool strip=false, any=false, has_cut=false;
        uint32_t mn=0, mx=0; };
    std::unordered_map<uint64_t, IbSpan> ib_span_cache;
    /* phase392 front cache (see header); cache_gen
     * bumped when the backing map clears. */
    struct IbSpanFront { bool valid=false;
        uint64_t key=0, cache_gen=0; IbSpan e; };
    IbSpanFront ib_span_front[256];
    uint64_t ib_span_cache_gen = 1;
    uint64_t skip_timeout_seen = 0, next_res_uid = 0; /* phase105 */
    /* 1.00 learned store DontCare: per-texture pending-write
     * track (kind 0 color, 1 depth; stencil has its own sig
     * learning below because sampling depth must not mark
     * stencil read and our stencil Load is unconditional).
     * Key = tex ptr mixed with kind; w/h/fmt validate against
     * pointer reuse, release erases. */
    struct StoreTrack { uint32_t w=0,h=0,fmt=0,streak=0;
        bool pending=false, read=false, learned=false,
             applied=false, blacklisted=false; /* phase229 */
        uint64_t bytes=0; };
    std::unordered_map<uint64_t, StoreTrack> store_track;
    /* Phase377: note_tex_read repeat cache (see header).
     * Gen bumped in store_dc_attach + release tex erase,
     * the only store_track mutation sites (grep-proven),
     * so a hit is an exact no-op repeat. */
    uint64_t store_track_gen = 1;
    struct TexReadCache { uint64_t ptr=0, gen=0; };
    TexReadCache tex_read_cache[256];
    std::unordered_map<uint64_t, uint32_t> stencil_unused_streak;
    std::unordered_set<uint64_t> stencil_dc_sigs;
    std::unordered_set<uint64_t> stencil_dc_blacklist; /* phase229 */
    bool pass_stencil_used=false, pass_stencil_dc=false,
         pass_has_stencil=false;
    /* Phase356: depth-unused sig learning, mirror stencil. */
    std::unordered_map<uint64_t, uint32_t> depth_unused_streak;
    std::unordered_set<uint64_t> depth_dc_sigs;
    std::unordered_set<uint64_t> depth_dc_blacklist;
    bool pass_depth_used=false, pass_depth_dc=false;
    /* 1.00 bind-plan skip: last identical declared-bind hash
     * in the live encoder (cleared in end_encoders) + res
     * generation bumped on release (handle-reuse guard). */
    uint64_t bind_plan_hash=0, res_gen=1, bind_plan_gen=0;
    bool bind_plan_valid=false;
    /* phase382: filled-plan identity for the generation
     * shortcut (cleared with bind_plan in end_encoders
     * via bind_plan_valid). */
    uint64_t bp_ctx_uid=0, bp_input_gen=0;
    const void *bp_vs=nullptr, *bp_ps=nullptr;
    /* phase379: last PS UAV block snapshot (live encoder
     * only, cleared with bind_plan in end_encoders). */
    Ac4MetalHandle uav_plan_h[15] = {};
    const void *uav_plan_ps = nullptr;
    uint64_t uav_plan_gen = 0;
    bool uav_plan_valid = false;
    /* phase405: filled-plan identity for the generation
     * shortcut (cleared via uav_plan_valid). */
    uint64_t uav_gen_ctx_uid = 0, uav_gen_input_gen = 0;
    /* phase380: last VB block snapshot (live encoder). */
    Ac4MetalHandle vb_plan_h[16] = {};
    uint32_t vb_plan_off[16] = {}, vb_plan_stride[16] = {};
    const void *vb_plan_res[16] = {};
    uint32_t vb_plan_ring_off[16] = {};
    const void *vb_plan_layout = nullptr;
    uint32_t vb_plan_used = 0;
    uint64_t vb_plan_gen = 0;
    bool vb_plan_valid = false;
    /* phase410: VB-plan gen shortcut identity +
     * global ring generation (bumped at every Res
     * ring_buf/ring_offset/ring_valid mutation). */
    uint64_t vb_gen_ctx_uid = 0, vb_gen_input_gen = 0;
    uint64_t vb_gen_ring_gen = 0, ring_gen = 1;
    /* phase381: last CB block snapshot, VS+PS declared
     * slots only (live encoder, cleared end_encoders).
     * replay = res-cache/stale/red-bind deltas
     * a repeat of the fill would have produced. */
    const void *cb_plan_sh[2] = {};
    const void *cb_plan_ph = nullptr;
    Ac4MetalHandle cb_plan_h[2][14] = {};
    const void *cb_plan_res[2][14] = {};
    const void *cb_plan_ring[2][14] = {};
    uint32_t cb_plan_ring_off[2][14] = {};
    bool cb_plan_ring_valid[2][14] = {};
    const void *cb_plan_bind_ring[2][14] = {};
    uint32_t cb_plan_bind_off[2][14] = {};
    bool cb_plan_bind_valid[2][14] = {};
    uint64_t cb_plan_replay[3] = {};
    uint64_t cb_plan_gen = 0;
    bool cb_plan_valid = false;
    /* phase416: identity the filled CB plan was proven
     * under (see header); masks recorded because a
     * shader Res mask can be rewritten at meta restore. */
    uint64_t cb_gen_ctx_uid = 0, cb_gen_input_gen = 0,
             cb_gen_ring_gen = 0;
    uint32_t cb_plan_mask[2] = {};
    /* phase417: last scene-census verdict (see header).
     * Not encoder-bound; replay = scene_state nocopy/
     * miss deltas a repeat of the fill would produce. */
    Ac4MetalHandle scene_verdict_h[3] = {};
    Ac4MetalHandle scene_verdict_res_h[3] = {};
    const void *scene_verdict_res[3] = {};
    int scene_verdict_cull = 0, scene_verdict_depth = 0;
    bool scene_verdict_blend_on = false;
    uint64_t scene_verdict_replay[2] = {};
    uint64_t scene_verdict_gen = 0;
    bool scene_verdict_valid = false;
    /* phase383: last fixed-state block snapshot (live
     * encoder, cleared end_encoders). replay = census
     * deltas a repeat of the fill would produce. */
    Ac4MetalHandle fx_plan_h[3] = {};
    Ac4MetalHandle fx_plan_res_h[3] = {};
    const void *fx_plan_res[3] = {};
    const void *fx_plan_att = nullptr;
    const void *fx_plan_def_depth = nullptr;
    uint32_t fx_plan_att_w = 0, fx_plan_att_h = 0;
    uint32_t fx_plan_stencil = 0, fx_plan_nvp = 0;
    uint32_t fx_plan_nsc = 0;
    uint32_t fx_plan_bf[4] = {}, fx_plan_vp[6] = {};
    int32_t fx_plan_sc[4] = {};
    bool fx_plan_used_stencil = false;
    bool fx_plan_used_depth = false;
    uint64_t fx_plan_replay[11] = {};
    uint64_t fx_plan_gen = 0;
    bool fx_plan_valid = false;
    /* phase403: gen identity of the fx snapshot. */
    uint64_t fx_gen_ctx_uid = 0, fx_gen_input_gen = 0;
    bool fx_gen_complete = false;
    /* phase384: last-PSO snapshot (see header). Cleared
     * by any render/compute pipeline call + shutdown;
     * replay = res-cache/eff-hash/stride/pipe-hit deltas
     * a repeat of the fill would produce. */
    id<MTLRenderPipelineState> pso_plan_pso = nil;
    uint64_t pso_plan_ctx_uid = 0;
    const void *pso_plan_vs = nullptr, *pso_plan_ps = nullptr;
    const void *pso_plan_vs_fn = nullptr;
    const void *pso_plan_ps_fn = nullptr;
    Ac4MetalHandle pso_plan_layout_h = 0, pso_plan_blend_h = 0;
    Ac4MetalHandle pso_plan_layout_res_h = 0;
    Ac4MetalHandle pso_plan_blend_res_h = 0;
    const void *pso_plan_layout_res = nullptr;
    const void *pso_plan_blend_res = nullptr;
    uint32_t pso_plan_strides[16] = {};
    const void *pso_plan_tex[8] = {};
    const void *pso_plan_ds_tex = nullptr;
    uint32_t pso_plan_nrtv = 0;
    uint64_t pso_plan_replay[6] = {};
    uint64_t pso_plan_gen = 0;
    bool pso_plan_valid = false;
    /* phase409: vb/rt input gens of the PSO snapshot
     * (cleared via pso_plan_valid). */
    uint64_t pso_gen_vb_input_gen = 0;
    uint64_t pso_gen_rt_input_gen = 0;
    /* phase385: last fetch-guard caps snapshot (see
     * header). Not encoder-bound: exact inputs + res_gen
     * prove the caps; replay = guard-hit + vb-res
     * vertex delta + inst vb-res prefix/slot. */
    Ac4MetalHandle guard_plan_layout_h = 0;
    const void *guard_plan_layout = nullptr;
    const void *guard_plan_vs = nullptr;
    const void *guard_plan_vs_fn = nullptr;
    bool guard_plan_generic = false;
    bool guard_plan_generic_from_layout = false;
    Ac4MetalHandle guard_plan_vb_h[16] = {};
    uint32_t guard_plan_vb_off[16] = {};
    uint32_t guard_plan_vb_stride[16] = {};
    const void *guard_plan_vb_res[16] = {};
    const void *guard_plan_vb_ring[16] = {};
    const void *guard_plan_vb_buf[16] = {};
    uint32_t guard_plan_vb_ring_off[16] = {};
    uint32_t guard_plan_vb_bytes[16] = {};
    bool guard_plan_vb_ring_valid[16] = {};
    uint64_t guard_plan_cap_v = 0;
    uint64_t guard_plan_cap_i[16] = {};
    uint32_t guard_plan_step_i[16] = {};
    uint64_t guard_plan_replay[2] = {};
    uint64_t guard_plan_replay_i[16] = {};
    uint64_t guard_plan_gen = 0;
    bool guard_plan_valid = false;
    /* phase413: gen identity of the guard snapshot
     * (cleared via guard_plan_valid). */
    uint64_t guard_gen_ctx_uid = 0;
    uint64_t guard_gen_input_gen = 0;
    uint64_t guard_gen_ring_gen = 0;
    /* phase387: last effective-RT snapshot (see header).
     * Not encoder-bound: exact inputs + res_gen prove the
     * EffRT; replay = rt-cache-hit / eff-tex-reuse deltas
     * a repeat of the fill would produce. Tex fields
     * retain the attachments (bounded 9). */
    uint64_t eff_plan_ctx_uid = 0;
    Ac4MetalHandle eff_plan_rtv[8] = {};
    uint32_t eff_plan_nrtv = 0;
    Ac4MetalHandle eff_plan_dsv = 0;
    Ac4MetalHandle eff_plan_res_h[9] = {};
    const void *eff_plan_res[9] = {};
    const void *eff_plan_owner[9] = {};
    id<MTLTexture> eff_plan_tex[8] = {};
    id<MTLTexture> eff_plan_ds_tex = nil;
    uint64_t eff_plan_replay[2] = {};
    uint64_t eff_plan_gen = 0;
    bool eff_plan_valid = false;
    /* phase407: rt_input_gen of the eff snapshot
     * (cleared via eff_plan_valid). */
    uint64_t eff_gen_input_gen = 0;
    /* phase388: last CS main-bind-loops snapshot (see
     * header). Live compute encoder only (cleared in
     * end_encoders with cc_valid). Tex/buf/sampler
     * fields retain the bound objects (bounded
     * 14+31+15+16); cb_note = buffers the CB loop
     * note_ring_bind'ed, srv/uav tex = note_tex_read
     * set, replay = repeat census deltas (res-cache/
     * stale/srv/samp/csuav hits + srv-buf/
     * uav-tex/uav-buf logical binds). */
    uint64_t cs_plan_ctx_uid = 0;
    const void *cs_plan_cs = nullptr;
    const void *cs_plan_ph_buf = nullptr;
    const void *cs_plan_def_samp = nullptr;
    Ac4MetalHandle cs_plan_cb_h[14] = {};
    const void *cs_plan_cb_res[14] = {};
    const void *cs_plan_cb_ring[14] = {};
    uint32_t cs_plan_cb_ring_off[14] = {};
    bool cs_plan_cb_ring_valid[14] = {};
    const void *cs_plan_cb_bind_ring[14] = {};
    uint32_t cs_plan_cb_bind_off[14] = {};
    bool cs_plan_cb_bind_valid[14] = {};
    id<MTLBuffer> cs_plan_cb_buf[14] = {};
    id<MTLBuffer> cs_plan_cb_note[14] = {};
    Ac4MetalHandle cs_plan_srv_h[31] = {};
    Ac4MetalHandle cs_plan_srv_res_h[31] = {};
    const void *cs_plan_srv_res[31] = {};
    const void *cs_plan_srv_owner[31] = {};
    id<MTLTexture> cs_plan_srv_tex[31] = {};
    id<MTLBuffer> cs_plan_srv_buf[31] = {};
    uint32_t cs_plan_srv_stride[31] = {};
    uint32_t cs_plan_srv_bytes[31] = {};
    uint32_t cs_plan_srv_va[31] = {};
    uint32_t cs_plan_srv_vdim[31] = {};
    uint32_t cs_plan_srv_fmt[31] = {};
    uint32_t cs_plan_srv_kind[31] = {};
    Ac4MetalHandle cs_plan_uav_h[15] = {};
    Ac4MetalHandle cs_plan_uav_res_h[15] = {};
    const void *cs_plan_uav_res[15] = {};
    const void *cs_plan_uav_owner[15] = {};
    id<MTLTexture> cs_plan_uav_tex[15] = {};
    id<MTLBuffer> cs_plan_uav_buf[15] = {};
    uint32_t cs_plan_uav_stride[15] = {};
    uint32_t cs_plan_uav_bytes[15] = {};
    uint32_t cs_plan_uav_va[15] = {};
    uint32_t cs_plan_uav_vdim[15] = {};
    uint32_t cs_plan_uav_fmt[15] = {};
    uint32_t cs_plan_uav_kind[15] = {};
    Ac4MetalHandle cs_plan_samp_h[16] = {};
    Ac4MetalHandle cs_plan_samp_res_h[16] = {};
    const void *cs_plan_samp_res[16] = {};
    id<MTLSamplerState> cs_plan_samp_state[16] = {};
    uint32_t cs_plan_bound[3] = {};
    uint64_t cs_plan_replay[8] = {};
    uint64_t cs_plan_gen = 0;
    bool cs_plan_valid = false;
    /* phase418: gen identity of the cs snapshot
     * (cleared via cs_plan_valid). */
    uint64_t cs_gen_input_gen = 0, cs_gen_ring_gen = 0;
    /* phase389: last CS tail snapshot (see header).
     * Live compute encoder only, hit only on a cs-plan
     * hit; replay = repeat census deltas of the tail
     * (cc hits, bufinfo, ph class counts, wrong-class,
     * uav-missing, srv/samp/csuav/class-mask cache
     * hits, lens clamp). Placeholder identities are
     * compared, not retained (globals own them). */
    const void *cstail_cs = nullptr;
    uint32_t cstail_masks[3] = {};
    bool cstail_parsed = false, cstail_bufinfo = false;
    int cstail_bufinfo_slot = -1;
    bool cstail_lens = false, cstail_placeholder = false;
    uint32_t cstail_class_masks[6] = {};
    const void *cstail_ph[7] = {};
    uint32_t cstail_bound[3] = {};
    uint32_t cstail_srv_vb[15] = {};
    uint32_t cstail_uav_vb[15] = {};
    bool cstail_samp_cmp[16] = {};
    uint64_t cstail_replay[22] = {};
    uint64_t cstail_gen = 0;
    bool cstail_valid = false;
    std::atomic<uint64_t> q_keys[8]{};
    std::atomic<uint64_t> q_gen{0}; /* phase394 */
    struct QPlan { uint64_t key=0, gen=0; bool verdict=false, valid=false; };
    QPlan q_plan[256]; /* phase394 encode-thread only */
    std::atomic<uint64_t> q_fault_keys[8]{};
    std::atomic<uint32_t> q_fault_n[8]{};
    /* Phase 76 fault verdict: last encoded op (kind 1=draw
     * vs/ps fnv, 2=dispatch cs fnv) so a cb page-fault log names
     * the encode stream tail instead of only the present count.
     * 0.74: err=17 at presents2959-3016, scene black+red diagonal
     * after; exact faulting encode was unproven from the log. */
    std::atomic<uint32_t> last_op_kind{0}, last_op_a{0}, last_op_b{0};
    std::atomic<uint64_t> last_op_presents{0};
    std::atomic<int> archive_dirty{0};
    std::atomic<uint64_t> fn_compile_n{0}, fn_compile_us{0}; /* round10 */
    uint64_t last_archive_present = 0;
    std::vector<Ac4PipelineKey> rec_keys; /* phase 29 distinct touched keys */
    /* Phase88: exact-key set beside rec_keys. record_pipeline_key
     * runs on EVERY draw/dispatch (render_pipeline/compute_pipeline)
     * and linearly memcmp-scanned all 674+ recorded keys per call. */
    struct PipeKeyHash { size_t operator()(const Ac4PipelineKey &k) const {
        return (size_t)ac4_metal_pipeline_key_hash(&k); } };
    struct PipeKeyEq { bool operator()(const Ac4PipelineKey &a,
        const Ac4PipelineKey &b) const {
        return !memcmp(&a, &b, sizeof a); } };
    std::unordered_set<Ac4PipelineKey, PipeKeyHash, PipeKeyEq> rec_key_set;
    /* phase379: direct-mapped recorded-key cache in front
     * of rec_key_set (filled only post-insert, set never
     * erased, so hits are recorded forever). */
    Ac4PipelineKey rec_key_cache[256] = {};
    uint64_t rec_key_cache_hash[256] = {};
    bool rec_key_cache_valid[256] = {};
    uint64_t pipe_tick = 0, evictions = 0;
    /* pending clears, keyed by view/swap handle */
    /* Round8: key = resource+mip+slice (was resource alone:
     * mip-chain clears consumed on wrong level); value double
     * so UINT UAV clears keep exact 32-bit values. */
    std::unordered_map<uint64_t, std::array<double,4>> clear_rtv;
    std::unordered_map<uint64_t, std::array<float,3>> clear_dsv; /* depth, stencil, flags */
    /* phase390: clear_gen bumps at every clear-map
     * insert/erase; clr_scan_* caches a no-hit draw
     * scan (see header). */
    uint64_t clear_gen = 1;
    /* phase529: any-clear verdict cache (see header). */
    struct AnyClrEnt { Ac4MetalHandle res = 0;
        uint64_t gen = 0; bool valid = false, value = false; };
    AnyClrEnt anyclr_cache[128];
    bool clr_scan_valid = false;
    uint64_t clr_scan_ctx_uid = 0, clr_scan_input_gen = 0;
    uint64_t clr_scan_clear_gen = 0, clr_scan_res_gen = 0;
    uint64_t clr_scan_replay = 0;
    /* phase393: dispatch twin, cs_input_gen-keyed. */
    bool cs_clr_scan_valid = false;
    uint64_t cs_clr_scan_ctx_uid = 0,
             cs_clr_scan_input_gen = 0;
    uint64_t cs_clr_scan_clear_gen = 0,
             cs_clr_scan_res_gen = 0;
    uint64_t cs_clr_scan_replay = 0;
    /* phase395: cached phase121 vbmin (see header). */
    bool vbmin_plan_valid = false;
    uint64_t vbmin_plan_ctx_uid = 0,
             vbmin_plan_input_gen = 0;
    uint64_t vbmin_plan_res_gen = 0;
    uint32_t vbmin_plan_value = 0;
    /* phase397: cached eff pending-clear verdict. */
    bool eff_clr_valid = false;
    Ac4MetalHandle eff_clr_rtv[8] = {};
    uint32_t eff_clr_nrtv = 0;
    Ac4MetalHandle eff_clr_dsv = 0;
    uint64_t eff_clr_clear_gen = 0, eff_clr_res_gen = 0;
    bool eff_clr_value = false;
    /* phase398: cached scissor-empty verdict. */
    bool sc19_valid = false;
    uint64_t sc19_ctx_uid = 0;
    Ac4MetalHandle sc19_raster = 0, sc19_raster_res_h = 0;
    const void *sc19_raster_res = nullptr;
    uint32_t sc19_nsc = 0;
    int32_t sc19_sc[4] = {};
    const void *sc19_tex = nullptr;
    uint64_t sc19_res_gen = 0;
    bool sc19_value = false;
    /* phase400: placeholder 14/15 plan (see header). */
    bool ph1415_valid = false;
    const void *ph1415_buf = nullptr;
    const void *ph1415_ring[3] = {};
    uint64_t ph1415_ovf_gen = 0;
    /* phase401: cached CS hazard verdict (see header).
     * hz_verdict: 0 prev empty (no census), 1 barrier,
     * 2 none. prev/next are exact resource-key sets. */
    bool hz_valid = false;
    uint64_t hz_ctx_uid = 0, hz_input_gen = 0;
    uint64_t hz_res_gen = 0, hz_replay = 0;
    uint32_t hz_prev[16] = {}, hz_nprev = 0;
    uint32_t hz_next[16] = {}, hz_nnext = 0;
    int hz_verdict = 0;
    /* triple-buffered constant-buffer Map ring */
    id<MTLBuffer> ring[3] = {nil,nil,nil};
    uint32_t ring_seg_bytes = 0, ring_seg = 0, ring_cursor = 0;
    std::atomic<int> ring_inflight[3];
    struct PendingMap { Ac4MetalHandle h=0; uint32_t offset=0, bytes=0, seg=0; bool ring=false;
                        id<MTLBuffer> ovf=nil; /* round2 overflow slice */
                        bool preserve=false; /* round14 READ map: keep ring_valid */
                        bool uploaded=false; /* round14 tex direct upload done */ };
    uint32_t ring_touched_mask = 0; /* round2 segs mapped since commit */
    uint64_t commit_seq_next = 1; /* round2 overflow gen */
    std::atomic<uint64_t> cb_done_upto{0};
    /* 0.92: cb_done_upto was a max, so an out-of-order CB
     * completion let alloc_ring_slice recycle an overflow
     * chunk whose own CB was still in flight (guest then
     * overwrites CB data the GPU is reading). Watermark is
     * now contiguous: completions park in this set until
     * every earlier seq is done. */
    std::mutex cb_done_mu;
    std::unordered_set<uint64_t> cb_done_ahead;
    struct OvfChunk { id<MTLBuffer> buf=nil; uint32_t cursor=0, cap=0;
                      uint64_t gen=0, last_present=0; };
    std::vector<OvfChunk> ovf_chunks; uint64_t ovf_live_bytes = 0;
    /* phase377: bind verdict cache (see note_ring_bind);
     * raw pointer key, no retain; gen bumps at the only
     * two membership sites (push / pressure erase). */
    uint64_t ovf_membership_gen = 1;
    struct OvfBindCache { uintptr_t ptr = 0; uint64_t gen = 0;
                          int32_t idx = -1; };
    OvfBindCache ovf_bind_cache[256];
    std::unordered_map<Ac4MetalHandle, PendingMap> pending_maps;
    uint64_t tex_resident_bytes = 0;
    /* Phase116 whole-game resident texture cache: every ASTC
     * texture is really created+uploaded on first launch;
     * the tail stays resident here (LRU, texture-budget cap)
     * and guest creates adopt it by sidecar fnv instead of
     * re-uploading. Evicted entries were still really built. */
    struct WgTex { id<MTLTexture> tex=nil; uint32_t w=0,h=0,mips=0,
                   slices=0,fmt=0; uint64_t bytes=0;
                   std::list<uint64_t>::iterator lru; };
    std::unordered_map<uint64_t, WgTex> wg_cache;
    std::list<uint64_t> wg_lru; /* front = oldest */
    uint64_t wg_cache_bytes = 0, wg_adopted = 0, wg_evicted = 0;
    /* phase118 wg miss reasons/adopt bytes/resident reload/
     * pressure evictions + map-coalesce opportunity counters
     * + encode epoch (bumped per encoded draw/dispatch). */
    uint64_t wg_miss_mips = 0, wg_miss_fmt = 0, wg_miss_dims = 0,
             wg_miss_noentry = 0, wg_adopt_bytes = 0,
             wg_resident_reloaded = 0, wg_pressure_evicted = 0;
    uint64_t map_coalesce_opp = 0, map_coalesce_bytes = 0;
    uint64_t encode_epoch = 1;
    int pressure_level = 0; /* phase58 memory-pressure guard */
    Ac4MetalStats stats{};
    uint64_t log_throttle = 0;
} G;

void logf_throttled(const char *what, uint32_t a = 0, uint32_t b = 0) {
    /* Phase58 gate (first 3 per reason, then every 1000th);
     * round3: was mutex + unordered_map on EVERY call incl
     * suppressed (class-placeholder loops call per draw/slot).
     * Lock-free open-address slots keyed by string-literal
     * pointer; same counts, same gate (ac4_metal_log_gate).
     * Slot exhaustion (>512 distinct reasons) logs ungated
     * rather than dropping diagnostics. */
    struct Slot { std::atomic<const char *> key{nullptr};
                  std::atomic<uint64_t> n{0}; };
    static Slot slots[512];
    size_t i = (size_t)(((uintptr_t)what >> 4) * 2654435761u) & 511;
    for (int probe = 0; probe < 512; probe++) {
        Slot &sl = slots[(i + probe) & 511];
        const char *k = sl.key.load(std::memory_order_acquire);
        if (k == what) {
            uint64_t n = sl.n.fetch_add(1, std::memory_order_relaxed) + 1;
            if (ac4_metal_log_gate(n))
                fprintf(stderr, "[ac4-metal] %s (%u,%u) x%llu\n",
                        what, a, b, (unsigned long long)n);
            return;
        }
        if (!k) {
            const char *exp = nullptr;
            if (sl.key.compare_exchange_strong(exp, what,
                    std::memory_order_acq_rel)) {
                uint64_t n = sl.n.fetch_add(1,
                    std::memory_order_relaxed) + 1;
                if (ac4_metal_log_gate(n))
                    fprintf(stderr, "[ac4-metal] %s (%u,%u) x%llu\n",
                            what, a, b, (unsigned long long)n);
                return;
            }
            if (exp == what) { probe--; continue; }
        }
    }
    fprintf(stderr, "[ac4-metal] %s (%u,%u) x?\n", what, a, b);
}
ResPtr find_res(Ac4MetalHandle h) {
    auto &g567 = G; /* phase567: refs once */
    if (ac4_metal_reslookuphot_local_nocopy(1)) g567.stats.reslookuphot_local_nocopy++; else g567.stats.reslookuphot_local_miss++;
    if (ac4_metal_resfindhot_local_nocopy(1)) g567.stats.resfindhot_local_nocopy++; else g567.stats.resfindhot_local_miss++; auto it = ac4_metal_res_find_maybe(g567.res.empty() ? 1 : 0) ? g567.res.find(h) : g567.res.end(); /*706*/ return it == g567.res.end() ? nullptr : it->second;
}
/* phase429: raw read, no ResPtr copy (see header);
 * caller holds g_mu, reads fields in-call only. */
Res *find_res_raw(Ac4MetalHandle h) {
    auto &g567 = G; /* phase567: refs once */
    if (ac4_metal_reslookuphot_local_nocopy(1)) g567.stats.reslookuphot_local_nocopy++; else g567.stats.reslookuphot_local_miss++;
    if (ac4_metal_resfindhot_local_nocopy(1)) g567.stats.resfindhot_local_nocopy++; else g567.stats.resfindhot_local_miss++; auto it = ac4_metal_res_find_maybe(g567.res.empty() ? 1 : 0) ? g567.res.find(h) : g567.res.end(); /*706*/
    return it == g567.res.end() ? nullptr : it->second.get();
}
/* Phase361: a create/alias storing a different Res under a
 * handle that is already live (no release in between) left
 * every handle-keyed cache serving the old object: res_gen
 * bumped only in ac4_metal_release, so the bind plan (hash
 * of handle values) hit and skipped SRV/sampler/class-
 * placeholder rebind, keeping the stale -- possibly
 * wrong-class -- texture bound in the live encoder
 * (err10-13 fault class, same stale class round13 fixed
 * for the IB cache on alias repoint only); cached_res
 * slots and CB/VB Res caches likewise. Fresh handle (the
 * normal create) and same-object re-store are exact prior:
 * one hash find per create, no draw-path cost. On replace:
 * bump res_gen (next draw rebinds desired state, bc/cc
 * identity caches encode only real changes), drop IB
 * cache and per-ctx Res caches naming the handle/old
 * object, mirroring the release sweep. Passes kept. */
void note_res_replace(Ac4MetalHandle h, const ResPtr &nw) {
    auto &g567 = G; /* phase567: refs once */
    if (ac4_metal_reslookuphot_local_nocopy(1)) g567.stats.reslookuphot_local_nocopy++; else g567.stats.reslookuphot_local_miss++;
    auto &st525 = g567.stats; /* phase525 */
    if (ac4_metal_resfindhot_local_nocopy(1)) g567.stats.resfindhot_local_nocopy++; else g567.stats.resfindhot_local_miss++; auto it = ac4_metal_res_find_maybe(g567.res.empty() ? 1 : 0) ? g567.res.find(h) : g567.res.end(); /*706*/
    if (!ac4_metal_res_replace_stale(it != g567.res.end(),
                                     it != g567.res.end() &&
                                     it->second == nw))
        return;
    ResPtr old = it->second;
    g567.res_gen++; st525.res_replaces++;
    logf_throttled("res replace stale caches dropped",
                   (uint32_t)h, old ? (uint32_t)old->kind : 0);
    if (g567.ib_cache_h == h || g567.ib_cache_res == h ||
        (old && g567.ib_cache_buf && old->buf == g567.ib_cache_buf)) {
        g567.ib_cache_h = 0; g567.ib_cache_res = 0;
        g567.ib_cache_buf = nil; g567.ib_cache_guest_len = 0; }
    for (auto &kv : g567.ctxs) {
        Ctx &c = *kv.second;
        auto clear_slot = [&](ResPtr &slot, Ac4MetalHandle &slot_h) {
            if (slot_h == h || (old && slot == old)) {
                slot.reset(); slot_h = 0; } };
        for (int i = 0; i < 6; i++)
            clear_slot(c.shader_res[i], c.shader_res_h[i]);
        clear_slot(c.layout_res, c.layout_res_h);
        clear_slot(c.blend_res, c.blend_res_h);
        clear_slot(c.depth_res, c.depth_res_h);
        clear_slot(c.raster_res, c.raster_res_h);
        clear_slot(c.ib_res, c.ib_res_h);
        for (int st = 0; st < 6; st++)
            for (int i = 0; i < 14; i++)
                if (c.cb[st][i].h == h ||
                    (old && c.cb[st][i].res == old))
                    c.cb[st][i].res.reset();
        for (int i = 0; i < 16; i++)
            if (c.vb[i].h == h || (old && c.vb[i].res == old))
                c.vb[i].res.reset();
        for (int st = 0; st < 6; st++) /* phase365 */
            for (int i = 0; i < 16; i++)
                if (c.sampler_res_h[st][i] == h ||
                    (old && c.sampler_res[st][i] == old)) {
                    c.sampler_res[st][i].reset();
                    c.sampler_res_h[st][i] = 0; }
        for (int st = 0; st < 6; st++) /* phase366 */
            for (int i = 0; i < 64; i++)
                if (c.srv_res_h[st][i] == h ||
                    (old && (c.srv_res[st][i] == old ||
                             c.srv_owner[st][i] == old))) {
                    c.srv_res[st][i].reset();
                    c.srv_owner[st][i].reset();
                    c.srv_res_h[st][i] = 0; }
        for (int i = 0; i < 64; i++) /* phase368 */
            if (c.cs_uav_res_h[i] == h ||
                (old && (c.cs_uav_res[i] == old ||
                         c.cs_uav_owner[i] == old))) {
                c.cs_uav_res[i].reset();
                c.cs_uav_owner[i].reset();
                c.cs_uav_res_h[i] = 0; }
        for (int i = 0; i < 9; i++) /* phase370 */
            if (c.rt_res_h[i] == h ||
                (old && (c.rt_res[i] == old ||
                         c.rt_owner[i] == old))) {
                c.rt_res[i].reset();
                c.rt_owner[i].reset();
                c.rt_res_h[i] = 0; }
    }
}
/* Round14: handle-checked Res cache slot. Release clears
 * matching slots in every ctx, so a reused handle value
 * can never resolve to the released resource. */
const ResPtr &cached_res(ResPtr &slot, /* phase446 */
        Ac4MetalHandle &slot_h, Ac4MetalHandle h) {
    auto &g587 = G; /* phase587: refs once */
    if (ac4_metal_lastghot_local_nocopy(1)) g587.stats.lastghot_local_nocopy++; else g587.stats.lastghot_local_miss++;
    auto &st525 = g587.stats; /* phase525 */
    if (h && slot_h == h) { st525.res_cache_hits++; return slot; } /*490 st below*/
    slot = find_res(h); slot_h = h; return slot;
}
/* Phase365: sampler Res via per-ctx cache (filled at set
 * time; lazy fill here covers any missed set path, exact
 * find_res result either way). */
const ResPtr &sampler_res_of(Ctx &c, int stage, int slot) {
    auto &g583 = G; /* phase583: refs once */
    if (ac4_metal_lookup2hot_local_nocopy(1)) g583.stats.lookup2hot_local_nocopy++; else g583.stats.lookup2hot_local_miss++;
    /* phase490: row/slot refs + stats once per slot. */
    auto &st490 = g583.stats;
    if (ac4_metal_rescache_local_nocopy(c.sampler[stage][slot] != 0))
        st490.rescache_local_nocopy++;
    else st490.rescache_local_miss++;
    Ac4MetalHandle h = c.sampler[stage][slot];
    auto &res_row490 = c.sampler_res[stage];
    auto &h_row490 = c.sampler_res_h[stage];
    if (ac4_metal_samp_res_nocopy(h_row490[slot], h)) {
        st490.samp_res_cache_hits++;
        st490.samp_res_nocopy++; /* phase412 */
        return res_row490[slot];
    }
    if (h) { st490.samp_res_cache_miss++;
             st490.samp_res_miss++; }
    res_row490[slot] = find_res(h);
    h_row490[slot] = h;
    return res_row490[slot];
}
/* Phase375: GS/HS shader Res via the round14 shader_res[6]
 * cache (cleared on release + phase361 replace for every
 * stage) instead of find_res per GS-bound draw; lazy fill
 * miss is the exact prior find_res result. Direct slot
 * read, so round14 res_cache_hits is not inflated. */
const ResPtr &stage_res_of(Ctx &c, int stage) { /* phase425 */
    auto &g583 = G; /* phase583: refs once */
    if (ac4_metal_lookup2hot_local_nocopy(1)) g583.stats.lookup2hot_local_nocopy++; else g583.stats.lookup2hot_local_miss++;
    auto &st490 = g583.stats; /* phase490 */
    Ac4MetalHandle h = c.shader[stage];
    auto &res490 = c.shader_res[stage];
    auto &h490 = c.shader_res_h[stage];
    if (ac4_metal_stage_res_nocopy(h490, h)) {
        st490.gshs_cache_hits++;
        st490.gshs_res_nocopy++;
        return res490;
    }
    if (h) { st490.gshs_cache_miss++;
             st490.gshs_res_nocopy_miss++; }
    res490 = find_res(h);
    h490 = h;
    return res490;
}
/* Phase93 round2: pending clears keyed by underlying resource;
 * RTV/SRV/UAV are distinct view handles over one resource, so
 * exact-handle keying missed alias reads and rebinds. */
const Global::ClrKeyEnt &clr_key_entry449(
    Ac4MetalHandle h); /* phase449 fwd */
Ac4MetalHandle res_key(Ac4MetalHandle h) {
    auto &g583 = G; /* phase583: refs once */
    if (ac4_metal_lookup2hot_local_nocopy(1)) g583.stats.lookup2hot_local_nocopy++; else g583.stats.lookup2hot_local_miss++;
    return clr_key_entry449(h).res; /* phase449 */
}
/* Phase371: same key from the phase366/368 cached
 * Res (cleared on release/phase361 replace, so never
 * stale), zero hash finds on hit; miss exact prior. */
Ac4MetalHandle cached_res_key(Ac4MetalHandle cached_h,
        Ac4MetalHandle h, const ResPtr &r) {
    auto &g583 = G; /* phase583: refs once */
    if (ac4_metal_lookup2hot_local_nocopy(1)) g583.stats.lookup2hot_local_nocopy++; else g583.stats.lookup2hot_local_miss++;
    auto &st525 = g583.stats; /* phase525 */
    uint64_t k = ac4_metal_clear_res_key(cached_h, h, r != nullptr,
        r && r->kind == RK_VIEW, r ? r->resource : 0);
    if (k) { st525.clear_res_cache_hits++; /*490*/
             return (Ac4MetalHandle)k; }
    return res_key(h);
}
/* Round8 clear identity for a view/swap handle.
 * phase397: key derived from the caller's single
 * find_res result; clear_key_of was find_res +
 * res_key(h) re-find, identical key by construction. */
uint64_t clear_key_of_res(Ac4MetalHandle h, const Res *r) { /* phase431 */
    uint32_t mip0=0, levels=0, slice0=0, slices=1;
    bool isview481 = r && r->kind == RK_VIEW; /*481*/
    Ac4MetalHandle rres481 = isview481 ? r->resource : 0;
    if (isview481)
        ac4_metal_view_subset(r->view_kind, r->vdesc.dimension,
            r->vdesc.a, r->vdesc.b, r->vdesc.c, r->vdesc.d,
            &mip0, &levels, &slice0, &slices);
    Ac4MetalHandle res = rres481 ? rres481 : h;
    return ac4_metal_clear_key(res, mip0, slice0);
}
uint64_t clear_key_of(Ac4MetalHandle h) {
    return clr_key_entry449(h).key; /* phase449 */
}
const Global::ClrKeyEnt &clr_key_entry449(
        Ac4MetalHandle h) {
    auto &g567 = G; /* phase567: refs once */
    if (ac4_metal_reslookuphot_local_nocopy(1)) g567.stats.reslookuphot_local_nocopy++; else g567.stats.reslookuphot_local_miss++;
    Global::ClrKeyEnt &e = g567.clr_key_cache[
        ac4_metal_clr_key_slot(h)];
    auto &st490 = g567.stats; /* phase490 */
    uint64_t res_gen490 = g567.res_gen;
    if (ac4_metal_clr_key_cache_hit(e.valid, e.h, h,
            e.gen, res_gen490)) {
        st490.clr_key_cache_hits++;
    } else {
        st490.clr_key_cache_miss++;
        Res *r = find_res_raw(h);
        e.has_res = r != nullptr;
        Ac4MetalHandle rres481 = (r && r->kind == RK_VIEW)
            ? r->resource : 0; /*481*/
        e.res = rres481 ? rres481 : h;
        e.key = clear_key_of_res(h, r);
        e.h = h; e.gen = res_gen490; e.valid = true;
    }
    if (ac4_metal_clear_key_nocopy(e.has_res))
        st490.clear_key_nocopy++;
    else st490.clear_key_miss++;
    return e;
}
bool any_clear_for_res(Ac4MetalHandle res) {
    auto &g567 = G; /* phase567: refs once */
    if (ac4_metal_reslookuphot_local_nocopy(1)) g567.stats.reslookuphot_local_nocopy++; else g567.stats.reslookuphot_local_miss++;
    auto &st530 = g567.stats; /* phase530 */
    if (ac4_metal_cbhandhot_local_nocopy(res != 0))
        st530.cbhandhot_local_nocopy++;
    else st530.cbhandhot_local_miss++;
    /* phase529: cached verdict, miss exact prior scan. */
    auto &e529 = g567.anyclr_cache[
        ac4_metal_anyclr_cache_slot(res)];
    if (ac4_metal_anyclr_cache_hit(e529.valid,
            e529.res == res, e529.gen == g567.clear_gen)) {
        st530.anyclr_cache_nocopy++;
        return e529.value; }
    st530.anyclr_cache_miss++;
    bool hit529 = false;
    for (auto &kv : g567.clear_rtv)
        if (ac4_metal_clear_key_res(kv.first) == res) {
            hit529 = true; break; }
    if (!hit529) for (auto &kv : g567.clear_dsv)
        if (ac4_metal_clear_key_res(kv.first) == res) {
            hit529 = true; break; }
    e529.res = res; e529.gen = g567.clear_gen;
    e529.value = hit529; e529.valid = true;
    return hit529;
}
/* Round3: setters call find_ctx per D3D call (~10k/frame);
 * single-entry cache, invalidated where ctxs[h] is replaced
 * (alias_context, shutdown). Same object returned.
 * phase433: raw Ctx* on cache hit, no shared_ptr copy
 * (see header); miss exact prior map find/create. */
static Ac4MetalHandle ctx_cache_h = 0;
static std::shared_ptr<Ctx> ctx_cache_c;
Ctx *find_ctx_raw(Ac4MetalHandle h) {
    auto &g567 = G; /* phase567: refs once */
    if (ac4_metal_reslookuphot_local_nocopy(1)) g567.stats.reslookuphot_local_nocopy++; else g567.stats.reslookuphot_local_miss++;
    auto &st490 = g567.stats; /* phase490 */
    if (ac4_metal_ctx_raw_nocopy(
            h && h == ctx_cache_h && ctx_cache_c)) {
        st490.ctx_raw_nocopy++;
        return ctx_cache_c.get(); }
    st490.ctx_raw_miss++;
    if (!h) { ctx_cache_h = 0; ctx_cache_c.reset(); }
    if (ac4_metal_resfindhot_local_nocopy(1)) g567.stats.resfindhot_local_nocopy++; else g567.stats.resfindhot_local_miss++; auto it = ac4_metal_res_find_maybe(g567.ctxs.empty() ? 1 : 0) ? g567.ctxs.find(h) : g567.ctxs.end(); /*706*/
    std::shared_ptr<Ctx> c;
    if (ac4_metal_ctx_found(it != g567.ctxs.end())) c = it->second;
    else { c = std::make_shared<Ctx>();
        if (ac4_metal_ctxinserthot_local_nocopy(1)) st490.ctxinserthot_local_nocopy++; else st490.ctxinserthot_local_miss++; /*682*/
        if (ac4_metal_ctxstoreassignhot_local_nocopy(1)) st490.ctxstoreassignhot_local_nocopy++; else st490.ctxstoreassignhot_local_miss++; if (ac4_metal_ctxstoreassignhot_maybe(1)) g567.ctxs[h] = c; else g567.ctxs.insert_or_assign(h, c); } /*682*/ /*872 identical store*/
    ctx_cache_h = h; ctx_cache_c = c; return c.get();
}
std::shared_ptr<Ctx> find_ctx(Ac4MetalHandle h) {
    find_ctx_raw(h); return ctx_cache_c; }
void find_ctx_cache_clear() {
    /* alias/shutdown replace map entries; drop cached pair by
     * re-pointing through a sentinel lookup next call. */
    find_ctx_raw(0);
}
/* Resolve view/swap/texture handle to texture + MTL format. */
id<MTLTexture> tex_of(Ac4MetalHandle h, uint32_t *fmt_out = nullptr, ResPtr *owner = nullptr) {
    auto &g567 = G; /* phase567: refs once */
    if (ac4_metal_reslookuphot_local_nocopy(1)) g567.stats.reslookuphot_local_nocopy++; else g567.stats.reslookuphot_local_miss++;
    auto &st525 = g567.stats; /* phase525 */
    if (ac4_metal_reswalkhot_local_nocopy(h != 0))
        st525.reswalkhot_local_nocopy++;
    else st525.reswalkhot_local_miss++;
    /* phase429: raw Res read; owner copy only when
     * wanted, from the same iterator (see header). */
    if (ac4_metal_resfindhot_local_nocopy(1)) g567.stats.resfindhot_local_nocopy++; else g567.stats.resfindhot_local_miss++; auto it = ac4_metal_res_find_maybe(g567.res.empty() ? 1 : 0) ? g567.res.find(h) : g567.res.end(); /*706*/
    if (it == g567.res.end()) return nil;
    Res *r = it->second.get();
    if (!r) return nil; /* exact prior find_res null */
    if (ac4_metal_res_raw_nocopy(1, owner != nullptr))
        st525.res_raw_nocopy++; else st525.res_raw_owner++;
    /* phase490: r fields once per walk level. */
    int kind490 = r->kind; id<MTLTexture> tex490 = r->tex;
    uint32_t fmt490 = r->mtl_format;
    Ac4MetalHandle resource490 = r->resource;
    if (kind490 == RK_VIEW) {
        /* Phase 40: an ASTC-override view owns a real MTL texture
         * view (same ASTC format); bind that, owner still the
         * resource texture. Other views: exact prior recursion. */
        if (tex490) {
            if (owner) *owner = find_res(resource490);
            if (fmt_out) *fmt_out = fmt490;
            return tex490;
        }
        id<MTLTexture> t = tex_of(resource490, fmt_out, owner);
        if (t && fmt_out && fmt490) *fmt_out = fmt490;
        return t;
    }
    if (fmt_out) *fmt_out = fmt490;
    if (owner) *owner = it->second;
    return tex490;
}
id<MTLBuffer> buf_of(Ac4MetalHandle h, ResPtr *owner = nullptr) {
    auto &g567 = G; /* phase567: refs once */
    if (ac4_metal_reslookuphot_local_nocopy(1)) g567.stats.reslookuphot_local_nocopy++; else g567.stats.reslookuphot_local_miss++;
    auto &st525 = g567.stats; /* phase525 */
    if (ac4_metal_resfindhot_local_nocopy(1)) g567.stats.resfindhot_local_nocopy++; else g567.stats.resfindhot_local_miss++; auto it = ac4_metal_res_find_maybe(g567.res.empty() ? 1 : 0) ? g567.res.find(h) : g567.res.end(); /*706*/ /* phase429 raw */
    if (it == g567.res.end()) return nil;
    Res *r = it->second.get();
    if (!r) return nil;
    if (ac4_metal_res_raw_nocopy(1, owner != nullptr))
        st525.res_raw_nocopy++; else st525.res_raw_owner++;
    /* phase490: r fields once per walk level. */
    if (r->kind == RK_VIEW) return buf_of(r->resource, owner);
    id<MTLBuffer> buf490 = r->buf;
    if (owner) *owner = it->second;
    return buf490;
}
/* phase442: tex+buf+tex-owner of one handle in a
 * single raw walk (see header); want_owner selects
 * the exact prior tex_of owner census class. */
struct TexBufRes { id<MTLTexture> tex; id<MTLBuffer> buf;
                   Res *owner; };
TexBufRes tex_buf_of(Ac4MetalHandle h, bool want_owner) {
    auto &g583 = G; /* phase583: refs once */
    if (ac4_metal_lookup2hot_local_nocopy(1)) g583.stats.lookup2hot_local_nocopy++; else g583.stats.lookup2hot_local_miss++;
    TexBufRes out{nil, nil, nullptr};
    Res *r = find_res_raw(h);
    auto &st490 = g583.stats; /* phase490 */
    if (ac4_metal_copy_res_nocopy(r != nullptr))
        st490.copy_res_nocopy++;
    else { st490.copy_res_miss++; return out; }
    uint64_t tex_levels = 0, buf_levels = 0;
    Res *cur = r; /* tex_of walk */
    while (cur && cur->kind == RK_VIEW && !cur->tex) {
        tex_levels++; cur = find_res_raw(cur->resource); }
    if (cur) { tex_levels++; out.tex = cur->tex;
        out.owner = cur->kind == RK_VIEW
            ? find_res_raw(cur->resource) : cur; }
    cur = r; /* buf_of walk */
    while (cur && cur->kind == RK_VIEW) {
        buf_levels++; cur = find_res_raw(cur->resource); }
    if (cur) { buf_levels++; out.buf = cur->buf; }
    st490.res_raw_nocopy += buf_levels +
        (want_owner ? 0 : tex_levels);
    if (want_owner) st490.res_raw_owner += tex_levels;
    return out;
}
/* phase444: tex_of walk from an already-resolved
 * raw Res (see header); res_raw census exact. */
id<MTLTexture> tex_of_raw(Res *r) {
    auto &g583 = G; /* phase583: refs once */
    if (ac4_metal_lookup2hot_local_nocopy(1)) g583.stats.lookup2hot_local_nocopy++; else g583.stats.lookup2hot_local_miss++;
    auto &st525 = g583.stats; /* phase525 */
    while (r) {
        if (ac4_metal_res_raw_nocopy(1, 0))
            st525.res_raw_nocopy++;
        if (r->kind != RK_VIEW) return r->tex;
        if (r->tex) return r->tex;
        r = find_res_raw(r->resource);
    }
    return nil;
}
/* phase445: update buf/tex/owner in one raw walk
 * (see header); census replay exact prior. */
struct UpdRes { id<MTLTexture> tex; id<MTLBuffer> buf;
                Res *owner; };
UpdRes upd_res_of(Ac4MetalHandle h) {
    auto &g583 = G; /* phase583: refs once */
    if (ac4_metal_lookup2hot_local_nocopy(1)) g583.stats.lookup2hot_local_nocopy++; else g583.stats.lookup2hot_local_miss++;
    auto &st528 = g583.stats; /* phase528 */
    if (ac4_metal_updwalkhot_local_nocopy(h != 0))
        st528.updwalkhot_local_nocopy++;
    else st528.updwalkhot_local_miss++;
    UpdRes out{nil, nil, nullptr};
    Res *r = find_res_raw(h);
    if (!ac4_metal_upd_res_nocopy(r != nullptr)) {
        st528.upd_res_miss++; return out; }
    st528.upd_res_nocopy++;
    uint64_t buf_levels = 0, tex_levels = 0;
    Res *tex_owner = nullptr; bool tex_done = false;
    Res *cur = r;
    while (cur) {
        buf_levels++;
        if (!tex_done) {
            tex_levels++;
            if (cur->kind == RK_VIEW && cur->tex) {
                out.tex = cur->tex;
                tex_owner = find_res_raw(cur->resource);
                tex_done = true;
            } else if (cur->kind != RK_VIEW) {
                out.tex = cur->tex; tex_owner = cur;
                tex_done = true; }
        }
        if (cur->kind != RK_VIEW) break;
        cur = find_res_raw(cur->resource);
    }
    if (cur) out.buf = cur->buf;
    out.owner = out.buf ? cur : tex_owner;
    st528.res_raw_owner += buf_levels +
        (out.buf ? 0 : tex_levels);
    return out;
}
/* Phase 75: small SRV/UAV buffers are allocated padded to 64KB
 * (see create_buffer) so a shader index a few elements past the
 * guest end reads/writes zeros instead of GPU page-faulting the
 * whole queue (0.73 rain dispatch err=354). Guest-visible size
 * stays bdesc.byte_width everywhere copies/clears/readback bound
 * by it; only shader addressing sees the pad. */
NSUInteger guest_buf_len(Ac4MetalHandle h, id<MTLBuffer> b) {
    if (!b) return 0;
    Res *owner = find_res_raw(h); /* phase429 */
    while (owner && owner->kind == RK_VIEW)
        owner = find_res_raw(owner->resource);
    if (owner && owner->bdesc.byte_width)
        return std::min<NSUInteger>(owner->bdesc.byte_width, b.length);
    return b.length;
}
/* phase441: raw content_gen bump (see header);
 * caller holds g_mu, owner read/mutated in-call. */
void bump_content_gen_raw(Ac4MetalHandle h) {
    auto &g583 = G; /* phase583: refs once */
    if (ac4_metal_lookup2hot_local_nocopy(1)) g583.stats.lookup2hot_local_nocopy++; else g583.stats.lookup2hot_local_miss++;
    auto &st525 = g583.stats; /* phase525 */
    Res *owner = find_res_raw(h);
    while (owner && owner->kind == RK_VIEW)
        owner = find_res_raw(owner->resource);
    if (ac4_metal_cgen_bump_nocopy(owner != nullptr,
            owner && owner->buf != nil)) {
        owner->content_gen++;
        st525.cgen_res_nocopy++;
    } else st525.cgen_res_miss++;
}
uint32_t hash_words(const uint32_t *w, size_t n, uint32_t seed = 2166136261u) {
    uint32_t h = seed;
    for (size_t i = 0; i < n; i++) { h ^= w[i]; h *= 16777619u; h ^= h >> 13; }
    return h ? h : 1;
}
void record_pipeline_key(const Ac4PipelineKey &k, uint64_t h) {
    auto &g571 = G; /* phase571: refs once */
    if (ac4_metal_reckeyhot_local_nocopy(1)) g571.stats.reckeyhot_local_nocopy++; else g571.stats.reckeyhot_local_miss++;
    auto &st525 = g571.stats; /* phase525 */
    /* Phase88 O(1) exact dedup (see rec_key_set); same recorded
     * set/order/cap as the old linear scan, no behaviour change.
     * Round3: consecutive draws repeat the same key; last-key
     * memcmp skips the set insert attempt (hash+probe/draw).
     * Phase379: non-consecutive repeats (alternating pipelines
     * every draw/dispatch) still paid a second full key hash
     * inside insert plus a set probe, although the caller
     * already hashed the key for pipelines.find and recorded
     * keys are never erased. Direct-mapped slot cache keyed
     * by that hash; hit skips insert exactly, miss is exact
     * prior insert + slot fill. Cap check stays first. */
    if (g571.rec_keys.size() >= 8192) return;
    static Ac4PipelineKey last{}; static bool last_valid = false;
    if (last_valid && !memcmp(&last, &k, sizeof k)) return;
    last = k; last_valid = true;
    uint32_t slot = ac4_metal_rec_key_cache_slot(h);
    int key_eq = g571.rec_key_cache_valid[slot] &&
        g571.rec_key_cache_hash[slot] == h &&
        !memcmp(&g571.rec_key_cache[slot], &k, sizeof k);
    if (ac4_metal_rec_key_cache_hit(
            g571.rec_key_cache_valid[slot],
            g571.rec_key_cache_hash[slot], h, key_eq)) {
        st525.rec_key_cache_hits++; return; }
    st525.rec_key_cache_miss++;
    if (ac4_metal_recemplacehot_local_nocopy(1)) st525.recemplacehot_local_nocopy++; else st525.recemplacehot_local_miss++; if (ac4_metal_reckeysetemplacehot_local_nocopy(1)) st525.reckeysetemplacehot_local_nocopy++; else st525.reckeysetemplacehot_local_miss++; if ((ac4_metal_reckeysetemplacehot_maybe(1) ? g571.rec_key_set.emplace(k) : g571.rec_key_set.insert(k)).second) /*789*/ { if (ac4_metal_recemplacehot_maybe(1)) g571.rec_keys.emplace_back(k); else g571.rec_keys.push_back(k); } /*759 in-place copy, identical key/order*/
    g571.rec_key_cache[slot] = k;
    g571.rec_key_cache_hash[slot] = h;
    g571.rec_key_cache_valid[slot] = true;
}
uint32_t bpp_for_mtl(uint32_t fmt) {
    switch (fmt) {
    case AC4_MTL_R8_UNORM: case AC4_MTL_A8_UNORM: case AC4_MTL_R8_SNORM:
    case AC4_MTL_R8_UINT: case AC4_MTL_R8_SINT: return 1;
    case AC4_MTL_R16_FLOAT: case AC4_MTL_R16_UNORM: case AC4_MTL_RG8_UNORM:
    case AC4_MTL_R16_SNORM: case AC4_MTL_R16_UINT: case AC4_MTL_R16_SINT:
    case AC4_MTL_RG8_SNORM: case AC4_MTL_RG8_UINT: case AC4_MTL_RG8_SINT:
    case AC4_MTL_DEPTH16_UNORM: case AC4_MTL_B5G6R5_UNORM:
    case AC4_MTL_B5G5R5A1_UNORM: return 2;
    case AC4_MTL_R32_FLOAT: case AC4_MTL_R32_UINT: case AC4_MTL_R32_SINT:
    case AC4_MTL_BGRA8_UNORM: case AC4_MTL_BGRA8_UNORM_SRGB:
    case AC4_MTL_RGBA8_UNORM: case AC4_MTL_RGBA8_UNORM_SRGB:
    case AC4_MTL_RGBA8_SNORM: case AC4_MTL_RGBA8_UINT:
    case AC4_MTL_RGBA8_SINT: case AC4_MTL_RGB10A2_UNORM:
    case AC4_MTL_RGB10A2_UINT: case AC4_MTL_RG11B10_FLOAT:
    case AC4_MTL_RGB9E5_FLOAT: case AC4_MTL_RG16_UNORM:
    case AC4_MTL_RG16_SNORM: case AC4_MTL_RG16_UINT:
    case AC4_MTL_RG16_SINT: case AC4_MTL_DEPTH32_FLOAT:
    case AC4_MTL_RG16_FLOAT: return 4; /* round4: RG16F=4B */
    case AC4_MTL_DEPTH32_FLOAT_STENCIL8: return 8; /* padded */
    case AC4_MTL_RGBA16_FLOAT:
    case AC4_MTL_RGBA16_UNORM: case AC4_MTL_RGBA16_SNORM:
    case AC4_MTL_RGBA16_UINT: case AC4_MTL_RGBA16_SINT:
    case AC4_MTL_RG32_FLOAT: case AC4_MTL_RG32_UINT:
    case AC4_MTL_RG32_SINT: return 8;
    case AC4_MTL_RGBA32_FLOAT: case AC4_MTL_RGBA32_UINT:
    case AC4_MTL_RGBA32_SINT: return 16;
    default: return 4;
    }
}
/* phase447: single raw walks (see header). */
static void tb_count447(Res *r) {
    auto &g584 = G; /* phase584: refs once */
    if (ac4_metal_rawownhot_local_nocopy(1)) g584.stats.rawownhot_local_nocopy++; else g584.stats.rawownhot_local_miss++;
    auto &st525 = g584.stats; /* phase525 */
    if (ac4_metal_tb_raw_nocopy(r != nullptr))
        st525.tb_raw_nocopy++;
    else st525.tb_raw_miss++; }
id<MTLBuffer> buf_owner_raw(Ac4MetalHandle h, Res **owner) {
    auto &g584 = G; /* phase584: refs once */
    if (ac4_metal_rawownhot_local_nocopy(1)) g584.stats.rawownhot_local_nocopy++; else g584.stats.rawownhot_local_miss++;
    auto &st525 = g584.stats; /* phase525 */
    Res *cur = find_res_raw(h); tb_count447(cur);
    *owner = nullptr;
    while (cur) {
        st525.res_raw_owner++;
        if (cur->kind != RK_VIEW) { *owner = cur;
            return cur->buf; }
        cur = find_res_raw(cur->resource);
    }
    return nil;
}
id<MTLTexture> tex_owner_raw(Ac4MetalHandle h, Res **owner) {
    auto &g584 = G; /* phase584: refs once */
    if (ac4_metal_rawownhot_local_nocopy(1)) g584.stats.rawownhot_local_nocopy++; else g584.stats.rawownhot_local_miss++;
    auto &st525 = g584.stats; /* phase525 */
    Res *cur = find_res_raw(h); tb_count447(cur);
    *owner = nullptr;
    while (cur) {
        st525.res_raw_owner++;
        if (cur->kind == RK_VIEW && cur->tex) {
            *owner = find_res_raw(cur->resource);
            return cur->tex; }
        if (cur->kind != RK_VIEW) { *owner = cur;
            return cur->tex; }
        cur = find_res_raw(cur->resource);
    }
    return nil;
}
/* phase451: map-family raw walks (see header). */
static void map_count451(Res *r) {
    auto &g584 = G; /* phase584: refs once */
    if (ac4_metal_rawownhot_local_nocopy(1)) g584.stats.rawownhot_local_nocopy++; else g584.stats.rawownhot_local_miss++;
    auto &st525 = g584.stats; /* phase525 */
    if (ac4_metal_map_raw_nocopy(r != nullptr))
        st525.map_raw_nocopy++;
    else st525.map_raw_miss++; }
id<MTLBuffer> map_buf_raw(Ac4MetalHandle h, Res **owner) {
    auto &g584 = G; /* phase584: refs once */
    if (ac4_metal_rawownhot_local_nocopy(1)) g584.stats.rawownhot_local_nocopy++; else g584.stats.rawownhot_local_miss++;
    auto &st525 = g584.stats; /* phase525 */
    Res *cur = find_res_raw(h); map_count451(cur);
    *owner = nullptr;
    while (cur) {
        st525.res_raw_owner++;
        if (cur->kind != RK_VIEW) { *owner = cur;
            return cur->buf; }
        cur = find_res_raw(cur->resource);
    }
    return nil;
}
id<MTLTexture> map_tex_raw(Ac4MetalHandle h, Res **owner) {
    auto &g584 = G; /* phase584: refs once */
    if (ac4_metal_rawownhot_local_nocopy(1)) g584.stats.rawownhot_local_nocopy++; else g584.stats.rawownhot_local_miss++;
    auto &st525 = g584.stats; /* phase525 */
    Res *cur = find_res_raw(h); map_count451(cur);
    *owner = nullptr;
    while (cur) {
        st525.res_raw_owner++;
        if (cur->kind == RK_VIEW && cur->tex) {
            *owner = find_res_raw(cur->resource);
            return cur->tex; }
        if (cur->kind != RK_VIEW) { *owner = cur;
            return cur->tex; }
        cur = find_res_raw(cur->resource);
    }
    return nil;
}
struct TbRaw447 { id<MTLTexture> t; id<MTLBuffer> b;
                  NSUInteger boff; Res *ur; Res *leaf; };
/* mode: 0 = buf iff !t (want_buf), 1 = buf always,
 * 2 = buf only (no tex walk). boff exact
 * buf_view_offset when b non-nil and mode != 2. */
TbRaw447 tex_buf_raw447(Ac4MetalHandle h, int mode,
                        bool want_buf) {
    auto &g584 = G; /* phase584: refs once */
    if (ac4_metal_rawownhot_local_nocopy(1)) g584.stats.rawownhot_local_nocopy++; else g584.stats.rawownhot_local_miss++;
    auto &st528 = g584.stats; /* phase528 */
    TbRaw447 out{nil, nil, 0, nullptr, nullptr};
    Res *r = find_res_raw(h); tb_count447(r);
    out.ur = r;
    if (!r) return out;
    Res *cur = r;
    if (mode != 2) {
        while (cur) {
            st528.res_raw_nocopy++;
            if (cur->kind == RK_VIEW && cur->tex) {
                out.t = cur->tex; break; }
            if (cur->kind != RK_VIEW) {
                out.t = cur->tex; break; }
            cur = find_res_raw(cur->resource);
        }
    }
    bool do_buf = mode == 1 || mode == 2 ||
        (!out.t && want_buf);
    if (do_buf) {
        cur = r;
        while (cur) {
            st528.res_raw_nocopy++;
            if (cur->kind != RK_VIEW) {
                out.leaf = cur; out.b = cur->buf; break; }
            cur = find_res_raw(cur->resource);
        }
    }
    if (out.b && mode != 2 && r->kind == RK_VIEW &&
        r->vdesc.dimension == 1) {
        Res *o = find_res_raw(r->resource);
        uint32_t stride = (o && o->bdesc.stride)
            ? o->bdesc.stride : bpp_for_mtl(r->mtl_format);
        uint64_t off = (uint64_t)r->vdesc.a * stride;
        uint64_t guest = (out.leaf &&
                out.leaf->bdesc.byte_width)
            ? std::min<uint64_t>(
                  out.leaf->bdesc.byte_width,
                  out.b.length)
            : (uint64_t)out.b.length;
        if (off >= guest) {
            logf_throttled(
                "buffer view offset oob, bind 0",
                r->vdesc.a, stride);
        } else out.boff = (NSUInteger)off;
    }
    return out;
}
/* buf + view_len_clamped exact in one walk; also
 * returns num/stride/first/guest/off for clearUAV. */
struct BufLen447 { id<MTLBuffer> b; uint32_t len;
    uint32_t num, stride, first; uint64_t guest;
    NSUInteger off; Res *ur; };
BufLen447 buf_len_raw447(Ac4MetalHandle h) {
    auto &g584 = G; /* phase584: refs once */
    if (ac4_metal_rawownhot_local_nocopy(1)) g584.stats.rawownhot_local_nocopy++; else g584.stats.rawownhot_local_miss++;
    auto &st528 = g584.stats; /* phase528 */
    BufLen447 out{nil, 0, 0, 0, 0, 0, 0, nullptr};
    TbRaw447 tb = tex_buf_raw447(h, 2, true);
    out.b = tb.b; out.ur = tb.ur;
    if (!out.b) return out;
    Res *r = tb.ur;
    if (r && r->kind == RK_VIEW &&
        r->vdesc.dimension == 1) {
        out.num = r->vdesc.b; out.first = r->vdesc.a;
        Res *o = find_res_raw(r->resource);
        out.stride = (o && o->bdesc.stride)
            ? o->bdesc.stride
            : bpp_for_mtl(r->mtl_format);
        uint64_t voff = (uint64_t)r->vdesc.a * out.stride;
        out.guest = (tb.leaf && tb.leaf->bdesc.byte_width)
            ? std::min<uint64_t>(
                  tb.leaf->bdesc.byte_width, out.b.length)
            : (uint64_t)out.b.length;
        if (voff >= out.guest)
            logf_throttled(
                "buffer view offset oob, bind 0",
                r->vdesc.a, out.stride);
        else out.off = (NSUInteger)voff;
    } else {
        out.guest = (tb.leaf && tb.leaf->bdesc.byte_width)
            ? std::min<uint64_t>(
                  tb.leaf->bdesc.byte_width, out.b.length)
            : (uint64_t)out.b.length;
    }
    out.len = ac4_metal_view_len_bytes(
        out.guest, out.off, out.num, out.stride);
    if (out.num && out.stride &&
        (uint64_t)out.len <
            (out.guest > out.off
                 ? out.guest - out.off : 0))
        st528.cs_lens_view_clamp++;
    return out;
}
bool is_depth_fmt(uint32_t fmt) {
    return fmt == AC4_MTL_DEPTH32_FLOAT || fmt == AC4_MTL_DEPTH24_STENCIL8
        || fmt == AC4_MTL_DEPTH16_UNORM
        || fmt == 255; /* legacy baked D24S8 keys */
}
/* Phase 69: formats Metal accepts as a color attachment. A8/ASTC/
 * depth in an RT slot must not attach (validation class); the
 * pipeline format is taken from the actual attachment texture, so
 * sanitize only guards genuinely non-renderable formats. */
bool is_color_rt_fmt(uint32_t fmt) {
    switch (fmt) {
    case AC4_MTL_BGRA8_UNORM: case AC4_MTL_BGRA8_UNORM_SRGB:
    case AC4_MTL_RGBA8_UNORM: case AC4_MTL_RGBA8_UNORM_SRGB:
    case AC4_MTL_RGBA8_SNORM: case AC4_MTL_RGBA8_UINT:
    case AC4_MTL_RGBA8_SINT: case AC4_MTL_RGB10A2_UNORM:
    case AC4_MTL_RGB10A2_UINT: case AC4_MTL_RG11B10_FLOAT:
    case AC4_MTL_RGBA16_FLOAT: case AC4_MTL_RGBA16_UNORM:
    case AC4_MTL_RGBA16_SNORM: case AC4_MTL_RGBA16_UINT:
    case AC4_MTL_RGBA16_SINT: case AC4_MTL_RGBA32_FLOAT:
    case AC4_MTL_RGBA32_UINT: case AC4_MTL_RGBA32_SINT:
    case AC4_MTL_R8_UNORM: case AC4_MTL_R8_SNORM:
    case AC4_MTL_R8_UINT: case AC4_MTL_R8_SINT:
    case AC4_MTL_R16_FLOAT: case AC4_MTL_R16_UNORM:
    case AC4_MTL_R16_SNORM: case AC4_MTL_R16_UINT:
    case AC4_MTL_R16_SINT: case AC4_MTL_RG8_UNORM:
    case AC4_MTL_RG8_SNORM: case AC4_MTL_RG8_UINT:
    case AC4_MTL_RG8_SINT: case AC4_MTL_RG16_FLOAT:
    case AC4_MTL_RG16_UNORM: case AC4_MTL_RG16_SNORM:
    case AC4_MTL_RG16_UINT: case AC4_MTL_RG16_SINT:
    case AC4_MTL_R32_FLOAT: case AC4_MTL_R32_UINT:
    case AC4_MTL_R32_SINT: case AC4_MTL_RG32_FLOAT:
    case AC4_MTL_RG32_UINT: case AC4_MTL_RG32_SINT: return true;
    default: return false; }
}
uint32_t normalize_ds_fmt(uint32_t fmt);
bool is_stencil_fmt(uint32_t fmt){return normalize_ds_fmt(fmt)==AC4_MTL_DEPTH32_FLOAT_STENCIL8;}
bool is_astc_fmt(uint32_t fmt){return ac4_metal_astc_is_any(fmt);} /* round18 incl sRGB */
/* Phase57 pre-fix audit: only formats Metal accepts as color RT on iOS.
 * ASTC/depth/unknown in an RT slot (BC placeholder views, typeless
 * reinterpretation) is a validation-abort class -> BGRA8. */
uint32_t sanitize_rt_fmt(uint32_t fmt){
    return is_color_rt_fmt(fmt) ? fmt : (uint32_t)AC4_MTL_BGRA8_UNORM; }
uint32_t sanitize_ds_fmt(uint32_t fmt){
    fmt=normalize_ds_fmt(fmt);
    return (fmt==AC4_MTL_DEPTH32_FLOAT||fmt==AC4_MTL_DEPTH32_FLOAT_STENCIL8
            ||fmt==AC4_MTL_DEPTH16_UNORM)
        ? fmt : (uint32_t)AC4_MTL_DEPTH32_FLOAT; }
float finite_or(float v,float d){return std::isfinite(v)?v:d;}
uint32_t normalize_ds_fmt(uint32_t fmt) {
    /* MTLPixelFormatDepth24Unorm_Stencil8 (255) is macOS-only; setting it
     * on iOS throws/aborts. Pipeline 11 was the first baked key with
     * ds=255 and bake died there (signal 6). Map to D32F_S8 (260). */
    return fmt == 255 ? (uint32_t)AC4_MTL_DEPTH32_FLOAT_STENCIL8 : fmt;
}

/* ---- encoder / command-buffer lifecycle (mutex held) ---- */
void end_encoders(); /* phase74: queue recovery in ensure_cb */
void commit_cb(bool wait = false);
bool quarantined(uint64_t key) {
    auto &g571 = G; /* phase571: refs once */
    if (ac4_metal_reckeyhot_local_nocopy(1)) g571.stats.reckeyhot_local_nocopy++; else g571.stats.reckeyhot_local_miss++;
    auto &st525 = g571.stats; /* phase525 */
    if (!key) return false;
    /* phase394: verdict cache (see header); miss exact prior */
    uint64_t gen = g571.q_gen.load();
    Global::QPlan &qp = g571.q_plan[ac4_metal_q_plan_slot(key)];
    if (ac4_metal_q_plan_hit(qp.valid, qp.key, key,
            qp.gen, gen)) {
        st525.q_plan_skip++;
        return qp.verdict;
    }
    st525.q_plan_miss++;
    bool v = false;
    for (int i=0;i<8;i++) if (g571.q_keys[i].load()==key) { v = true; break; }
    qp.key = key; qp.gen = gen; qp.verdict = v; qp.valid = true;
    return v;
}
void note_op(uint32_t kind, uint32_t a, uint32_t b,
             uint32_t n = 0, uint32_t vbmin = 0) {
    auto &g566 = G; /* phase566: refs once */
    if (ac4_metal_ensurecb2hot_local_nocopy(kind != 0)) g566.stats.ensurecb2hot_local_nocopy++; else g566.stats.ensurecb2hot_local_miss++;
    auto &st525 = g566.stats; /* phase525 */
    /* phase106: was memmove of 1023 entries on every op once
     * full (~1000 draws/frame); circular overwrite instead.
     * Phase121: n/vbmin name the faulting draw shape. */
    /* phase470: op_n/op_head locals (was 2x/3x). */
    const uint32_t op_n470 = g566.op_n;
    const uint32_t op_head470 = g566.op_head;
    if (op_n470 < 1024) {
        g566.op_ring[(op_head470 + op_n470) & 1023] =
            {kind,a,b,n,vbmin};
        g566.op_n = op_n470 + 1;
    } else {
        g566.op_ring[op_head470] = {kind,a,b,n,vbmin};
        g566.op_head = (op_head470 + 1) & 1023;
        st525.op_ring_wraps++;
    }
}
void maybe_commit_segment() {
    /* 0.98 UNDO 0.97 segment commits exactly (Hamza red line: fix
     * made it worse, undo it): 13096 seg commits flooded inflight,
     * disc 374->1499, tout 265->553, fps 2.40->1.81, ram->2077.
     * Whole-frame commit at present only, proven 0.96 shape.
     * Kept from 0.97: queue-gen poison guard, fault quarantine,
     * pass snapshot, CS desired binds, copy validate (bind/skip
     * gains: skip_pipe 418->174). seg97 verdict commits must read
     * 0 in 0.98 logs, proving the undo. */
    return;
}
void recover_queue_if_poisoned() {
    auto &g566 = G; /* phase566: refs once */
    if (ac4_metal_ensurecb2hot_local_nocopy(1)) g566.stats.ensurecb2hot_local_nocopy++; else g566.stats.ensurecb2hot_local_miss++;
    auto &st525 = g566.stats; /* phase525 */
    const bool poisoned470 = g566.queue_poisoned.exchange(0);
    id<MTLDevice> dev470 = g566.device; /* phase470 */
    if (poisoned470 && dev470) {
        end_encoders(); g566.cb = nil; g566.seg_passes = 0; g566.op_n = 0;
        g566.queue = [dev470 newCommandQueue];
        g566.queue_gen.fetch_add(1);
        fprintf(stderr, "[ac4-metal] command queue recreated after "
                "cb error presents=%llu err=%llu gen=%llu\n",
                (unsigned long long)st525.presents,
                (unsigned long long)g566.cb_errors.load(),
                (unsigned long long)g566.queue_gen.load());
    }
}
id<MTLCommandBuffer> ensure_cb() {
    auto &g566 = G; /* phase566: refs once */
    if (ac4_metal_ensurecb2hot_local_nocopy(1)) g566.stats.ensurecb2hot_local_nocopy++; else g566.stats.ensurecb2hot_local_miss++;
    auto &st511 = g566.stats; /* phase511 */
    auto &cb545 = g566.cb;
    auto &queue545 = g566.queue;
    auto &cb_snap_passes545 = g566.cb_snap_passes;
    auto &cb_snap_draws545 = g566.cb_snap_draws;
    auto &cb_snap_indices545 = g566.cb_snap_indices;
    auto &cb_snap_dispatch545 = g566.cb_snap_dispatch;
    auto &cb_snap_copy545 = g566.cb_snap_copy;
    auto &cb_snap_attach545 = g566.cb_snap_attach;
    auto &cb_snap_binds545 = g566.cb_snap_binds;
    auto &cb_snap_maps545 = g566.cb_snap_maps;
    auto &cb_snap_ring545 = g566.cb_snap_ring;
    auto &cb_snap_passpix545 = g566.cb_snap_passpix;
    auto &op_n545 = g566.op_n;
    if (ac4_metal_ensureflushhot_local_nocopy(cb545 != nil || queue545 != nil))
        st511.ensureflushhot_local_nocopy++;
    else st511.ensureflushhot_local_miss++;
    if (ac4_metal_ensurecbhot_local_nocopy(cb545 != nil || queue545 != nil))
        st511.ensurecbhot_local_nocopy++;
    else st511.ensurecbhot_local_miss++;
    /* Phase 68: log-not-abort sweep. Draw/dispatch encode were
     * guarded (phase63/67); encoder/command-buffer creation,
     * blit/copy/update encode, present and commit were not, so a
     * Metal validation NSException there killed the process at
     * the TitleScreen transition with no marker. Same class,
     * same guard: log, discard the command buffer, guest redraws
     * next present. */
    recover_queue_if_poisoned(); /* 0.97 gen-tagged */
    /* phase470: cb/queue locals after recovery
     * (was cb545 check+assign+return, queue545 2x). */
    id<MTLCommandBuffer> cb470 = cb545;
    id<MTLCommandQueue> queue470 = queue545;
    if (ac4_metal_ensure_local_nocopy(
            cb470 != nil || queue470 != nil))
        st511.ensure_local_nocopy++;
    else st511.ensure_local_miss++;
    if (!cb470 && queue470) {
        /* Phase93 composition snapshot for slow-CB log. */
        cb_snap_passes545 = st511.render_passes;
        cb_snap_draws545 = st511.draws + st511.draw_indexed;
        cb_snap_indices545 = st511.indices_total;
        cb_snap_dispatch545 = st511.dispatches;
        cb_snap_copy545 = st511.copy_bytes;
        cb_snap_attach545 = st511.attach_bytes;
        cb_snap_binds545 = st511.bind_api_calls;
        cb_snap_maps545 = st511.maps; /* phase231 */
        cb_snap_ring545 = st511.ring_alloc_bytes;
        cb_snap_passpix545 = st511.pass_pixels;
        op_n545 = 0; /* 0.97 op ring per CB segment */
        @try { cb470 = [queue470 commandBuffer];
               cb545 = cb470; }
        @catch (NSException *e) {
            fprintf(stderr, "[metal] commandBuffer exception %s\n",
                    e.reason ? e.reason.UTF8String : "?");
            cb545 = nil; cb470 = nil; } }
    return cb470;
}
void end_encoders() {
    auto &g559 = G; /* phase559 */
    if (ac4_metal_endcommit2hot_local_nocopy(1))
        g559.stats.endcommit2hot_local_nocopy++;
    else g559.stats.endcommit2hot_local_miss++;
    auto &st507 = g559.stats; /* phase507 */
    auto &pass_any_clear543 = g559.pass_any_clear;
    auto &pass_ncolor543 = g559.pass_ncolor;
    auto &pass_max_verts543 = g559.pass_max_verts;
    auto &pass_max_inst543 = g559.pass_max_inst;
    auto &pass_ds_atlas543 = g559.pass_ds_atlas;
    auto &pass_indices543 = g559.pass_indices;
    auto &pass_any_load543 = g559.pass_any_load;
    auto &pass_first_verts543 = g559.pass_first_verts;
    auto &pass_first_vp_full543 = g559.pass_first_vp_full;
    auto &pass_first_sc_full543 = g559.pass_first_sc_full;
    auto &pass_load_bytes543 = g559.pass_load_bytes;
    auto &pass_first_seen543 = g559.pass_first_seen;
    auto &pass_first_blend_off543 = g559.pass_first_blend_off;
    auto &pass_first_depth_off543 = g559.pass_first_depth_off;
    auto &dc_sigs543 = g559.dc_sigs;
    auto &dc_blacklist543 = g559.dc_blacklist;
    auto &pass_has_stencil543 = g559.pass_has_stencil;
    auto &pass_stencil_used543 = g559.pass_stencil_used;
    auto &pass_stencil_dc543 = g559.pass_stencil_dc;
    auto &stencil_dc_sigs543 = g559.stencil_dc_sigs;
    auto &stencil_dc_blacklist543 = g559.stencil_dc_blacklist;
    auto &stencil_unused_streak543 = g559.stencil_unused_streak;
    auto &pass_has_ds543 = g559.pass_has_ds;
    auto &pass_depth_used543 = g559.pass_depth_used;
    auto &pass_depth_dc543 = g559.pass_depth_dc;
    auto &depth_dc_sigs543 = g559.depth_dc_sigs;
    auto &depth_dc_blacklist543 = g559.depth_dc_blacklist;
    auto &depth_unused_streak543 = g559.depth_unused_streak;
    auto &dc_gen543 = g559.dc_gen;
    auto &pass_sig543 = g559.pass_sig;
    auto &pass_dc_applied543 = g559.pass_dc_applied;
    auto &pass_first_ps543 = g559.pass_first_ps;
    auto &pass_w543 = g559.pass_w;
    auto &pass_h543 = g559.pass_h;
    auto &bc_valid543 = g559.bc_valid;
    auto &cc_valid543 = g559.cc_valid;
    auto &bind_plan_valid543 = g559.bind_plan_valid;
    auto &uav_plan_valid543 = g559.uav_plan_valid;
    auto &vb_plan_valid543 = g559.vb_plan_valid;
    auto &cb_plan_valid543 = g559.cb_plan_valid;
    auto &fx_plan_valid543 = g559.fx_plan_valid;
    auto &cs_plan_valid543 = g559.cs_plan_valid;
    auto &cstail_valid543 = g559.cstail_valid;
    auto &renc543 = g559.renc;
    auto &pass_nrtv543 = g559.pass_nrtv;
    auto &pass_dsv543 = g559.pass_dsv;
    auto &cenc543 = g559.cenc;
    auto &cs_prev_uav_res543 = g559.cs_prev_uav_res;
    auto &benc543 = g559.benc;
    if (ac4_metal_endencpasshot_local_nocopy(renc543 != nil))
        st507.endencpasshot_local_nocopy++;
    else st507.endencpasshot_local_miss++;
    if (ac4_metal_endenchot_local_nocopy(renc543 != nil))
        st507.endenchot_local_nocopy++;
    else st507.endenchot_local_miss++;
    /* Round13 pass census at encoder end (counters only;
     * judged here because draws-per-pass / post-quad /
     * DontCare-candidate are only known once the pass ends).
     * Clear-restart passes end empty with a consumed clear. */
    /* phase468 HARDER end_encoders locals:
     * pass_sig543 ~23x, g559.pass_draws 6x, dc-learn
     * 6-field sum computed twice, each encoder
     * checked then messaged then nilled. Hoist;
     * sig/draws unmutated until reset below. */
    id<MTLRenderCommandEncoder> renc468 = renc543;
    id<MTLComputeCommandEncoder> cenc468 = cenc543;
    id<MTLBlitCommandEncoder> benc468 = benc543;
    if (ac4_metal_endenc_local_nocopy(
            renc468 != nil || cenc468 != nil ||
            benc468 != nil))
        st507.endenc_local_nocopy++;
    else st507.endenc_local_miss++;
    if (renc468) {
        const uint64_t sig468 = pass_sig543; /*468s*/
        const uint64_t draws468 = g559.pass_draws; /*468d*/
        switch (ac4_metal_pass_draw_bucket(draws468)) {
        case 0: st507.pass_empty++;
            if (pass_any_clear543) st507.pass_clear_only++;
            break;
        case 1: st507.pass_1draw++; break;
        case 2: st507.pass_2_8++; break;
        case 3: st507.pass_9_64++; break;
        default: st507.pass_65p++; break;
        }
        if (ac4_metal_is_post_quad(pass_ncolor543, draws468,
                pass_max_verts543, pass_max_inst543))
            st507.post_quad_passes++;
        if (pass_ds_atlas543) {
            st507.ds_only_atlas_draws += draws468;
            st507.ds_only_atlas_indices += pass_indices543;
        }
        if (ac4_metal_dontcare_candidate(pass_any_load543,
                pass_first_verts543, pass_first_vp_full543,
                pass_first_sc_full543)) {
            st507.dontcare_cand_passes++;
            st507.dontcare_cand_bytes += pass_load_bytes543;
        }
        /* 0.99 learned DontCare load: 0.98 dontcare_cand
         * 71328 passes/97455MB upper bound, attach_ld
         * 161MB/pf. A pass signature (attachment tex set)
         * whose first draw is a fullscreen quad, blend off,
         * full write mask, depth/stencil cannot reject, PS
         * has no discard: loaded color is overwritten unread
         * on every pixel, so next identical pass loads
         * DontCare. Any shape change unlearns. DS load kept. */
        auto dc_sum468 = [&st507]() {
            return st507.dc_learned +
                st507.dc_unlearned +
                st507.stencil_learned +
                st507.stencil_unlearned +
                st507.depth_learned +
                st507.depth_unlearned; };
        uint64_t dc448_learn0 = dc_sum468(); /*448*/
        if (ac4_metal_dclearnorderhot_local_nocopy(1)) st507.dclearnorderhot_local_nocopy++; else st507.dclearnorderhot_local_miss++; /*666*/
        if (sig468 && pass_ncolor543) {
            bool ok = pass_first_seen543 &&
                pass_first_verts543 > 0 && pass_first_verts543 <= 6 &&
                pass_first_vp_full543 && pass_first_sc_full543 &&
                pass_first_blend_off543 && pass_first_depth_off543;
            if (ac4_metal_dclearncounthot_local_nocopy(1)) st507.dclearncounthot_local_nocopy++; else st507.dclearncounthot_local_miss++; if (ac4_metal_dclearnfindhot_local_nocopy(1)) st507.dclearnfindhot_local_nocopy++; else st507.dclearnfindhot_local_miss++; /*800 695*/
            if (ok && !(ac4_metal_dc_learn_count_needed(dc_sigs543.empty() ? 1 : 0) && (ac4_metal_dclearnfindhot_maybe(1) ? dc_sigs543.find(sig468) != dc_sigs543.end() : dc_sigs543.count(sig468) != 0)) &&
                ac4_metal_dc_learn_ok(
                    ac4_metal_dc_learn_count_needed(dc_blacklist543.empty() ? 1 : 0) && (ac4_metal_dclearnfindhot_maybe(1) ? dc_blacklist543.find(sig468) != dc_blacklist543.end() : dc_blacklist543.count(sig468) != 0))) { /*695*/
                if (dc_sigs543.size() > 4096) dc_sigs543.clear();
                if (ac4_metal_dcemplacehot_local_nocopy(1)) st507.dcemplacehot_local_nocopy++; else st507.dcemplacehot_local_miss++; if (ac4_metal_dcemplacehot_maybe(1)) dc_sigs543.emplace(sig468); else dc_sigs543.insert(sig468); /*784*/
                st507.dc_learned++;
            } else if (!ok && pass_first_seen543) {
                if (ac4_metal_dcerasefixhot_local_nocopy(1)) st507.dcerasefixhot_local_nocopy++; else st507.dcerasefixhot_local_miss++; /*703 was invalid if(if( syntax from 699*/
                if (ac4_metal_dc_erase_maybe(dc_sigs543.empty() ? 1 : 0) && dc_sigs543.erase(sig468)) { /*699*/
                /* phase229: contradiction after apply = proven
                 * wrong frame; blacklist, never relearn. */
                if (dc_blacklist543.size() > 4096)
                    dc_blacklist543.clear();
                if (ac4_metal_dcemplacehot_local_nocopy(1)) st507.dcemplacehot_local_nocopy++; else st507.dcemplacehot_local_miss++; if (ac4_metal_dcemplacehot_maybe(1)) dc_blacklist543.emplace(sig468); else dc_blacklist543.insert(sig468); /*784*/
                st507.dc_unlearned++;
                }
            }
        }
        /* 1.00 stencil-unused sig learning (x2, see header). */
        if (ac4_metal_dc_sig_ok(sig468) && pass_has_stencil543) { /*689*/
            if (pass_stencil_used543) {
                if (ac4_metal_dcerasefixhot_local_nocopy(1)) st507.dcerasefixhot_local_nocopy++; else st507.dcerasefixhot_local_miss++; /*703*/
                if (ac4_metal_dc_erase_maybe(stencil_dc_sigs543.empty() ? 1 : 0) && stencil_dc_sigs543.erase(sig468)) { /*699*/
                    if (stencil_dc_blacklist543.size() > 4096)
                        stencil_dc_blacklist543.clear();
                    if (ac4_metal_stdepdcemplacehot_local_nocopy(1)) st507.stdepdcemplacehot_local_nocopy++; else st507.stdepdcemplacehot_local_miss++; if (ac4_metal_stdepdcemplacehot_maybe(1)) stencil_dc_blacklist543.emplace(sig468); else stencil_dc_blacklist543.insert(sig468); /*785*/
                    st507.stencil_unlearned++; }
                if (ac4_metal_streakresethot_local_nocopy(1)) st507.streakresethot_local_nocopy++; else st507.streakresethot_local_miss++; if (ac4_metal_ststreakassignhot_local_nocopy(1)) st507.ststreakassignhot_local_nocopy++; else st507.ststreakassignhot_local_miss++; if (ac4_metal_ststreakassignhot_maybe(1)) stencil_unused_streak543[sig468] = 0; else stencil_unused_streak543.insert_or_assign(sig468, 0); /*689*/ /*873 identical store*/
            } else {
                if (stencil_unused_streak543.size() > 4096) {
                    stencil_unused_streak543.clear();
                    if (ac4_metal_dcclearhot_local_nocopy(1)) st507.dcclearhot_local_nocopy++; else st507.dcclearhot_local_miss++; if (ac4_metal_dcclearhot_maybe(stencil_dc_sigs543.empty() ? 1 : 0)) stencil_dc_sigs543.clear(); /*726*/
                    dc_gen543++; /* phase448 */
                }
                if (ac4_metal_streakinchot_local_nocopy(1)) st507.streakinchot_local_nocopy++; else st507.streakinchot_local_miss++; auto streak_it698 = stencil_unused_streak543.try_emplace(sig468, 0).first; uint32_t st = ac4_metal_streak_next(streak_it698->second); streak_it698->second = st; /*698 try_emplace constructs 0 only when absent, same stored streak*/
                if (ac4_metal_dclearncounthot_local_nocopy(1)) st507.dclearncounthot_local_nocopy++; else st507.dclearncounthot_local_miss++; if (ac4_metal_dclearnfindhot_local_nocopy(1)) st507.dclearnfindhot_local_nocopy++; else st507.dclearnfindhot_local_miss++; /*800 695*/
                if (ac4_metal_stencil_dc_learned(st) &&
                    !(ac4_metal_dc_learn_count_needed(stencil_dc_sigs543.empty() ? 1 : 0) && (ac4_metal_dclearnfindhot_maybe(1) ? stencil_dc_sigs543.find(sig468) != stencil_dc_sigs543.end() : stencil_dc_sigs543.count(sig468) != 0)) &&
                    ac4_metal_dc_learn_ok(
                        ac4_metal_dc_learn_count_needed(stencil_dc_blacklist543.empty() ? 1 : 0) && (ac4_metal_dclearnfindhot_maybe(1) ? stencil_dc_blacklist543.find(sig468) != stencil_dc_blacklist543.end() : stencil_dc_blacklist543.count(sig468) != 0))) { /*695*/
                    if (ac4_metal_stdepdcemplacehot_local_nocopy(1)) st507.stdepdcemplacehot_local_nocopy++; else st507.stdepdcemplacehot_local_miss++; if (ac4_metal_stdepdcemplacehot_maybe(1)) stencil_dc_sigs543.emplace(sig468); else stencil_dc_sigs543.insert(sig468); /*785*/
                    st507.stencil_learned++;
                }
            }
        }
        pass_has_stencil543 = pass_stencil_used543 =
            pass_stencil_dc543 = false;
        /* Phase356 depth-unused sig learning (x2, mirror
         * stencil; contradiction blacklists permanently,
         * phase229 contract). */
        if (ac4_metal_dc_sig_ok(sig468) && pass_has_ds543 && draws468) { /*689*/
            if (pass_depth_used543) {
                if (ac4_metal_dcerasefixhot_local_nocopy(1)) st507.dcerasefixhot_local_nocopy++; else st507.dcerasefixhot_local_miss++; /*703*/
                if (ac4_metal_dc_erase_maybe(depth_dc_sigs543.empty() ? 1 : 0) && depth_dc_sigs543.erase(sig468)) { /*699*/
                    if (depth_dc_blacklist543.size() > 4096)
                        depth_dc_blacklist543.clear();
                    if (ac4_metal_stdepdcemplacehot_local_nocopy(1)) st507.stdepdcemplacehot_local_nocopy++; else st507.stdepdcemplacehot_local_miss++; if (ac4_metal_stdepdcemplacehot_maybe(1)) depth_dc_blacklist543.emplace(sig468); else depth_dc_blacklist543.insert(sig468); /*785*/
                    st507.depth_unlearned++; }
                if (ac4_metal_streakresethot_local_nocopy(1)) st507.streakresethot_local_nocopy++; else st507.streakresethot_local_miss++; if (ac4_metal_depstreakassignhot_local_nocopy(1)) st507.depstreakassignhot_local_nocopy++; else st507.depstreakassignhot_local_miss++; if (ac4_metal_depstreakassignhot_maybe(1)) depth_unused_streak543[sig468] = 0; else depth_unused_streak543.insert_or_assign(sig468, 0); /*689*/ /*874 identical store*/
            } else {
                if (depth_unused_streak543.size() > 4096) {
                    depth_unused_streak543.clear();
                    if (ac4_metal_dcclearhot_maybe(depth_dc_sigs543.empty() ? 1 : 0)) depth_dc_sigs543.clear(); /*726*/
                    dc_gen543++; /* phase448 */
                }
                if (ac4_metal_streakinchot_local_nocopy(1)) st507.streakinchot_local_nocopy++; else st507.streakinchot_local_miss++; auto streak_it698 = depth_unused_streak543.try_emplace(sig468, 0).first; uint32_t st = ac4_metal_streak_next(streak_it698->second); streak_it698->second = st; /*698*/
                if (ac4_metal_dclearncounthot_local_nocopy(1)) st507.dclearncounthot_local_nocopy++; else st507.dclearncounthot_local_miss++; if (ac4_metal_dclearnfindhot_local_nocopy(1)) st507.dclearnfindhot_local_nocopy++; else st507.dclearnfindhot_local_miss++; /*800 695*/
                if (ac4_metal_depth_dc_learned(st) &&
                    !(ac4_metal_dc_learn_count_needed(depth_dc_sigs543.empty() ? 1 : 0) && (ac4_metal_dclearnfindhot_maybe(1) ? depth_dc_sigs543.find(sig468) != depth_dc_sigs543.end() : depth_dc_sigs543.count(sig468) != 0)) &&
                    ac4_metal_dc_learn_ok(
                        ac4_metal_dc_learn_count_needed(depth_dc_blacklist543.empty() ? 1 : 0) && (ac4_metal_dclearnfindhot_maybe(1) ? depth_dc_blacklist543.find(sig468) != depth_dc_blacklist543.end() : depth_dc_blacklist543.count(sig468) != 0))) { /*695*/
                    if (ac4_metal_stdepdcemplacehot_local_nocopy(1)) st507.stdepdcemplacehot_local_nocopy++; else st507.stdepdcemplacehot_local_miss++; if (ac4_metal_stdepdcemplacehot_maybe(1)) depth_dc_sigs543.emplace(sig468); else depth_dc_sigs543.insert(sig468); /*785*/
                    st507.depth_learned++;
                }
            }
        }
        pass_depth_used543 = pass_depth_dc543 = false;
        if (dc_sum468() != dc448_learn0)
            dc_gen543++; /* phase448 learn mutation */
        pass_sig543 = 0; pass_dc_applied543 = false;
        pass_first_blend_off543 = pass_first_depth_off543 = false;
        pass_first_ps543 = 0;
        pass_ncolor543 = 0; pass_w543 = pass_h543 = 0;
        pass_has_ds543 = pass_any_load543 = pass_any_clear543 =
            pass_ds_atlas543 = pass_first_seen543 =
            pass_first_vp_full543 = pass_first_sc_full543 = false;
        pass_first_verts543 = 0;
        pass_indices543 = 0; pass_load_bytes543 = 0;
        pass_max_verts543 = 0; pass_max_inst543 = 0;
    }
    bc_valid543 = false; /* phase72: bindings die with the encoder */
    cc_valid543 = false; /* phase360: compute binds likewise */
    bind_plan_valid543 = false; /* 1.00 */
    uav_plan_valid543 = false; /* phase379 */
    vb_plan_valid543 = false; /* phase380 */
    cb_plan_valid543 = false; /* phase381 */
    fx_plan_valid543 = false; /* phase383 */
    cs_plan_valid543 = false; /* phase388 */
    cstail_valid543 = false; /* phase389 */
    @try { if (renc468) [renc468 endEncoding]; }
    @catch (NSException *e) { fprintf(stderr,"[metal] renc endEncoding exception %s\n",e.reason?e.reason.UTF8String:"?"); }
    renc543 = nil; pass_nrtv543 = 0; pass_dsv543 = 0;
    @try { if (cenc468) [cenc468 endEncoding]; }
    @catch (NSException *e) { fprintf(stderr,"[metal] cenc endEncoding exception %s\n",e.reason?e.reason.UTF8String:"?"); }
    cenc543 = nil; if (ac4_metal_csprevclearhot_local_nocopy(1)) st507.csprevclearhot_local_nocopy++; else st507.csprevclearhot_local_miss++; if (ac4_metal_csprevclearhot_maybe(cs_prev_uav_res543.empty() ? 1 : 0)) cs_prev_uav_res543.clear(); /*718 round17*/
    @try { if (benc468) [benc468 endEncoding]; }
    @catch (NSException *e) { fprintf(stderr,"[metal] benc endEncoding exception %s\n",e.reason?e.reason.UTF8String:"?"); }
    benc543 = nil;
}
void discard_cb_after_exception(const char *where, NSException *e) {
    auto &g571 = G; /* phase571: refs once */
    if (ac4_metal_reckeyhot_local_nocopy(1)) g571.stats.reckeyhot_local_nocopy++; else g571.stats.reckeyhot_local_miss++;
    auto &st525 = g571.stats; /* phase525 */
    AC4Marker("[ac4-metal] stage %s encode exception skipped "
              "presents=%llu draws=%llu indexed=%llu: %s\n",
              where, (unsigned long long)st525.presents,
              (unsigned long long)st525.draws,
              (unsigned long long)st525.draw_indexed,
              e.reason ? e.reason.UTF8String : "?");
    end_encoders();
    if (g571.cb) { g571.cb = nil; g571.seg_passes = 0; g571.op_n = 0;
                 st525.background_discards++; }
}
/* 0.92 contiguous CB-done watermark (see Global). Called
 * from completion handlers and from the commit-exception
 * path (handler never fires there; without this the
 * watermark would stall and overflow recycling stop). */
void mark_cb_done(uint64_t commit_seq) {
    auto &g571 = G; /* phase571: refs once */
    if (ac4_metal_reckeyhot_local_nocopy(1)) g571.stats.reckeyhot_local_nocopy++; else g571.stats.reckeyhot_local_miss++;
    std::lock_guard<std::mutex> lk(g571.cb_done_mu);
    uint64_t done = g571.cb_done_upto.load();
    if (commit_seq <= done) return;
    if (commit_seq > done + 1) {
        if (ac4_metal_cbdonefixhot_local_nocopy(1)) g571.stats.cbdonefixhot_local_nocopy++; else g571.stats.cbdonefixhot_local_miss++; if (ac4_metal_cbdonefixhot_maybe(1)) g571.cb_done_ahead.emplace(commit_seq); else g571.cb_done_ahead.insert(commit_seq); return; } /*788*/
    done = commit_seq;
    if (ac4_metal_cbdonehot_local_nocopy(1)) g571.stats.cbdonehot_local_nocopy++; else g571.stats.cbdonehot_local_miss++; /*697 788 was undefined st525*/
    while (ac4_metal_cb_done_ahead_maybe(g571.cb_done_ahead.empty() ? 1 : 0) && g571.cb_done_ahead.erase(done + 1)) done++; /*697 empty erase is exactly 0*/
    g571.cb_done_upto.store(done);
}
void commit_cb(bool wait) {
    auto &g559 = G; /* phase559 */
    if (ac4_metal_endcommit2hot_local_nocopy(1))
        g559.stats.endcommit2hot_local_nocopy++;
    else g559.stats.endcommit2hot_local_miss++;
    auto &st509 = g559.stats; /* phase509 */
    auto &cb544 = g559.cb;
    auto &background544 = g559.background;
    auto &ring_touched_mask544 = g559.ring_touched_mask;
    auto &seg_passes544 = g559.seg_passes;
    auto &op_n544 = g559.op_n;
    auto &frame_commit_state544 = g559.frame_commit_state;
    auto &skip_encode544 = g559.skip_encode;
    auto &cb_snap_draws544 = g559.cb_snap_draws;
    auto &cb_snap_dispatch544 = g559.cb_snap_dispatch;
    auto &cb_sem544 = g559.cb_sem;
    auto &cb_timeouts544 = g559.cb_timeouts;
    auto &cb_inflight544 = g559.cb_inflight;
    auto &ring_seg544 = g559.ring_seg;
    auto &commit_seq_next544 = g559.commit_seq_next;
    auto &ring_inflight544 = g559.ring_inflight;
    auto &cb_snap_passes544 = g559.cb_snap_passes;
    auto &cb_snap_indices544 = g559.cb_snap_indices;
    auto &cb_snap_copy544 = g559.cb_snap_copy;
    auto &cb_snap_attach544 = g559.cb_snap_attach;
    auto &cb_snap_binds544 = g559.cb_snap_binds;
    auto &cb_snap_maps544 = g559.cb_snap_maps;
    auto &cb_snap_ring544 = g559.cb_snap_ring;
    auto &cb_snap_passpix544 = g559.cb_snap_passpix;
    auto &queue_gen544 = g559.queue_gen;
    auto &op_ring544 = g559.op_ring;
    auto &op_head544 = g559.op_head;
    auto &last_op_kind544 = g559.last_op_kind;
    auto &last_op_a544 = g559.last_op_a;
    auto &last_op_b544 = g559.last_op_b;
    auto &last_op_presents544 = g559.last_op_presents;
    if (ac4_metal_cbcommithot_local_nocopy(cb544 != nil))
        st509.cbcommithot_local_nocopy++;
    else st509.cbcommithot_local_miss++;
    if (ac4_metal_commithot_local_nocopy(cb544 != nil))
        st509.commithot_local_nocopy++;
    else st509.commithot_local_miss++;
    end_encoders();
    /* phase469 HARDER commit_cb locals: cb544
     * checked 3x then messaged 3x, op_head544 per
     * op-ring copy element, handler buf GPU
     * start/end 3x each + buf.error 6x, op entry
     * kind/a/b/n re-read per fault-loop element.
     * Hoist; same CB/object/values/order. */
    id<MTLCommandBuffer> cb469 = cb544;
    if (ac4_metal_commitcb_local_nocopy(cb469 != nil))
        st509.commitcb_local_nocopy++;
    else st509.commitcb_local_miss++;
    if (cb469 && background544.load()) {
        /* Phase 60: never submit GPU work from background
         * (0.58 log: repeated kIOGPUCommandBufferCallbackError
         * BackgroundExecutionNotPermitted). Discard encoded
         * work; guest state/CPU uploads are unaffected and the
         * next foreground present redraws. */
        cb544 = nil; ring_touched_mask544 = 0; /* round2 */
        seg_passes544 = 0; op_n544 = 0;
        st509.background_discards++;
        frame_commit_state544 = 2; st509.log113_frame_discarded++;
        return;
    }
    if (cb469 && !wait && ac4_metal_skip_cb_drop(skip_encode544,
            st509.draws + st509.draw_indexed - cb_snap_draws544,
            st509.dispatches - cb_snap_dispatch544)) {
        /* phase112: inert skip frame, see header. No sem
         * wait (no tout), no GPU queue slot, no stale clear
         * executing after the real frame. Copies in it were
         * already timeout-discarded in 1.10 (tout138). */
        cb544 = nil; ring_touched_mask544 = 0;
        seg_passes544 = 0; op_n544 = 0;
        st509.skip_cb_dropped++;
        frame_commit_state544 = 0; /* last good frame may blit */
        return;
    }
    if (cb469) {
        /* Phase 61: bound in-flight command buffers (max 3).
         * 0.58/0.59 both died silently at the logo->TitleScreen
         * transition with no signal/crash line, RAM far from cap:
         * unbounded GPU submission accumulating during streaming
         * is the adjacent proven-risk class. On timeout discard
         * this buffer instead of submitting more work to a
         * stalled GPU; guest redraws next present. Completion
         * handlers take no lock, so waiting here cannot deadlock
         * against them. */
        uint64_t commit_t0 = mono_us_now();
        long commit_wait_rc = dispatch_semaphore_wait(cb_sem544,
                dispatch_time(DISPATCH_TIME_NOW, 200000000));
        stat_time_add(st509.commit_wait_us,
                      st509.commit_wait_max_us,
                      mono_us_now() - commit_t0);
        if (commit_wait_rc != 0) { /* phase92 UNDO phase91 2s wait exactly: 0.89 proof fps0.5 frame_p95 2090ms tout52 err5 gpu_ms_max9879 black diagonal vs 0.88 fps3.5 blocks; the 2s backpressure floored fps and fixed nothing, so restore proven 200ms bound. Per-CB last_op + gpu_ms guard logging kept (judged useful, not harmful). */
            cb_timeouts544.fetch_add(1);
            fprintf(stderr, "[ac4-metal] cb bound timeout inflight=%llu "
                    "presents=%llu; discarding\n",
                    (unsigned long long)cb_inflight544.load(),
                    (unsigned long long)st509.presents);
            cb544 = nil; ring_touched_mask544 = 0; /* round2 */
            seg_passes544 = 0; op_n544 = 0;
            st509.seg_discards++; /* 0.97 tail segment only */
            frame_commit_state544 = 2; st509.log113_frame_discarded++;
            return;
        }
        /* Phase93 round2: tag every seg mapped into this CB
         * (slices may span segs), not only the current seg. */
        uint32_t seg_mask = ring_touched_mask544 | (1u << ring_seg544);
        ring_touched_mask544 = 0;
        uint64_t commit_seq = commit_seq_next544++;
        for (int i = 0; i < 3; i++)
            if (seg_mask & (1u << i)) ring_inflight544[i].fetch_add(1);
        cb_inflight544.fetch_add(1);
        /* Phase 67 discriminating markers: cb sequence + presents at
         * commit, completion sampled, error always (cap 20), flushed.
         * Silent-kill cause unproven; these separate GPU error /
         * stall / never-completed at the TitleScreen transition. */
        static std::atomic<uint64_t> cb_seq{0};
        uint64_t seq = cb_seq.fetch_add(1) + 1;
        uint64_t pres = st509.presents;
        /* phase91 logging only: capture last_op at commit; the
         * error handler reading the live atomics named a later
         * frame's final quad (2ff7cec1) every time in 0.88. */
        /* Phase93: this CB's encoded composition; slow-CB log
         * in the handler separates pass-traffic vs indices vs
         * copy vs dispatch as the seconds-long GPU hog. */
        uint64_t c_passes = st509.render_passes - cb_snap_passes544;
        uint64_t c_draws = st509.draws + st509.draw_indexed
                           - cb_snap_draws544;
        uint64_t c_indices = st509.indices_total - cb_snap_indices544;
        uint64_t c_dispatch = st509.dispatches - cb_snap_dispatch544;
        uint64_t c_copy_mb = (st509.copy_bytes - cb_snap_copy544) >> 20;
        uint64_t c_attach_mb = (st509.attach_bytes - cb_snap_attach544) >> 20;
        uint64_t c_binds = st509.bind_api_calls - cb_snap_binds544;
        uint64_t c_maps = st509.maps - cb_snap_maps544; /* phase231 */
        uint64_t c_ring_kb =
            (st509.ring_alloc_bytes - cb_snap_ring544) >> 10;
        uint64_t c_passpix_k =
            (st509.pass_pixels - cb_snap_passpix544) >> 10;
        uint64_t cb_gen = queue_gen544.load(); /* 0.97 */
        uint32_t seg_passes_done = seg_passes544; seg_passes544 = 0;
        (void)seg_passes_done;
        struct OpsCap { Global::OpEnt v[1024]; } ops_cap;
        uint32_t ops_n = op_n544;
        const uint32_t op_head469 = op_head544;
        for (uint32_t i=0;i<ops_n;i++)
            ops_cap.v[i] = op_ring544[(op_head469 + i) & 1023];
        op_n544 = 0; op_head544 = 0;
        uint32_t lop_kind = last_op_kind544.load();
        uint32_t lop_a = last_op_a544.load(), lop_b = last_op_b544.load();
        uint64_t lop_pres = last_op_presents544.load();
        [cb469 addCompletedHandler:^(id<MTLCommandBuffer> buf) {
            auto &g590 = G; /* phase590: refs once in-handler */
            auto &st530 = g590.stats; /* phase530 in-handler */
            if (ac4_metal_cbhandlerhot_local_nocopy(1)) g590.stats.cbhandlerhot_local_nocopy++; else g590.stats.cbhandlerhot_local_miss++;
            const double gpu_end469 = buf.GPUEndTime;
            auto &gpu_ms_sum544h = g590.gpu_ms_sum;
            auto &gpu_cb_n544h = g590.gpu_cb_n;
            auto &gpu_ms_last544h = g590.gpu_ms_last;
            auto &gpu_ms_frame_last544h = g590.gpu_ms_frame_last;
            auto &gpu_ms_max544h = g590.gpu_ms_max;
            auto &swap415_last_fault_pres544h = g590.swap415_last_fault_pres;
            auto &swap910_tainted544h = g590.swap910_tainted; /*910*/
            auto &queue_gen544h = g590.queue_gen;
            auto &queue_poisoned544h = g590.queue_poisoned;
            auto &seg_limit544h = g590.seg_limit;
            auto &seg_limit_until544h = g590.seg_limit_until;
            auto &q_fault_keys544h = g590.q_fault_keys;
            auto &q_fault_n544h = g590.q_fault_n;
            auto &q_keys544h = g590.q_keys;
            auto &q_gen544h = g590.q_gen;
            auto &cb_errors544h = g590.cb_errors;
            auto &cb_completed544h = g590.cb_completed;
            auto &cb_inflight544h = g590.cb_inflight;
            auto &ring_inflight544h = g590.ring_inflight;
            auto &cb_sem544h = g590.cb_sem;
            const double gpu_start469 = buf.GPUStartTime;
            NSError *err469 = buf.error; /*469e*/
            if (gpu_end469 > gpu_start469 &&
                gpu_end469 - gpu_start469 < 10.0) {
                /* phase91: 0.88 gpu_ms_max=6148139792071 (epoch
                 * minus near-zero start on error CBs) poisoned
                 * the verdict; reject implausible spans. */
                uint64_t gms = (uint64_t)((gpu_end469 -
                    gpu_start469) * 1000.0);
                gpu_ms_sum544h.fetch_add(gms); gpu_cb_n544h.fetch_add(1); gpu_ms_last544h.store(gms);
                if (ac4_metal_frame_cb(c_passes)) { /* phase111 */
                    gpu_ms_frame_last544h.store(gms);
                    st530.frame_gpu_ms_last = gms;
                } else st530.tiny_cb_completions++;
                uint64_t cur = gpu_ms_max544h.load();
                while (gms > cur && !gpu_ms_max544h.compare_exchange_weak(cur, gms)) {}
                if (gms > st530.log113_worst_gpu_ms) {
                    st530.log113_worst_gpu_ms = gms;
                    st530.log113_worst_seq = seq;
                    st530.log113_worst_present = pres;
                    st530.log113_worst_passes = c_passes;
                    st530.log113_worst_draws = c_draws;
                    st530.log113_worst_attach_mb = c_attach_mb;
                    st530.log113_worst_binds = c_binds;
                    /* phase231: full worst-CB composition +
                     * top op key by indices (op ring). */
                    st530.log231_worst_indices = c_indices;
                    st530.log231_worst_dispatch = c_dispatch;
                    st530.log231_worst_copy_mb = c_copy_mb;
                    st530.log231_worst_passpix_k = c_passpix_k;
                    st530.log231_worst_maps = c_maps;
                    st530.log231_worst_ring_kb = c_ring_kb;
                    { uint64_t keys[1024]; uint32_t ns[1024];
                      for (uint32_t i = 0; i < ops_n; i++) {
                          const Global::OpEnt &o469 =
                              ops_cap.v[i];
                          keys[i] = o469.kind == 2
                              ? (0x8000000000000000ull |
                                 o469.a)
                              : (((uint64_t)o469.a << 32) |
                                 o469.b);
                          ns[i] = o469.n; }
                      uint64_t tk = 0, ti = 0;
                      uint64_t td = ac4_metal_op_top(keys, ns,
                          ops_n, &tk, &ti);
                      st530.log231_worst_topkey = tk;
                      st530.log231_worst_top_draws = td;
                      st530.log231_worst_top_indices = ti; } }
                if (gms > 100) { /* phase93 slow-CB composition */
                    static std::atomic<uint64_t> slow_n{0};
                    uint64_t sn = slow_n.fetch_add(1) + 1;
                    if (sn <= 40 || sn % 20 == 0)
                        fprintf(stderr, "[ac4-metal] slow cb seq=%llu "
                            "presents=%llu gpu_ms=%llu passes=%llu "
                            "draws=%llu indices=%llu dispatch=%llu "
                            "copy_mb=%llu attach_mb=%llu binds=%llu "
                            "passpix_k=%llu maps=%llu ring_kb=%llu "
                            "last_op=%u/%08x/%08x\n",
                            (unsigned long long)seq,
                            (unsigned long long)pres,
                            (unsigned long long)gms,
                            (unsigned long long)c_passes,
                            (unsigned long long)c_draws,
                            (unsigned long long)c_indices,
                            (unsigned long long)c_dispatch,
                            (unsigned long long)c_copy_mb,
                            (unsigned long long)c_attach_mb,
                            (unsigned long long)c_binds,
                            (unsigned long long)c_passpix_k,
                            (unsigned long long)c_maps,
                            (unsigned long long)c_ring_kb,
                            lop_kind, lop_a, lop_b);
                }
            }
            if (err469) {
                swap415_last_fault_pres544h.store(pres);
                swap910_tainted544h.store(1); /*910*/
                if (!st530.log113_first_err_present) {
                    st530.log113_first_err_present = pres;
                    st530.log113_first_err_code = (uint64_t)err469.code; }
                if (cb_gen == queue_gen544h.load())
                    queue_poisoned544h.store(1); /* phase74 recovery */
                else st530.poison_stale_ignored++; /* 0.97 */
                st530.fault_cb_ops = ops_n;
                if (ops_n) { /* phase114: 1.12 err code1 innocent-
                     * victim left first_err topkey0/faultdist0
                     * (faultops735). Name distinct/top for every
                     * code; isolation/quarantine below stay
                     * code3-only exact prior. */
                    /* 0.97 adaptive isolation + quarantine only
                     * when every op shares one key, twice. */
                    uint32_t lim = seg_limit544h.load();
                    uint32_t nl = lim > 4 ? 4 : (lim > 1 ? 1 : 1);
                    if (err469.code == 3) { /* phase114 */
                        seg_limit544h.store(nl);
                        seg_limit_until544h.store(pres + 60);
                        st530.fault_isolate_level = nl; }
                    auto key_of = [](const Global::OpEnt &o)->uint64_t{
                        return o.kind == 2
                            ? (0x8000000000000000ull | o.a)
                            : (((uint64_t)o.a << 32) | o.b); };
                    uint64_t k0 = key_of(ops_cap.v[0]); bool same = k0 != 0;
                    uint32_t top=0; uint64_t topk=0;
                    { /* 1.00 sorted distinct/top (was O(n^2)
                         * in completion handler); distinct-many
                         * + low top repeat = no quarantine, the
                         * terminal op alone is not the culprit.
                         * phase659: same-key check and keys fill
                         * were two passes computing key_of twice
                         * per op -> one pass, identical same/keys. */
                      uint64_t keys[1024]; keys[0]=k0;
                      if (ac4_metal_faultkeyfillhot_local_nocopy(1)) st530.faultkeyfillhot_local_nocopy++; else st530.faultkeyfillhot_local_miss++;
                      for (uint32_t i=1;i<ops_n;i++) {
                          keys[i]=key_of(ops_cap.v[i]);
                          if (keys[i] != k0) same = false; }
                      if (ac4_metal_faultsorthot_local_nocopy(1)) st530.faultsorthot_local_nocopy++; else st530.faultsorthot_local_miss++; /*761*/
                      if (ac4_metal_faultsorthot_maybe((same || ops_n < 2) ? 1 : 0))
                          std::sort(keys, keys+ops_n); /*758 all-same/trivial: sorted==filled*/
                      uint32_t dk=0, run=0;
                      for (uint32_t i=0;i<ops_n;i++) {
                          run = (i && keys[i]==keys[i-1]) ? run+1 : 1;
                          if (run==1) dk++;
                          if (run>top) { top=run; topk=keys[i]; } }
                      st530.fault_distinct = dk;
                      st530.fault_top_repeat = top;
                      st530.fault_top_key = topk;
                      if (!st530.log113_first_err_topkey) st530.log113_first_err_topkey = topk;
                      uint64_t top_n_sum = 0; uint32_t top_n_max = 0, top_vbmin = 0;
                      for (uint32_t i=0;i<ops_n;i++) {
                          const Global::OpEnt &o469 =
                              ops_cap.v[i];
                          if (key_of(o469) == topk) {
                              top_n_sum += o469.n;
                              if (o469.n > top_n_max) top_n_max = o469.n;
                              if (o469.vbmin &&
                                  (!top_vbmin || o469.vbmin < top_vbmin))
                                  top_vbmin = o469.vbmin; } }
                      fprintf(stderr, "[ac4-metal] fault cb distinct=%u top=%u/%016llx mid=%u/%08x/%08x top_n_sum=%llu top_n_max=%u top_vbmin=%u\n",
                        dk, top, (unsigned long long)topk,
                        ops_cap.v[ops_n/2].kind, ops_cap.v[ops_n/2].a, ops_cap.v[ops_n/2].b,
                        (unsigned long long)top_n_sum, top_n_max, top_vbmin); }
                    fprintf(stderr, "[ac4-metal] fault cb ops=%u "
                        "first=%u/%08x/%08x last=%u/%08x/%08x "
                        "same_key=%d isolate=%u\n", ops_n,
                        ops_cap.v[0].kind, ops_cap.v[0].a, ops_cap.v[0].b,
                        ops_cap.v[ops_n-1].kind, ops_cap.v[ops_n-1].a,
                        ops_cap.v[ops_n-1].b, (int)same, nl);
                    /* phase106: candidate is the same-key key
                     * (old rule) or the faulting CB's top key
                     * when it repeats >=32 (Video_50: same top
                     * ~124/1024 in 16 faults, qkeys stayed 0). */
                    uint64_t cand = same ? k0 : topk;
                    if (err469.code == 3 && cand && ac4_metal_fault_q_candidate((int)same, top)) {
                        st530.qtop_hits++;
                        for (int i=0;i<8;i++) {
                            uint64_t cur = q_fault_keys544h[i].load();
                            if (cur == cand || (!cur &&
                                q_fault_keys544h[i].compare_exchange_strong(cur,cand))) {
                                if (q_fault_n544h[i].fetch_add(1)+1 >=
                                    ac4_metal_fault_q_threshold((int)same)) {
                                    bool added=false;
                                    for (int j=0;j<8;j++) {
                                        uint64_t q=q_keys544h[j].load();
                                        if (q==cand) { added=true; break; }
                                        if (!q && q_keys544h[j].compare_exchange_strong(q,cand)) {
                                            added=true; st530.qtop_added++; q_gen544h.fetch_add(1); break; } } /* phase394 */
                                    if (added) {
                                        uint32_t nq=0;
                                        for (int j=0;j<8;j++) if (q_keys544h[j].load()) nq++;
                                        st530.quarantine_keys = nq; } }
                                break; } } }
                }
                uint64_t n = cb_errors544h.fetch_add(1) + 1;
                if (n <= 20) {
                    AC4Marker("[ac4-metal] stage cb error seq=%llu "
                            "presents=%llu #%llu code=%ld: %s\n",
                            (unsigned long long)seq,
                            (unsigned long long)pres,
                            (unsigned long long)n,
                            (long)err469.code,
                            err469.localizedDescription.UTF8String);
                    AC4Marker("[ac4-metal] stage cb error last_op "
                            "kind=%u a=%08x b=%08x presents=%llu\n",
                            lop_kind, lop_a, lop_b,
                            (unsigned long long)lop_pres); }
            } else if (seq <= 3 || seq % 500 == 0) {
                AC4Marker("[ac4-metal] stage cb completed seq=%llu "
                        "presents=%llu\n", (unsigned long long)seq,
                        (unsigned long long)pres); }
            cb_completed544h.fetch_add(1);
            cb_inflight544h.fetch_sub(1);
            for (int i = 0; i < 3; i++)
                if (seg_mask & (1u << i)) ring_inflight544h[i].fetch_sub(1);
            mark_cb_done(commit_seq); /* 0.92 contiguous */
            dispatch_semaphore_signal(cb_sem544h);
        }];
        @try {
            [cb469 commit]; frame_commit_state544 = 1; st509.log113_frame_committed++;
            if (wait) [cb469 waitUntilCompleted];
        } @catch (NSException *e) {
            /* Commit never happened: completion handler will not
             * fire, so roll back the in-flight accounting or the
             * cb bound leaks shut after 3 failures. */
            AC4Marker("[ac4-metal] stage cb commit exception seq=%llu "
                      "presents=%llu: %s\n",
                      (unsigned long long)seq,
                      (unsigned long long)pres,
                      e.reason ? e.reason.UTF8String : "?");
            cb_inflight544.fetch_sub(1);
            for (int i = 0; i < 3; i++)
                if (seg_mask & (1u << i)) ring_inflight544[i].fetch_sub(1);
            mark_cb_done(commit_seq); /* 0.92: no handler fires */
            dispatch_semaphore_signal(cb_sem544);
        }
        seg_passes544 = 0; op_n544 = 0;
        cb544 = nil;
    }
}
id<MTLBlitCommandEncoder> ensure_blit() {
    auto &g571 = G; /* phase571: refs once */
    if (ac4_metal_reckeyhot_local_nocopy(1)) g571.stats.reckeyhot_local_nocopy++; else g571.stats.reckeyhot_local_miss++;
    auto &st527 = g571.stats; /* phase527 */
    /* phase470: benc local, refreshed after the
     * maybe-commit exactly as the prior re-read. */
    id<MTLBlitCommandEncoder> benc470 = g571.benc;
    if (!benc470) { maybe_commit_segment(); /* 0.97 */
                    benc470 = g571.benc; }
    if (!benc470) { if (g571.renc) st527.pass_break_copy++;
                   end_encoders(); id<MTLCommandBuffer> cb = ensure_cb();
                   if (cb) { @try { benc470 = [cb blitCommandEncoder];
                                    g571.benc = benc470; }
                       @catch (NSException *e) {
                           fprintf(stderr,"[metal] blit encoder exception %s\n",
                                   e.reason?e.reason.UTF8String:"?");
                           g571.benc = nil; benc470 = nil; } } }
    return benc470;
}

/* ---- D3D11 state-desc word layouts (desc_words = raw struct words,
 * floats bit-cast). Offsets documented here are the contract with the
 * d3d11trace forwarder:
 *  blend   D3D11_BLEND_DESC: [0]AlphaToCoverage [1]IndependentBlend,
 *          RT i at 2+i*8: +0 BlendEnable +1 SrcBlend +2 DestBlend
 *          +3 BlendOp +4 SrcBlendAlpha +5 DestBlendAlpha +6 BlendOpAlpha
 *          +7 RenderTargetWriteMask.
 *  depth   D3D11_DEPTH_STENCIL_DESC: [0]DepthEnable [1]DepthWriteMask
 *          [2]DepthFunc [3]StencilEnable [4]StencilReadMask
 *          [5]StencilWriteMask [6..9]Front{Fail,DepthFail,Pass,Func}
 *          [10..13]Back{Fail,DepthFail,Pass,Func}.
 *  raster  D3D11_RASTERIZER_DESC: [0]FillMode [1]CullMode
 *          [2]FrontCounterClockwise [3]DepthBias [4]DepthBiasClamp(f)
 *          [5]SlopeScaledDepthBias(f) [6]DepthClipEnable
 *          [7]ScissorEnable [8]MultisampleEnable [9]AntialiasedLineEnable.
 *  sampler D3D11_SAMPLER_DESC: [0]Filter [1]AddressU [2]AddressV
 *          [3]AddressW [4]MipLODBias(f) [5]MaxAnisotropy
 *          [6]ComparisonFunc [7..10]BorderColor(f) [11]MinLOD(f) [12]MaxLOD(f).
 * Short word arrays are tolerated: missing words take D3D11 defaults. */
uint32_t word_at(const std::vector<uint32_t> &w, size_t i, uint32_t dflt) {
    return i < w.size() ? w[i] : dflt;
}
float fword_at(const std::vector<uint32_t> &w, size_t i, float dflt) {
    if (i >= w.size()) return dflt; float f; uint32_t u = w[i];
    memcpy(&f, &u, 4); return f;
}
MTLBlendFactor blend_factor(uint32_t d3d) { /* D3D11_BLEND */
    switch (d3d) {
    case 1: return MTLBlendFactorZero; case 2: return MTLBlendFactorOne;
    case 3: return MTLBlendFactorSourceColor;
    case 4: return MTLBlendFactorOneMinusSourceColor;
    case 5: return MTLBlendFactorSourceAlpha;
    case 6: return MTLBlendFactorOneMinusSourceAlpha;
    case 7: return MTLBlendFactorDestinationAlpha;
    case 8: return MTLBlendFactorOneMinusDestinationAlpha;
    case 9: return MTLBlendFactorDestinationColor;
    case 10: return MTLBlendFactorOneMinusDestinationColor;
    case 11: return MTLBlendFactorSourceAlphaSaturated;
    case 14: return MTLBlendFactorBlendColor;
    case 15: return MTLBlendFactorOneMinusBlendColor;
    /* Round8: D3D 16-19 are dual-source SRC1, not blend alpha. */
    case 16: return MTLBlendFactorSource1Color;
    case 17: return MTLBlendFactorOneMinusSource1Color;
    case 18: return MTLBlendFactorSource1Alpha;
    case 19: return MTLBlendFactorOneMinusSource1Alpha;
    default: return MTLBlendFactorOne;
    }
}
MTLBlendOperation blend_op(uint32_t d3d) { /* D3D11_BLEND_OP */
    switch (d3d) {
    case 2: return MTLBlendOperationSubtract;
    case 3: return MTLBlendOperationReverseSubtract;
    case 4: return MTLBlendOperationMin; case 5: return MTLBlendOperationMax;
    default: return MTLBlendOperationAdd;
    }
}
MTLCompareFunction compare_fn(uint32_t d3d) { /* D3D11_COMPARISON_FUNC */
    switch (d3d) {
    case 1: return MTLCompareFunctionNever; case 2: return MTLCompareFunctionLess;
    case 3: return MTLCompareFunctionEqual; case 4: return MTLCompareFunctionLessEqual;
    case 5: return MTLCompareFunctionGreater; case 6: return MTLCompareFunctionNotEqual;
    case 7: return MTLCompareFunctionGreaterEqual;
    default: return MTLCompareFunctionAlways;
    }
}
MTLStencilOperation stencil_op(uint32_t d3d) { /* D3D11_STENCIL_OP */
    switch (d3d) {
    case 2: return MTLStencilOperationZero; case 3: return MTLStencilOperationReplace;
    case 4: return MTLStencilOperationIncrementClamp;
    case 5: return MTLStencilOperationDecrementClamp;
    case 6: return MTLStencilOperationInvert;
    case 7: return MTLStencilOperationIncrementWrap;
    case 8: return MTLStencilOperationDecrementWrap;
    default: return MTLStencilOperationKeep;
    }
}
MTLSamplerAddressMode address_mode(uint32_t d3d) { /* D3D11_TEXTURE_ADDRESS_MODE */
    switch (d3d) {
    case 2: return MTLSamplerAddressModeMirrorRepeat;
    case 3: return MTLSamplerAddressModeClampToEdge;
    case 4: return MTLSamplerAddressModeClampToBorderColor;
    case 5: return MTLSamplerAddressModeMirrorClampToEdge;
    default: return MTLSamplerAddressModeRepeat;
    }
}
BlendParsed parse_blend(const std::vector<uint32_t> &w) {
    BlendParsed b;
    b.alpha_to_coverage = word_at(w,0,0) != 0;
    b.independent = word_at(w,1,0) != 0;
    for (int i = 0; i < 8; i++) {
        size_t o = 2 + (size_t)i * 8; auto &rt = b.rt[i];
        rt.enable = word_at(w,o+0,0) != 0; rt.src = word_at(w,o+1,2);
        rt.dst = word_at(w,o+2,1); rt.op = word_at(w,o+3,1);
        rt.src_a = word_at(w,o+4,2); rt.dst_a = word_at(w,o+5,1);
        rt.op_a = word_at(w,o+6,1); rt.mask = word_at(w,o+7,0xf);
    }
    return b;
}
RasterParsed parse_raster(const std::vector<uint32_t> &w) {
    RasterParsed r;
    r.fill = word_at(w,0,3); r.cull = word_at(w,1,3);
    r.front_ccw = word_at(w,2,0) != 0;
    r.depth_bias = (int32_t)word_at(w,3,0);
    r.depth_bias_clamp = fword_at(w,4,0); r.slope_bias = fword_at(w,5,0);
    r.depth_clip = word_at(w,6,1) != 0; r.scissor = word_at(w,7,0) != 0;
    r.multisample = word_at(w,8,0) != 0;
    r.aa_line = word_at(w,9,0) != 0; /* round19: parsed, counted */
    return r;
}
id<MTLDepthStencilState> make_depth_state(const std::vector<uint32_t> &w) {
    auto &g572 = G; /* phase572: refs once */
    if (ac4_metal_statecachehot_local_nocopy(1)) g572.stats.statecachehot_local_nocopy++; else g572.stats.statecachehot_local_miss++;
    MTLDepthStencilDescriptor *d = [[MTLDepthStencilDescriptor alloc] init];
    bool depth_enable = word_at(w,0,1) != 0;
    d.depthCompareFunction = depth_enable ? compare_fn(word_at(w,2,2))
                                          : MTLCompareFunctionAlways;
    d.depthWriteEnabled = depth_enable && word_at(w,1,1) != 0;
    if (word_at(w,3,0)) {
        uint32_t rmask479 = word_at(w,4,0xff); /*479*/
        uint32_t wmask479 = word_at(w,5,0xff);
        for (int side = 0; side < 2; side++) {
            size_t o = 6 + (size_t)side * 4;
            MTLStencilDescriptor *s = [[MTLStencilDescriptor alloc] init];
            s.stencilFailureOperation = stencil_op(word_at(w,o+0,1));
            s.depthFailureOperation = stencil_op(word_at(w,o+1,1));
            s.depthStencilPassOperation = stencil_op(word_at(w,o+2,1));
            s.stencilCompareFunction = compare_fn(word_at(w,o+3,8));
            s.readMask = rmask479; s.writeMask = wmask479; /*479*/
            if (side == 0) d.frontFaceStencil = s; else d.backFaceStencil = s;
        }
    }
    @try { return [g572.device newDepthStencilStateWithDescriptor:d]; } @catch(NSException*e){ fprintf(stderr,"[metal] depthstate exception %s\n",e.reason?e.reason.UTF8String:"?"); return nil; }
}
id<MTLSamplerState> make_sampler_state(const std::vector<uint32_t> &w) {
    auto &g572 = G; /* phase572: refs once */
    if (ac4_metal_statecachehot_local_nocopy(1)) g572.stats.statecachehot_local_nocopy++; else g572.stats.statecachehot_local_miss++;
    MTLSamplerDescriptor *d = [[MTLSamplerDescriptor alloc] init];
    uint32_t filter = word_at(w,0,0x15);
    uint32_t fd[5]; ac4_metal_sampler_filter(filter, fd);
    bool comparison = fd[3] != 0; /* round8: MAXIMUM != comparison */
    d.minFilter = fd[0] ? MTLSamplerMinMagFilterLinear : MTLSamplerMinMagFilterNearest;
    d.magFilter = fd[1] ? MTLSamplerMinMagFilterLinear : MTLSamplerMinMagFilterNearest;
    d.mipFilter = fd[2] ? MTLSamplerMipFilterLinear : MTLSamplerMipFilterNearest;
    d.sAddressMode = address_mode(word_at(w,1,1));
    d.tAddressMode = address_mode(word_at(w,2,1));
    d.rAddressMode = address_mode(word_at(w,3,1));
    /* Round20: per-create sampler census moved to
     * note_sampler_create (state cache hits must still
     * count as creates, exactly as before). */
    d.maxAnisotropy = ac4_metal_sampler_anisotropy(
        filter, word_at(w,5,1));
    if (comparison) d.compareFunction = compare_fn(word_at(w,6,2));
    float minlod = finite_or(fword_at(w,11,0),0);
    float maxlod = finite_or(fword_at(w,12,1000.0f),1000.0f);
    float lodmin479 = std::max(0.0f,std::min(1000.0f,minlod));
    d.lodMinClamp = lodmin479; /*479: no readback*/
    d.lodMaxClamp = std::max(lodmin479,std::min(1000.0f,maxlod));
    /* Round8: nearest expressible border (white shadow border
     * was built opaque black = occluded outside frustum). */
    { int bc = ac4_metal_border_choice(fword_at(w,7,0), fword_at(w,8,0),
                                       fword_at(w,9,0), fword_at(w,10,0));
      d.borderColor = bc==2 ? MTLSamplerBorderColorOpaqueWhite
                    : bc==0 ? MTLSamplerBorderColorTransparentBlack
                            : MTLSamplerBorderColorOpaqueBlack; }
    @try { return [g572.device newSamplerStateWithDescriptor:d]; } @catch(NSException*e){ fprintf(stderr,"[metal] sampler exception %s\n",e.reason?e.reason.UTF8String:"?"); return nil; }
}

/* Round20 per-create sampler census (was inside
 * make_sampler_state; cache hits count identically). */
void note_sampler_create(const std::vector<uint32_t> &w) {
    auto &g572 = G; /* phase572: refs once */
    if (ac4_metal_statecachehot_local_nocopy(1)) g572.stats.statecachehot_local_nocopy++; else g572.stats.statecachehot_local_miss++;
    auto &st513 = g572.stats; /* phase513 */
    uint32_t filter = word_at(w,0,0x15);
    uint32_t fd[5]; ac4_metal_sampler_filter(filter, fd);
    bool comparison = fd[3] != 0;
    float bias = finite_or(fword_at(w,4,0),0);
    if (ac4_metal_lod_bias_nonzero(bias)) {
        st513.sampler_lod_bias++;
        if (bias < 0) st513.sampler_bias_neg++;
        else st513.sampler_bias_pos++; }
    uint32_t aniso479 = word_at(w,5,1); /*479: was x2*/
    if (aniso479 > 1) st513.sampler_aniso++;
    if (comparison) st513.sampler_cmp_create++;
    if (filter & 0x40u) st513.sampler_aniso_true++;
    else if (aniso479 > 1)
        st513.sampler_aniso_suppressed++;
    if (ac4_metal_sampler_is_minmax(filter))
        st513.sampler_minmax++;
    float minlod = finite_or(fword_at(w,11,0),0);
    float maxlod = finite_or(fword_at(w,12,1000.0f),1000.0f);
    float lod_min = std::max(0.0f,std::min(1000.0f,minlod));
    float lod_max = std::max(lod_min,std::min(1000.0f,maxlod));
    if (comparison && lod_max > 0)
        st513.cmp_sampler_lodmax_gt0++;
}
/* Round20 state cache: D3D11 runtime returns the existing
 * state object for an identical desc; guest churn creates
 * duplicates and every one made a new MTL state. Exact
 * words compared; cap 4096 distinct, beyond = bypass. */
id<MTLDepthStencilState> cached_depth_state(
        const std::vector<uint32_t> &w) {
    auto &g572 = G; /* phase572: refs once */
    if (ac4_metal_statecachehot_local_nocopy(1)) g572.stats.statecachehot_local_nocopy++; else g572.stats.statecachehot_local_miss++;
    auto &st513 = g572.stats; /* phase513 */
    uint64_t key = ac4_metal_state_key_hash(1, w.data(),
                                            (uint32_t)w.size());
    auto &bucket479 = g572.state_cache[key]; /*479: 1 hash*/
    for (auto &e : bucket479)
        if (e.kind == 1 && e.words == w) {
            st513.state_cache_hit++; return e.depth; }
    st513.state_cache_miss++;
    id<MTLDepthStencilState> st = make_depth_state(w);
    if (st513.state_cache_distinct < 4096) {
        if (ac4_metal_statemvhot_local_nocopy(1)) st513.statemvhot_local_nocopy++; else st513.statemvhot_local_miss++;
        if (ac4_metal_stateenthot_local_nocopy(1)) st513.stateenthot_local_nocopy++; else st513.stateenthot_local_miss++; /*764*/
        if (ac4_metal_statedepwordsassignhot_local_nocopy(1)) st513.statedepwordsassignhot_local_nocopy++; else st513.statedepwordsassignhot_local_miss++; if (ac4_metal_stateenthot_maybe(1)) { auto &e764 = bucket479.emplace_back(); e764.kind = 1; if (ac4_metal_statedepwordsassignhot_maybe(e764.words.size() != w.size() ? 1 : 0)) e764.words.resize(w.size()); /*904 same-size skip*/ if (!w.empty()) memcpy(e764.words.data(), w.data(), w.size() * 4); e764.depth = st; }
        else { Global::StateCacheEnt e; e.kind = 1; if (ac4_metal_statedepwordsassignhot_maybe(e.words.size() != w.size() ? 1 : 0)) e.words.resize(w.size()); if (!w.empty()) memcpy(e.words.data(), w.data(), w.size() * 4); e.depth = st; bucket479.push_back(std::move(e)); } /*764 in-place, was local+move*/
        st513.state_cache_distinct++;
    } else st513.state_cache_bypass++;
    return st;
}
id<MTLSamplerState> cached_sampler_state(
        const std::vector<uint32_t> &w) {
    auto &g572 = G; /* phase572: refs once */
    if (ac4_metal_statecachehot_local_nocopy(1)) g572.stats.statecachehot_local_nocopy++; else g572.stats.statecachehot_local_miss++;
    auto &st513 = g572.stats; /* phase513 */
    uint64_t key = ac4_metal_state_key_hash(3, w.data(),
                                            (uint32_t)w.size());
    auto &bucket479 = g572.state_cache[key]; /*479: 1 hash*/
    for (auto &e : bucket479)
        if (e.kind == 3 && e.words == w) {
            st513.state_cache_hit++; return e.sampler; }
    st513.state_cache_miss++;
    id<MTLSamplerState> st = make_sampler_state(w);
    if (st513.state_cache_distinct < 4096) {
        if (ac4_metal_statemvhot_local_nocopy(1)) st513.statemvhot_local_nocopy++; else st513.statemvhot_local_miss++;
        if (ac4_metal_stateenthot_local_nocopy(1)) st513.stateenthot_local_nocopy++; else st513.stateenthot_local_miss++; /*764*/
        if (ac4_metal_statesampwordsassignhot_local_nocopy(1)) st513.statesampwordsassignhot_local_nocopy++; else st513.statesampwordsassignhot_local_miss++; if (ac4_metal_stateenthot_maybe(1)) { auto &e764 = bucket479.emplace_back(); e764.kind = 3; if (ac4_metal_statesampwordsassignhot_maybe(e764.words.size() != w.size() ? 1 : 0)) e764.words.resize(w.size()); /*905 same-size skip*/ if (!w.empty()) memcpy(e764.words.data(), w.data(), w.size() * 4); e764.sampler = st; }
        else { Global::StateCacheEnt e; e.kind = 3; if (ac4_metal_statesampwordsassignhot_maybe(e.words.size() != w.size() ? 1 : 0)) e.words.resize(w.size()); if (!w.empty()) memcpy(e.words.data(), w.data(), w.size() * 4); e.sampler = st; bucket479.push_back(std::move(e)); } /*764 in-place, was local+move*/
        st513.state_cache_distinct++;
    } else st513.state_cache_bypass++;
    return st;
}

/* ---- shaders: MSL from cfg.msl_dir/<fnv>_<stage>.msl, else placeholder.
 * Entry point convention (dxbc2msl): ac4_<stage>_<fnv8hex>; fallbacks:
 * first function in the library. CS threadgroup size is parsed from the
 * dxbc2msl comment "// dcl_thread_group X, Y, Z" when present. ---- */
const char *stage_name(int stage) {
    static const char *n[6] = {"vs","gs","ps","hs","ds","cs"};
    return (stage >= 0 && stage < 6) ? n[stage] : "ps";
}
void ac4_bake_log(const char *fmt,...){
    static std::mutex bake_mu; std::lock_guard<std::mutex> _bl(bake_mu);
    const char *dir=getenv("AC4_LOG_DIR"); if(!dir)return;
    /* phase606: cached append handle (was fopen+fclose and a
     * path-string alloc per line; bake pipelines log ~6 lines
     * each). Same mutex, same bytes/order, fflush+fsync per
     * line kept; reopen only when AC4_LOG_DIR changes or the
     * open fails (retried next line, as before). Launch trim
     * runs before the first bake line; append mode writes at
     * current EOF. */
    static FILE *bake_f606 = nullptr;
    static std::string bake_dir606;
    bool cached606 = bake_f606 && bake_dir606 == dir;
    if (ac4_metal_bakeloghot_local_nocopy(cached606)) G.stats.bakeloghot_local_nocopy++; else G.stats.bakeloghot_local_miss++; /*606*/
    if (!cached606) {
        if (bake_f606) { fclose(bake_f606); bake_f606 = nullptr; }
        bake_dir606 = dir;
        if (ac4_metal_bakelogpathhot_local_nocopy(1)) G.stats.bakelogpathhot_local_nocopy++; else G.stats.bakelogpathhot_local_miss++; std::string bakep772; bakep772.reserve(bake_dir606.size() + 13); if (ac4_metal_bakelogpathhot_maybe(1)) { if (ac4_metal_bakelogappendhot_local_nocopy(1)) G.stats.bakelogappendhot_local_nocopy++; else G.stats.bakelogappendhot_local_miss++; if (ac4_metal_bakelogappendhot_maybe(1)) bakep772.append(bake_dir606.data(), bake_dir606.size()); else bakep772.append(bake_dir606); bakep772.append("/ac4-bake.log", 13); } bake_f606 = fopen(bakep772.c_str(), "a"); /*808*/
        if (!bake_f606) { if (ac4_metal_bakedirclrhot_local_nocopy(1)) G.stats.bakedirclrhot_local_nocopy++; else G.stats.bakedirclrhot_local_miss++; if (ac4_metal_bakedirclrhot_maybe(bake_dir606.empty() ? 1 : 0)) bake_dir606.clear(); return; } /*728*/
    }
    va_list ap;va_start(ap,fmt);vfprintf(bake_f606,fmt,ap);va_end(ap);
    fputc('\n',bake_f606);fflush(bake_f606);fsync(fileno(bake_f606));}
std::string read_file(const std::string &path) {
    /* phase594: sized single read, identical bytes.
     * phase616: fopen/fseek/ftell/fread instead of
     * std::ifstream construction + locale/streambuf
     * machinery per file (14194 MSL + recipes/manifest);
     * missing/empty/unreadable = empty string exactly as
     * the ifstream path gave, short read trimmed to the
     * bytes actually read as gcount trim did. */
    auto &g616 = G; /*616 refs once*/
    if (ac4_metal_readfilehot_local_nocopy(!path.empty())) g616.stats.readfilehot_local_nocopy++; else g616.stats.readfilehot_local_miss++; /*616*/
    FILE *f616 = fopen(path.c_str(), "rb");
    if (!f616) return std::string();
    /*640 fstat size for regular files (was fseek/ftell/
     * fseek per file); non-regular keeps exact prior seek
     * verdict, empty regular = empty as n<=0 gave. */
    long n616 = -1;
    { struct stat sb640;
      if (::fstat(fileno(f616), &sb640) == 0)
          n616 = ac4_metal_readfile_size_verdict(
              S_ISREG(sb640.st_mode) ? 1 : 0,
              (long)sb640.st_size); }
    if (ac4_metal_readstathot_local_nocopy(n616 >= 0)) g616.stats.readstathot_local_nocopy++; else g616.stats.readstathot_local_miss++;
    if (n616 == 0) { fclose(f616); return std::string(); }
    if (n616 < 0) {
        if (fseek(f616, 0, SEEK_END) != 0) { fclose(f616);
            return std::string(); }
        n616 = ftell(f616);
        if (n616 <= 0 || fseek(f616, 0, SEEK_SET) != 0) {
            fclose(f616); return std::string(); } }
    std::unique_ptr<char[]> buf798; std::string s616;
    if (ac4_metal_readfilebufhot_local_nocopy(1)) g616.stats.readfilebufhot_local_nocopy++; else g616.stats.readfilebufhot_local_miss++;
    int use798 = ac4_metal_readfilebufhot_maybe(1);
    if (use798) buf798.reset(new char[(size_t)n616]); else s616.assign((size_t)n616, '\0'); /*798 uninit, fread+got trim identical bytes*/
    size_t got616 = fread(use798 ? buf798.get() : &s616[0], 1, (size_t)n616, f616);
    fclose(f616);
    if (ac4_metal_readresizehot_local_nocopy(1)) g616.stats.readresizehot_local_nocopy++; else g616.stats.readresizehot_local_miss++; if (!use798 && ac4_metal_readresizehot_maybe((long)s616.size(), (long)got616)) s616.resize(got616); /*729*/
    return use798 ? std::string(buf798.get(), got616) : s616;
}
id<MTLFunction> compile_msl(const char *src, const char *entry, size_t entry_len) { /*648 entry len known*/
    auto &g573 = G; /* phase573: refs once */
    if (ac4_metal_pipearchivehot_local_nocopy(1)) g573.stats.pipearchivehot_local_nocopy++; else g573.stats.pipearchivehot_local_miss++;
    auto &st526 = g573.stats; /* phase526 */
    auto dev479 = g573.device; /*479 locals*/
    const char *entry479 = entry; /*644*/
    if (ac4_metal_statearch_local_nocopy(dev479 != nil))
        st526.statearch_local_nocopy++;
    else st526.statearch_local_miss++;
    if (!dev479 || !src || !src[0]) return nil; /*645 empty src same nil verdict*/
    uint64_t fn_t0 = mono_us_now(); /* round10 */
    NSError *err = nil;
    NSString *nssrc = [NSString stringWithUTF8String:src];
    if (!nssrc) { ac4_bake_log("MSL source not UTF8 entry=%s",entry479); return nil; }
    id<MTLLibrary> lib = nil;
    @try { lib = [dev479 newLibraryWithSource:nssrc options:nil error:&err]; }
    @catch(NSException*e){ ac4_bake_log("MSL compile exception entry=%s %s",entry479,e.reason?e.reason.UTF8String:"?"); return nil; }
    if (!lib) { /* Phase82: cap the compiler dump (0.79 bake log
                 * carried full candidate lists per failure). */
        NSString *e = err ? err.localizedDescription : @"?";
        if (e.length > 240) e = [e substringToIndex:240];
        ac4_bake_log("MSL compile failed entry=%s err=%s",entry479,e.UTF8String);
        logf_throttled("MSL compile failed"); return nil; }
    if (ac4_metal_entrynshot_local_nocopy(entry_len > 0)) st526.entrynshot_local_nocopy++; else st526.entrynshot_local_miss++; /*648*/
    id<MTLFunction> fn = [lib newFunctionWithName:
        [[NSString alloc] initWithBytes:entry479 length:entry_len
            encoding:NSUTF8StringEncoding]]; /*648 was stringWithUTF8String strlen scan*/
    if (!fn) { if (ac4_metal_fnfirsthot_local_nocopy(1)) st526.fnfirsthot_local_nocopy++; else st526.fnfirsthot_local_miss++; auto fn479 = ac4_metal_fnfirsthot_maybe(1) ? lib.functionNames.firstObject : (lib.functionNames.count > 0 ? lib.functionNames[0] : nil); /*835 identical first/nil*/
        if (fn479) fn = [lib newFunctionWithName:fn479]; }
    g573.fn_compile_n++; g573.fn_compile_us += mono_us_now() - fn_t0;
    return fn;
}
const char *placeholder_msl(int stage) { /*645 literals, no per-call string construct/alloc*/
    if (stage == AC4_STAGE_VS)
        return "#include <metal_stdlib>\nusing namespace metal;\n"
               "struct Ac4PhOut { float4 pos [[position]]; };\n"
               "vertex Ac4PhOut ac4_placeholder_vs(uint vid [[vertex_id]]) {"
               " Ac4PhOut o; o.pos = float4(0.0,0.0,0.5,1.0); return o; }\n";
    if (stage == AC4_STAGE_CS)
        return "#include <metal_stdlib>\nusing namespace metal;\n"
               "kernel void ac4_placeholder_cs() {}\n";
    return "#include <metal_stdlib>\nusing namespace metal;\n"
           "fragment float4 ac4_placeholder_ps() { return float4(0.5,0.5,0.5,1.0); /* phase81 grey, never magenta */ }\n";
}
bool load_shader_function(const ResPtr &r) { /* phase430 */
    auto &g573 = G; /* phase573: refs once */
    if (ac4_metal_pipearchivehot_local_nocopy(1)) g573.stats.pipearchivehot_local_nocopy++; else g573.stats.pipearchivehot_local_miss++;
    auto &st526 = g573.stats; /* phase526 */
    if (r->stage == AC4_STAGE_GS || r->stage == AC4_STAGE_HS || r->stage == AC4_STAGE_DS)
        return false; /* recorded only; draws counted + skipped */
    char fnv8[16]; { /*626 manual %08x, identical digits*/
        static const char hx626[] = "0123456789abcdef";
        uint32_t fv626 = r->fnv;
        for (int i626 = 7; i626 >= 0; i626--) {
            fnv8[i626] = hx626[fv626 & 0xfu]; fv626 >>= 4; }
        fnv8[8] = 0; }
    if (ac4_metal_shaderloadhot_local_nocopy(!g573.msl_dir.empty())) g573.stats.shaderloadhot_local_nocopy++; else g573.stats.shaderloadhot_local_miss++;
    if (ac4_metal_fnvhexhot_local_nocopy(1)) g573.stats.fnvhexhot_local_nocopy++; else g573.stats.fnvhexhot_local_miss++; /*626*/
    if (ac4_metal_fnvdechot_local_nocopy(1)) g573.stats.fnvdechot_local_nocopy++; else g573.stats.fnvdechot_local_miss++; /*627*/
    const char *stg604 = stage_name(r->stage); /*604 cached*/
    char fnvdec604[16]; int declen639 = 0;
    { /*627 manual %u, identical digits
     * incl 0; 604 no to_string alloc*/
        uint32_t dv627 = r->fnv; char rev627[10]; int rn627 = 0;
        do { rev627[rn627++] = (char)('0' + dv627 % 10u);
             dv627 /= 10u; } while (dv627);
        for (int i627 = 0; i627 < rn627; i627++)
            fnvdec604[i627] = rev627[rn627 - 1 - i627];
        fnvdec604[rn627] = 0; declen639 = rn627; }
    if (ac4_metal_shpathhot_local_nocopy(stg604 != nullptr)) g573.stats.shpathhot_local_nocopy++; else g573.stats.shpathhot_local_miss++; /*604*/
    char entry638[16]; /*638 manual entry, no reserve alloc*/
    ac4_metal_format_entry_name(entry638, stg604, fnv8);
    if (ac4_metal_entrynamehot_local_nocopy(1)) g573.stats.entrynamehot_local_nocopy++; else g573.stats.entrynamehot_local_miss++;
    if (!g573.msl_dir.empty()) {
        /* phase594: build each candidate path only when reached;
         * first-hit shaders previously paid 3 dead path builds
         * (each 4-5 string concats) per load. Same paths/order. */
        std::string p; /*604 reused across candidates*/
        p.reserve(g573.msl_dir.size() + 24);
        if (ac4_metal_candpathhot_local_nocopy(1)) g573.stats.candpathhot_local_nocopy++; else g573.stats.candpathhot_local_miss++; /*639*/
        for (int ci594 = 0; ci594 < 4; ci594++) {
            if (ac4_metal_candpclearhot_local_nocopy(1)) g573.stats.candpclearhot_local_nocopy++; else g573.stats.candpclearhot_local_miss++; if (ac4_metal_candpclearhot_maybe(p.empty() ? 1 : 0)) p.clear(); /*724*/
            if (ac4_metal_candpathappendhot_local_nocopy(1)) g573.stats.candpathappendhot_local_nocopy++; else g573.stats.candpathappendhot_local_miss++; if (ac4_metal_candpathappendhot_maybe(1)) { p.append(g573.msl_dir.data(), g573.msl_dir.size()); p.append("/", 1); } else { p += g573.msl_dir; p.push_back('/'); } /*781*/
            char suf639[32]; /*639 manual suffix, same bytes*/
            int sl639 = ac4_metal_candidate_suffix(suf639,
                ci594, fnv8, fnvdec604, declen639, stg604);
            p.append(suf639, (size_t)sl639);
            std::string src = read_file(p);
            if (src.empty()) continue;
            unsigned x=0,y=0,z=0;
            if (ac4_metal_tgfindhot_local_nocopy(1)) g573.stats.tgfindhot_local_nocopy++; else g573.stats.tgfindhot_local_miss++; if (ac4_metal_tgstrfindhot_local_nocopy(1)) g573.stats.tgstrfindhot_local_nocopy++; else g573.stats.tgstrfindhot_local_miss++; size_t tgp722 = ac4_metal_tgstrfindhot_maybe(1) ? ac4_metal_find_within_n(src.c_str(), src.size(), 0, "dcl_thread_group", 16, src.size()) : src.find("dcl_thread_group", 0, 16); /*823*/ const char *tg = tgp722 == std::string::npos ? nullptr : src.c_str() + tgp722; /*722*/
            if (ac4_metal_tgparsehot_local_nocopy(1)) g573.stats.tgparsehot_local_nocopy++; else g573.stats.tgparsehot_local_miss++; /*618*/
            if (tg && ac4_metal_parse_thread_group(tg, &x, &y, &z) == 3 && x && y && z) {
                r->tg[0]=x; r->tg[1]=y; r->tg[2]=z;
            }
            /* Phase 63: record depth/comparison slots this shader
             * declares (depth2d t15 at texture 15, comparison
             * sampler s15 at sampler 15)
             * so apply_render_state can bind class-correct
             * placeholders when the guest leaves them unbound or
             * binds a non-depth texture / non-comparison sampler.
             * The BGRA placeholder + default sampler at a used
             * depth slot is a Metal validation-abort class, newly
             * reachable now that sample_compare shaders compile. */
            r->class_mask_valid = false; /* phase376 */
            if (ac4_metal_slotclearhot_local_nocopy(1)) st526.slotclearhot_local_nocopy++; else st526.slotclearhot_local_miss++; /*717*/
            if (ac4_metal_slot_clear_maybe(r->depth_tex_slots.empty() ? 1 : 0)) r->depth_tex_slots.clear(); if (ac4_metal_slot_clear_maybe(r->cmp_sampler_slots.empty() ? 1 : 0)) r->cmp_sampler_slots.clear();
            if (ac4_metal_slot_clear_maybe(r->tex3d_tex_slots.empty() ? 1 : 0)) r->tex3d_tex_slots.clear(); /* phase76 */
            if (ac4_metal_slot_clear_maybe(r->ms_tex_slots.empty() ? 1 : 0)) r->ms_tex_slots.clear(); if (ac4_metal_slot_clear_maybe(r->cube_tex_slots.empty() ? 1 : 0)) r->cube_tex_slots.clear();
            if (ac4_metal_slot_clear_maybe(r->array_tex_slots.empty() ? 1 : 0)) r->array_tex_slots.clear(); /* phase77 */
            const char *srcp643 = src.c_str();
            const size_t srcn643 = src.size(); /*643 locals*/
            if (ac4_metal_srclocalshot_local_nocopy(1)) g573.stats.srclocalshot_local_nocopy++; else g573.stats.srclocalshot_local_miss++;
            if (ac4_metal_buflensfindhot_local_nocopy(1)) g573.stats.buflensfindhot_local_nocopy++; else g573.stats.buflensfindhot_local_miss++; r->buf_lens = ac4_metal_buflensfindhot_maybe(1) ? ac4_metal_find_within_n(srcp643, srcn643, 0, "ac4_buf_lens [[buffer(15)]]", 27, srcn643) != (size_t)-1 : src.find("ac4_buf_lens [[buffer(15)]]",0,27) != std::string::npos; /*814*/
            if (ac4_metal_slotdispatchhot_local_nocopy(1)) g573.stats.slotdispatchhot_local_nocopy++; else g573.stats.slotdispatchhot_local_miss++; /*631*/
            if (ac4_metal_withinnhot_local_nocopy(1)) g573.stats.withinnhot_local_nocopy++; else g573.stats.withinnhot_local_miss++; /*630*/
            if (ac4_metal_findlenhot_local_nocopy(1)) g573.stats.findlenhot_local_nocopy++; else g573.stats.findlenhot_local_miss++; /*629 explicit find lengths, was strlen(needle) per find/hit*/
            if (ac4_metal_shparsehot_local_nocopy(1)) g573.stats.shparsehot_local_nocopy++; else g573.stats.shparsehot_local_miss++;
            if (ac4_metal_slotnamehot_local_nocopy(1)) g573.stats.slotnamehot_local_nocopy++; else g573.stats.slotnamehot_local_miss++; /*614*/
            if (ac4_metal_classscanboundhot_local_nocopy(1)) g573.stats.classscanboundhot_local_nocopy++; else g573.stats.classscanboundhot_local_miss++; /*599*/
            if (ac4_metal_slotparsehot_local_nocopy(1)) g573.stats.slotparsehot_local_nocopy++; else g573.stats.slotparsehot_local_miss++; /*615*/
            r->slots_parsed = ac4_metal_parse_slot_masks(srcp643,
                &r->slot_buf_mask, &r->slot_tex_mask,
                &r->slot_samp_mask) != 0; /* phase93 */
            if (ac4_metal_rdefhot_local_nocopy(1)) g573.stats.rdefhot_local_nocopy++; else g573.stats.rdefhot_local_miss++; /*613*/
            r->class_flags =
                ac4_metal_shader_class_flags(srcp643);
            if (ac4_metal_discardfindhot_local_nocopy(1)) g573.stats.discardfindhot_local_nocopy++; else g573.stats.discardfindhot_local_miss++; if (ac4_metal_discardfindhot_maybe(1) ? ac4_metal_find_within_n(srcp643, srcn643, 0, "discard_fragment", 16, srcn643) != (size_t)-1 : src.find("discard_fragment",0,16) != std::string::npos) /*815*/
                r->class_flags |= 0x10000u; /* 0.99 DontCare guard */
            r->color_outputs =
                ac4_metal_color_outputs(srcp643); /* round16 */
            if (ac4_metal_coloroutshot_local_nocopy(1)) g573.stats.coloroutshot_local_nocopy++; else g573.stats.coloroutshot_local_miss++; /*632*/
            { if (ac4_metal_countfindhot_local_nocopy(1)) g573.stats.countfindhot_local_nocopy++; else g573.stats.countfindhot_local_miss++; size_t cp = ac4_metal_countfindhot_maybe(1) ? ac4_metal_find_within_n(srcp643, srcn643, 0, "_count [[buffer(30)]]", 21, srcn643) : src.find("_count [[buffer(30)]]",0,21); /*816*/
              r->bufinfo_count = cp != std::string::npos;
              r->bufinfo_slot = -1;
              if (r->bufinfo_count && cp > 1 && src[cp-1] >= '0' &&
                  src[cp-1] <= '9') r->bufinfo_slot = src[cp-1] - '0';
            } /* round17 slot parse */
            if (ac4_metal_depthfindhot_local_nocopy(1)) g573.stats.depthfindhot_local_nocopy++; else g573.stats.depthfindhot_local_miss++; for (size_t pos = 0; (pos = ac4_metal_depthfindhot_maybe(1) ? ac4_metal_find_within_n(srcp643, srcn643, pos, "depth", 5, srcn643) : src.find("depth",pos,5)) != std::string::npos; pos += 5) { /*817*/
                size_t a = ac4_metal_find_within_n(srcp643, srcn643, pos, "[[texture(", 10, 48); /*599*/
                if (a == std::string::npos) continue;
                int slot = ac4_metal_parse_slot_num(srcp643 + a + 10); /*615*/
                if (slot >= 0 && slot < 31)
                    if (ac4_metal_slotemplacehot_local_nocopy(1)) g573.stats.slotemplacehot_local_nocopy++; else g573.stats.slotemplacehot_local_miss++; if (ac4_metal_slotemplacehot_maybe(1)) r->depth_tex_slots.emplace_back(slot); else r->depth_tex_slots.push_back(slot); /*776*/
            }
            if (ac4_metal_cmpfindhot_local_nocopy(1)) g573.stats.cmpfindhot_local_nocopy++; else g573.stats.cmpfindhot_local_miss++; for (size_t pos = 0; (pos = ac4_metal_cmpfindhot_maybe(1) ? ac4_metal_find_within_n(srcp643, srcn643, pos, "/* comparison sampler */", 24, srcn643) : src.find("/* comparison sampler */",pos,24)) != std::string::npos; pos += 24) { /*818*/
                size_t a = ac4_metal_rfind_within_n(srcp643, srcn643, pos, "[[sampler(", 10, 48); /*599*/
                if (a == std::string::npos) continue;
                int slot = ac4_metal_parse_slot_num(srcp643 + a + 10); /*615*/
                if (slot >= 0 && slot < 16)
                    if (ac4_metal_cmpslotemplacehot_local_nocopy(1)) g573.stats.cmpslotemplacehot_local_nocopy++; else g573.stats.cmpslotemplacehot_local_miss++; if (ac4_metal_cmpslotemplacehot_maybe(1)) r->cmp_sampler_slots.emplace_back(slot); else r->cmp_sampler_slots.push_back(slot); /*824 776*/
            }
            if (ac4_metal_tex3dfindhot_local_nocopy(1)) g573.stats.tex3dfindhot_local_nocopy++; else g573.stats.tex3dfindhot_local_miss++; for (size_t pos = 0; (pos = ac4_metal_tex3dfindhot_maybe(1) ? ac4_metal_find_within_n(srcp643, srcn643, pos, "texture3d", 9, srcn643) : src.find("texture3d",pos,9)) != std::string::npos; pos += 9) { /*819*/
                size_t a = ac4_metal_find_within_n(srcp643, srcn643, pos, "[[texture(", 10, 64); /*599*/
                if (a == std::string::npos) continue;
                int slot = ac4_metal_parse_slot_num(srcp643 + a + 10); /*615*/
                if (slot >= 0 && slot < 31)
                    if (ac4_metal_tex3dslotemplacehot_local_nocopy(1)) g573.stats.tex3dslotemplacehot_local_nocopy++; else g573.stats.tex3dslotemplacehot_local_miss++; if (ac4_metal_tex3dslotemplacehot_maybe(1)) r->tex3d_tex_slots.emplace_back(slot); else r->tex3d_tex_slots.push_back(slot); /*825 776*/
            }
            /* Phase77: remaining declared texture classes. A 2D
             * BGRA placeholder (or wrong-class guest texture) at a
             * texture2d_ms (401 PS) / texturecube (380 PS) slot is
             * the same GPU-fault class phase63/76 fixed for depth/
             * tex3d; parse every class so binds can be corrected. */
            if (ac4_metal_msfindhot_local_nocopy(1)) g573.stats.msfindhot_local_nocopy++; else g573.stats.msfindhot_local_miss++; for (size_t pos = 0; (pos = ac4_metal_msfindhot_maybe(1) ? ac4_metal_find_within_n(srcp643, srcn643, pos, "texture2d_ms", 12, srcn643) : src.find("texture2d_ms",pos,12)) != std::string::npos; pos += 12) { /*820*/
                size_t a = ac4_metal_find_within_n(srcp643, srcn643, pos, "[[texture(", 10, 64); /*599*/
                if (a == std::string::npos) continue;
                int slot = ac4_metal_parse_slot_num(srcp643 + a + 10); /*615*/
                if (slot >= 0 && slot < 31) { if (ac4_metal_msslotemplacehot_local_nocopy(1)) g573.stats.msslotemplacehot_local_nocopy++; else g573.stats.msslotemplacehot_local_miss++; if (ac4_metal_msslotemplacehot_maybe(1)) r->ms_tex_slots.emplace_back(slot); else r->ms_tex_slots.push_back(slot); } /*826 776*/
            }
            if (ac4_metal_cubefindhot_local_nocopy(1)) g573.stats.cubefindhot_local_nocopy++; else g573.stats.cubefindhot_local_miss++; for (size_t pos = 0; (pos = ac4_metal_cubefindhot_maybe(1) ? ac4_metal_find_within_n(srcp643, srcn643, pos, "texturecube", 11, srcn643) : src.find("texturecube",pos,11)) != std::string::npos; pos += 11) { /*821*/
                size_t a = ac4_metal_find_within_n(srcp643, srcn643, pos, "[[texture(", 10, 64); /*599*/
                if (a == std::string::npos) continue;
                int slot = ac4_metal_parse_slot_num(srcp643 + a + 10); /*615*/
                if (slot >= 0 && slot < 31) { if (ac4_metal_cubeslotemplacehot_local_nocopy(1)) g573.stats.cubeslotemplacehot_local_nocopy++; else g573.stats.cubeslotemplacehot_local_miss++; if (ac4_metal_cubeslotemplacehot_maybe(1)) r->cube_tex_slots.emplace_back(slot); else r->cube_tex_slots.push_back(slot); } /*827 776*/
            }
            if (ac4_metal_arrayfindhot_local_nocopy(1)) g573.stats.arrayfindhot_local_nocopy++; else g573.stats.arrayfindhot_local_miss++; for (size_t pos = 0; (pos = ac4_metal_arrayfindhot_maybe(1) ? ac4_metal_find_within_n(srcp643, srcn643, pos, "texture2d_array", 15, srcn643) : src.find("texture2d_array",pos,15)) != std::string::npos; pos += 15) { /*822*/
                size_t a = ac4_metal_find_within_n(srcp643, srcn643, pos, "[[texture(", 10, 64); /*599*/
                if (a == std::string::npos) continue;
                int slot = ac4_metal_parse_slot_num(srcp643 + a + 10); /*615*/
                if (slot >= 0 && slot < 31) { if (ac4_metal_arrayslotemplacehot_local_nocopy(1)) g573.stats.arrayslotemplacehot_local_nocopy++; else g573.stats.arrayslotemplacehot_local_miss++; if (ac4_metal_arrayslotemplacehot_maybe(1)) r->array_tex_slots.emplace_back(slot); else r->array_tex_slots.push_back(slot); } /*836 776*/
            }
            if (ac4_metal_entrycstrhot_local_nocopy(1)) g573.stats.entrycstrhot_local_nocopy++; else g573.stats.entrycstrhot_local_miss++; /*644*/
            if (ac4_metal_phmslhot_local_nocopy(1)) g573.stats.phmslhot_local_nocopy++; else g573.stats.phmslhot_local_miss++; /*645*/
            r->fn = compile_msl(src.c_str(), entry638, 15); /*648*/
            if (r->fn) { r->placeholder = false; return true; }
        }
    }
    char phentry644[32]; /*644 stack placeholder entry*/
    size_t phlen648 = 0;
    { char *o644 = ac4_metal_fmt_str(phentry644,
          "ac4_placeholder_");
      o644 = ac4_metal_fmt_str(o644, stage_name(r->stage));
      *o644 = 0; phlen648 = (size_t)(o644 - phentry644); }
    r->fn = compile_msl(placeholder_msl(r->stage),
                        phentry644, phlen648); /*648*/
    r->placeholder = true;
    { std::lock_guard<std::recursive_mutex> _l(g_mu);
      st526.placeholder_shaders++; }
    if (r->fn) logf_throttled("placeholder shader (no MSL)", r->fnv, (uint32_t)r->stage);
    return r->fn != nil;
}
id<MTLFunction> function_for_fnv(uint32_t fnv, int stage) {
    auto &g554 = G; /* phase554: meta maps ref once */
    auto &st526 = g554.stats; /* phase526 */
    /* Phase82 (Hamza 0.79 stuck Building shaders 0%): compile
     * OUTSIDE g_mu. The old build held AC4_LOCK for all 14194
     * serial compiles, so the main thread's 1s perfTick blocked
     * on g_mu in ac4_metal_stats/live_pipelines and the queued
     * progress updates never ran (heartbeat + stage froze at
     * shader-build, pipelines=13, presents=0). Cache maps are
     * touched only under brief locks; MTLDevice library compile
     * is thread-safe, so workers compile in parallel. */
    { std::lock_guard<std::recursive_mutex> _l(g_mu);
      if (ac4_metal_fnfindhot_local_nocopy(1)) st526.fnfindhot_local_nocopy++; else st526.fnfindhot_local_miss++; auto it = ac4_metal_fn_find_maybe(g554.fn_by_fnv.empty() ? 1 : 0) ? g554.fn_by_fnv.find(fnv) : g554.fn_by_fnv.end(); /*701*/
      if (it != g554.fn_by_fnv.end()) return it->second; }
    auto r = std::make_shared<Res>(); r->kind = RK_SHADER; r->stage = stage; r->fnv = fnv;
    if (!load_shader_function(r)) return nil;
    std::lock_guard<std::recursive_mutex> _l(g_mu);
    if (ac4_metal_fnfindhot_local_nocopy(1)) st526.fnfindhot_local_nocopy++; else st526.fnfindhot_local_miss++; auto it = ac4_metal_fn_find_maybe(g554.fn_by_fnv.empty() ? 1 : 0) ? g554.fn_by_fnv.find(fnv) : g554.fn_by_fnv.end(); /*701*/
    if (it != g554.fn_by_fnv.end()) return it->second;
    if (g554.fn_by_fnv.size() > 8192) g554.fn_by_fnv.clear(); /* phase81: keep slot metadata */
    /* phase491: r fields once per publish. */
    Res *rp491 = r.get();
    if (ac4_metal_shmeta_local_nocopy(rp491->fn != nil))
        st526.shmeta_local_nocopy++;
    else st526.shmeta_local_miss++;
    id<MTLFunction> fn491 = rp491->fn;
    /* phase595: insert_or_assign (1 hash, overwrite kept) and
     * move the 6 slot vectors (r is local, dead after return)
     * instead of operator[] default-construct+copy per map. */
    if (ac4_metal_shmetapubhot_local_nocopy(1)) st526.shmetapubhot_local_nocopy++; else st526.shmetapubhot_local_miss++;
    if (ac4_metal_fnassignhot_local_nocopy(1)) st526.fnassignhot_local_nocopy++; else st526.fnassignhot_local_miss++; if (ac4_metal_fnassignhot_maybe(1)) g554.fn_by_fnv[fnv] = fn491; else g554.fn_by_fnv.insert_or_assign(fnv, fn491); /*843 identical store*/
    if (ac4_metal_tgassignhot_local_nocopy(1)) st526.tgassignhot_local_nocopy++; else st526.tgassignhot_local_miss++; if (ac4_metal_tgassignhot_maybe(1)) g554.tg_by_fnv[fnv] = std::array<uint32_t,3>{rp491->tg[0], rp491->tg[1], rp491->tg[2]}; else g554.tg_by_fnv.insert_or_assign(fnv, std::array<uint32_t,3>{rp491->tg[0], rp491->tg[1], rp491->tg[2]}); /*845 identical store*/
    if (ac4_metal_placeassignhot_local_nocopy(1)) st526.placeassignhot_local_nocopy++; else st526.placeassignhot_local_miss++; if (ac4_metal_placeassignhot_maybe(1)) g554.fn_is_placeholder[fnv] = rp491->placeholder; else g554.fn_is_placeholder.insert_or_assign(fnv, rp491->placeholder); /*841 identical store*/
    if (ac4_metal_depthassignhot_local_nocopy(1)) st526.depthassignhot_local_nocopy++; else st526.depthassignhot_local_miss++; if (ac4_metal_depthassignhot_maybe(1)) g554.depth_slots_by_fnv[fnv] = std::move(rp491->depth_tex_slots); else g554.depth_slots_by_fnv.insert_or_assign(fnv, std::move(rp491->depth_tex_slots)); /*847 identical move store*/
    if (ac4_metal_cmpassignhot_local_nocopy(1)) st526.cmpassignhot_local_nocopy++; else st526.cmpassignhot_local_miss++; if (ac4_metal_cmpassignhot_maybe(1)) g554.cmp_slots_by_fnv[fnv] = std::move(rp491->cmp_sampler_slots); else g554.cmp_slots_by_fnv.insert_or_assign(fnv, std::move(rp491->cmp_sampler_slots)); /*848 identical move store*/
    if (ac4_metal_tex3dassignhot_local_nocopy(1)) st526.tex3dassignhot_local_nocopy++; else st526.tex3dassignhot_local_miss++; if (ac4_metal_tex3dassignhot_maybe(1)) g554.tex3d_slots_by_fnv[fnv] = std::move(rp491->tex3d_tex_slots); else g554.tex3d_slots_by_fnv.insert_or_assign(fnv, std::move(rp491->tex3d_tex_slots)); /*849 identical move store*/
    if (ac4_metal_msassignhot_local_nocopy(1)) st526.msassignhot_local_nocopy++; else st526.msassignhot_local_miss++; if (ac4_metal_msassignhot_maybe(1)) g554.ms_slots_by_fnv[fnv] = std::move(rp491->ms_tex_slots); else g554.ms_slots_by_fnv.insert_or_assign(fnv, std::move(rp491->ms_tex_slots)); /*850 identical move store*/
    if (ac4_metal_cubeassignhot_local_nocopy(1)) st526.cubeassignhot_local_nocopy++; else st526.cubeassignhot_local_miss++; if (ac4_metal_cubeassignhot_maybe(1)) g554.cube_slots_by_fnv[fnv] = std::move(rp491->cube_tex_slots); else g554.cube_slots_by_fnv.insert_or_assign(fnv, std::move(rp491->cube_tex_slots)); /*851 identical move store*/
    if (ac4_metal_arrayassignhot_local_nocopy(1)) st526.arrayassignhot_local_nocopy++; else st526.arrayassignhot_local_miss++; if (ac4_metal_arrayassignhot_maybe(1)) g554.array_slots_by_fnv[fnv] = std::move(rp491->array_tex_slots); else g554.array_slots_by_fnv.insert_or_assign(fnv, std::move(rp491->array_tex_slots)); /*852 identical move store*/
    if (ac4_metal_lensassignhot_local_nocopy(1)) st526.lensassignhot_local_nocopy++; else st526.lensassignhot_local_miss++; if (ac4_metal_lensassignhot_maybe(1)) g554.lens_by_fnv[fnv] = rp491->buf_lens; else g554.lens_by_fnv.insert_or_assign(fnv, rp491->buf_lens); /*840 identical store*/
    if (ac4_metal_countassignhot_local_nocopy(1)) st526.countassignhot_local_nocopy++; else st526.countassignhot_local_miss++; if (ac4_metal_countassignhot_maybe(1)) g554.count_by_fnv[fnv] = rp491->bufinfo_slot; else g554.count_by_fnv.insert_or_assign(fnv, rp491->bufinfo_slot); /*839 identical store*/
    if (ac4_metal_maskassignhot_local_nocopy(1)) st526.maskassignhot_local_nocopy++; else st526.maskassignhot_local_miss++; if (ac4_metal_maskassignhot_maybe(1)) g554.slot_masks_by_fnv[fnv] = std::array<uint32_t,4>{rp491->slot_buf_mask, rp491->slot_tex_mask, rp491->slot_samp_mask, rp491->slots_parsed ? 1u : 0u}; else g554.slot_masks_by_fnv.insert_or_assign(fnv, std::array<uint32_t,4>{rp491->slot_buf_mask, rp491->slot_tex_mask, rp491->slot_samp_mask, rp491->slots_parsed ? 1u : 0u}); /*846 identical store, phase93*/
    if (ac4_metal_classassignhot_local_nocopy(1)) st526.classassignhot_local_nocopy++; else st526.classassignhot_local_miss++; if (ac4_metal_classassignhot_maybe(1)) g554.class_by_fnv[fnv] = rp491->class_flags | (rp491->color_outputs << 8); else g554.class_by_fnv.insert_or_assign(fnv, rp491->class_flags | (rp491->color_outputs << 8)); /*842 identical store, round16*/
    return fn491;
}

/* Phase78: building (build_all_shaders/function_for_fnv) fills
 * fn_by_fnv + slot metadata, but CreateShader's cache hit set
 * only r->fn/tg, and ensure_shader_fn returned at once on r->fn.
 * Every guest shader therefore had empty depth/cmp/tex3d/ms/
 * cube/array slots and buf_lens=false: 0.76 verdict ph=0 lens=0
 * with dispatch=8216 (fog tex3d + rain structured known), so
 * class placeholders were never bound and structured loads
 * clamped against placeholder_buf zeros. Restore all metadata
 * on every cache hit. */
void restore_shader_meta(const ResPtr &r) { /* phase430 */
    auto &g554 = G; /* phase554: meta maps ref once */
    auto &st526 = g554.stats; /* phase526 */
    /* 0.94: metadata is immutable per fnv; restoring copied
     * 6 vectors + ~12 hash lookups on EVERY draw. Once only. */
    if (ac4_metal_shmetahot_local_nocopy(1)) /* phase554 */
        st526.shmetahot_local_nocopy++;
    else st526.shmetahot_local_miss++;
    if (r->meta_restored_once) return;
    r->meta_restored_once = true;
    uint32_t fnv491 = r->fnv; /* phase491: fnv once */
    if (ac4_metal_metavecskiphot_local_nocopy(1)) st526.metavecskiphot_local_nocopy++; else st526.metavecskiphot_local_miss++; /*657*/
    if (ac4_metal_metafindhot_local_nocopy(1)) st526.metafindhot_local_nocopy++; else st526.metafindhot_local_miss++; /*705*/
    /* phase595: find-only restore; operator[] inserted a
     * default entry into 9 maps for a missing fnv (map growth
     * + rehash) while returning the same default values. */
    { auto it595 = (ac4_metal_meta_find_maybe(g554.fn_is_placeholder.empty() ? 1 : 0) ? g554.fn_is_placeholder.find(fnv491) : g554.fn_is_placeholder.end());
      r->placeholder = it595 != g554.fn_is_placeholder.end()
          ? it595->second : false; }
    r->class_mask_valid = false; /* phase376 */
    { auto it595 = (ac4_metal_meta_find_maybe(g554.depth_slots_by_fnv.empty() ? 1 : 0) ? g554.depth_slots_by_fnv.find(fnv491) : g554.depth_slots_by_fnv.end());
      if (it595 != g554.depth_slots_by_fnv.end())
          { if (ac4_metal_metaslotcopyhot_local_nocopy(1)) st526.metaslotcopyhot_local_nocopy++; else st526.metaslotcopyhot_local_miss++; if (ac4_metal_metaslotcopyhot_maybe(1)) { if (ac4_metal_metaslotresizehot_local_nocopy(1)) st526.metaslotresizehot_local_nocopy++; else st526.metaslotresizehot_local_miss++; if (ac4_metal_metaslotresizehot_maybe(r->depth_tex_slots.size() != it595->second.size() ? 1 : 0)) r->depth_tex_slots.resize(it595->second.size()); /*883 same-size skip*/ if (!it595->second.empty()) memcpy(r->depth_tex_slots.data(), it595->second.data(), it595->second.size() * sizeof(int)); } } /*749*/
      else if (!r->depth_tex_slots.empty())
          r->depth_tex_slots.clear(); } /*657*/
    { auto it595 = (ac4_metal_meta_find_maybe(g554.cmp_slots_by_fnv.empty() ? 1 : 0) ? g554.cmp_slots_by_fnv.find(fnv491) : g554.cmp_slots_by_fnv.end());
      if (it595 != g554.cmp_slots_by_fnv.end())
          { if (ac4_metal_metaslotcopyhot_local_nocopy(1)) st526.metaslotcopyhot_local_nocopy++; else st526.metaslotcopyhot_local_miss++; if (ac4_metal_metaslotcopyhot_maybe(1)) { if (ac4_metal_metaslotresizehot_local_nocopy(1)) st526.metaslotresizehot_local_nocopy++; else st526.metaslotresizehot_local_miss++; if (ac4_metal_metaslotresizehot_maybe(r->cmp_sampler_slots.size() != it595->second.size() ? 1 : 0)) r->cmp_sampler_slots.resize(it595->second.size()); /*883 same-size skip*/ if (!it595->second.empty()) memcpy(r->cmp_sampler_slots.data(), it595->second.data(), it595->second.size() * sizeof(int)); } } /*749*/
      else if (!r->cmp_sampler_slots.empty())
          r->cmp_sampler_slots.clear(); } /*657*/
    { auto it595 = (ac4_metal_meta_find_maybe(g554.tex3d_slots_by_fnv.empty() ? 1 : 0) ? g554.tex3d_slots_by_fnv.find(fnv491) : g554.tex3d_slots_by_fnv.end());
      if (it595 != g554.tex3d_slots_by_fnv.end())
          { if (ac4_metal_metaslotcopyhot_local_nocopy(1)) st526.metaslotcopyhot_local_nocopy++; else st526.metaslotcopyhot_local_miss++; if (ac4_metal_metaslotcopyhot_maybe(1)) { if (ac4_metal_metaslotresizehot_local_nocopy(1)) st526.metaslotresizehot_local_nocopy++; else st526.metaslotresizehot_local_miss++; if (ac4_metal_metaslotresizehot_maybe(r->tex3d_tex_slots.size() != it595->second.size() ? 1 : 0)) r->tex3d_tex_slots.resize(it595->second.size()); /*883 same-size skip*/ if (!it595->second.empty()) memcpy(r->tex3d_tex_slots.data(), it595->second.data(), it595->second.size() * sizeof(int)); } } /*749*/
      else if (!r->tex3d_tex_slots.empty())
          r->tex3d_tex_slots.clear(); } /*657*/
    { auto it595 = (ac4_metal_meta_find_maybe(g554.ms_slots_by_fnv.empty() ? 1 : 0) ? g554.ms_slots_by_fnv.find(fnv491) : g554.ms_slots_by_fnv.end());
      if (it595 != g554.ms_slots_by_fnv.end())
          { if (ac4_metal_metaslotcopyhot_local_nocopy(1)) st526.metaslotcopyhot_local_nocopy++; else st526.metaslotcopyhot_local_miss++; if (ac4_metal_metaslotcopyhot_maybe(1)) { if (ac4_metal_metaslotresizehot_local_nocopy(1)) st526.metaslotresizehot_local_nocopy++; else st526.metaslotresizehot_local_miss++; if (ac4_metal_metaslotresizehot_maybe(r->ms_tex_slots.size() != it595->second.size() ? 1 : 0)) r->ms_tex_slots.resize(it595->second.size()); /*883 same-size skip*/ if (!it595->second.empty()) memcpy(r->ms_tex_slots.data(), it595->second.data(), it595->second.size() * sizeof(int)); } } /*749*/
      else if (!r->ms_tex_slots.empty())
          r->ms_tex_slots.clear(); } /*657*/
    { auto it595 = (ac4_metal_meta_find_maybe(g554.cube_slots_by_fnv.empty() ? 1 : 0) ? g554.cube_slots_by_fnv.find(fnv491) : g554.cube_slots_by_fnv.end());
      if (it595 != g554.cube_slots_by_fnv.end())
          { if (ac4_metal_metaslotcopyhot_local_nocopy(1)) st526.metaslotcopyhot_local_nocopy++; else st526.metaslotcopyhot_local_miss++; if (ac4_metal_metaslotcopyhot_maybe(1)) { if (ac4_metal_metaslotresizehot_local_nocopy(1)) st526.metaslotresizehot_local_nocopy++; else st526.metaslotresizehot_local_miss++; if (ac4_metal_metaslotresizehot_maybe(r->cube_tex_slots.size() != it595->second.size() ? 1 : 0)) r->cube_tex_slots.resize(it595->second.size()); /*883 same-size skip*/ if (!it595->second.empty()) memcpy(r->cube_tex_slots.data(), it595->second.data(), it595->second.size() * sizeof(int)); } } /*749*/
      else if (!r->cube_tex_slots.empty())
          r->cube_tex_slots.clear(); } /*657*/
    { auto it595 = (ac4_metal_meta_find_maybe(g554.array_slots_by_fnv.empty() ? 1 : 0) ? g554.array_slots_by_fnv.find(fnv491) : g554.array_slots_by_fnv.end());
      if (it595 != g554.array_slots_by_fnv.end())
          { if (ac4_metal_metaslotcopyhot_local_nocopy(1)) st526.metaslotcopyhot_local_nocopy++; else st526.metaslotcopyhot_local_miss++; if (ac4_metal_metaslotcopyhot_maybe(1)) { if (ac4_metal_metaslotresizehot_local_nocopy(1)) st526.metaslotresizehot_local_nocopy++; else st526.metaslotresizehot_local_miss++; if (ac4_metal_metaslotresizehot_maybe(r->array_tex_slots.size() != it595->second.size() ? 1 : 0)) r->array_tex_slots.resize(it595->second.size()); /*883 same-size skip*/ if (!it595->second.empty()) memcpy(r->array_tex_slots.data(), it595->second.data(), it595->second.size() * sizeof(int)); } } /*749*/
      else if (!r->array_tex_slots.empty())
          r->array_tex_slots.clear(); } /*657*/
    { auto it595 = (ac4_metal_meta_find_maybe(g554.lens_by_fnv.empty() ? 1 : 0) ? g554.lens_by_fnv.find(fnv491) : g554.lens_by_fnv.end());
      r->buf_lens = it595 != g554.lens_by_fnv.end()
          ? it595->second : false; }
    { auto it595 = (ac4_metal_meta_find_maybe(g554.count_by_fnv.empty() ? 1 : 0) ? g554.count_by_fnv.find(fnv491) : g554.count_by_fnv.end());
      r->bufinfo_slot = it595 != g554.count_by_fnv.end()
          ? it595->second : -1; }
    r->bufinfo_count = r->bufinfo_slot >= 0;
    { auto sm = (ac4_metal_meta_find_maybe(g554.slot_masks_by_fnv.empty() ? 1 : 0) ? g554.slot_masks_by_fnv.find(fnv491) : g554.slot_masks_by_fnv.end()); /* phase93 */
      if (sm != g554.slot_masks_by_fnv.end()) {
          r->slot_buf_mask = sm->second[0];
          r->slot_tex_mask = sm->second[1];
          r->slot_samp_mask = sm->second[2];
          r->slots_parsed = sm->second[3] != 0; } }
    { auto cf = (ac4_metal_meta_find_maybe(g554.class_by_fnv.empty() ? 1 : 0) ? g554.class_by_fnv.find(fnv491) : g554.class_by_fnv.end()); /* round16 */
      if (cf != g554.class_by_fnv.end()) {
          r->class_flags = cf->second & 0x100ffu; /* 0.99 +discard bit */
          r->color_outputs = (cf->second >> 8) & 0xffu; } }
    auto tg = (ac4_metal_meta_find_maybe(g554.tg_by_fnv.empty() ? 1 : 0) ? g554.tg_by_fnv.find(fnv491) : g554.tg_by_fnv.end());
    if (tg != g554.tg_by_fnv.end()) {
        r->tg[0]=tg->second[0]; r->tg[1]=tg->second[1];
        r->tg[2]=tg->second[2];
    }
    st526.meta_restored++;
}
/* Phase 58: shaders compile lazily on first use, not at Create.
 * Device 0.56 spent ~80 s before first Present eagerly compiling
 * hundreds of pixel shaders the loading screen never binds. */
bool ensure_shader_fn(const ResPtr &r) { /* phase430 */
    auto &g554 = G; /* phase554: meta maps ref once */
    auto &st526 = g554.stats; /* phase526 */
    if (!ac4_metal_ensure_fn_nocopy(r != nullptr)) {
        st526.ensure_fn_miss++; return false; }
    st526.ensure_fn_nocopy++;
    if (ac4_metal_shmetahot_local_nocopy(1)) /* phase554 */
        st526.shmetahot_local_nocopy++;
    else st526.shmetahot_local_miss++;
    uint32_t fnv491 = r->fnv; /* phase491 */
    if (r->fn) { /* phase78: fn may come from CreateShader cache */
        if (ac4_metal_fncachehot_local_nocopy(1)) st526.fncachehot_local_nocopy++; else st526.fncachehot_local_miss++; /*675*/
        if (ac4_metal_fncounthot_local_nocopy(1)) st526.fncounthot_local_nocopy++; else st526.fncounthot_local_miss++; /*792*/
        if (!r->meta_restored_once && ac4_metal_fn_cache_maybe(g554.fn_by_fnv.empty() ? 1 : 0) && (ac4_metal_fncounthot_maybe(1) ? g554.fn_by_fnv.find(fnv491) != g554.fn_by_fnv.end() : g554.fn_by_fnv.count(fnv491) != 0))
            restore_shader_meta(r); /* 0.95: was hash lookup/draw */
        return true; }
    int stage491 = r->stage;
    if (stage491 == AC4_STAGE_GS || stage491 == AC4_STAGE_HS ||
        stage491 == AC4_STAGE_DS) return false;
    if (ac4_metal_fnbyfnvfindhot_local_nocopy(1)) st526.fnbyfnvfindhot_local_nocopy++; else st526.fnbyfnvfindhot_local_miss++; auto cached = ac4_metal_fn_by_fnv_find_maybe(g554.fn_by_fnv.empty() ? 1 : 0) ? g554.fn_by_fnv.find(fnv491) : g554.fn_by_fnv.end(); /*711*/
    if (cached != g554.fn_by_fnv.end() && cached->second) {
        r->fn = cached->second;
        restore_shader_meta(r); /* phase78 */
        return true;
    }
    if (!load_shader_function(r)) return false;
    if (r->fn) {
        if (g554.fn_by_fnv.size() > 8192) g554.fn_by_fnv.clear();
        /* phase595: insert_or_assign, r lives so slots copy. */
        if (ac4_metal_ensfnassignhot_local_nocopy(1)) st526.ensfnassignhot_local_nocopy++; else st526.ensfnassignhot_local_miss++; if (ac4_metal_ensfnassignhot_maybe(1)) g554.fn_by_fnv[fnv491] = r->fn; else g554.fn_by_fnv.insert_or_assign(fnv491, r->fn); /*853 identical store*/
        if (ac4_metal_ensplaceassignhot_local_nocopy(1)) st526.ensplaceassignhot_local_nocopy++; else st526.ensplaceassignhot_local_miss++; if (ac4_metal_ensplaceassignhot_maybe(1)) g554.fn_is_placeholder[fnv491] = r->placeholder; else g554.fn_is_placeholder.insert_or_assign(fnv491, r->placeholder); /*854 identical store*/
        if (ac4_metal_ensdepthassignhot_local_nocopy(1)) st526.ensdepthassignhot_local_nocopy++; else st526.ensdepthassignhot_local_miss++; if (ac4_metal_ensdepthassignhot_maybe(1)) g554.depth_slots_by_fnv[fnv491] = r->depth_tex_slots; else g554.depth_slots_by_fnv.insert_or_assign(fnv491, r->depth_tex_slots); /*855 identical copy store*/
        if (ac4_metal_enscmpassignhot_local_nocopy(1)) st526.enscmpassignhot_local_nocopy++; else st526.enscmpassignhot_local_miss++; if (ac4_metal_enscmpassignhot_maybe(1)) g554.cmp_slots_by_fnv[fnv491] = r->cmp_sampler_slots; else g554.cmp_slots_by_fnv.insert_or_assign(fnv491, r->cmp_sampler_slots); /*856 identical copy store*/
        if (ac4_metal_enstex3dassignhot_local_nocopy(1)) st526.enstex3dassignhot_local_nocopy++; else st526.enstex3dassignhot_local_miss++; if (ac4_metal_enstex3dassignhot_maybe(1)) g554.tex3d_slots_by_fnv[fnv491] = r->tex3d_tex_slots; else g554.tex3d_slots_by_fnv.insert_or_assign(fnv491, r->tex3d_tex_slots); /*857 identical copy store*/
        if (ac4_metal_ensmsassignhot_local_nocopy(1)) st526.ensmsassignhot_local_nocopy++; else st526.ensmsassignhot_local_miss++; if (ac4_metal_ensmsassignhot_maybe(1)) g554.ms_slots_by_fnv[fnv491] = r->ms_tex_slots; else g554.ms_slots_by_fnv.insert_or_assign(fnv491, r->ms_tex_slots); /*858 identical copy store*/
        if (ac4_metal_enscubeassignhot_local_nocopy(1)) st526.enscubeassignhot_local_nocopy++; else st526.enscubeassignhot_local_miss++; if (ac4_metal_enscubeassignhot_maybe(1)) g554.cube_slots_by_fnv[fnv491] = r->cube_tex_slots; else g554.cube_slots_by_fnv.insert_or_assign(fnv491, r->cube_tex_slots); /*859 identical copy store*/
        if (ac4_metal_ensarrayassignhot_local_nocopy(1)) st526.ensarrayassignhot_local_nocopy++; else st526.ensarrayassignhot_local_miss++; if (ac4_metal_ensarrayassignhot_maybe(1)) g554.array_slots_by_fnv[fnv491] = r->array_tex_slots; else g554.array_slots_by_fnv.insert_or_assign(fnv491, r->array_tex_slots); /*860 identical copy store*/
        if (ac4_metal_enslensassignhot_local_nocopy(1)) st526.enslensassignhot_local_nocopy++; else st526.enslensassignhot_local_miss++; if (ac4_metal_enslensassignhot_maybe(1)) g554.lens_by_fnv[fnv491] = r->buf_lens; else g554.lens_by_fnv.insert_or_assign(fnv491, r->buf_lens); /*861 identical copy store*/
        if (ac4_metal_enscountassignhot_local_nocopy(1)) st526.enscountassignhot_local_nocopy++; else st526.enscountassignhot_local_miss++; if (ac4_metal_enscountassignhot_maybe(1)) g554.count_by_fnv[fnv491] = r->bufinfo_slot; else g554.count_by_fnv.insert_or_assign(fnv491, r->bufinfo_slot); /*862 identical copy store*/
        if (ac4_metal_ensmaskassignhot_local_nocopy(1)) st526.ensmaskassignhot_local_nocopy++; else st526.ensmaskassignhot_local_miss++; if (ac4_metal_ensmaskassignhot_maybe(1)) g554.slot_masks_by_fnv[fnv491] = std::array<uint32_t,4>{r->slot_buf_mask, r->slot_tex_mask, r->slot_samp_mask, r->slots_parsed ? 1u : 0u}; else g554.slot_masks_by_fnv.insert_or_assign(fnv491, std::array<uint32_t,4>{r->slot_buf_mask, r->slot_tex_mask, r->slot_samp_mask, r->slots_parsed ? 1u : 0u}); /* phase93 */ /*863 identical copy store*/
        if (ac4_metal_ensclassassignhot_local_nocopy(1)) st526.ensclassassignhot_local_nocopy++; else st526.ensclassassignhot_local_miss++; if (ac4_metal_ensclassassignhot_maybe(1)) g554.class_by_fnv[fnv491] = r->class_flags | (r->color_outputs << 8); else g554.class_by_fnv.insert_or_assign(fnv491, r->class_flags | (r->color_outputs << 8)); /* round16 */ /*864 identical copy store*/
        if (ac4_metal_enstgassignhot_local_nocopy(1)) st526.enstgassignhot_local_nocopy++; else st526.enstgassignhot_local_miss++; if (ac4_metal_enstgassignhot_maybe(1)) g554.tg_by_fnv[fnv491] = std::array<uint32_t,3>{r->tg[0], r->tg[1], r->tg[2]}; else g554.tg_by_fnv.insert_or_assign(fnv491, std::array<uint32_t,3>{r->tg[0], r->tg[1], r->tg[2]}); /*865 identical copy store*/
    }
    return r->fn != nil;
}

/* ---- pipeline cache: capped live set, LRU eviction, binary archive ---- */
void evict_pipelines_to(size_t cap) {
    auto &g573 = G; /* phase573: refs once */
    if (ac4_metal_pipearchivehot_local_nocopy(1)) g573.stats.pipearchivehot_local_nocopy++; else g573.stats.pipearchivehot_local_miss++;
    auto &st526 = g573.stats; /* phase526 */
    if (ac4_metal_shaderhot_local_nocopy(cap != 0))
        st526.shaderhot_local_nocopy++;
    else st526.shaderhot_local_miss++;
    /* phase493: map ref + size + oldest last_use locals;
     * erase of a live iterator drops size by exactly 1. */
    auto &pipes493 = g573.pipelines;
    size_t n493 = pipes493.size();
    if (ac4_metal_evictarch_local_nocopy(n493 != 0))
        st526.evictarch_local_nocopy++;
    else st526.evictarch_local_miss++;
    size_t evict650 = n493 > cap ? n493 - cap : 0;
    if (ac4_metal_evictbatchhot_local_nocopy(evict650 > 1 && evict650 < n493)) st526.evictbatchhot_local_nocopy++; else st526.evictbatchhot_local_miss++; /*650*/
    if (evict650 > 1 && evict650 < n493) {
        /*650 one scan + exact k-oldest select; (last_use,
         * iteration index) is the repeated-scan order. */
        struct Cand650 { decltype(pipes493.begin()) it;
                         uint64_t use; size_t idx; };
        std::vector<Cand650> cand650; cand650.reserve(n493);
        size_t idx650 = 0;
        if (ac4_metal_evictcandhot_local_nocopy(1)) st526.evictcandhot_local_nocopy++; else st526.evictcandhot_local_miss++; /*766*/
        for (auto it650 = pipes493.begin();
             it650 != pipes493.end(); ++it650, ++idx650)
            if (ac4_metal_evictcandhot_maybe(1)) { auto &c766 = cand650.emplace_back(); c766.it = it650; c766.use = it650->second.last_use; c766.idx = idx650; }
            else cand650.push_back({it650, it650->second.last_use, idx650}); /*766 in-place, was temp+copy*/
        std::nth_element(cand650.begin(),
            cand650.begin() + (ptrdiff_t)evict650,
            cand650.end(),
            [](const Cand650 &a650, const Cand650 &b650) {
                return a650.use != b650.use
                    ? a650.use < b650.use
                    : a650.idx < b650.idx; });
        for (size_t i650 = 0; i650 < evict650; i650++)
            pipes493.erase(cand650[i650].it);
        g573.evictions += evict650; n493 = cap;
        g573.pso_plan_valid = false; /* phase384 */
    }
    while (n493 > cap) {
        auto oldest = pipes493.begin();
        auto oldest_use493 = oldest->second.last_use;
        auto end493 = pipes493.end();
        for (auto it = pipes493.begin(); it != end493; ++it) {
            auto use493 = it->second.last_use;
            if (use493 < oldest_use493) {
                oldest = it; oldest_use493 = use493; }
        }
        pipes493.erase(oldest); g573.evictions++; n493--;
        g573.pso_plan_valid = false; /* phase384: map entry gone */
    }
}
void evict_pipelines() {
    auto &g573 = G; /* phase573: refs once */
    if (ac4_metal_pipearchivehot_local_nocopy(1)) g573.stats.pipearchivehot_local_nocopy++; else g573.stats.pipearchivehot_local_miss++;
    uint32_t cap478 = g573.cfg.max_live_pipelines; /*478*/
    evict_pipelines_to(ac4_metal_pipe_live_cap(cap478)); /*686*/
}
void archive_add_render(MTLRenderPipelineDescriptor *d) {
    auto &g573 = G; /* phase573: refs once */
    if (ac4_metal_pipearchivehot_local_nocopy(1)) g573.stats.pipearchivehot_local_nocopy++; else g573.stats.pipearchivehot_local_miss++;
    auto &st526 = g573.stats; /* phase526 */
    auto arch479 = g573.archive; /*479*/
    if (!arch479) return;
    /* Phase82: 0.79 archive serialize FAILED "expecting 'fragment'
     * stage in pipeline no. 34" -- a depth-only/no-PS descriptor
     * was added and poisoned every serialize, so nothing baked
     * persisted. Skip fragment-less descriptors (runtime still
     * compiles them sync on demand). */
    if (!d.fragmentFunction) {
        logf_throttled("archive addRender skipped no fragment");
        return;
    }
    if (@available(iOS 14.0, macOS 11.0, *)) {
        NSError *err = nil;
        @try { [arch479 addRenderPipelineFunctionsWithDescriptor:d error:&err]; }
        @catch (NSException *e) { ac4_bake_log("archive addRender exception %s %s",e.name.UTF8String,e.reason.UTF8String); st526.arch_add_fail++; return; } /*493*/
        /* Round7: err was ignored and dirty set before the add,
         * so a failed/poisoning add (arch fail19 class) was
         * invisible and serialize retried a poisoned archive. */
        auto &st493 = g573.stats; /* phase493 */
        if (err) { st493.arch_add_fail++;
            ac4_bake_log("archive addRender FAILED %s",err.localizedDescription.UTF8String);
            return; }
        st493.arch_add_ok++; /* round10 */
        g573.archive_dirty.store(1); /* phase74: serialize periodically */
    }
}
void archive_add_compute(MTLComputePipelineDescriptor *d) {
    auto &g573 = G; /* phase573: refs once */
    if (ac4_metal_pipearchivehot_local_nocopy(1)) g573.stats.pipearchivehot_local_nocopy++; else g573.stats.pipearchivehot_local_miss++;
    auto &st526 = g573.stats; /* phase526 */
    auto arch479 = g573.archive; /*479*/
    if (!arch479) return;
    if (@available(iOS 14.0, macOS 11.0, *)) {
        NSError *err = nil;
        @try { [arch479 addComputePipelineFunctionsWithDescriptor:d error:&err]; }
        @catch (NSException *e) { ac4_bake_log("archive addCompute exception %s %s",e.name.UTF8String,e.reason.UTF8String); st526.arch_add_fail++; return; }
        auto &st493 = g573.stats; /* phase493 */
        if (err) { st493.arch_add_fail++;
            ac4_bake_log("archive addCompute FAILED %s",err.localizedDescription.UTF8String);
            return; }
        st493.arch_add_ok++; /* round10 */
        g573.archive_dirty.store(1);
    }
}
bool archive_serialize() {
    auto &g573 = G;
    if (ac4_metal_archstathot_local_nocopy(1)) g573.stats.archstathot_local_nocopy++; else g573.stats.archstathot_local_miss++; /*598*/ /* phase573: refs once */
    if (ac4_metal_archskiphot_local_nocopy(1)) g573.stats.archskiphot_local_nocopy++; else g573.stats.archskiphot_local_miss++; /*609*/
    if (ac4_metal_pipearchivehot_local_nocopy(1)) g573.stats.pipearchivehot_local_nocopy++; else g573.stats.pipearchivehot_local_miss++;
    auto arch479 = g573.archive; /*479 locals*/
    auto &archive_path493 = g573.archive_path; /* phase493 */
    auto &st493 = g573.stats;
    if (!arch479 || archive_path493.empty()) return false;
    if (@available(iOS 14.0, macOS 11.0, *)) {
        /* Round10: build_all serialized the WHOLE archive after
         * every 512-batch (28 writes) although VS/PS functions are
         * never archive-added (only CS66 + bake/recipe/runtime
         * pipelines are), so most writes were byte-identical IO.
         * Skip when nothing was added since the last successful
         * serialize and the file exists; dirty clears only on ok
         * (round7 retry semantics kept, now centralised). */
        if (!g573.archive_dirty.load() &&
            ::access(archive_path493.c_str(), F_OK) == 0) { /*598*/
            st493.archive_serialize_skipped++;
            return true;
        }
        /* phase609: NSString path + file manager only when
         * really serializing (was built before the skip
         * check on every batch call). */
        NSFileManager *fm479 = [NSFileManager defaultManager];
        if (ac4_metal_archpathstrhot_local_nocopy(1)) st493.archpathstrhot_local_nocopy++; else st493.archpathstrhot_local_miss++; NSString *path = ac4_metal_archpathstrhot_maybe(1) ? [[NSString alloc] initWithBytes:archive_path493.data() length:archive_path493.size() encoding:NSUTF8StringEncoding] : [NSString stringWithUTF8String:archive_path493.c_str()]; /*830 known length, identical path*/
        NSString *dir = [path stringByDeletingLastPathComponent];
        [fm479 createDirectoryAtPath:dir
            withIntermediateDirectories:YES attributes:nil error:nil];
        NSError *err = nil;
        uint64_t t0 = mono_us_now();
        @try { bool ok=[arch479 serializeToURL:[NSURL fileURLWithPath:path] error:&err];
               st493.archive_serialize_us += mono_us_now() - t0;
               if(ok){ st493.archive_ok++; g573.archive_dirty.store(0);
                   { struct stat sb598; st493.archive_bytes =
                     ::stat(archive_path493.c_str(), &sb598) == 0 ?
                     (unsigned long long)sb598.st_size : 0; } } /*598*/
               else st493.archive_fail++;
               if(!ok) fprintf(stderr,"[ac4-metal] archive serialize FAILED %s\n",err?err.localizedDescription.UTF8String:"?");
               return ok; } @catch(NSException*e){ ac4_bake_log("archive serialize exception %s",e.reason?e.reason.UTF8String:"?"); return false; }
    }
    return false;
}
/* Phase 58: real vertex layout for pipeline creation. */
struct VtxLayout {
    const std::vector<Ac4InputElem> *elems = nullptr;
    uint32_t strides[16] = {};
    uint32_t elem_count = 0;
};
MTLVertexFormat vertex_format(uint32_t dxgi) {
    switch (dxgi) { /* DXGI_FORMAT -> MTLVertexFormat */
    case 2: return MTLVertexFormatFloat4;   /* R32G32B32A32_FLOAT */
    case 3: return MTLVertexFormatUInt4; case 4: return MTLVertexFormatInt4;
    case 6: return MTLVertexFormatFloat3;   /* R32G32B32_FLOAT */
    case 7: return MTLVertexFormatUInt3; case 8: return MTLVertexFormatInt3;
    case 10: return MTLVertexFormatHalf4;   /* R16G16B16A16_FLOAT */
    case 11: return MTLVertexFormatUShort4Normalized;
    case 12: return MTLVertexFormatUShort4;
    case 13: return MTLVertexFormatShort4Normalized;
    case 14: return MTLVertexFormatShort4;
    case 16: return MTLVertexFormatFloat2;  /* R32G32_FLOAT */
    case 17: return MTLVertexFormatUInt2; case 18: return MTLVertexFormatInt2;
    case 28: return MTLVertexFormatUChar4Normalized; /* R8G8B8A8_UNORM */
    case 29: return MTLVertexFormatUChar4Normalized;
    case 30: return MTLVertexFormatUChar4; case 31: return MTLVertexFormatChar4Normalized;
    case 32: return MTLVertexFormatChar4;
    case 34: return MTLVertexFormatHalf2;   /* R16G16_FLOAT */
    case 35: return MTLVertexFormatUShort2Normalized;
    case 36: return MTLVertexFormatUShort2;
    case 37: return MTLVertexFormatShort2Normalized;
    case 38: return MTLVertexFormatShort2;
    case 41: return MTLVertexFormatFloat;   /* R32_FLOAT */
    case 42: return MTLVertexFormatUInt; case 43: return MTLVertexFormatInt;
    case 49: return MTLVertexFormatUChar2Normalized; /* R8G8_UNORM */
    case 50: return MTLVertexFormatUChar2;
    case 51: return MTLVertexFormatChar2Normalized;
    case 52: return MTLVertexFormatChar2;
    case 54: return MTLVertexFormatHalf;    /* R16_FLOAT */
    case 56: return MTLVertexFormatUShortNormalized;
    case 57: return MTLVertexFormatUShort;
    case 58: return MTLVertexFormatShortNormalized;
    case 59: return MTLVertexFormatShort;
    /* Round8 packed attrs fell to Float4 (16B read of 4B elem):
     * RGB10A2, RG11B10, RGB9E5, BGRA8/BGRX8 colour attrs. */
    case 24: return MTLVertexFormatUInt1010102Normalized;
    /* Round10 CI fix (50927257221): MTLVertexFormatUInt1010102
     * does not exist in the real SDK (shim invented it). DXGI25
     * R10G10B10A2_UINT has no exact Metal vertex format; UInt
     * keeps the 4B element size + packed bits in .x (normalized
     * would value-convert), unpacking is guest-shader-visible
     * only if such an element is ever bound. */
    case 25: return MTLVertexFormatUInt;
    case 26: return MTLVertexFormatFloatRG11B10;
    case 67: return MTLVertexFormatFloatRGB9E5;
    case 87: case 88: case 90: case 92:
        return MTLVertexFormatUChar4Normalized_BGRA;
    case 61: return MTLVertexFormatUCharNormalized; /* R8_UNORM */
    case 62: return MTLVertexFormatUChar;
    case 63: return MTLVertexFormatCharNormalized;
    case 64: return MTLVertexFormatChar;
    /* Round19 size-correct approximations (were Float4:
     * 16B read of a 1/2/4B element): A8, packed YUV,
     * B5G6R5/B5G5R5A1/B4G4R4A4=115 (no Metal vertex
     * format, packed bits in .x), BGRA/BGRX sRGB
     * 91/93 (were missing), typeless/depth formats in
     * a layout mapped by size. Class counted at create
     * (ac4_metal_vertex_format_class). */
    case 65: return MTLVertexFormatUCharNormalized;
    case 68: case 69: return MTLVertexFormatUInt;
    case 85: case 86: case 115: return MTLVertexFormatUShort;
    case 89: return MTLVertexFormatUInt1010102Normalized;
    case 91: case 93: /* BGRA/BGRX sRGB (87/88/90/92 above) */
        return MTLVertexFormatUChar4Normalized_BGRA;
    case 1: return MTLVertexFormatUInt4;
    case 5: return MTLVertexFormatUInt3;
    case 9: return MTLVertexFormatUShort4;
    case 15: return MTLVertexFormatUInt2;
    case 23: return MTLVertexFormatUInt;
    case 27: return MTLVertexFormatUChar4;
    case 33: return MTLVertexFormatUShort2;
    case 19: case 20: case 21: case 22: case 39:
    case 40: case 44: case 45: case 46: case 47:
        return MTLVertexFormatUInt;
    case 48: return MTLVertexFormatUChar2;
    case 53: case 55: return MTLVertexFormatUShort;
    case 60: return MTLVertexFormatUChar;
    default: return MTLVertexFormatFloat4;
    }
}
uint32_t vertex_format_bytes(MTLVertexFormat f) {
    switch (f) {
    case MTLVertexFormatFloat4: case MTLVertexFormatUInt4:
    case MTLVertexFormatInt4: return 16;
    case MTLVertexFormatFloat3: case MTLVertexFormatUInt3:
    case MTLVertexFormatInt3: return 12;
    case MTLVertexFormatHalf4: case MTLVertexFormatUShort4Normalized:
    case MTLVertexFormatUShort4: case MTLVertexFormatShort4Normalized:
    case MTLVertexFormatShort4: case MTLVertexFormatFloat2:
    case MTLVertexFormatUInt2: case MTLVertexFormatInt2: return 8;
    case MTLVertexFormatHalf2: case MTLVertexFormatUShort2Normalized:
    case MTLVertexFormatUShort2: case MTLVertexFormatShort2Normalized:
    case MTLVertexFormatShort2: case MTLVertexFormatFloat:
    case MTLVertexFormatUInt: case MTLVertexFormatInt: return 4;
    case MTLVertexFormatUChar4Normalized: case MTLVertexFormatUChar4:
    case MTLVertexFormatChar4Normalized: case MTLVertexFormatChar4:
    case MTLVertexFormatUInt1010102Normalized:
    case MTLVertexFormatFloatRG11B10:
    case MTLVertexFormatFloatRGB9E5:
    case MTLVertexFormatUChar4Normalized_BGRA: return 4;
    case MTLVertexFormatUChar2Normalized: case MTLVertexFormatUChar2:
    case MTLVertexFormatChar2Normalized: case MTLVertexFormatChar2:
    case MTLVertexFormatHalf: case MTLVertexFormatUShortNormalized:
    case MTLVertexFormatUShort: case MTLVertexFormatShortNormalized:
    case MTLVertexFormatShort: return 2;
    default: return 1;
    }
}

/* Phase86 exact pipeline recipes. 0.83: all 14194 shader
 * functions built before guest, but scene pipeline STATES
 * (VS+PS+layout+blend+RT/DS) still compiled sync mid-cutscene
 * (sync_pipe 719->889, pipes 111->281, skip_pipe 355) because
 * bake descriptors are generic and never match runtime ones.
 * Record the exact descriptor inputs of every runtime-created
 * pipeline to <archive>.recipes; next launch prebuilds them
 * into the live cache before guest entry (bazomba-style
 * build-everything-on-launch). First session still records. */
struct PipeRecipe {
    uint32_t magic, version;
    Ac4PipelineKey key;
    uint32_t sample_count, mode, elem_count, has_blend;
    Ac4InputElem elems[31];
    uint32_t strides[16];
    uint32_t blend_words[59];
};
void blend_encode(const BlendParsed *b, uint32_t w[59]) {
    memset(w, 0, 59 * sizeof(uint32_t));
    if (!b) return;
    w[0] = b->enable; w[1] = b->alpha_to_coverage; w[2] = b->independent;
    for (int i = 0; i < 8; i++) {
        uint32_t *r = w + 3 + i * 7;
        r[0]=b->rt[i].enable; r[1]=b->rt[i].src; r[2]=b->rt[i].dst;
        r[3]=b->rt[i].op; r[4]=b->rt[i].src_a; r[5]=b->rt[i].dst_a;
        r[6]=ac4_metal_blend_mask_pack(b->rt[i].mask,b->rt[i].op_a); /* round7 */
    }
}
BlendParsed blend_decode(const uint32_t w[59]) {
    BlendParsed b;
    b.enable = w[0]; b.alpha_to_coverage = w[1]; b.independent = w[2];
    for (int i = 0; i < 8; i++) {
        const uint32_t *r = w + 3 + i * 7;
        b.rt[i].enable=r[0]; b.rt[i].src=r[1]; b.rt[i].dst=r[2];
        b.rt[i].op=r[3]; b.rt[i].src_a=r[4]; b.rt[i].dst_a=r[5];
        b.rt[i].op_a=ac4_metal_blend_opa_unpack(r[6]); /* round7 */
        b.rt[i].mask=ac4_metal_blend_mask_unpack(r[6]);
    }
    return b;
}
std::string recipes_path() {
    auto &g579 = G; /* phase579: refs once */
    if (ac4_metal_tailbindhot_local_nocopy(1)) g579.stats.tailbindhot_local_nocopy++; else g579.stats.tailbindhot_local_miss++;
    if (ac4_metal_recpathhot_local_nocopy(1)) g579.stats.recpathhot_local_nocopy++; else g579.stats.recpathhot_local_miss++; /*764*/
    if (g579.archive_path.empty()) return std::string();
    std::string rp764; rp764.reserve(g579.archive_path.size() + 8);
    if (ac4_metal_recpathhot_maybe(1)) { if (ac4_metal_recpathappendhot_local_nocopy(1)) g579.stats.recpathappendhot_local_nocopy++; else g579.stats.recpathappendhot_local_miss++; if (ac4_metal_recpathappendhot_maybe(1)) rp764.append(g579.archive_path.data(), g579.archive_path.size()); else rp764.append(g579.archive_path); rp764.append(".recipes", 8); } /*804*/
    return rp764;
}
void recipes_load_hashes() {
    auto &g579 = G; /* phase579: refs once */
    if (ac4_metal_tailbindhot_local_nocopy(1)) g579.stats.tailbindhot_local_nocopy++; else g579.stats.tailbindhot_local_miss++;
    /* phase553: recipe hash sets/loaded refs once. */
    auto &recipes_loaded553 = g579.recipes_loaded;
    auto &recipe_hashes553 = g579.recipe_hashes;
    auto &recipe_seed_hashes553 = g579.recipe_seed_hashes;
    if (recipes_loaded553) return;
    recipes_loaded553 = true;
    if (ac4_metal_recloadbulkhot_local_nocopy(1)) g579.stats.recloadbulkhot_local_nocopy++; else g579.stats.recloadbulkhot_local_miss++; /*607*/
    std::string p = recipes_path(); if (p.empty()) return;
    /* phase607: bulk read once (was per-record fread, the
     * phase605 twin missed here); same record order and
     * magic/version split, partial tail ignored, missing
     * file = empty image = no hashes, as fopen failure. */
    std::string raw607 = read_file(p);
    size_t nrec607 = ac4_metal_record_count(raw607.size(),
                                            sizeof(PipeRecipe));
    if (ac4_metal_recloadkeyhot_local_nocopy(nrec607 > 0)) g579.stats.recloadkeyhot_local_nocopy++; else g579.stats.recloadkeyhot_local_miss++; /*651*/
    for (size_t ri607 = 0; ri607 < nrec607; ri607++) {
        /*651 magic/version/key only, no full-record copy*/
        const char *rec651 = raw607.data() +
            ri607 * sizeof(PipeRecipe);
        uint32_t magic651, version651; Ac4PipelineKey key651;
        memcpy(&magic651, rec651, sizeof magic651);
        if (magic651 != 0xAC4E8601u) continue;
        memcpy(&version651, rec651 + sizeof magic651,
               sizeof version651);
        memcpy(&key651, rec651 + offsetof(PipeRecipe, key),
               sizeof key651);
        /* Phase87: v1 = exact runtime recipe (dedup set for
         * record_recipe); v2 = seeded generic entry. A seeded
         * hash must NOT block exact recording later, so the
         * sets stay separate. */
        if (version651 == 2) {
            if (ac4_metal_recipehashemplacehot_local_nocopy(1)) g579.stats.recipehashemplacehot_local_nocopy++; else g579.stats.recipehashemplacehot_local_miss++; if (ac4_metal_recipehashemplacehot_maybe(1)) recipe_seed_hashes553.emplace(ac4_metal_pipeline_key_hash(&key651)); else recipe_seed_hashes553.insert(ac4_metal_pipeline_key_hash(&key651)); /*786*/
        } else {
            if (ac4_metal_recipehashemplacehot_local_nocopy(1)) g579.stats.recipehashemplacehot_local_nocopy++; else g579.stats.recipehashemplacehot_local_miss++; if (ac4_metal_recipehashemplacehot_maybe(1)) recipe_hashes553.emplace(ac4_metal_pipeline_key_hash(&key651)); else recipe_hashes553.insert(ac4_metal_pipeline_key_hash(&key651)); /*786*/
        }
    }
}
void record_recipe(const Ac4PipelineKey &key, const BlendParsed *blend,
                   uint32_t sample_count, const VtxLayout *vl, int mode) {
    auto &g579 = G; /* phase579: refs once */
    if (ac4_metal_tailbindhot_local_nocopy(1)) g579.stats.tailbindhot_local_nocopy++; else g579.stats.tailbindhot_local_miss++;
    auto &st522 = g579.stats; /* phase522 */
    auto &recipe_hashes553 = g579.recipe_hashes; /* phase553 */
    if (ac4_metal_recipehot_local_nocopy(1))
        st522.recipehot_local_nocopy++;
    else st522.recipehot_local_miss++;
    recipes_load_hashes();
    uint64_t h = ac4_metal_pipeline_key_hash(&key);
    if (ac4_metal_reccounthot_local_nocopy(1)) st522.reccounthot_local_nocopy++; else st522.reccounthot_local_miss++; if (ac4_metal_recfindhot_local_nocopy(1)) st522.recfindhot_local_nocopy++; else st522.recfindhot_local_miss++; /*801 677*/
    if (ac4_metal_recipe_hash_maybe(recipe_hashes553.empty() ? 1 : 0) && (ac4_metal_recfindhot_maybe(1) ? recipe_hashes553.find(h) != recipe_hashes553.end() : recipe_hashes553.count(h) != 0)) return;
    std::string p = recipes_path(); if (p.empty()) return;
    PipeRecipe r{}; r.magic = 0xAC4E8601u; r.version = 1;
    r.key = key; r.sample_count = sample_count; r.mode = (uint32_t)mode;
    r.has_blend = blend ? 1 : 0;
    blend_encode(blend, r.blend_words);
    if (vl && vl->elems) {
        const auto &elems553 = *vl->elems; /* phase553 */
        uint32_t elem_count553 =
            (uint32_t)std::min<size_t>(elems553.size(), 31);
        r.elem_count = elem_count553;
        for (uint32_t i = 0; i < elem_count553; i++)
            r.elems[i] = elems553[i];
        memcpy(r.strides, vl->strides, sizeof r.strides);
    }
    FILE *fp = fopen(p.c_str(), "ab"); if (!fp) return;
    if (fwrite(&r, sizeof r, 1, fp) == 1) {
        if (ac4_metal_recipehashemplacehot_local_nocopy(1)) st522.recipehashemplacehot_local_nocopy++; else st522.recipehashemplacehot_local_miss++; if (ac4_metal_recipehashemplacehot_maybe(1)) recipe_hashes553.emplace(h); else recipe_hashes553.insert(h); /*786*/
        st522.recipes_recorded++;
    }
    fclose(fp);
}
MTLRenderPipelineDescriptor *render_desc(id<MTLFunction> vs, id<MTLFunction> ps,
        const Ac4PipelineKey &key, const BlendParsed *blend, uint32_t sample_count,
        const VtxLayout *vl, int vtx_mode) { /* 0 exact 1 generic 2 none */
    auto &g562 = G; /* phase562: refs once */
    if (ac4_metal_pipecreatehot_local_nocopy(vl != nullptr)) g562.stats.pipecreatehot_local_nocopy++; else g562.stats.pipecreatehot_local_miss++;
    auto &st521 = g562.stats; /* phase521 */
    if (ac4_metal_renderdeschot_local_nocopy(vl != nullptr))
        st521.renderdeschot_local_nocopy++;
    else st521.renderdeschot_local_miss++;
    uint32_t layout_elems = vl ? vl->elem_count : 0;
    if (ac4_metal_desc_prop_local_nocopy(1))
        st521.desc_prop_local_nocopy++; /* phase457 */
    MTLRenderPipelineDescriptor *d = [[MTLRenderPipelineDescriptor alloc] init];
    d.vertexFunction = vs; d.fragmentFunction = ps;
    uint32_t rsc457 = sample_count ? sample_count : 1;
    d.rasterSampleCount = rsc457;
    if (blend && rsc457>1) d.alphaToCoverageEnabled = blend->alpha_to_coverage;
    for (int i = 0; i < 8; i++) {
        if (!key.rt_formats[i]) continue;
        auto *att = d.colorAttachments[i];
        MTLPixelFormat att_fmt457 =
            (MTLPixelFormat)sanitize_rt_fmt(key.rt_formats[i]);
        att.pixelFormat = att_fmt457; /* phase457 */
        if (blend) {
            const auto &rt = blend->rt[blend->independent ? i : 0];
            att.blendingEnabled = rt.enable && att_fmt457!=MTLPixelFormatR32Uint && att_fmt457!=MTLPixelFormatR32Sint
                && att_fmt457!=MTLPixelFormatRGBA8Uint && att_fmt457!=MTLPixelFormatRGBA8Sint
                && att_fmt457!=MTLPixelFormatRGBA16Uint && att_fmt457!=MTLPixelFormatRGBA16Sint
                && att_fmt457!=MTLPixelFormatRGBA32Uint && att_fmt457!=MTLPixelFormatRGBA32Sint
                && att_fmt457!=MTLPixelFormatRG16Uint && att_fmt457!=MTLPixelFormatRG16Sint
                && att_fmt457!=MTLPixelFormatRG32Uint && att_fmt457!=MTLPixelFormatRG32Sint
                && att_fmt457!=MTLPixelFormatR8Uint && att_fmt457!=MTLPixelFormatR8Sint
                && att_fmt457!=MTLPixelFormatR16Uint && att_fmt457!=MTLPixelFormatR16Sint
                && att_fmt457!=MTLPixelFormatRG8Uint && att_fmt457!=MTLPixelFormatRG8Sint
                && att_fmt457!=MTLPixelFormatRGB10A2Uint;
            att.sourceRGBBlendFactor = blend_factor(rt.src);
            att.destinationRGBBlendFactor = blend_factor(rt.dst);
            att.rgbBlendOperation = blend_op(rt.op);
            att.sourceAlphaBlendFactor = blend_factor(rt.src_a);
            att.destinationAlphaBlendFactor = blend_factor(rt.dst_a);
            att.alphaBlendOperation = blend_op(rt.op_a);
            /* Phase78: D3D mask bits R1G2B4A8, Metal A1B2G4R8.
             * Direct cast turned RGB(0x7) into G+B+A: red never
             * written (0.76 teal; magenta placeholder -> blue). */
            att.writeMask = (MTLColorWriteMask)
                ac4_metal_color_write_mask(rt.mask);
            if (rt.mask != 0xf) st521.write_mask_remaps++;
            if (rt.mask == 0x1) st521.mask_red_only++; /* phase83 red probe */
        }
    }
    if (key.ds_format) {
        uint32_t ds = sanitize_ds_fmt(key.ds_format);
        d.depthAttachmentPixelFormat = (MTLPixelFormat)ds;
        if (ds == AC4_MTL_DEPTH32_FLOAT_STENCIL8)
            d.stencilAttachmentPixelFormat = (MTLPixelFormat)ds;
    }
    if (vtx_mode == 0 && vl && vl->elems && !vl->elems->empty()) {
        /* Phase 58 exact: attribute i = layout element i, stream
         * slot s at vertex buffer 30-s (bind convention), stride =
         * bound VB stride for that slot (fallback: max elem end). */
        uint32_t n = std::min<uint32_t>((uint32_t)vl->elems->size(), 31u);
        /* 0.93 vertex-descriptor cache: exact layout+strides
         * key, built once at prebuild/first use, reused after. */
        std::string vd_key; if (ac4_metal_vdkeyapphot_local_nocopy(1)) st521.vdkeyapphot_local_nocopy++; else st521.vdkeyapphot_local_miss++; if (ac4_metal_vdkeyapphot_maybe(1)) { vd_key.reserve(1 + n * sizeof(Ac4InputElem) + sizeof vl->strides); if (ac4_metal_vdkeyappendhot_local_nocopy(1)) st521.vdkeyappendhot_local_nocopy++; else st521.vdkeyappendhot_local_miss++; if (ac4_metal_vdkeyappendhot_maybe(1)) vd_key.append("E", 1); else vd_key.push_back('E'); /*783*/ vd_key.append((const char *)vl->elems->data(), n * sizeof(Ac4InputElem)); vd_key.append((const char *)vl->strides, sizeof vl->strides); } /*741 no zero-fill, identical key bytes*/
        if (ac4_metal_vtxfindhot_local_nocopy(1)) st521.vtxfindhot_local_nocopy++; else st521.vtxfindhot_local_miss++; auto vd_it = ac4_metal_vtx_find_maybe(g562.vtx_desc_cache.empty() ? 1 : 0) ? g562.vtx_desc_cache.find(vd_key) : g562.vtx_desc_cache.end(); /*702*/
        if (vd_it != g562.vtx_desc_cache.end()) {
            st521.vtx_desc_hit++;
            d.vertexDescriptor = vd_it->second;
        } else {
        st521.vtx_desc_miss++;
        MTLVertexDescriptor *vd = [MTLVertexDescriptor vertexDescriptor];
        /* Round19: recipe elems recorded before append
         * resolution may carry 0xffffffff; resolve a copy
         * (layout creates already store resolved elems). */
        std::vector<Ac4InputElem> elems19; if (ac4_metal_elemcopyhot_local_nocopy(1)) st521.elemcopyhot_local_nocopy++; else st521.elemcopyhot_local_miss++; if (ac4_metal_elemcopyhot_maybe(1)) { if (ac4_metal_elemcopyresizehot_local_nocopy(1)) st521.elemcopyresizehot_local_nocopy++; else st521.elemcopyresizehot_local_miss++; if (ac4_metal_elemcopyresizehot_maybe(elems19.size() != n ? 1 : 0)) elems19.resize(n); /*892 same-size skip*/ if (n) memcpy(elems19.data(), vl->elems->data(), (size_t)n * sizeof(Ac4InputElem)); } /*740*/
        ac4_metal_resolve_append(elems19.data(), n);
        uint32_t need[16] = {};
        uint32_t inst_step678[16] = {}; bool inst678[16] = {};
        if (ac4_metal_vdinststephot_local_nocopy(1)) st521.vdinststephot_local_nocopy++; else st521.vdinststephot_local_miss++; /*678*/
        for (uint32_t i = 0; i < n; i++) {
            const Ac4InputElem &e = elems19[i];
            uint32_t slot = std::min(e.slot, 15u);
            MTLVertexFormat f = vertex_format(e.format);
            auto *vd_att457 = vd.attributes[i]; /* phase457 */
            vd_att457.format = f;
            vd_att457.offset = std::min(e.offset, 2047u);
            vd_att457.bufferIndex = ac4_metal_vb_buffer_index(slot);
            need[slot] = std::max(need[slot],
                                  e.offset + vertex_format_bytes(f));
            if (e.slot_class == 1) { inst678[slot] = true;
                inst_step678[slot] =
                    ac4_metal_vd_inst_step_rate(e.step_rate); }
        }
        for (uint32_t slot = 0; slot < 16; slot++) {
            if (!need[slot]) continue;
            uint32_t stride = vl->strides[slot] ? vl->strides[slot]
                                                : need[slot];
            stride = std::max(stride, need[slot]);
            auto *vd_lay457 =
                vd.layouts[ac4_metal_vb_buffer_index(slot)];
            vd_lay457.stride = std::min(2048u, stride);
            vd_lay457.stepFunction =
                MTLVertexStepFunctionPerVertex;
            if (inst678[slot]) { /*678: was 16 x n rescan*/
                vd_lay457.stepFunction =
                    MTLVertexStepFunctionPerInstance;
                vd_lay457.stepRate = inst_step678[slot];
            }
        }
        if (ac4_metal_vdkeymovehot_local_nocopy(1)) st521.vdkeymovehot_local_nocopy++; else st521.vdkeymovehot_local_miss++; /*680*/
        if (ac4_metal_vd_cache_insert_ok(
                g562.vtx_desc_cache.size()))
            { if (ac4_metal_vdcacheassignhot_local_nocopy(1)) st521.vdcacheassignhot_local_nocopy++; else st521.vdcacheassignhot_local_miss++; if (ac4_metal_vdcacheassignhot_maybe(1)) g562.vtx_desc_cache[std::move(vd_key)] = vd; else g562.vtx_desc_cache.insert_or_assign(std::move(vd_key), vd); } /*680 key dead after*/ /*866 identical store*/
        d.vertexDescriptor = vd;
        }
    } else if (vtx_mode <= 1) {
        if (!layout_elems && vs) { /* phase457 */
            NSUInteger vs_n457 = vs.vertexAttributes.count;
            if (vs_n457 > 0) layout_elems = (uint32_t)vs_n457; }
        if (layout_elems) {
            /* Generic fallback (bake / no elements forwarded):
             * float4 attributes, stride elem_count*16, stream 0. */
            uint32_t n = std::min(layout_elems, 16u);
            char vd_buf[32]; { /*628 manual G%08x:%u key,
             * identical bytes (n<=16, 1-2 digits)*/
                static const char hx628[] = "0123456789abcdef";
                uint32_t fv628 = key.vs_fnv; vd_buf[0] = 'G';
                for (int i628 = 8; i628 >= 1; i628--) {
                    vd_buf[i628] = hx628[fv628 & 0xfu]; fv628 >>= 4; }
                vd_buf[9] = ':';
                if (n >= 10) { vd_buf[10] = (char)('0' + n / 10);
                    vd_buf[11] = (char)('0' + n % 10);
                    vd_buf[12] = 0; }
                else { vd_buf[10] = (char)('0' + n);
                    vd_buf[11] = 0; } }
            if (ac4_metal_vdkeyhot_local_nocopy(1)) st521.vdkeyhot_local_nocopy++; else st521.vdkeyhot_local_miss++; /*628*/
            std::string vd_key; if (ac4_metal_vdkeylenhot_local_nocopy(1)) st521.vdkeylenhot_local_nocopy++; else st521.vdkeylenhot_local_miss++; if (ac4_metal_vdkeylenhot_maybe(1)) vd_key.assign(vd_buf); /*758 reverted: assign(ptr,len) not in libcxx.tbd, vd_buf NUL-terminated at same len*/
            if (ac4_metal_vtxfindhot_local_nocopy(1)) st521.vtxfindhot_local_nocopy++; else st521.vtxfindhot_local_miss++; auto vd_it = ac4_metal_vtx_find_maybe(g562.vtx_desc_cache.empty() ? 1 : 0) ? g562.vtx_desc_cache.find(vd_key) : g562.vtx_desc_cache.end(); /*702*/
            if (vd_it != g562.vtx_desc_cache.end()) {
                st521.vtx_desc_hit++;
                d.vertexDescriptor = vd_it->second;
            } else {
            st521.vtx_desc_miss++;
            MTLVertexDescriptor *vd = [MTLVertexDescriptor vertexDescriptor];
            auto vs_atts457 = vs ? vs.vertexAttributes : nil;
            NSUInteger vs_att_n457 =
                vs_atts457 ? vs_atts457.count : 0; /* phase457 */
            for (uint32_t i = 0; i < n; i++) {
                /* Phase79: generic/bake descriptor must match the
                 * VS stage_in types. Float4 for an int4/uint4
                 * attribute (packed positions) fails pipeline
                 * creation, so bake reported ok while nothing was
                 * built and gameplay compiled async (skip_pipe,
                 * fps6-10). Type each attribute from reflection. */
                MTLVertexFormat f = MTLVertexFormatFloat4;
                if (vs && i < vs_att_n457) {
                    switch (vs_atts457[i].attributeType) {
                    case MTLDataTypeInt: f = MTLVertexFormatInt; break;
                    case MTLDataTypeInt2: f = MTLVertexFormatInt2; break;
                    case MTLDataTypeInt3: f = MTLVertexFormatInt3; break;
                    case MTLDataTypeInt4: f = MTLVertexFormatInt4; break;
                    case MTLDataTypeUInt: f = MTLVertexFormatUInt; break;
                    case MTLDataTypeUInt2: f = MTLVertexFormatUInt2; break;
                    case MTLDataTypeUInt3: f = MTLVertexFormatUInt3; break;
                    case MTLDataTypeUInt4: f = MTLVertexFormatUInt4; break;
                    case MTLDataTypeFloat: f = MTLVertexFormatFloat; break;
                    case MTLDataTypeFloat2: f = MTLVertexFormatFloat2; break;
                    case MTLDataTypeFloat3: f = MTLVertexFormatFloat3; break;
                    default: break;
                    }
                }
                auto *vd_att457 = vd.attributes[i];
                vd_att457.format = f;
                vd_att457.offset = i * 16;
                vd_att457.bufferIndex = 30;
            }
            auto *vd_lay457 = vd.layouts[30]; /* phase457 */
            vd_lay457.stride = std::min(2048u, std::max(16u, std::min(layout_elems,16u) * 16));
            vd_lay457.stepFunction = MTLVertexStepFunctionPerVertex;
            if (ac4_metal_vdkeymovehot_local_nocopy(1)) st521.vdkeymovehot_local_nocopy++; else st521.vdkeymovehot_local_miss++; /*680*/
            if (ac4_metal_vd_cache_insert_ok(
                    g562.vtx_desc_cache.size()))
                { if (ac4_metal_vdcacheassignhot_local_nocopy(1)) st521.vdcacheassignhot_local_nocopy++; else st521.vdcacheassignhot_local_miss++; if (ac4_metal_vdcacheassignhot_maybe(1)) g562.vtx_desc_cache[std::move(vd_key)] = vd; else g562.vtx_desc_cache.insert_or_assign(std::move(vd_key), vd); } /*680*/ /*866 identical store*/
            d.vertexDescriptor = vd;
            }
        }
    }
    if (g562.archive) {
        if (@available(iOS 14.0, macOS 11.0, *)) d.binaryArchives = @[g562.archive];
    }
    return d;
}
/* Phase 74 async pipeline compile: device 0.72 compiled 100+
 * pipelines synchronously on the guest thread during scene load
 * (pipes 151->382, fps 6.5-13). A cache miss now compiles on a
 * serial background queue and the draw/dispatch is skipped for
 * that frame (guest redraws next present); building/bake passes
 * sync_compile=true and keeps the exact prior behaviour. Failed
 * keys are remembered so a bad descriptor is not retried forever. */
id<MTLRenderPipelineState> render_pipeline(const Ac4PipelineKey &key,
        id<MTLFunction> vs, id<MTLFunction> ps, const BlendParsed *blend,
        uint32_t sample_count, const VtxLayout *vl,
        bool sync_compile = false, bool from_bake = false) {
    auto &g562 = G; /* phase562: refs once */
    if (ac4_metal_pipecreatehot_local_nocopy(vs != nil)) g562.stats.pipecreatehot_local_nocopy++; else g562.stats.pipecreatehot_local_miss++;
    auto &st498 = g562.stats; /* phase498 */
    if (ac4_metal_psohot_local_nocopy(vs != nil))
        st498.psohot_local_nocopy++;
    else st498.psohot_local_miss++;
    uint32_t vs_fnv498 = key.vs_fnv, ps_fnv498 = key.ps_fnv; /*649 was self-init*/
    uint32_t ds_fmt498 = key.ds_format, rt0_fmt498 = key.rt_formats[0];
    if (ac4_metal_pipekeyhot_local_nocopy(vs_fnv498 != 0)) st498.pipekeyhot_local_nocopy++; else st498.pipekeyhot_local_miss++; /*649*/
    g562.pso_plan_valid = false; /* phase384: record/map state moves */
    uint64_t h = ac4_metal_pipeline_key_hash(&key);
    record_pipeline_key(key, h); /* phase 29/379 */
    if (ac4_metal_pipefindhot_local_nocopy(1)) st498.pipefindhot_local_nocopy++; else st498.pipefindhot_local_miss++; auto it = ac4_metal_pipe_find_maybe(g562.pipelines.empty() ? 1 : 0) ? g562.pipelines.find(h) : g562.pipelines.end(); /*704*/
    if (it != g562.pipelines.end() && it->second.rps) {
        it->second.last_use = ++g562.pipe_tick;
        st498.pipe_cache_hits++; /* phase83 */
        return it->second.rps;
    }
    if (!g562.device || !vs) return nil;
    if (ac4_metal_pipefailhot_local_nocopy(1)) st498.pipefailhot_local_nocopy++; else st498.pipefailhot_local_miss++; if (ac4_metal_pipefailfindhot_local_nocopy(1)) st498.pipefailfindhot_local_nocopy++; else st498.pipefailfindhot_local_miss++; /*802 674*/
    if (ac4_metal_pipe_failed_maybe(g562.pipe_failed.empty() ? 1 : 0) && (ac4_metal_pipefailfindhot_maybe(1) ? g562.pipe_failed.find(h) != g562.pipe_failed.end() : g562.pipe_failed.count(h) != 0)) return nil;
    (void)sync_compile; /* phase81: always sync, no async gameplay compile */
    st498.sync_pipe_compiles++;
    uint64_t pipe_t0 = mono_us_now(); (void)pipe_t0;
    AC4Marker("[ac4-metal] stage new render pipeline vs=%08x ps=%08x presents=%llu\n", vs_fnv498, ps_fnv498, (unsigned long long)st498.presents);
    /* Phase81: no attempt-3 magenta placeholder pipeline (0.78:
     * 13 pipelines, SV_IsFrontFace locn mismatch). A real failure
     * skips the draw and counts pipe_failures in the verdict. */
    struct Attempt { id<MTLFunction> v, p; int mode; };
    Attempt attempts[3] = {{vs, ps, 0}, {vs, ps, 1}, {vs, ps, 2}};
    for (int a = 0; a < 3; a++) {
        if (a == 0 && !(vl && vl->elems && !vl->elems->empty())) continue;
        MTLRenderPipelineDescriptor *d = render_desc(attempts[a].v, attempts[a].p,
                                                     key, blend, sample_count,
                                                     vl, attempts[a].mode);
        NSError *err = nil;
        id<MTLRenderPipelineState> pso = nil;
        @try { pso = [g562.device newRenderPipelineStateWithDescriptor:d error:&err]; }
        @catch (NSException *e) {
            ac4_bake_log("render pipeline exception vs=%08x ps=%08x ds=%u rt0=%u %s %s",
                vs_fnv498,ps_fnv498,ds_fmt498,rt0_fmt498,
                e.name.UTF8String,e.reason.UTF8String);
            pso = nil;
        }
        if (!pso && err) ac4_bake_log("render pipeline error vs=%08x ps=%08x ds=%u err=%s",
            vs_fnv498,ps_fnv498,ds_fmt498,err.localizedDescription.UTF8String);
        if (pso) {
            archive_add_render(d);
            /* Phase83 ROOT (0.80 red/fps1/ram2322): runtime draws
             * with NO input layout (rain drops 1b318a78/b2e23b68,
             * fullscreen/copy passes; guest correctly sets no
             * layout for SV_VertexID shaders) passed vl=nullptr
             * and the old `if (vl)` cache gate recompiled the
             * same pipeline on EVERY draw: 982 creations in 45
             * presents (rain pair x744), sync_pipe=1621, pipes
             * stuck 189 evict=0, ~22 sync compiles + archive
             * adds per frame = fps1 and gpu +10MB/frame. Cache
             * every runtime pipeline; the key already carries
             * layout_fnv=0 + state/rt/ds, so a no-layout PSO can
             * never serve a layout draw. Bake stays archive-only
             * (generic descriptor under an exact recorded key
             * would serve wrong vertex layout, phase74). */
            if (!from_bake) {
                PipeEntry e; e.rps = pso; e.last_use = ++g562.pipe_tick;
                if (ac4_metal_pipeinserthot_local_nocopy(1)) st498.pipeinserthot_local_nocopy++; else st498.pipeinserthot_local_miss++; /*686*/
                if (ac4_metal_pipeassignhot_local_nocopy(1)) st498.pipeassignhot_local_nocopy++; else st498.pipeassignhot_local_miss++; if (ac4_metal_pipeassignhot_maybe(1)) g562.pipelines[h] = e; else g562.pipelines.insert_or_assign(h, e); evict_pipelines(); /*686*/ /*868 identical copy store*/
                record_recipe(key, blend, sample_count, vl, a); /* phase86 */
            }
            AC4Marker("[ac4-metal] stage render pipeline created "
                    "vs=%08x ps=%08x attempt=%d presents=%llu pipes=%zu\n",
                    vs_fnv498, ps_fnv498, a,
                    (unsigned long long)st498.presents,
                    g562.pipelines.size());
            if (a) logf_throttled("pipeline fallback used", (uint32_t)a, vs_fnv498);
            stat_time_add(st498.sync_pipe_us,
                          st498.sync_pipe_max_us,
                          mono_us_now() - pipe_t0);
            return pso;
        }
    }
    stat_time_add(st498.sync_pipe_us, st498.sync_pipe_max_us,
                  mono_us_now() - pipe_t0);
    if (ac4_metal_pipefailemplacehot_local_nocopy(1)) st498.pipefailemplacehot_local_nocopy++; else st498.pipefailemplacehot_local_miss++; if (ac4_metal_pipefailemplacehot_maybe(1)) g562.pipe_failed.emplace(h); else g562.pipe_failed.insert(h); /*787*/ st498.pipe_failures++;
    if (!st498.first_pipe_fail_vs && !st498.first_pipe_fail_ps) {
        st498.first_pipe_fail_vs = vs_fnv498; /* round7 */
        st498.first_pipe_fail_ps = ps_fnv498; }
    st498.last_pipe_fail_vs = vs_fnv498; /* round2 */
    st498.last_pipe_fail_ps = ps_fnv498;
    AC4Marker("[ac4-metal] stage render pipeline FAILED "
            "vs=%08x ps=%08x presents=%llu\n", vs_fnv498, ps_fnv498,
            (unsigned long long)st498.presents);
    logf_throttled("render pipeline creation failed", vs_fnv498, ps_fnv498);
    return nil;
}
id<MTLComputePipelineState> compute_pipeline(uint32_t cs_fnv, id<MTLFunction> fn,
        bool sync_compile = false) {
    auto &g562 = G; /* phase562: refs once */
    if (ac4_metal_pipecreatehot_local_nocopy(fn != nil)) g562.stats.pipecreatehot_local_nocopy++; else g562.stats.pipecreatehot_local_miss++;
    auto &st498 = g562.stats; /* phase498 */
    g562.pso_plan_valid = false; /* phase384: record/map state moves */
    Ac4PipelineKey key{}; key.cs_fnv = cs_fnv;
    uint64_t h = ac4_metal_pipeline_key_hash(&key);
    record_pipeline_key(key, h); /* phase 29/379 */
    if (ac4_metal_pipefindhot_local_nocopy(1)) st498.pipefindhot_local_nocopy++; else st498.pipefindhot_local_miss++; auto it = ac4_metal_pipe_find_maybe(g562.pipelines.empty() ? 1 : 0) ? g562.pipelines.find(h) : g562.pipelines.end(); /*704*/
    if (it != g562.pipelines.end() && it->second.cps) {
        it->second.last_use = ++g562.pipe_tick; return it->second.cps;
    }
    if (!g562.device || !fn) return nil;
    if (ac4_metal_pipefailfindhot_local_nocopy(1)) st498.pipefailfindhot_local_nocopy++; else st498.pipefailfindhot_local_miss++; if (ac4_metal_pipe_failed_maybe(g562.pipe_failed.empty() ? 1 : 0) && (ac4_metal_pipefailfindhot_maybe(1) ? g562.pipe_failed.find(h) != g562.pipe_failed.end() : g562.pipe_failed.count(h) != 0)) return nil; /*802 674*/
    (void)sync_compile; st498.sync_pipe_compiles++;
    uint64_t pipe_t0 = mono_us_now();
    AC4Marker("[ac4-metal] stage new compute pipeline cs=%08x presents=%llu\n", cs_fnv, (unsigned long long)st498.presents);
    MTLComputePipelineDescriptor *d = [[MTLComputePipelineDescriptor alloc] init];
    d.computeFunction = fn;
    if (g562.archive) {
        if (@available(iOS 14.0, macOS 11.0, *)) d.binaryArchives = @[g562.archive];
    }
    NSError *err = nil;
    id<MTLComputePipelineState> pso = nil;
    @try { pso = [g562.device newComputePipelineStateWithDescriptor:d options:0 reflection:nil error:&err]; }
    @catch (NSException *e) {
        ac4_bake_log("compute pipeline exception cs=%08x %s %s",cs_fnv,e.name.UTF8String,e.reason.UTF8String);
        pso = nil;
    }
    if (!pso && err) ac4_bake_log("compute pipeline error cs=%08x err=%s",cs_fnv,err.localizedDescription.UTF8String);
    stat_time_add(st498.sync_pipe_us, st498.sync_pipe_max_us,
                  mono_us_now() - pipe_t0);
    if (!pso) { if (ac4_metal_pipefailemplacehot_local_nocopy(1)) st498.pipefailemplacehot_local_nocopy++; else st498.pipefailemplacehot_local_miss++; if (ac4_metal_pipefailemplacehot_maybe(1)) g562.pipe_failed.emplace(h); else g562.pipe_failed.insert(h); /*787*/ st498.pipe_failures++;
        if (!st498.first_pipe_fail_vs && !st498.first_pipe_fail_ps)
            st498.first_pipe_fail_ps = cs_fnv; /* round7 cs fail */
        AC4Marker("[ac4-metal] stage compute pipeline FAILED "
            "cs=%08x presents=%llu\n", cs_fnv,
            (unsigned long long)st498.presents);
        logf_throttled("compute pipeline creation failed", cs_fnv); return nil; }
    AC4Marker("[ac4-metal] stage compute pipeline created cs=%08x "
            "presents=%llu\n", cs_fnv,
            (unsigned long long)st498.presents);
    archive_add_compute(d);
    PipeEntry e; e.cps = pso; e.last_use = ++g562.pipe_tick;
    if (ac4_metal_pipeinserthot_local_nocopy(1)) st498.pipeinserthot_local_nocopy++; else st498.pipeinserthot_local_miss++; /*686*/
    if (ac4_metal_cpipeassignhot_local_nocopy(1)) st498.cpipeassignhot_local_nocopy++; else st498.cpipeassignhot_local_miss++; if (ac4_metal_cpipeassignhot_maybe(1)) g562.pipelines[h] = e; else g562.pipelines.insert_or_assign(h, e); evict_pipelines(); /*686*/ /*869 identical copy store*/
    return pso;
}

/* ---- render pass / encoder binding ---- */
/* Phase 59: effective attachment set, shared by pipeline format
 * selection and pass creation so they can never disagree.
 * Device 0.57 proof: guest OMSetRenderTargets(7, array, 0) +
 * ClearRenderTargetView(NULL) before the Bink video Draw(6); no
 * valid RTV in the array and no DSV, so every draw skipped
 * no-RT (att193 skip_rt192, indexed0) while Present blitted the
 * blank swapchain. The guest never creates an RTV on the
 * backbuffer in this path. When (and only when) the guest OM
 * state has no valid color RT and no valid DS, attach the
 * swapchain texture as RT0 instead of dropping the draw.
 * A valid guest RT or a depth-only pass is never overridden. */
struct EffRT { Ac4MetalHandle rtv[8] = {}; uint32_t nrtv = 0;
               Ac4MetalHandle dsv = 0; bool fallback = false;
               /* phase364: tex_of resolved once here, reused
                * by pipeline/pass/apply (was ~4x/draw). */
               id<MTLTexture> tex[8] = {}; id<MTLTexture> ds_tex = nil; };
id<MTLTexture> eff_first_tex(const EffRT &e) {
    return ac4_metal_eff_first_is_ds(e.nrtv) ? e.ds_tex : e.tex[0]; }
/* Phase370: RT/DSV tex via per-ctx Res+owner cache
 * (slot 0-7 RTV, 8 DSV; lazy fill, cleared release +
 * phase361 replace). Owner itself a view falls back to
 * tex_of recursion exact prior; tex derived fresh from
 * Res so a wg-adopted texture is never stale. Passes
 * kept, sped up: targets change per pass, not per draw. */
id<MTLTexture> rt_tex_of(Ctx &c, int slot, Ac4MetalHandle h) {
    auto &g585 = G; /* phase585: refs once */
    if (ac4_metal_srvuavhot_local_nocopy(1)) g585.stats.srvuavhot_local_nocopy++; else g585.stats.srvuavhot_local_miss++;
    auto &st519 = g585.stats; /* phase519 */
    if (ac4_metal_rthot_local_nocopy(h != 0))
        st519.rthot_local_nocopy++;
    else st519.rthot_local_miss++;
    if (!h || slot < 0 || slot >= 9) return nil;
    Res *ur, *uo; /* phase428 raw, no ResPtr copy */
    int view_no_owner = c.rt_res[slot] &&
        c.rt_res[slot]->kind == RK_VIEW &&
        c.rt_res[slot]->resource && !c.rt_owner[slot];
    if (ac4_metal_rt_res_nocopy(c.rt_res_h[slot], h,
            c.rt_res[slot] != nullptr, view_no_owner)) {
        st519.rt_res_cache_hits++;
        st519.rt_res_nocopy++;
        ur = c.rt_res[slot].get();
        uo = c.rt_owner[slot].get();
    } else {
        st519.rt_res_cache_miss++;
        st519.rt_res_nocopy_miss++;
        c.rt_res[slot] = find_res(h); /* phase435 direct */
        c.rt_owner[slot] =
            (c.rt_res[slot] &&
             c.rt_res[slot]->kind == RK_VIEW)
            ? find_res(c.rt_res[slot]->resource)
            : c.rt_res[slot];
        if (ac4_metal_lazy_fill_nocopy(
                c.rt_res[slot] != nullptr))
            st519.lazy_fill_nocopy++;
        else st519.lazy_fill_miss++;
        c.rt_res_h[slot] = h;
        ur = c.rt_res[slot].get();
        uo = c.rt_owner[slot].get();
    }
    if (uo && uo->kind == RK_VIEW) return tex_of(h);
    if (!ur) return nil;
    return ur->kind == RK_VIEW
        ? (ur->tex ? ur->tex : (uo ? uo->tex : nil)) : ur->tex;
}
EffRT effective_rt(Ctx &c) {
    auto &g549 = G; /* phase549 HARDER hot local */
    auto &st520 = g549.stats; /* phase520 */
    auto &efv536 = g549.eff_plan_valid; /* phase536 */
    auto &efrp536 = g549.eff_plan_replay;
    auto &efuid536 = g549.eff_plan_ctx_uid;
    auto &efgig536 = g549.eff_gen_input_gen;
    auto &efgen536 = g549.eff_plan_gen;
    auto &rgen536 = g549.res_gen;
    auto &efn536 = g549.eff_plan_nrtv;
    auto &efd536 = g549.eff_plan_dsv;
    auto &efrtv536 = g549.eff_plan_rtv;
    auto &eftx536 = g549.eff_plan_tex;
    if (ac4_metal_effplanhot_local_nocopy(1))
        st520.effplanhot_local_nocopy++;
    else st520.effplanhot_local_miss++;
    if (ac4_metal_effrthot_local_nocopy(1))
        st520.effrthot_local_nocopy++;
    else st520.effrthot_local_miss++;
    /* Phase387 eff-RT plan skip (see header): identical
     * ctx/targets/cache/derived-tex inputs + res_gen =
     * identical EffRT, repeat census replayed. Derived
     * tex re-read from the held Res/owner fields (no
     * ResPtr copies, no pixelFormat calls on a hit). */
    { uint32_t nrtv387 = std::min(c.nrtv, 8u);
      /* phase407: identical ctx/rt-gen/res-gen =
       * identical targets+cache+tex (see header);
       * skip the 8+9-slot compare. */
      bool eff_gen_hit = ac4_metal_eff_gen_hit(
          efv536,
          efuid536 == c.ctx_uid,
          efgig536 == c.rt_input_gen,
          efgen536, rgen536);
      if (eff_gen_hit) st520.eff_gen_skip++;
      else st520.eff_gen_miss++;
      bool same387 = eff_gen_hit || (efv536 &&
          efuid536 == c.ctx_uid &&
          efn536 == nrtv387 &&
          efd536 == c.dsv);
      if (!eff_gen_hit && same387) for (int i = 0; i < 8; i++)
          if (efrtv536[i] != c.rtv[i]) {
              same387 = false; break; }
      if (!eff_gen_hit && same387) for (int i = 0; i < 9; i++) {
          Ac4MetalHandle h387 = i < 8
              ? (i < (int)nrtv387 ? c.rtv[i] : 0) : c.dsv;
          if (!h387) continue;
          const Res *ur387 = c.rt_res[i].get();
          const Res *uo387 = c.rt_owner[i].get();
          int vno387 = ur387 && ur387->kind == RK_VIEW &&
              ur387->resource && !uo387;
          if (!ac4_metal_eff_plan_slot_ok(h387,
                  c.rt_res_h[i], ur387 != nullptr, vno387,
                  uo387 && uo387->kind == RK_VIEW) ||
              g549.eff_plan_res_h[i] != c.rt_res_h[i] ||
              g549.eff_plan_res[i] != (const void*)ur387 ||
              g549.eff_plan_owner[i] != (const void*)uo387) {
              same387 = false; break; }
          id<MTLTexture> t387 = ur387->kind == RK_VIEW
              ? (ur387->tex ? ur387->tex
                            : (uo387 ? uo387->tex : nil))
              : ur387->tex;
          id<MTLTexture> plan387 = i < 8
              ? eftx536[i] : g549.eff_plan_ds_tex;
          if (t387 != plan387) { same387 = false; break; }
      }
      if (ac4_metal_eff_plan_hit(efv536, same387,
              efgen536, rgen536)) {
          st520.eff_plan_skip++;
          /* phase407: inputs proven identical; refresh
           * identity so the next draw gen-hits. */
          efgig536 = c.rt_input_gen;
          st520.rt_res_cache_hits += efrp536[0];
          st520.eff_tex_reuse += efrp536[1];
          EffRT e; e.nrtv = efn536;
          e.dsv = efd536; e.fallback = false;
          for (int i = 0; i < 8; i++) {
              e.rtv[i] = efrtv536[i];
              e.tex[i] = eftx536[i]; }
          e.ds_tex = g549.eff_plan_ds_tex;
          return e;
      }
      st520.eff_plan_miss++;
    }
    EffRT e; e.nrtv = std::min(c.nrtv, 8u); e.dsv = c.dsv;
    for (uint32_t i = 0; i < 8; i++) e.rtv[i] = c.rtv[i];
    bool any_color = false;
    for (uint32_t i = 0; i < e.nrtv; i++) {
        id<MTLTexture> t = rt_tex_of(c, (int)i, e.rtv[i]);
        e.tex[i] = t; /* phase370 */
        if (t && is_color_rt_fmt((uint32_t)t.pixelFormat)) any_color = true;
    }
    bool any_ds = false;
    if (e.dsv) { id<MTLTexture> t = rt_tex_of(c, 8, e.dsv);
        e.ds_tex = t; /* phase370 */
        any_ds = t && is_depth_fmt((uint32_t)t.pixelFormat); }
    if (e.nrtv || e.dsv) st520.eff_tex_reuse++; /* phase364 */
    if (!any_color && !any_ds && g549.swapchain_h) {
        id<MTLTexture> t = tex_of(g549.swapchain_h);
        if (t && is_color_rt_fmt((uint32_t)t.pixelFormat)) {
            for (uint32_t i = 0; i < 8; i++) { e.rtv[i] = 0; e.tex[i] = nil; }
            e.rtv[0] = g549.swapchain_h; e.tex[0] = t; e.nrtv = 1;
            e.dsv = 0; e.ds_tex = nil;
            e.fallback = true;
        }
    }
    /* Phase387 fill: only a non-fallback result with a
     * resolved color/DS target and complete resolution
     * on every called slot (see header). */
    if (!e.fallback && (any_color || any_ds)) {
        bool ok387 = true; uint64_t hits387 = 0;
        for (int i = 0; i < 9 && ok387; i++) {
            Ac4MetalHandle h387 = i < 8
                ? (i < (int)e.nrtv ? e.rtv[i] : 0) : e.dsv;
            if (!h387) continue;
            hits387++;
            const Res *ur387 = c.rt_res[i].get();
            const Res *uo387 = c.rt_owner[i].get();
            int vno387 = ur387 && ur387->kind == RK_VIEW &&
                ur387->resource && !uo387;
            ok387 = ac4_metal_eff_plan_slot_ok(h387,
                c.rt_res_h[i], ur387 != nullptr, vno387,
                uo387 && uo387->kind == RK_VIEW);
        }
        if (ok387) {
            efuid536 = c.ctx_uid;
            for (int i = 0; i < 8; i++) {
                efrtv536[i] = e.rtv[i];
                eftx536[i] = e.tex[i]; }
            efn536 = e.nrtv;
            efd536 = e.dsv;
            g549.eff_plan_ds_tex = e.ds_tex;
            for (int i = 0; i < 9; i++) {
                g549.eff_plan_res_h[i] = c.rt_res_h[i];
                g549.eff_plan_res[i] =
                    (const void*)c.rt_res[i].get();
                g549.eff_plan_owner[i] =
                    (const void*)c.rt_owner[i].get(); }
            efrp536[0] = hits387;
            efrp536[1] =
                (e.nrtv || e.dsv) ? 1 : 0;
            efgen536 = rgen536;
            efgig536 = c.rt_input_gen;
            efv536 = true;
        } else efv536 = false;
    } else efv536 = false;
    return e;
}

/* 0.93: one preallocated render-pass descriptor, fully reset
 * per pass instead of allocating a fresh descriptor (121
 * passes/frame in 0.92). Every attachment field the backend
 * ever sets is cleared here, so reuse cannot leak a stale
 * texture/resolve/clear into the next pass. */
MTLRenderPassDescriptor *pass_desc_template() {
    auto &g577 = G; /* phase577: refs once */
    if (ac4_metal_texreadhot_local_nocopy(1)) g577.stats.texreadhot_local_nocopy++; else g577.stats.texreadhot_local_miss++;
    auto &g575 = G; /* phase575: refs once */
    if (ac4_metal_passphhot_local_nocopy(1)) g575.stats.passphhot_local_nocopy++; else g575.stats.passphhot_local_miss++;
    auto &st522 = g575.stats; /* phase522 */
    if (!g575.pass_desc_template) {
        g575.pass_desc_template =
            [MTLRenderPassDescriptor renderPassDescriptor];
        st522.pass_desc_new++;
    } else st522.pass_desc_reuse++;
    MTLRenderPassDescriptor *pd = g575.pass_desc_template;
    /*1080 da456/sa456 aliases removed, pd.depthAttachment/pd.stencilAttachment direct*/
    if (ac4_metal_da456alias1080_known(1)) st522.da456alias1080_nocopy++; else st522.da456alias1080_miss++;
    if (ac4_metal_ds_att_local_nocopy(pd != nil))
        st522.ds_att_local_nocopy++;
    else st522.ds_att_local_miss++;
    auto *catt995 = pd.colorAttachments; /*995 base once*/
    if (ac4_metal_catt995_known(catt995!=nil?1:0)) st522.catt995_nocopy++; else st522.catt995_miss++;
    for (int i = 0; i < 8; i++) {
        auto *a = catt995[i]; /*995*/
        if (ac4_metal_passdesc918_skip(a.texture == nil)) {
            st522.passdesc918_nocopy++; continue; } /*918*/
        st522.passdesc918_miss++;
        a.texture = nil; a.resolveTexture = nil;
        a.resolveLevel = 0; a.resolveSlice = 0;
        a.resolveDepthPlane = 0;
        a.loadAction = MTLLoadActionDontCare;
        a.storeAction = MTLStoreActionDontCare;
        a.clearColor = MTLClearColorMake(0,0,0,0);
    }
    if (ac4_metal_passdesc918_skip(pd.depthAttachment.texture == nil))
        st522.passdesc918_nocopy++; /*918*/
    else { st522.passdesc918_miss++;
    pd.depthAttachment.texture = nil;
    pd.depthAttachment.resolveTexture = nil;
    pd.depthAttachment.level = 0; pd.depthAttachment.slice = 0;
    pd.depthAttachment.resolveLevel = 0;
    pd.depthAttachment.resolveSlice = 0;
    pd.depthAttachment.resolveDepthPlane = 0;
    pd.depthAttachment.loadAction = MTLLoadActionDontCare;
    pd.depthAttachment.storeAction = MTLStoreActionDontCare;
    pd.depthAttachment.clearDepth = 1.0; }
    if (ac4_metal_passdesc918_skip(pd.stencilAttachment.texture == nil))
        st522.passdesc918_nocopy++; /*918*/
    else { st522.passdesc918_miss++;
    pd.stencilAttachment.texture = nil;
    pd.stencilAttachment.resolveTexture = nil;
    pd.stencilAttachment.level = 0; pd.stencilAttachment.slice = 0;
    pd.stencilAttachment.resolveLevel = 0;
    pd.stencilAttachment.resolveSlice = 0;
    pd.stencilAttachment.resolveDepthPlane = 0;
    pd.stencilAttachment.loadAction = MTLLoadActionDontCare;
    pd.stencilAttachment.storeAction = MTLStoreActionDontCare;
    pd.stencilAttachment.clearStencil = 0; }
    pd.renderTargetArrayLength = 0;
    pd.renderTargetWidth = 0; pd.renderTargetHeight = 0;
    pd.defaultRasterSampleCount = 1;
    pd.visibilityResultBuffer = nil;
    return pd;
}
bool eff_has_pending_clear(const EffRT &e) { /* 0.95 */
    auto &g549 = G; /* phase549 HARDER hot local */
    if (ac4_metal_effclrhot_local_nocopy(1))
        g549.stats.effclrhot_local_nocopy++;
    else g549.stats.effclrhot_local_miss++;
    auto &st522 = g549.stats; /* phase522 */
    if (ac4_metal_effclrcounthot_local_nocopy(1)) st522.effclrcounthot_local_nocopy++; else st522.effclrcounthot_local_miss++; /*673*/
    if (ac4_metal_clrcounthot_local_nocopy(1)) st522.clrcounthot_local_nocopy++; else st522.clrcounthot_local_miss++; /*793*/
    if (g549.clear_rtv.empty() && g549.clear_dsv.empty()) return false;
    /* phase397: identical handles + clear/res gens =
     * identical verdict (see header); skip key scan. */
    bool eff_clr_same = g549.eff_clr_valid &&
        g549.eff_clr_nrtv == e.nrtv && g549.eff_clr_dsv == e.dsv;
    for (int i = 0; eff_clr_same && i < 8; i++)
        if (g549.eff_clr_rtv[i] != e.rtv[i])
            eff_clr_same = false;
    if (ac4_metal_eff_clr_plan_hit(g549.eff_clr_valid,
            eff_clr_same, g549.eff_clr_clear_gen, g549.clear_gen,
            g549.eff_clr_res_gen, g549.res_gen)) {
        st522.eff_clr_plan_skip++;
        return g549.eff_clr_value;
    }
    st522.eff_clr_plan_miss++;
    bool hit = false, complete = true;
    for (uint32_t i = 0; i < e.nrtv && i < 8; i++)
        if (e.rtv[i]) {
            Res *r = find_res_raw(e.rtv[i]); /* phase431 */
            if (!r) complete = false;
            /* phase529: empty map count is exactly 0. */
            if (ac4_metal_eff_clear_count_needed(hit ? 1 : 0) &&
                !g549.clear_rtv.empty() && (ac4_metal_clrcounthot_maybe(1) ? g549.clear_rtv.find(clear_key_of_res(e.rtv[i], r)) != g549.clear_rtv.end() : g549.clear_rtv.count(clear_key_of_res(e.rtv[i], r)) != 0))
                hit = true; /*673*/
        }
    if (e.dsv) {
        Res *r = find_res_raw(e.dsv); /* phase431 */
        if (!r) complete = false;
        if (ac4_metal_eff_clear_count_needed(hit ? 1 : 0) &&
            !g549.clear_dsv.empty() &&
            (ac4_metal_clrcounthot_maybe(1) ? g549.clear_dsv.find(clear_key_of_res(e.dsv, r)) != g549.clear_dsv.end() : g549.clear_dsv.count(clear_key_of_res(e.dsv, r)) != 0))
            hit = true; /* phase529 empty=0, 673 */
    }
    if (complete) {
        for (int i = 0; i < 8; i++)
            g549.eff_clr_rtv[i] = e.rtv[i];
        g549.eff_clr_nrtv = e.nrtv; g549.eff_clr_dsv = e.dsv;
        g549.eff_clr_clear_gen = g549.clear_gen;
        g549.eff_clr_res_gen = g549.res_gen;
        g549.eff_clr_value = hit; g549.eff_clr_valid = true;
    } else g549.eff_clr_valid = false;
    return hit;
}
/* 1.00: mark a texture read (SRV/UAV/copy/resolve/present/
 * mips). A read of a DontCare-stored pending write unlearns
 * immediately (pattern changed; that frame may be wrong,
 * same contract as 0.99 dc load). Cheap: map empty/small,
 * only called for declared guest binds + copy sources. */
void note_tex_read(id<MTLTexture> t) {
    auto &g577 = G; /* phase577: refs once */
    if (ac4_metal_texreadhot_local_nocopy(1)) g577.stats.texreadhot_local_nocopy++; else g577.stats.texreadhot_local_miss++;
    auto &g575 = G; /* phase575: refs once */
    if (ac4_metal_passphhot_local_nocopy(1)) g575.stats.passphhot_local_nocopy++; else g575.stats.passphhot_local_miss++;
    auto &st482 = g575.stats; /* phase482 */
    auto &track482 = g575.store_track;
    if (ac4_metal_storetrack_local_nocopy(t != nil && !track482.empty()))
        st482.storetrack_local_nocopy++;
    else st482.storetrack_local_miss++;
    if (!t || track482.empty()) return;
    /* Phase377: repeat note in same store_track gen is
     * an exact no-op (was 2 hash finds per bound SRV/UAV
     * tex per draw/dispatch, PS UAV loop outside the
     * bind plan every draw). Miss runs exact prior. */
    uint64_t tptr = (uint64_t)(uintptr_t)t;
    auto &trc = g575.tex_read_cache[
        ac4_metal_tex_read_cache_slot(tptr)];
    /*1100 gen482 alias removed, g575.store_track_gen direct*/ if (ac4_metal_gen482alias1100_known(1)) st482.gen482alias1100_nocopy++; else st482.gen482alias1100_miss++;
    if (ac4_metal_tex_read_cache_hit(trc.ptr, tptr,
            trc.gen, g575.store_track_gen)) {
        st482.tex_read_cache_hits++; return; }
    st482.tex_read_cache_miss++;
    if (ac4_metal_trackfindhot_local_nocopy(1)) st482.trackfindhot_local_nocopy++; else st482.trackfindhot_local_miss++; /*719*/
    for (uint64_t kind = 0; kind < 2; kind++) {
        auto it = ac4_metal_track_find_maybe(track482.empty() ? 1 : 0) ? track482.find(
            tptr ^ (kind * 0x9e3779b97f4a7c15ull)) : track482.end(); /*719*/
        if (it == track482.end()) continue;
        auto &e482 = it->second;
        if (!e482.pending) continue;
        if (e482.applied && e482.learned) {
            e482.learned = false; e482.streak = 0;
            e482.blacklisted = true; /* phase229 */
            st482.store_unlearned++;
        }
        e482.read = true;
    }
    trc.ptr = tptr; trc.gen = g575.store_track_gen;
}
/* 1.00: evaluate previous pending write at re-attach, learn
 * after 2 wasted cycles, return apply-DontCare for THIS
 * write. Caller excludes swapchain + MSAA. next_load_is_load
 * = this attach Loads prior contents (consumes the store). */
bool store_dc_attach(id<MTLTexture> t, uint64_t kind,
                     bool next_load_is_load, uint64_t bytes,
                     bool eligible) {
    auto &g577 = G; /* phase577: refs once */
    if (ac4_metal_texreadhot_local_nocopy(1)) g577.stats.texreadhot_local_nocopy++; else g577.stats.texreadhot_local_miss++;
    auto &g575 = G; /* phase575: refs once */
    if (ac4_metal_passphhot_local_nocopy(1)) g575.stats.passphhot_local_nocopy++; else g575.stats.passphhot_local_miss++;
    auto &st522 = g575.stats; /* phase522 */
    if (!t) return false;
    auto &st482 = g575.stats; auto &track482 = g575.store_track;
    g575.store_track_gen++; /* phase377: pending/read reset */
    if (track482.size() > 4096) track482.clear();
    uint64_t key = (uint64_t)(uintptr_t)t ^
                   (kind * 0x9e3779b97f4a7c15ull);
    if (ac4_metal_storeemplacehot_local_nocopy(ac4_metal_store_track_key_ok((uint64_t)(uintptr_t)t, kind))) st482.storeemplacehot_local_nocopy++; else st482.storeemplacehot_local_miss++; Global::StoreTrack &tr = track482.try_emplace(key).first->second; /*693*/
    /* phase453: shape properties once (see header) */
    /*1101 t_w453/t_h453/t_fmt453 aliases removed, shape direct*/ if (ac4_metal_tshape453alias1101_known(1)) st482.tshape453alias1101_nocopy++; else st482.tshape453alias1101_miss++;
    if (ac4_metal_cls_prop_local_nocopy(1))
        st522.cls_prop_local_nocopy++;
    if (tr.w != (uint32_t)t.width || tr.h != (uint32_t)t.height ||
        tr.fmt != (uint32_t)t.pixelFormat) {
        tr = Global::StoreTrack{}; /* pointer reuse / shape change */
        tr.w = (uint32_t)t.width; tr.h = (uint32_t)t.height;
        tr.fmt = (uint32_t)t.pixelFormat;
    }
    /*1104 pend482/read482 aliases removed, tr fields direct*/ if (ac4_metal_pendread482alias1104_known(1)) st482.pendread482alias1104_nocopy++; else st482.pendread482alias1104_miss++;
    bool learned482 = tr.learned;
    if (ac4_metal_store_wasted(tr.pending, tr.read,
                               next_load_is_load)) {
        uint32_t streak482 = ++tr.streak;
        st482.store_waste_passes++;
        st482.store_waste_bytes += tr.bytes;
        if (!learned482 && ac4_metal_store_learned(streak482) &&
            ac4_metal_dc_learn_ok(tr.blacklisted)) {
            tr.learned = true; learned482 = true;
            st482.store_learned++;
        }
    } else if (tr.pending) {
        if (learned482) { st482.store_unlearned++;
            tr.blacklisted = true; } /* phase229 */
        tr.learned = false; learned482 = false; tr.streak = 0;
    }
    bool apply = learned482 && eligible;
    tr.pending = true; tr.read = false; tr.applied = apply;
    tr.bytes = bytes;
    if (apply) {
        st482.store_dc_passes++;
        st482.store_dc_bytes += bytes;
    }
    return apply;
}
bool pass_matches(const EffRT &e) { /* round3 hoist */
    auto &g561 = G; /* phase561 */
    if (ac4_metal_renc2hot_local_nocopy(1))
        g561.stats.renc2hot_local_nocopy++;
    else g561.stats.renc2hot_local_miss++;
    if (!g561.renc) return false;
    /* 0.96: identity = resolved attachment texture, not RTV
     * handle. Different views of one resource (or trailing
     * null slots) reopened the identical descriptor with
     * Load+Store + full rebind. Any texture difference still
     * breaks, so semantics are identical by construction. */
    /*1105 et482/pt482 aliases removed, tex rows direct*/ if (ac4_metal_etpt482alias1105_known(1)) g561.stats.etpt482alias1105_nocopy++; else g561.stats.etpt482alias1105_miss++;
    for (uint32_t i = 0; i < 8; i++)
        if (e.tex[i] != g561.pass_tex[i]) return false; /* phase364 */
    return e.ds_tex == g561.pass_ds_tex;
}
id<MTLRenderCommandEncoder> ensure_render_encoder(Ctx &c,
        const EffRT &eff) { /* round3 hoist */
    auto &g561 = G; /* phase561 */
    if (ac4_metal_renc2hot_local_nocopy(1))
        g561.stats.renc2hot_local_nocopy++;
    else g561.stats.renc2hot_local_miss++;
    auto &st504 = g561.stats; /* phase504 */
    auto &renc539 = g561.renc; /* phase539 */
    auto &pddc539 = g561.pass_depth_dc;
    auto &cld539 = g561.clear_dsv;
    auto &phs539 = g561.pass_has_stencil;
    auto &psu539 = g561.pass_stencil_used;
    auto &psdc539 = g561.pass_stencil_dc;
    auto &clr539 = g561.clear_rtv;
    /*1044 dstex942 alias removed, eff.ds_tex direct*/
    if (ac4_metal_dstexalias1044_known(1)) st504.dstexalias1044_nocopy++; else st504.dstexalias1044_miss++;
    if (ac4_metal_dstex942_known(eff.ds_tex!=nil?1:0)) st504.dstex942_nocopy++; else st504.dstex942_miss++;
    /*1043 nrtv933 alias removed, eff.nrtv direct*/
    if (ac4_metal_nrtvalias1043_known(1)) st504.nrtvalias1043_nocopy++; else st504.nrtvalias1043_miss++;
    if (ac4_metal_nrtv933_known((int)eff.nrtv)) st504.nrtv933_nocopy++; else st504.nrtv933_miss++;
    if (ac4_metal_rencpasshot_local_nocopy(eff.nrtv != 0))
        st504.rencpasshot_local_nocopy++;
    else st504.rencpasshot_local_miss++;
    if (ac4_metal_renderenc_local_nocopy(eff.nrtv != 0))
        st504.renderenc_local_nocopy++;
    else st504.renderenc_local_miss++;
    /* 0.95: deferred in-pass clear must restart so LoadClear
     * consumption applies it; reused encoder would drop it. */
    bool pend917 = false, pend917_valid = false; /*917*/
    if (pass_matches(eff)) {
        pend917 = eff_has_pending_clear(eff);
        pend917_valid = true;
        if (!pend917) return renc539;
    }
    maybe_commit_segment(); /* 0.97: commit tail at pass boundary;
        commit_cb ends encoders, pass state below re-created */
    /*1040 hasrenc934 alias removed, renc539!=nil direct*/
    if (ac4_metal_hasrencalias1040_known(1)) st504.hasrencalias1040_nocopy++; else st504.hasrencalias1040_miss++;
    if (ac4_metal_hasrenc934_known((renc539 != nil)?1:0)) st504.hasrenc934_nocopy++; else st504.hasrenc934_miss++;
    if (renc539 != nil) { /*934*/
        if (ac4_metal_pendclr917_reuse(pend917_valid)) {
            st504.pendclr917_nocopy++;
        } else {
            st504.pendclr917_miss++;
            pend917 = eff_has_pending_clear(eff);
        }
        if (pend917) st504.clear_coalesced++;
    }
    if (renc539 != nil) st504.pass_break_rt++; /*934*/ /* round2 */
    end_encoders();
    id<MTLCommandBuffer> cb = ensure_cb(); if (!cb) return nil;
    MTLRenderPassDescriptor *pd = pass_desc_template(); /* 0.93 reuse */
    /*1048 catt978 alias removed, pd.colorAttachments direct*/
    if (ac4_metal_cattalias1048_known(1)) st504.cattalias1048_nocopy++; else st504.cattalias1048_miss++;
    if (ac4_metal_catt978_known(pd.colorAttachments!=nil?1:0)) st504.catt978_nocopy++; else st504.catt978_miss++;
    /*1085 dead da456/sa456 declarations removed, pd.depthAttachment/pd.stencilAttachment direct*/
    if (ac4_metal_da456dead1085_known(1)) st504.da456dead1085_nocopy++; else st504.da456dead1085_miss++;
    bool any = false; NSUInteger aw=0,ah=0,asc=0;
    uint64_t dc_sig = 1469598103934665603ull; /* 0.99 */
    /*1049 rtvlim945 alias removed, eff.nrtv limit direct*/
    if (ac4_metal_rtvlimalias1049_known(1)) st504.rtvlimalias1049_nocopy++; else st504.rtvlimalias1049_miss++;
    /*1060 rtvlimfix1060*/
    if (ac4_metal_rtvlimfix1060_known(1)) st504.rtvlimfix1060_nocopy++; else st504.rtvlimfix1060_miss++;
    if (ac4_metal_rtvlim945_known((eff.nrtv < 8 ? eff.nrtv : 8)!=0?1:0)) st504.rtvlim945_nocopy++; else st504.rtvlim945_miss++;
    /*1045 etex972 alias removed, eff.tex direct*/
    if (ac4_metal_etexalias1045_known(1)) st504.etexalias1045_nocopy++; else st504.etexalias1045_miss++;
    if (ac4_metal_efftex972_known(eff.tex!=nullptr?1:0)) st504.efftex972_nocopy++; else st504.efftex972_miss++;
    for (uint32_t i = 0; i < (eff.nrtv < 8 ? eff.nrtv : 8); i++) { /*933 945 1049*/
        dc_sig ^= (uint64_t)(uintptr_t)eff.tex[i]; /*364 972 1045*/
        dc_sig *= 1099511628211ull; }
    dc_sig ^= (uint64_t)(uintptr_t)eff.ds_tex /*942 1044*/
              + eff.nrtv; /*933*/
    /* Phase229: first-draw identity in sig (see header). PS
     * via handle-checked cache, state handles + vp/sc rects;
     * a clear-only pass gets whatever state is current, which
     * simply misses (Load, exact prior safe path). */
    { /* phase427: dc-sig PS Res no-copy (see header);
       * miss exact prior find_res held in a local. */
      const Res *psh229; /* phase446 raw miss */
      /*1050 psh973 alias removed, c.shader[AC4_STAGE_PS] direct*/
      if (ac4_metal_pshalias1050_known(1)) st504.pshalias1050_nocopy++; else st504.pshalias1050_miss++;
      if (ac4_metal_psslot973_known(c.shader[AC4_STAGE_PS]!=0?1:0)) st504.psslot973_nocopy++; else st504.psslot973_miss++;
      /*1056 psrh984/psr984 aliases removed, c.shader_res_h/c.shader_res direct*/
      if (ac4_metal_psresalias1056_known(1)) st504.psresalias1056_nocopy++; else st504.psresalias1056_miss++;
      if (ac4_metal_psres984_known(c.shader_res_h!=nullptr?1:0)) st504.psres984_nocopy++; else st504.psres984_miss++;
      if (ac4_metal_dc_sig_res_cached(
              c.shader_res_h[AC4_STAGE_PS], c.shader[AC4_STAGE_PS])) { /*973 984 1050*/
          st504.dc_sig_res_nocopy++;
          psh229 = c.shader_res[AC4_STAGE_PS].get(); /*984 1056*/
      } else {
          st504.dc_sig_res_miss++;
          psh229 = find_res_raw(c.shader[AC4_STAGE_PS]); /*973 1050*/
          if (ac4_metal_miss_raw_nocopy(psh229 != nullptr))
              st504.miss_raw_nocopy++; else st504.miss_raw_miss++;
      }
      dc_sig = ac4_metal_dc_sig_mix(dc_sig,
                   psh229 ? psh229->fnv : 0);
      /*1022 dcstate963 alias removed, state word direct*/
      if (ac4_metal_dcstatealias1022_known(1)) st504.dcstatealias1022_nocopy++; else st504.dcstatealias1022_miss++;
      /*1023 dcraster963 alias removed, raster word direct*/
      if (ac4_metal_dcrasteralias1023_known(1)) st504.dcrasteralias1023_nocopy++; else st504.dcrasteralias1023_miss++;
      if (ac4_metal_dcsigstate963_known((((uint64_t)c.blend << 32) | c.depth)!=0?1:0)) st504.dcsigstate963_nocopy++; else st504.dcsigstate963_miss++;
      dc_sig = ac4_metal_dc_sig_mix(dc_sig, ((uint64_t)c.blend << 32) | c.depth); /*963 1022*/
      dc_sig = ac4_metal_dc_sig_mix(dc_sig, ((uint64_t)c.raster << 32) | ((uint64_t)c.nvp << 8) | c.nsc); /*963 1023*/
      /*1024 vp979/sc979 aliases removed, c.vp[0]/c.sc[0] direct*/
      if (ac4_metal_dcvpscalias1024_known(1)) st504.dcvpscalias1024_nocopy++; else st504.dcvpscalias1024_miss++;
      if (ac4_metal_dcvpsc979_known(c.vp[0]!=nullptr?1:0)) st504.dcvpsc979_nocopy++; else st504.dcvpsc979_miss++;
      for (int i = 0; i < 4; i++) {
          uint32_t bits; memcpy(&bits, &c.vp[0][i], 4); /*1024*/
          dc_sig = ac4_metal_dc_sig_mix(dc_sig, bits);
          dc_sig = ac4_metal_dc_sig_mix(dc_sig,
                       (uint64_t)(uint32_t)c.sc[0][i]); /*1024*/ } }
    bool dc_apply, dc_stencil448, dc_depth448;
    { /* phase448 verdict cache (see header) */
      Global::DcVerdict &dv = g561.dc_vcache[
          ac4_metal_dc_vcache_slot(dc_sig)];
      /*1041 dcgen974 alias removed, g561.dc_gen direct*/
      if (ac4_metal_dcgenalias1041_known(1)) st504.dcgenalias1041_nocopy++; else st504.dcgenalias1041_miss++;
      if (ac4_metal_dcgen974_known(g561.dc_gen!=0?1:0)) st504.dcgen974_nocopy++; else st504.dcgen974_miss++;
      if (ac4_metal_dc_vcache_hit(dv.valid, dv.sig,
              dc_sig, dv.gen, g561.dc_gen)) { /*974*/
          st504.dc_vcache_hits++;
      } else {
          st504.dc_vcache_miss++;
          if (ac4_metal_dcvhot_local_nocopy(1)) st504.dcvhot_local_nocopy++; else st504.dcvhot_local_miss++; /*676*/
          if (ac4_metal_dccounthot_local_nocopy(1)) st504.dccounthot_local_nocopy++; else st504.dccounthot_local_miss++; /*794*/
          /*1057 g561.dc_sigs/g561.dc_blacklist/g561.stencil_dc_sigs/g561.depth_dc_sigs/g561.depth_dc_blacklist aliases removed, g561 sets direct*/
          if (ac4_metal_dcsetsalias1057_known(1)) st504.dcsetsalias1057_nocopy++; else st504.dcsetsalias1057_miss++;
          if (ac4_metal_dcsets980_known(g561.dc_sigs.empty()?1:0)) st504.dcsets980_nocopy++; else st504.dcsets980_miss++;
          /*1082 dccount1004 alias removed, ac4_metal_dccounthot_maybe(1) direct*/
          if (ac4_metal_dccountalias1082_known(1)) st504.dccountalias1082_nocopy++; else st504.dccountalias1082_miss++;
          if (ac4_metal_dccount1004_known(ac4_metal_dccounthot_maybe(1)?1:0)) st504.dccount1004_nocopy++; else st504.dccount1004_miss++;
          dv.apply = ac4_metal_dc_set_maybe(g561.dc_sigs.empty() ? 1 : 0) && (ac4_metal_dccounthot_maybe(1) ? g561.dc_sigs.find(dc_sig) != g561.dc_sigs.end() : g561.dc_sigs.count(dc_sig) != 0) &&
              ac4_metal_dc_learn_ok(
                  ac4_metal_dc_set_maybe(g561.dc_blacklist.empty() ? 1 : 0) && (ac4_metal_dccounthot_maybe(1) ? g561.dc_blacklist.find(dc_sig) != g561.dc_blacklist.end() : g561.dc_blacklist.count(dc_sig) != 0) != 0);
          dv.stencil =
              ac4_metal_dc_set_maybe(g561.stencil_dc_sigs.empty() ? 1 : 0) && (ac4_metal_dccounthot_maybe(1) ? g561.stencil_dc_sigs.find(dc_sig) != g561.stencil_dc_sigs.end() : g561.stencil_dc_sigs.count(dc_sig) != 0) != 0;
          dv.depth = ac4_metal_dc_set_maybe(g561.depth_dc_sigs.empty() ? 1 : 0) && (ac4_metal_dccounthot_maybe(1) ? g561.depth_dc_sigs.find(dc_sig) != g561.depth_dc_sigs.end() : g561.depth_dc_sigs.count(dc_sig) != 0) &&
              ac4_metal_dc_learn_ok(
                  ac4_metal_dc_set_maybe(g561.depth_dc_blacklist.empty() ? 1 : 0) && (ac4_metal_dccounthot_maybe(1) ? g561.depth_dc_blacklist.find(dc_sig) != g561.depth_dc_blacklist.end() : g561.depth_dc_blacklist.count(dc_sig) != 0) != 0);
          dv.sig = dc_sig; dv.gen = g561.dc_gen; /*974*/
          dv.valid = true;
      }
      dc_apply = dv.apply;
      dc_stencil448 = dv.stencil;
      dc_depth448 = dv.depth;
    }
    phs539 = psu539 =
        psdc539 = false; /* 1.00 */
    g561.pass_depth_used = pddc539 = false; /* phase356 */
    /*924 dead attached[] removed*/
    MTLLoadAction attached_la[8] = {}; /* phase415 */
    uint32_t ncolor = 0; bool any_load = false; /* round4 */
    bool any_clear = false, has_ds = false; /* round13 */
    uint64_t load_bytes = 0;
    /*1042 fallback938 alias removed, eff.fallback direct*/
    if (ac4_metal_fallbackalias1042_known(1)) st504.fallbackalias1042_nocopy++; else st504.fallbackalias1042_miss++;
    if (ac4_metal_fallback938_known(eff.fallback?1:0)) st504.fallback938_nocopy++; else st504.fallback938_miss++;
    /*1058 rth981/rtr981 aliases removed, c.rt_res_h/c.rt_res direct*/
    if (ac4_metal_rtresalias1058_known(1)) st504.rtresalias1058_nocopy++; else st504.rtresalias1058_miss++;
    if (ac4_metal_rtres981_known(c.rt_res_h!=nullptr?1:0)) st504.rtres981_nocopy++; else st504.rtres981_miss++;
    /*1046 ertv977 alias removed, eff.rtv direct*/
    if (ac4_metal_ertvalias1046_known(1)) st504.ertvalias1046_nocopy++; else st504.ertvalias1046_miss++;
    if (ac4_metal_effrtv977_known(eff.rtv!=nullptr?1:0)) st504.effrtv977_nocopy++; else st504.effrtv977_miss++;
    /*1047 swaph985 alias removed, g561.swapchain_h direct*/
    if (ac4_metal_swaphalias1047_known(1)) st504.swaphalias1047_nocopy++; else st504.swaphalias1047_miss++;
    if (ac4_metal_swaph985_known(g561.swapchain_h!=0?1:0)) st504.swaph985_nocopy++; else st504.swaph985_miss++;
    /*1053 clr_end986 alias removed, clr539.end() direct*/
    if (ac4_metal_clrendalias1053_known(1)) st504.clrendalias1053_nocopy++; else st504.clrendalias1053_miss++;
    if (ac4_metal_clrend986_known(1)) st504.clrend986_nocopy++; else st504.clrend986_miss++;
    /*1051 swtex991 alias removed, g561.swap_tex_cached direct*/
    if (ac4_metal_swtexalias1051_known(1)) st504.swtexalias1051_nocopy++; else st504.swtexalias1051_miss++;
    if (ac4_metal_swtex991_known(g561.swap_tex_cached!=nil?1:0)) st504.swtex991_nocopy++; else st504.swtex991_miss++;
    /*1054 cld539.empty() alias removed, cld539.empty() direct*/
    if (ac4_metal_cldemptyalias1054_known(1)) st504.cldemptyalias1054_nocopy++; else st504.cldemptyalias1054_miss++;
    if (ac4_metal_cldempty992_known(cld539.empty()?1:0)) st504.cldempty992_nocopy++; else st504.cldempty992_miss++;
    /*1059 clr_empty990 alias removed, clr539.empty() direct*/
    if (ac4_metal_clremptyalias1059_known(1)) st504.clremptyalias1059_nocopy++; else st504.clremptyalias1059_miss++;
    if (ac4_metal_clrempty990_known(clr539.empty()?1:0)) st504.clrempty990_nocopy++; else st504.clrempty990_miss++;
    for (uint32_t i = 0; i < (eff.nrtv < 8 ? eff.nrtv : 8); i++) { /*933 945 1049 1060*/
        id<MTLTexture> t = eff.tex[i]; if (!t) continue; /*364 972 1045*/
        /*1073 eff.rtv[i] alias removed, eff.rtv[i] direct*/
        if (ac4_metal_rtv935alias1073_known(1)) st504.rtv935alias1073_nocopy++; else st504.rtv935alias1073_miss++;
        if (ac4_metal_rtv935_known(eff.rtv[i]!=0?1:0)) st504.rtv935_nocopy++; else st504.rtv935_miss++; /* phase364 */
        /*1083 fmt450 alias removed, (uint32_t)t.pixelFormat direct*/
        if (ac4_metal_fmt450alias1083_known(1)) st504.fmt450alias1083_nocopy++; else st504.fmt450alias1083_miss++;
        /*1094 color tw450/th450 aliases removed, t.width/t.height direct*/
        if (ac4_metal_ctwthalias1094_known(1)) st504.ctwthalias1094_nocopy++; else st504.ctwthalias1094_miss++;
        /*1095 color ((t != nil) ? t.sampleCount : 0) alias removed, t.sampleCount direct*/
        if (ac4_metal_ctscalias1095_known(1)) st504.ctscalias1095_nocopy++; else st504.ctscalias1095_miss++;
        /*1087 color bpp450 alias removed, bpp expression direct*/
        if (ac4_metal_cbpp450alias1087_known(1)) st504.cbpp450alias1087_nocopy++; else st504.cbpp450alias1087_miss++;
        if (ac4_metal_cattachlocal1001_known(1)) st504.cattachlocal1001_nocopy++; else st504.cattachlocal1001_miss++; /*1001 t non-nil proven by continue above*/
        if (ac4_metal_attach_local_nocopy(1)) /*1001 known*/
            st504.attach_local_nocopy++;
        else st504.attach_local_miss++;
        if (!is_color_rt_fmt((uint32_t)t.pixelFormat)) { logf_throttled("rtv non-renderable skipped",eff.rtv[i],(uint32_t)t.pixelFormat) /*935*/; continue; }
        if (!aw) { aw=t.width; ah=t.height; asc=t.sampleCount; }
        else if (t.width!=aw||t.height!=ah||t.sampleCount!=asc) { logf_throttled("rtv size/sample mismatch skipped",eff.rtv[i]) /*935*/; continue; }
        /*1075 att alias removed, pd.colorAttachments[i] direct*/
        if (ac4_metal_attalias1075_known(1)) st504.attalias1075_nocopy++; else st504.attalias1075_miss++;
        pd.colorAttachments[i].texture = t; pd.colorAttachments[i].storeAction = MTLStoreActionStore; any = true;
        if (ac4_metal_attachdead924_dead(1)) st504.attachdead924_nocopy++; else st504.attachdead924_miss++; /*924*/
        ncolor++;
        uint64_t ab913 = ac4_metal_attach913_bytes(t.width, t.height, bpp_for_mtl((uint32_t)t.pixelFormat)); /*913 once*/
        if (ac4_metal_attach913_local_nocopy(1)) st504.attach913_nocopy++; else st504.attach913_miss++;
        /*1092 abs925 alias removed, MSAA byte expression direct*/
        if (ac4_metal_abs925alias1092_known(1)) st504.abs925alias1092_nocopy++; else st504.abs925alias1092_miss++;
        if (ac4_metal_attachmsaa925_bytes(1,1)) st504.attachmsaa925_nocopy++; else st504.attachmsaa925_miss++;
        st504.attach_store_bytes += ac4_metal_attachmsaa925_bytes(ab913, t.sampleCount); /* round4/0.97 925 */
        /* Phase93: Load+Store volume estimate (clear = store
         * only, adjusted below via clear hit). */
        /*1014 abs961 alias removed, abs925*2 direct*/
        if (ac4_metal_absalias1014_known(1)) st504.absalias1014_nocopy++; else st504.absalias1014_miss++;
        if (ac4_metal_attachbytes961_known(ac4_metal_attachmsaa925_bytes(ab913, t.sampleCount)!=0?1:0)) st504.attachbytes961_nocopy++; else st504.attachbytes961_miss++;
        st504.attach_bytes += ac4_metal_attachmsaa925_bytes(ab913, t.sampleCount) * 2; /*913 925 961 1014*/
        uint64_t clr_key448; /* phase448 slot key */
        if (c.rt_res_h[i] == eff.rtv[i]) { /*935 981*/
            /*1090 color rr448 alias removed, c.rt_res[i].get() direct*/
            if (ac4_metal_crr448alias1090_known(1)) st504.crr448alias1090_nocopy++; else st504.crr448alias1090_miss++;
            if (ac4_metal_clear_key_nocopy(c.rt_res[i].get() != nullptr))
                st504.clear_key_nocopy++;
            else st504.clear_key_miss++;
            clr_key448 = clear_key_of_res(eff.rtv[i], c.rt_res[i].get()); /*935*/
        } else clr_key448 = clear_key_of(eff.rtv[i]); /*935*/
        if (ac4_metal_clrfindhot_local_nocopy(1)) st504.clrfindhot_local_nocopy++; else st504.clrfindhot_local_miss++; auto cl = ac4_metal_clear_find_maybe(clr539.empty() ? 1 : 0) ? clr539.find(clr_key448) : clr539.end() /*986 990 1053*/; /*700 round8*/
        if (cl != clr539.end()) /*986 1053*/ {
            pd.colorAttachments[i].loadAction = MTLLoadActionClear;
            attached_la[i] = MTLLoadActionClear; /*919*/
            if (ac4_metal_attachla919_known(0)) st504.attachla919_nocopy++; else st504.attachla919_miss++;
            { /*1072 clr966 alias removed, cl->second direct*/
              if (ac4_metal_clr966alias1072_known(1)) st504.clr966alias1072_nocopy++; else st504.clr966alias1072_miss++;
              if (ac4_metal_clrrgba966_known(cl->second[0]!=0?1:0)) st504.clrrgba966_nocopy++; else st504.clrrgba966_miss++;
              pd.colorAttachments[i].clearColor = MTLClearColorMake(cl->second[0], cl->second[1],
                                               cl->second[2], cl->second[3]); }
            any_clear = true; /* round13 */
            clr539.erase(cl); g561.clear_gen++;
            st504.attach_bytes -= ab913; /*913*/
        } else if (dc_apply) { /* 0.99 learned DontCare */
            pd.colorAttachments[i].loadAction = MTLLoadActionDontCare;
            attached_la[i] = MTLLoadActionDontCare; /*919*/
            if (ac4_metal_attachla919_known(2)) st504.attachla919_nocopy++; else st504.attachla919_miss++;
            st504.dc_load_passes++;
            st504.dc_load_bytes += ab913; /*913*/
            st504.attach_bytes -= ab913; /*913*/
        } else { pd.colorAttachments[i].loadAction = MTLLoadActionLoad;
            attached_la[i] = MTLLoadActionLoad; /*919*/
            if (ac4_metal_attachla919_known(1)) st504.attachla919_nocopy++; else st504.attachla919_miss++; any_load = true;
            load_bytes += ab913; /* round13 913 */
            st504.attach_load_bytes += ab913; /*913*/ }
        /*1055 attached_la[i] alias removed, attached_la[i] direct*/
        if (ac4_metal_laalias1055_known(1)) st504.laalias1055_nocopy++; else st504.laalias1055_miss++;
        if (ac4_metal_attachla993_known(attached_la[i]==MTLLoadActionLoad?1:0)) st504.attachla993_nocopy++; else st504.attachla993_miss++;
        /*1036 isswap929 alias removed, eff.rtv[i]==g561.swapchain_h direct 1047*/
        if (ac4_metal_isswapalias1036_known(1)) st504.isswapalias1036_nocopy++; else st504.isswapalias1036_miss++;
        if (ac4_metal_swap929_known((eff.rtv[i] == g561.swapchain_h)?1:0)) st504.swap929_nocopy++; else st504.swap929_miss++;
        { /*916 swap415 census folded, identical counts*/
          /*1007 swtex982 alias removed, g561.swap_tex_cached direct 1051*/
          if (ac4_metal_swtexalias1007_known(1)) st504.swtexalias1007_nocopy++; else st504.swtexalias1007_miss++;
          if (ac4_metal_swaptex982_known(g561.swap_tex_cached!=nil?1:0)) st504.swaptex982_nocopy++; else st504.swaptex982_miss++;
          if (ac4_metal_swapfold916_is_swap(eff.rtv[i] == g561.swapchain_h,
                  g561.swap_tex_cached && t == g561.swap_tex_cached)) {
              if (ac4_metal_swapfold916_local_nocopy(1)) st504.swapfold916_nocopy++; else st504.swapfold916_miss++;
              g561.swap415_frame_passes++;
              /*1009 la923 alias removed, attached_la[i] direct*/
              if (ac4_metal_laalias1009_known(1)) st504.laalias1009_nocopy++; else st504.laalias1009_miss++;
              if (ac4_metal_swapla923_known(attached_la[i]==MTLLoadActionLoad?1:0)) st504.swapla923_nocopy++; else st504.swapla923_miss++;
              if (attached_la[i] == MTLLoadActionClear) {
                  st504.swap415_pass_clear++;
                  g561.swap910_frame_clears++; }
              else if (attached_la[i] == MTLLoadActionDontCare) { /*923 1009*/
                  st504.swap415_pass_dc++;
                  g561.swap415_frame_dcs++; } /*1205*/
              else { st504.swap415_pass_load++;
                  g561.swap415_frame_loads++; }
              g561.swap415_last_dc =
                  attached_la[i] == MTLLoadActionDontCare ? 1 : 0; /*923 1009*/
          } }
        { /* 1.00 learned store DontCare (never swapchain/MSAA) */
          /*1010 sb alias removed, ab913 direct*/
          if (ac4_metal_sbalias1010_known(1)) st504.sbalias1010_nocopy++; else st504.sbalias1010_miss++;
          /*1037 csingle937 alias removed, t.sampleCount==1 direct*/
          if (ac4_metal_csinglealias1037_known(1)) st504.csinglealias1037_nocopy++; else st504.csinglealias1037_miss++;
          if (ac4_metal_csingle937_known((t.sampleCount == 1)?1:0)) st504.csingle937_nocopy++; else st504.csingle937_miss++;
          /*1068 elig alias removed, eligibility direct*/
          if (ac4_metal_eligalias1068_known(1)) st504.eligalias1068_nocopy++; else st504.eligalias1068_miss++;
          /*1038 loadla930 alias removed, attached_la[i]==MTLLoadActionLoad direct*/
          if (ac4_metal_loadlaalias1038_known(1)) st504.loadlaalias1038_nocopy++; else st504.loadlaalias1038_miss++;
          if (ac4_metal_loadla930_known((attached_la[i] == MTLLoadActionLoad)?1:0)) st504.loadla930_nocopy++; else st504.loadla930_miss++;
          if (ac4_metal_storela921_known((attached_la[i] == MTLLoadActionLoad)?1:0)) st504.storela921_nocopy++; else st504.storela921_miss++; /*921*/
          if (store_dc_attach(t, 0,
                  attached_la[i] == MTLLoadActionLoad, ab913, (!eff.fallback && !(eff.rtv[i] == g561.swapchain_h) && (t.sampleCount == 1)))) { /*930 1038*/
              pd.colorAttachments[i].storeAction = MTLStoreActionDontCare;
              st504.attach_store_bytes -= ab913; /*1010*/
              st504.attach_bytes -= ab913; /*1010*/
          } }
    }
    /* phase916: swap415 census folded above */
    /*1039 hasaw994 alias removed, aw!=0 direct*/
    if (ac4_metal_hasawalias1039_known(1)) st504.hasawalias1039_nocopy++; else st504.hasawalias1039_miss++;
    if (ac4_metal_hasaw994_known((aw != 0)?1:0)) st504.hasaw994_nocopy++; else st504.hasaw994_miss++;
    /*1074 eff.dsv alias removed, eff.dsv direct*/
    if (ac4_metal_dsv940alias1074_known(1)) st504.dsv940alias1074_nocopy++; else st504.dsv940alias1074_miss++;
    if (ac4_metal_dsv940_known(eff.dsv!=0?1:0)) st504.dsv940_nocopy++; else st504.dsv940_miss++;
    if (eff.dsv) { /*940*/
        id<MTLTexture> t = eff.ds_tex; /*942 1044 phase364*/
        /*1081 dt1003 alias removed, t!=nil direct; 1084 invalid identifier fixed exact*/
        if (ac4_metal_dt1003alias1081_known(1)) st504.dt1003alias1081_nocopy++; else st504.dt1003alias1081_miss++;
        if (ac4_metal_dt1003fix1084_known(1)) st504.dt1003fix1084_nocopy++; else st504.dt1003fix1084_miss++;
        if (ac4_metal_hastalias1018_known(1)) st504.hastalias1018_nocopy++; else st504.hastalias1018_miss++;
        if (ac4_metal_hast999_known((t != nil)?1:0)) st504.hast999_nocopy++; else st504.hast999_miss++;
        /*1086 depth fmt450 alias removed, format expression direct*/
        if (ac4_metal_dfmt450alias1086_known(1)) st504.dfmt450alias1086_nocopy++; else st504.dfmt450alias1086_miss++;
        /*1097 depth tw450/th450 aliases removed, conditional size direct*/
        if (ac4_metal_dtwthalias1097_known(1)) st504.dtwthalias1097_nocopy++; else st504.dtwthalias1097_miss++;
        /*1098 depth tsc450 alias removed, conditional sampleCount direct*/
        if (ac4_metal_dtscalias1098_known(1)) st504.dtscalias1098_nocopy++; else st504.dtscalias1098_miss++;
        /*1089 depth bpp450 alias removed, bpp expression direct*/
        if (ac4_metal_dbpp450alias1089_known(1)) st504.dbpp450alias1089_nocopy++; else st504.dbpp450alias1089_miss++;
        if (ac4_metal_dattachlocal1000_known((t != nil)?1:0)) st504.dattachlocal1000_nocopy++; else st504.dattachlocal1000_miss++; /*1000 1018*/
        if (ac4_metal_attach_local_nocopy((t != nil))) /*1000 1018 known*/
            st504.attach_local_nocopy++;
        else st504.attach_local_miss++;
        if (ac4_metal_dtexguard1003_known((t != nil)?1:0)) st504.dtexguard1003_nocopy++; else st504.dtexguard1003_miss++;
        if ((t != nil) && !is_depth_fmt((uint32_t)t.pixelFormat)) { logf_throttled("dsv non-depth skipped",eff.dsv,(uint32_t)t.pixelFormat) /*940*/; t=nil;  }
        if ((t != nil) && (aw != 0) && (((t != nil) ? t.width : 0)!=aw||((t != nil) ? t.height : 0)!=ah||((t != nil) ? t.sampleCount : 0)!=asc)) /*994*/ { logf_throttled("dsv size/sample mismatch skipped",eff.dsv) /*940*/; t=nil;  }
        if ((t != nil)) { /*1003*/
            has_ds = true; /* round13 */
            if (!(aw != 0)) { aw = ((t != nil) ? t.width : 0); ah = ((t != nil) ? t.height : 0); asc = ((t != nil) ? t.sampleCount : 0); } /*994*/
            pd.depthAttachment.texture = t; /*924*/
            pd.depthAttachment.storeAction = MTLStoreActionStore; any = true;
            uint64_t db914 = ac4_metal_dattach914_bytes(((t != nil) ? t.width : 0), ((t != nil) ? t.height : 0), bpp_for_mtl((t != nil) ? (uint32_t)t.pixelFormat : 0)); /*914 once*/
            if (ac4_metal_dattach914_local_nocopy(1)) st504.dattach914_nocopy++; else st504.dattach914_miss++;
            /*1093 dbs926 alias removed, MSAA byte expression direct*/
            if (ac4_metal_dbs926alias1093_known(1)) st504.dbs926alias1093_nocopy++; else st504.dbs926alias1093_miss++;
            if (ac4_metal_dattachmsaa926_bytes(1,1)) st504.dattachmsaa926_nocopy++; else st504.dattachmsaa926_miss++;
            /*1015 dbs962 alias removed, dbs926*2 direct*/
            if (ac4_metal_dbsalias1015_known(1)) st504.dbsalias1015_nocopy++; else st504.dbsalias1015_miss++;
            if (ac4_metal_dattachbytes962_known(ac4_metal_dattachmsaa926_bytes(db914, ((t != nil) ? t.sampleCount : 0))!=0?1:0)) st504.dattachbytes962_nocopy++; else st504.dattachbytes962_miss++;
            st504.attach_bytes += ac4_metal_dattachmsaa926_bytes(db914, ((t != nil) ? t.sampleCount : 0)) * 2; /* phase93 914 926 962 1015 */
            st504.attach_store_bytes += db914; /*914*/
            /* Phase 69: pipeline declares stencil format whenever
             * ds is D32F_S8, so the pass must attach stencil every
             * time, not only on a pending clear (mismatch class). */
            /*1088 fmt450 compile-breaker fixed, format direct*/
            if (ac4_metal_fmt450fix1088_known(1)) st504.fmt450fix1088_nocopy++; else st504.fmt450fix1088_miss++;
            phs539 = is_stencil_fmt((uint32_t)t.pixelFormat);
            /*1020 hasstencil996 alias removed, phs539 direct*/
            if (ac4_metal_hasstencilalias1020_known(1)) st504.hasstencilalias1020_nocopy++; else st504.hasstencilalias1020_miss++;
            if (ac4_metal_hasstencil996_known(phs539?1:0)) st504.hasstencil996_nocopy++; else st504.hasstencil996_miss++;
            /*998 psu/psdc already false, redundant reset skipped*/
            if (ac4_metal_streset998_known(1)) st504.streset998_nocopy++; else st504.streset998_miss++;
            uint64_t dsv_key448; /* phase448 once */
            /*1078 dsv_res448 alias removed, slot verdict direct*/
            if (ac4_metal_dsvresalias1078_known(1)) st504.dsvresalias1078_nocopy++; else st504.dsvresalias1078_miss++;
            /*1064 (((t != nil) ? t.sampleCount : 0) == 1) alias removed, ((t != nil) ? t.sampleCount : 0)==1 direct*/
            if (ac4_metal_singlealias1064_known(1)) st504.singlealias1064_nocopy++; else st504.singlealias1064_miss++;
            if (ac4_metal_singlesample932_known((((t != nil) ? t.sampleCount : 0) == 1)?1:0)) st504.singlesample932_nocopy++; else st504.singlesample932_miss++;
            /*1065 (c.rt_res_h[8] == eff.dsv) alias removed, c.rt_res_h[8]==eff.dsv direct*/
            if (ac4_metal_dsvslotalias1065_known(1)) st504.dsvslotalias1065_nocopy++; else st504.dsvslotalias1065_miss++;
            if (ac4_metal_dsvslot928_known((c.rt_res_h[8] == eff.dsv)?1:0)) st504.dsvslot928_nocopy++; else st504.dsvslot928_miss++;
            if ((c.rt_res_h[8] == eff.dsv)) {
                /*1091 depth rr448 alias removed, c.rt_res[8].get() direct*/
                if (ac4_metal_drr448alias1091_known(1)) st504.drr448alias1091_nocopy++; else st504.drr448alias1091_miss++;
                if (ac4_metal_clear_key_nocopy(
                        c.rt_res[8].get() != nullptr))
                    st504.clear_key_nocopy++;
                else st504.clear_key_miss++;
                dsv_key448 = clear_key_of_res(eff.dsv, c.rt_res[8].get()); /*940*/
            } else { dsv_key448 = clear_key_of(eff.dsv); /*940*/ }
            if (ac4_metal_clrfindhot_local_nocopy(1)) st504.clrfindhot_local_nocopy++; else st504.clrfindhot_local_miss++; /*1099 cld_end988 alias removed, cld539.end() direct*/ if (ac4_metal_cldendalias1099_known(1)) st504.cldendalias1099_nocopy++; else st504.cldendalias1099_miss++;
            if (ac4_metal_cldend988_known(1)) st504.cldend988_nocopy++; else st504.cldend988_miss++;
            auto cl448 = ac4_metal_clear_find_maybe(cld539.empty() ? 1 : 0) ? cld539.find(dsv_key448) : cld539.end(); /*700 988 992*/
            /*1069 (cl448 != cld539.end()) alias removed, cl448!=cld539.end() direct*/
            if (ac4_metal_hasclralias1069_known(1)) st504.hasclralias1069_nocopy++; else st504.hasclralias1069_miss++;
            if (ac4_metal_hasclr936_known((cl448 != cld539.end())?1:0)) st504.hasclr936_nocopy++; else st504.hasclr936_miss++;
            /*1070 (((cl448 != cld539.end())) ? (uint32_t)cl448->second[2] : 0) alias removed, flags direct*/
            if (ac4_metal_cflagsalias1070_known(1)) st504.cflagsalias1070_nocopy++; else st504.cflagsalias1070_miss++;
            if (ac4_metal_clrflags931_known((cl448 != cld539.end())?1:0)) st504.clrflags931_nocopy++; else st504.clrflags931_miss++;
            /*1066 (((((cl448 != cld539.end())) ? (uint32_t)cl448->second[2] : 0) & 2) != 0) alias removed, ((((cl448 != cld539.end())) ? (uint32_t)cl448->second[2] : 0)&2)!=0 direct*/
            if (ac4_metal_stencilflagalias1066_known(1)) st504.stencilflagalias1066_nocopy++; else st504.stencilflagalias1066_miss++;
            if (ac4_metal_stencilflag953_known((((((cl448 != cld539.end())) ? (uint32_t)cl448->second[2] : 0) & 2) != 0)?1:0)) st504.stencilflag953_nocopy++; else st504.stencilflag953_miss++;
            if (phs539) { /*996 1020*/
                pd.stencilAttachment.texture = t;
                pd.stencilAttachment.storeAction = MTLStoreActionStore;
                pd.stencilAttachment.loadAction = MTLLoadActionLoad;
                /* 1.00 stencil-unused sig: prior identical
                 * passes never enabled stencil, so load+store
                 * of the stencil plane is pure traffic. A
                 * pending stencil clear vetoes (it writes). */
                if ((c.rt_res_h[8] == eff.dsv)) { /*928 known*/
                    /* phase448 replay 2nd clear_key_of
                     * census exact on slot path */
                    if (ac4_metal_clear_key_nocopy(c.rt_res[8].get() != nullptr)) /*1078 slot path only*/
                        st504.clear_key_nocopy++;
                    else st504.clear_key_miss++;
                }
                /*1034 stclear957 alias removed, (cl448 != cld539.end())&&(((((cl448 != cld539.end())) ? (uint32_t)cl448->second[2] : 0) & 2) != 0) direct*/
                if (ac4_metal_stclearalias1034_known(1)) st504.stclearalias1034_nocopy++; else st504.stclearalias1034_miss++;
                if (ac4_metal_stclear957_known(((cl448 != cld539.end()) && (((((cl448 != cld539.end())) ? (uint32_t)cl448->second[2] : 0) & 2) != 0))?1:0)) st504.stclear957_nocopy++; else st504.stclear957_miss++;
                if ((cl448 != cld539.end()) && (((((cl448 != cld539.end())) ? (uint32_t)cl448->second[2] : 0) & 2) != 0)) psu539 = true;
                if (!((cl448 != cld539.end()) && (((((cl448 != cld539.end())) ? (uint32_t)cl448->second[2] : 0) & 2) != 0)) && (((t != nil) ? t.sampleCount : 0) == 1) && /*932 957 1034*/
                    dc_stencil448) { /* phase448 */
                    pd.stencilAttachment.loadAction =
                        MTLLoadActionDontCare;
                    pd.stencilAttachment.storeAction =
                        MTLStoreActionDontCare;
                    psdc539 = true;
                    /*1077 sb alias removed, ac4_metal_dattach914_bytes(((t != nil) ? t.width : 0), ((t != nil) ? t.height : 0), 1) direct*/
                    if (ac4_metal_sbalias1077_known(1)) st504.sbalias1077_nocopy++; else st504.sbalias1077_miss++;
                    /*1016 sb954 alias removed, sb*2 direct*/
                    if (ac4_metal_sb954alias1016_known(1)) st504.sb954alias1016_nocopy++; else st504.sb954alias1016_miss++;
                    if (ac4_metal_stencildcbytes954_known(ac4_metal_dattach914_bytes(((t != nil) ? t.width : 0), ((t != nil) ? t.height : 0), 1)!=0?1:0)) st504.stencildcbytes954_nocopy++; else st504.stencildcbytes954_miss++;
                    st504.stencil_dc_passes++;
                    st504.stencil_dc_bytes += ac4_metal_dattach914_bytes(((t != nil) ? t.width : 0), ((t != nil) ? t.height : 0), 1);
                    st504.attach_store_bytes -=
                        std::min(st504.attach_store_bytes, db914); /*1006*/
                    st504.attach_bytes -=
                        std::min(st504.attach_bytes, ac4_metal_dattach914_bytes(((t != nil) ? t.width : 0), ((t != nil) ? t.height : 0), 1) * 2); /*954 1016 1077*/
                }
            }
            /* Phase356 depth-unused sig: prior identical
             * passes never consumed depth, so load+store of
             * the depth plane is pure traffic. A pending
             * depth clear vetoes (it writes depth). Pass
             * itself is kept exactly; only attachment
             * traffic is cut. */
            /*1005 cl alias removed, cl448 direct*/
            if (ac4_metal_clalias1005_known(1)) st504.clalias1005_nocopy++; else st504.clalias1005_miss++;
            bool depth_load922 = false; /*922 known*/
            /*1079 depthdc997 mirror removed, pddc539 direct*/
            if (ac4_metal_depthdcalias1079_known(1)) st504.depthdcalias1079_nocopy++; else st504.depthdcalias1079_miss++;
            if (ac4_metal_depthdc997_known(0)) st504.depthdc997_nocopy++; else st504.depthdc997_miss++;
            /*1067 (((((cl448 != cld539.end())) ? (uint32_t)cl448->second[2] : 0) & 1) != 0) alias removed, ((((cl448 != cld539.end())) ? (uint32_t)cl448->second[2] : 0)&1)!=0 direct*/
            if (ac4_metal_depthflagalias1067_known(1)) st504.depthflagalias1067_nocopy++; else st504.depthflagalias1067_miss++;
            if (ac4_metal_depthflag952_known((((((cl448 != cld539.end())) ? (uint32_t)cl448->second[2] : 0) & 1) != 0)?1:0)) st504.depthflag952_nocopy++; else st504.depthflag952_miss++;
            /*1035 depthclear958 alias removed, (cl448 != cld539.end())&&(((((cl448 != cld539.end())) ? (uint32_t)cl448->second[2] : 0) & 1) != 0) direct*/
            if (ac4_metal_depthclearalias1035_known(1)) st504.depthclearalias1035_nocopy++; else st504.depthclearalias1035_miss++;
            if (ac4_metal_depthclear958_known(((cl448 != cld539.end()) && (((((cl448 != cld539.end())) ? (uint32_t)cl448->second[2] : 0) & 1) != 0))?1:0)) st504.depthclear958_nocopy++; else st504.depthclear958_miss++;
            if ((cl448 != cld539.end()) && (((((cl448 != cld539.end())) ? (uint32_t)cl448->second[2] : 0) & 1) != 0)) g561.pass_depth_used = true;
            if (!((cl448 != cld539.end()) && (((((cl448 != cld539.end())) ? (uint32_t)cl448->second[2] : 0) & 1) != 0)) && (((t != nil) ? t.sampleCount : 0) == 1) && /*932 958 1035*/
                dc_depth448) { /* phase448 */
                pddc539 = true; /*997 1079*/
                if (ac4_metal_dbsalias1006_known(1)) st504.dbsalias1006_nocopy++; else st504.dbsalias1006_miss++; /*1006 sb alias removed*/
                /*1017 sb951 alias removed, db914*2 direct*/
                if (ac4_metal_sb951alias1017_known(1)) st504.sb951alias1017_nocopy++; else st504.sb951alias1017_miss++;
                if (ac4_metal_depthdcbytes951_known(db914!=0?1:0)) st504.depthdcbytes951_nocopy++; else st504.depthdcbytes951_miss++;
                st504.depth_dc_passes++;
                st504.depth_dc_bytes += db914 * 2; /*951 1017*/
                st504.attach_bytes -=
                    std::min(st504.attach_bytes, db914 * 2); /*951 1017*/
                st504.attach_store_bytes -=
                    std::min(st504.attach_store_bytes, db914); /*1006*/
            }
            if ((cl448 != cld539.end())) { /*936*/
                /*1071 dcl983 alias removed, cl448->second direct*/
                if (ac4_metal_dclalias1071_known(1)) st504.dclalias1071_nocopy++; else st504.dclalias1071_miss++;
                if (ac4_metal_dclrarr983_known(1)) st504.dclrarr983_nocopy++; else st504.dclrarr983_miss++;
                /* Round2: respect D3D11_CLEAR_DEPTH=1/STENCIL=2;
                 * depth-only clear must not clear stencil. */
                /*1012 cflags dead alias removed, (((cl448 != cld539.end())) ? (uint32_t)cl448->second[2] : 0)/flags direct*/
                if (ac4_metal_cflagsalias1012_known(1)) st504.cflagsalias1012_nocopy++; else st504.cflagsalias1012_miss++;
                if ((((((cl448 != cld539.end())) ? (uint32_t)cl448->second[2] : 0) & 1) != 0)) { /*952 known*/
                    any_clear = true; /* round13 */
                    pd.depthAttachment.loadAction = MTLLoadActionClear;
                    { /*1013 dclr967 alias removed, cl448->second[0] direct*/
                      if (ac4_metal_dclralias1013_known(1)) st504.dclralias1013_nocopy++; else st504.dclralias1013_miss++;
                      if (ac4_metal_depthclr967_known(cl448->second[0]!=0?1:0)) st504.depthclr967_nocopy++; else st504.depthclr967_miss++;
                      pd.depthAttachment.clearDepth = cl448->second[0]; }
                    st504.attach_bytes -= db914; /*914*/
                } else if (pddc539) { /*997 1079 phase356*/
                    pd.depthAttachment.loadAction =
                        MTLLoadActionDontCare;
                } else { pd.depthAttachment.loadAction =
                        MTLLoadActionLoad; any_load = true; depth_load922 = true; /*922*/
                    load_bytes += db914; /*914*/
                    st504.attach_load_bytes += db914; /*914*/ }
                if (ac4_metal_stencilfmt927_known(phs539?1:0) /*996*/) st504.stencilfmt927_nocopy++; else st504.stencilfmt927_miss++; /*927*/
                if ((((((cl448 != cld539.end())) ? (uint32_t)cl448->second[2] : 0) & 2) != 0) && phs539) /*996*/ { /*927 953 known*/
                    pd.stencilAttachment.loadAction = MTLLoadActionClear;
                    pd.stencilAttachment.clearStencil = (uint32_t)cl448->second[1]; /*983*/
                }
                cld539.erase(cl448); /*1005*/ g561.clear_gen++;
            } else if (pddc539) { /*997 1079 phase356*/
                pd.depthAttachment.loadAction =
                    MTLLoadActionDontCare;
            } else { pd.depthAttachment.loadAction =
                    MTLLoadActionLoad; any_load = true; depth_load922 = true; /*922*/
                load_bytes += db914; /*914*/
                st504.attach_load_bytes += db914; /*914*/ }
            if (pddc539) { /*997 1079 phase356*/
                pd.depthAttachment.storeAction =
                    MTLStoreActionDontCare;
                /* Still evaluate prior pending write exactly;
                 * eligible=false so no double DontCare. */
                store_dc_attach(t, 1, false,
                    db914, /*914*/
                    false);
            } else { /* 1.00 learned depth store DontCare */
              if (ac4_metal_sbfix1008_known(1)) st504.sbfix1008_nocopy++; else st504.sbfix1008_miss++; /*1008*/
              if (ac4_metal_depthla922_known(depth_load922?1:0)) st504.depthla922_nocopy++; else st504.depthla922_miss++; /*922*/
              if (store_dc_attach(t, 1,
                      depth_load922,
                      db914, (((t != nil) ? t.sampleCount : 0) == 1))) { /*932 1006*/
                  pd.depthAttachment.storeAction =
                      MTLStoreActionDontCare;
                  st504.attach_store_bytes -=
                      std::min(st504.attach_store_bytes, db914); /*1008 sb undefined fix*/
                  st504.attach_bytes -=
                      std::min(st504.attach_bytes, db914); /*1006*/
              } }
        }
    }
    if (!any) return nil;
    /*1019 hasds943 alias removed, has_ds direct*/
    if (ac4_metal_hasdsalias1019_known(1)) st504.hasdsalias1019_nocopy++; else st504.hasdsalias1019_miss++;
    if (ac4_metal_hasds943_known(has_ds?1:0)) st504.hasds943_nocopy++; else st504.hasds943_miss++;
    /*1061 (ncolor != 0) alias removed, ncolor!=0 direct*/
    if (ac4_metal_hascoloralias1061_known(1)) st504.hascoloralias1061_nocopy++; else st504.hascoloralias1061_miss++;
    if (ac4_metal_hascolor939_known((ncolor != 0)?1:0)) st504.hascolor939_nocopy++; else st504.hascolor939_miss++;
    /*1026 nocolor955 alias removed, !(ncolor != 0) direct*/
    if (ac4_metal_nocoloralias1026_known(1)) st504.nocoloralias1026_nocopy++; else st504.nocoloralias1026_miss++;
    if (ac4_metal_nocolor955_known(!(ncolor != 0)?1:0)) st504.nocolor955_nocopy++; else st504.nocolor955_miss++;
    @try { renc539 = [cb renderCommandEncoderWithDescriptor:pd]; } @catch(NSException*e){ fprintf(stderr,"[metal] render encoder exception %s\n",e.reason?e.reason.UTF8String:"?"); return nil; }
    st504.render_passes++; g561.seg_passes++; /* phase86/0.97 */
    /*1021 pload975/pclear975 aliases removed, any_load/any_clear direct*/
    if (ac4_metal_passanyalias1021_known(1)) st504.passanyalias1021_nocopy++; else st504.passanyalias1021_miss++;
    if (ac4_metal_passany975_known(any_load?1:0)) st504.passany975_nocopy++; else st504.passany975_miss++;
    if (any_load) st504.load_action_passes++; /*975 1021 round4*/
    /*1027 passmrt947 alias removed, ncolor>1 direct*/
    if (ac4_metal_passmrtalias1027_known(1)) st504.passmrtalias1027_nocopy++; else st504.passmrtalias1027_miss++;
    if (ac4_metal_passmrt947_known(ncolor>1?1:0)) st504.passmrt947_nocopy++; else st504.passmrt947_miss++;
    if (ncolor > 1) st504.mrt_passes++; /*947 1027*/
    if (!(ncolor != 0)) st504.ds_only_passes++; /*939 955 1026*/
    /* Round13 pass census (counters only). */
    /*1028 colords950 alias removed, (ncolor != 0)&&has_ds direct*/
    if (ac4_metal_colordsalias1028_known(1)) st504.colordsalias1028_nocopy++; else st504.colordsalias1028_miss++;
    if (ac4_metal_colords950_known(((ncolor != 0) && has_ds)?1:0)) st504.colords950_nocopy++; else st504.colords950_miss++;
    /*1029 colnods959 alias removed, (ncolor != 0)&&!has_ds direct*/
    if (ac4_metal_colnodsalias1029_known(1)) st504.colnodsalias1029_nocopy++; else st504.colnodsalias1029_miss++;
    if (ac4_metal_colnods959_known(((ncolor != 0) && !has_ds)?1:0)) st504.colnods959_nocopy++; else st504.colnods959_miss++;
    if ((ncolor != 0) && has_ds) st504.pass_color_ds++; /*950 1028*/
    else if ((ncolor != 0) && !has_ds) st504.pass_color_nods++; /*959 1029*/
    if (eff.fallback) st504.pass_fallback++; /*938*/
    /*1030 passmsaa948 alias removed, asc>1 direct*/
    if (ac4_metal_passmsaaalias1030_known(1)) st504.passmsaaalias1030_nocopy++; else st504.passmsaaalias1030_miss++;
    if (ac4_metal_passmsaa948_known(asc>1?1:0)) st504.passmsaa948_nocopy++; else st504.passmsaa948_miss++;
    if (asc > 1) st504.pass_msaa++; /*948 1030*/
    /*1062 ((uint32_t)aw)/((uint32_t)ah) aliases removed, casts direct*/
    if (ac4_metal_passwhalias1062_known(1)) st504.passwhalias1062_nocopy++; else st504.passwhalias1062_miss++;
    if (ac4_metal_passwh944_known(((uint32_t)aw)!=0?1:0)) st504.passwh944_nocopy++; else st504.passwh944_miss++;
    switch (ac4_metal_rt_size_bucket(((uint32_t)aw), ((uint32_t)ah))) { /*944*/
    case 0: st504.rt_le256++; break;
    case 1: st504.rt_le512++; break;
    case 2: st504.rt_le1024++; break;
    case 3: st504.rt_le2048++; break;
    default: st504.rt_gt2048++; break;
    }
    g561.pass_ncolor = ncolor; g561.pass_w = ((uint32_t)aw); /*944*/
    g561.pass_h = ((uint32_t)ah); /*944*/ g561.pass_has_ds = has_ds; /*943 1019*/
    { if (ac4_metal_passload968_known(any_load?1:0)) st504.passload968_nocopy++; else st504.passload968_miss++; /*968 975*/
      g561.pass_any_load = any_load; g561.pass_any_clear = any_clear; /*1021*/ }
    g561.pass_load_bytes = load_bytes;
    g561.pass_indices = 0; g561.pass_max_verts = 0; g561.pass_max_inst = 0;
    g561.pass_first_seen = false; g561.pass_first_verts = 0;
    g561.pass_first_vp_full = false; g561.pass_first_sc_full = false;
    /*1031 dsonly949 alias removed, !(ncolor != 0)&&has_ds direct*/
    if (ac4_metal_dsonlyalias1031_known(1)) st504.dsonlyalias1031_nocopy++; else st504.dsonlyalias1031_miss++;
    if (ac4_metal_dsonly949_known((!(ncolor != 0) && has_ds)?1:0)) st504.dsonly949_nocopy++; else st504.dsonly949_miss++;
    /*1063 ((!(ncolor != 0) && has_ds) && ac4_metal_is_ds_atlas(((uint32_t)aw), ((uint32_t)ah))) alias removed, verdict expression direct*/
    if (ac4_metal_passatlasalias1063_known(1)) st504.passatlasalias1063_nocopy++; else st504.passatlasalias1063_miss++;
    if (ac4_metal_passatlas956_known(((!(ncolor != 0) && has_ds) && ac4_metal_is_ds_atlas(((uint32_t)aw), ((uint32_t)ah)))?1:0)) st504.passatlas956_nocopy++; else st504.passatlas956_miss++;
    g561.pass_ds_atlas = ((!(ncolor != 0) && has_ds) && ac4_metal_is_ds_atlas(((uint32_t)aw), ((uint32_t)ah))); /*956*/
    /*1033 dssmall960 alias removed, expression direct*/
    if (ac4_metal_dssmallalias1033_known(1)) st504.dssmallalias1033_nocopy++; else st504.dssmallalias1033_miss++;
    if (ac4_metal_dssmall960_known(((!(ncolor != 0) && has_ds) && !((!(ncolor != 0) && has_ds) && ac4_metal_is_ds_atlas(((uint32_t)aw), ((uint32_t)ah))))?1:0)) st504.dssmall960_nocopy++; else st504.dssmall960_miss++;
    if (((!(ncolor != 0) && has_ds) && ac4_metal_is_ds_atlas(((uint32_t)aw), ((uint32_t)ah)))) st504.ds_only_atlas++; /*956 960*/
    else if ((!(ncolor != 0) && has_ds) && !((!(ncolor != 0) && has_ds) && ac4_metal_is_ds_atlas(((uint32_t)aw), ((uint32_t)ah)))) st504.ds_only_small++; /*960 1033*/
    g561.pass_draws = 0; /* phase93 */
    g561.pass_sig = dc_sig; g561.pass_dc_applied = dc_apply; /* 0.99 */
    if (ac4_metal_passpix946_known(((uint32_t)aw)!=0?1:0)) st504.passpix946_nocopy++; else st504.passpix946_miss++; /*946*/
    st504.pass_pixels += (uint64_t)((uint32_t)aw) * ((uint32_t)ah); /* 0.99 944 946 casts once*/
    g561.pass_nrtv = eff.nrtv; /*933*/ g561.pass_dsv = eff.dsv; /*940*/
    { /*1002 snapshot aliases removed, eff.rtv/eff.tex direct 1045 1046*/
      if (ac4_metal_snapalias1002_known(eff.rtv!=nullptr?1:0)) st504.snapalias1002_nocopy++; else st504.snapalias1002_miss++;
      if (ac4_metal_snapbase989_known(eff.rtv!=nullptr?1:0)) st504.snapbase989_nocopy++; else st504.snapbase989_miss++;
      /*1025 prtv964/ptex964 aliases removed, pass_rtv/pass_tex direct*/
      if (ac4_metal_snapptralias1025_known(1)) st504.snapptralias1025_nocopy++; else st504.snapptralias1025_miss++;
      if (ac4_metal_passsnap964_known(eff.rtv!=nullptr?1:0)) st504.passsnap964_nocopy++; else st504.passsnap964_miss++;
      for (int i = 0; i < 8; i++) { g561.pass_rtv[i] = eff.rtv[i]; /*1025 1046*/
        /* 0.97: snapshot eff-resolved tex, not attached[] (nil
         * for skipped attachments made identical eff sets never
         * match -> reopen Load+Store+rebind every draw). */
        g561.pass_tex[i] = eff.tex[i]; } } /* phase364 964 1002 1025 1045*/
    g561.pass_ds_tex = eff.ds_tex; /*942 1044*/
    /*924*/
    return renc539;
}
/* Phase 71: resolve a CB's ring slice at draw/dispatch encode
 * time, not at SetConstantBuffers time. The guest updates CB
 * contents via Map/Unmap far more often than it re-binds them
 * (host census cap6000: Map/Unmap x883109 vs VSSetConstantBuffers
 * x51275 + PSSetConstantBuffers x62426), which is legal D3D11:
 * the binding persists and later draws see the new contents.
 * Snapshotting the slice at set time froze every CB at its
 * first-set contents (often the zero slice from before the first
 * update): the title-menu final quad VS (2ff7cec1) reads its
 * identity matrix from cb0.v[41..44], so a stale zero slice
 * collapses all six verts to clip 0 and the swapchain stays
 * black with no clear, while the Bink quad (no CB matrix) shows.
 * Immediate contexts encode synchronously at the draw call, so
 * the resource's latest slice here is exactly the contents D3D11
 * would use for this draw; repeated Map/Unmap between draws
 * still gives each draw its own slice. Deferred execute already
 * re-snapshotted at execute time, so this is no worse there.
 * Verdict counter logs how often the set-time snapshot was stale. */
id<MTLBuffer> cb_latest(const CbBind &b, NSUInteger *off_out) {
    auto &g585 = G; /* phase585: refs once */
    if (ac4_metal_srvuavhot_local_nocopy(1)) g585.stats.srvuavhot_local_nocopy++; else g585.stats.srvuavhot_local_miss++;
    /* phase402: held Res read in place (see header);
     * miss exact prior find_res held in local. */
    auto &st492 = g585.stats; /* phase492 */
    if (ac4_metal_cblatest_local_nocopy(b.res != nullptr))
        st492.cblatest_local_nocopy++;
    else st492.cblatest_local_miss++;
    /*1102 b_ring aliases removed, bind fields direct*/ if (ac4_metal_cbring492alias1102_known(1)) st492.cbring492alias1102_nocopy++; else st492.cbring492alias1102_miss++;
    const Res *r; /* phase446 raw miss */
    if (ac4_metal_cb_latest_cached(b.res != nullptr)) {
        st492.cb_latest_nocopy++;
        st492.res_cache_hits++;
        r = b.res.get();
    } else {
        st492.cb_latest_miss++;
        r = find_res_raw(b.h);
        if (ac4_metal_miss_raw_nocopy(r != nullptr))
            st492.miss_raw_nocopy++; else st492.miss_raw_miss++;
    }
    /*1103 r_ring_buf492 alias removed, conditional direct*/ if (ac4_metal_rring492alias1103_known(1)) st492.rring492alias1103_nocopy++; else st492.rring492alias1103_miss++;
    if (r && r->ring_valid && (r ? r->ring_buf : nil)) {
        if (!b.ring_valid || b.ring != (r ? r->ring_buf : nil) ||
            b.ring_off != r->ring_offset) {
            /* Round3: aggregate in verdict (cb_stale); 0.90
             * stderr x2.57M proved rate, lines now first 3. */
            if (++st492.cb_stale_resolves <= 3)
                fprintf(stderr, "[ac4-metal] cb stale snapshot "
                        "resolved latest x%llu presents=%llu\n",
                        (unsigned long long)st492.cb_stale_resolves,
                        (unsigned long long)st492.presents);
        }
        *off_out = r->ring_offset;
        return (r ? r->ring_buf : nil);
    }
    *off_out = b.ring_valid ? b.ring_off : 0;
    return b.ring_valid ? b.ring : buf_of(b.h);
}
/* Phase 72 cached encoder binds (see Global bc_*). */
void bc_reset_if_needed() {
    auto &g548 = G; /* phase548 HARDER hot local */
    if (g548.bc_valid) return;
    /* phase492: array bases once per reset. */
    auto *vbuf492 = g548.bc_vbuf; auto *fbuf492 = g548.bc_fbuf;
    auto *vbuf_off492 = g548.bc_vbuf_off;
    auto *fbuf_off492 = g548.bc_fbuf_off;
    auto *vtex492 = g548.bc_vtex; auto *ftex492 = g548.bc_ftex;
    auto *vsamp492 = g548.bc_vsamp; auto *fsamp492 = g548.bc_fsamp;
    for (int i = 0; i < 31; i++) {
        vbuf492[i] = nil; fbuf492[i] = nil;
        vbuf_off492[i] = fbuf_off492[i] = ~(NSUInteger)0;
        vtex492[i] = nil; ftex492[i] = nil;
    }
    for (int i = 0; i < 16; i++) vsamp492[i] = fsamp492[i] = nil;
    g548.bc_pso = nil; g548.bc_depth = nil; g548.bc_stencil_ref = 0xffffffffu;
    g548.bc_sample_mask_valid = false; /* round13 */
    g548.bc_cull = g548.bc_winding = g548.bc_fill = -1;
    g548.bc_lens_valid[0] = g548.bc_lens_valid[1] = false; /* round3 */
    g548.bc_dbias = g548.bc_slope = g548.bc_dclamp = 1e30f;
    /* memcpy, not fill loops: clang patternizes those to
     * memset_pattern16, a new TBD import (phase85 lesson). */
    { static const float nb[4] = {1e30f,1e30f,1e30f,1e30f};
      static const int64_t ns[4] = {-1,-1,-1,-1};
      static const double nv[6] = {1e30,1e30,1e30,1e30,1e30,1e30};
      memcpy(g548.bc_blend, nb, sizeof nb);
      memcpy(g548.bc_sc, ns, sizeof ns);
      memcpy(g548.bc_vp, nv, sizeof nv); }
    g548.bc_valid = true;
}
/* Phase102: mark a ring segment read by the live CB (see
 * ac4_metal_ring_touch_mask). Three pointer compares; the
 * bc-cache hit path must mark too, the draw still reads
 * the slice in this CB. */
void note_ring_bind(id<MTLBuffer> buf) {
    auto &g569 = G; /* phase569: refs once */
    if (ac4_metal_ringbind2hot_local_nocopy(buf != nil)) g569.stats.ringbind2hot_local_nocopy++; else g569.stats.ringbind2hot_local_miss++;
    auto &st486 = g569.stats; /* phase486 */
    if (ac4_metal_bindcache_local_nocopy(buf != nil))
        st486.bindcache_local_nocopy++;
    else st486.bindcache_local_miss++;
    if (!buf) return;
    auto *ring486 = g569.ring;
    for (int i = 0; i < 3; i++) if (buf == ring486[i]) {
        uint32_t before = g569.ring_touched_mask;
        uint32_t after486 =
            ac4_metal_ring_touch_mask(before, i);
        g569.ring_touched_mask = after486;
        st486.ring_bind_touches++;
        if (after486 != before)
            st486.ring_bind_seg_new++;
        return;
    }
    /* Overflow chunk bound in this CB: recycle must wait
     * for THIS commit gen, not the alloc gen.
     * Phase377: this ran on every bc_set_buf (13018 binds
     * worst 1.19 CB) and linear-scanned up to 32 chunks
     * (64MB cap / 2MB min) for every non-ring buffer.
     * Direct-mapped verdict cache: hit replays the exact
     * scan verdict for the live chunk set (membership gen
     * bumps on push/erase only), chunk gen/last_present
     * mutation below identical; miss scans exact prior
     * and fills. Positive hit re-verifies chunk identity. */
    uintptr_t bp = (uintptr_t)(__bridge void *)buf;
    auto &ce = g569.ovf_bind_cache[ac4_metal_ovf_bind_slot(bp)];
    auto &chunks486 = g569.ovf_chunks;
    /*1106 mgen486/csn486 aliases removed, gen fields direct*/ if (ac4_metal_ovfgen486alias1106_known(1)) st486.ovfgen486alias1106_nocopy++; else st486.ovfgen486alias1106_miss++;
    if (ac4_metal_ovf_bind_hit(ce.ptr, ce.gen, bp, g569.ovf_membership_gen)) {
        if (ce.idx < 0) { st486.ovf_bind_cache_hits++; return; }
        if ((size_t)ce.idx < chunks486.size() &&
            chunks486[ce.idx].buf == buf) {
            st486.ovf_bind_cache_hits++;
            auto &ch = chunks486[ce.idx];
            if (ch.gen < g569.commit_seq_next) {
                ch.gen = g569.commit_seq_next;
                ch.last_present = st486.presents;
                st486.ring_bind_seg_new++;
            }
            st486.ring_bind_touches++;
            return;
        }
        /* identity mismatch: fall through to exact scan */
    }
    st486.ovf_bind_cache_miss++;
    int32_t found = -1;
    size_t nch486 = chunks486.size();
    for (size_t i = 0; i < nch486; i++)
        if (buf == chunks486[i].buf) { found = (int32_t)i; break; }
    ce.ptr = bp; ce.gen = g569.ovf_membership_gen; ce.idx = found;
    if (found >= 0) {
        auto &ch = chunks486[found];
        if (ch.gen < g569.commit_seq_next) {
            ch.gen = g569.commit_seq_next;
            ch.last_present = st486.presents;
            st486.ring_bind_seg_new++;
        }
        st486.ring_bind_touches++;
        return;
    }
}
void bc_set_buf(id<MTLRenderCommandEncoder> enc, bool vertex,
                id<MTLBuffer> buf, NSUInteger off, NSUInteger idx) {
    auto &g569 = G; /* phase569: refs once */
    if (ac4_metal_ringbind2hot_local_nocopy(buf != nil)) g569.stats.ringbind2hot_local_nocopy++; else g569.stats.ringbind2hot_local_miss++;
    note_ring_bind(buf); /* phase102 */
    if (ac4_metal_bindreset915_skip(g569.bc_valid)) g569.stats.bindreset915_nocopy++; else { g569.stats.bindreset915_miss++; bc_reset_if_needed(); } /*915*/
    id<MTLBuffer> __strong *slot = vertex ? &g569.bc_vbuf[idx] : &g569.bc_fbuf[idx];
    NSUInteger *soff = vertex ? &g569.bc_vbuf_off[idx] : &g569.bc_fbuf_off[idx];
    auto &st492 = g569.stats; /* phase492 */
    if (*slot == buf && *soff == off) {
        st492.red_bind_buf++; return; } /* round13 */
    *slot = buf; *soff = off; st492.bind_api_calls++;
    st492.bind_buf_calls++; /* phase231 */
    if (vertex) [enc setVertexBuffer:buf offset:off atIndex:idx];
    else [enc setFragmentBuffer:buf offset:off atIndex:idx];
}
bool bc_set_tex(id<MTLRenderCommandEncoder> enc, bool vertex,
                id<MTLTexture> tex, NSUInteger idx) {
    auto &g569 = G; /* phase569: refs once */
    if (ac4_metal_ringbind2hot_local_nocopy(tex != nil)) g569.stats.ringbind2hot_local_nocopy++; else g569.stats.ringbind2hot_local_miss++;
    if (ac4_metal_bindreset915_skip(g569.bc_valid)) g569.stats.bindreset915_nocopy++; else { g569.stats.bindreset915_miss++; bc_reset_if_needed(); } /*915*/
    id<MTLTexture> __strong *slot = vertex ? &g569.bc_vtex[idx] : &g569.bc_ftex[idx];
    auto &st492 = g569.stats; /* phase492 */
    if (*slot == tex) { st492.red_bind_tex++; return false; }
    *slot = tex; st492.bind_api_calls++;
    st492.bind_tex_calls++; /* phase231 */
    if (vertex) [enc setVertexTexture:tex atIndex:idx];
    else [enc setFragmentTexture:tex atIndex:idx];
    return true; /* 1.00: actual encode, for ph verdict */
}
void bc_set_samp(id<MTLRenderCommandEncoder> enc, bool vertex,
                 id<MTLSamplerState> ss, NSUInteger idx) {
    auto &g569 = G; /* phase569: refs once */
    if (ac4_metal_ringbind2hot_local_nocopy(ss != nil)) g569.stats.ringbind2hot_local_nocopy++; else g569.stats.ringbind2hot_local_miss++;
    if (ac4_metal_bindreset915_skip(g569.bc_valid)) g569.stats.bindreset915_nocopy++; else { g569.stats.bindreset915_miss++; bc_reset_if_needed(); } /*915*/
    id<MTLSamplerState> __strong *slot = vertex ? &g569.bc_vsamp[idx] : &g569.bc_fsamp[idx];
    auto &st492 = g569.stats; /* phase492 */
    if (*slot == ss) { st492.red_bind_samp++; return; }
    *slot = ss; st492.bind_api_calls++;
    st492.bind_samp_calls++; /* phase231 */
    if (vertex) [enc setVertexSamplerState:ss atIndex:idx];
    else [enc setFragmentSamplerState:ss atIndex:idx];
}
void bind_cb(id<MTLRenderCommandEncoder> enc, Ctx &c, int stage, bool vertex,
             const ResPtr &sh) {
    auto &g579 = G; /* phase579: refs once */
    if (ac4_metal_tailbindhot_local_nocopy(1)) g579.stats.tailbindhot_local_nocopy++; else g579.stats.tailbindhot_local_miss++;
    /* Phase86 desired-state binds; phase93: only CB slots the
     * MSL signature declares (0.90: 14 slots x2 stages bound
     * every pass although VS/PS declare ~2-6). Unparsed shader
     * keeps exact prior full scan. Declared-but-unbound still
     * binds placeholder (phase59 fault guard). */
    /* 0.93 bind plan: iterate declared slots only (prebuilt
     * mask from shader signature), not a 14-slot scan/draw. */
    /* phase487: placeholder + cb row locals once per
     * bind_cb (was G.placeholder_buf re-read 3x/slot). */
    auto &st487 = g579.stats;
    if (ac4_metal_srvbind_local_nocopy(sh != nullptr))
        st487.srvbind_local_nocopy++;
    else st487.srvbind_local_miss++;
    id<MTLBuffer> ph_buf487 = g579.placeholder_buf;
    /*1107 cb_row487 alias removed, cb row direct*/ if (ac4_metal_cbrow487alias1107_known(1)) st487.cbrow487alias1107_nocopy++; else st487.cbrow487alias1107_miss++;
    uint32_t cb_mask = (sh && sh->slots_parsed)
        ? (sh->slot_buf_mask & 0x3fffu) : 0x3fffu;
    while (cb_mask) {
        int slot = __builtin_ctz(cb_mask);
        cb_mask &= cb_mask - 1;
        const CbBind &b = c.cb[stage][slot];
        if (!b.h) { if (ph_buf487)
            bc_set_buf(enc, vertex, ph_buf487, 0, (NSUInteger)slot);
            continue; }
        NSUInteger off = 0;
        id<MTLBuffer> buf = cb_latest(b, &off);
        if (!buf) { /* 0.96: nil-fetch fault class, placeholder */
            if (ph_buf487)
                bc_set_buf(enc, vertex, ph_buf487, 0,
                           (NSUInteger)slot);
            continue; }
        if (off + 16 > buf.length) { logf_throttled("cb offset oob placeholder",slot,(uint32_t)off);
            if (ph_buf487) bc_set_buf(enc, vertex, ph_buf487, 0, (NSUInteger)slot);
            continue; }
        bc_set_buf(enc, vertex, buf, off, (NSUInteger)slot);
    }
}
/* Phase 74: buffer SRV/UAV view FirstElement offset. Binding at
 * offset 0 always (prior) read/wrote the wrong subrange for
 * structured/raw views. dimension 1 = BUFFER, a = FirstElement,
 * stride from the resource desc (structured) or view format. */
NSUInteger buf_view_offset(Ac4MetalHandle h, id<MTLBuffer> b) {
    Res *r = find_res_raw(h); /* phase429 */
    if (!r || r->kind != RK_VIEW || r->vdesc.dimension != 1 || !b)
        return 0;
    Res *o = find_res_raw(r->resource); /* phase429 */
    uint32_t stride = (o && o->bdesc.stride) ? o->bdesc.stride
        : bpp_for_mtl(r->mtl_format);
    uint64_t off = (uint64_t)r->vdesc.a * stride;
    /* phase127: bound by guest len, not pad-inclusive alloc:
     * FirstElement into the 4KB/64KB pad bound pad bytes
     * with lens 0. Normal off<guest exact prior. */
    if (off >= guest_buf_len(h, b)) {
        logf_throttled("buffer view offset oob, bind 0",
                       r->vdesc.a, stride);
        return 0;
    }
    return (NSUInteger)off;
}
/* 0.96: class-owned slot gets its class placeholder from the
 * class loops in apply_render_state; binding the generic
 * placeholder first only churned the bc-cache (2 encodes/draw/
 * slot, never cache-stable). Skip generic there; final bound
 * state identical, fault guard intact. */
/* Phase376: class-slot masks lazy-cached in the shader
 * Res (was up to 5 linear vector scans per unbound/
 * wrong-class slot per draw/dispatch in class_tex_owned,
 * bind_srv_sampler and the CS placeholder scan).
 * Placeholder existence still read fresh per call, so
 * verdicts are identical; fill invalidated at parse
 * clear + meta restore, the only vector mutations. */
const uint32_t *ensure_class_masks(const ResPtr &sh) {
    auto &g585 = G; /* phase585: refs once */
    if (ac4_metal_srvuavhot_local_nocopy(1)) g585.stats.srvuavhot_local_nocopy++; else g585.stats.srvuavhot_local_miss++;
    if (!sh) return nullptr;
    auto &st489 = g585.stats; /* phase489 */
    if (ac4_metal_derived_cache_hit(sh->class_mask_valid)) {
        st489.class_mask_cache_hits++;
        return sh->class_slot_mask; }
    st489.class_mask_cache_miss++;
    const std::vector<int> *vecs[6] = {
        &sh->depth_tex_slots, &sh->cmp_sampler_slots,
        &sh->tex3d_tex_slots, &sh->ms_tex_slots,
        &sh->cube_tex_slots, &sh->array_tex_slots};
    for (int i = 0; i < 6; i++) {
        uint32_t m = 0;
        for (int slot : *vecs[i])
            m = ac4_metal_class_mask_add(m, slot);
        sh->class_slot_mask[i] = m;
    }
    sh->class_mask_valid = true;
    return sh->class_slot_mask;
}
bool class_tex_owned(const ResPtr &sh, int slot) {
    auto &g575 = G; /* phase575: refs once */
    if (ac4_metal_passphhot_local_nocopy(1)) g575.stats.passphhot_local_nocopy++; else g575.stats.passphhot_local_miss++;
    /* phase489: mask words locals once; placeholder
     * existence still read fresh only on mask hit,
     * exact prior short-circuit order. */
    auto &st489 = g575.stats;
    if (ac4_metal_classbind_local_nocopy(sh != nullptr))
        st489.classbind_local_nocopy++;
    else st489.classbind_local_miss++;
    if (!sh || sh->placeholder) return false;
    const uint32_t *m = ensure_class_masks(sh);
    uint32_t m0_489 = m[0], m2_489 = m[2], m3_489 = m[3],
             m4_489 = m[4], m5_489 = m[5];
    if (ac4_metal_class_mask_has(m0_489, slot) && g575.placeholder_depth_tex)
        return true;
    if (ac4_metal_class_mask_has(m2_489, slot) && g575.placeholder_tex3d)
        return true;
    if (ac4_metal_class_mask_has(m3_489, slot) && g575.placeholder_ms_tex)
        return true;
    if (ac4_metal_class_mask_has(m4_489, slot) && g575.placeholder_cube_tex)
        return true;
    if (ac4_metal_class_mask_has(m5_489, slot) && g575.placeholder_array_tex)
        return true;
    return false;
}
/* Phase366: SRV Res+owner via per-ctx cache (filled at
 * CT_SRV set; lazy fill covers any missed set path).
 * Usable only when owner is not itself a view: tex_of/
 * buf_of recurse past a view owner, one-level derivation
 * would differ, so that case falls back exact prior.
 * Tex/buf/offset derivation mirrors tex_of/buf_of/
 * buf_view_offset. */
bool srv_res_of(Ctx &c, int stage, int slot,
                Res* &ur, Res* &uo) { /* phase419 raw */
    auto &g585 = G; /* phase585: refs once */
    if (ac4_metal_srvuavhot_local_nocopy(1)) g585.stats.srvuavhot_local_nocopy++; else g585.stats.srvuavhot_local_miss++;
    auto &st522 = g585.stats; /* phase522 */
    if (ac4_metal_srvreshot_local_nocopy(slot >= 0))
        st522.srvreshot_local_nocopy++;
    else st522.srvreshot_local_miss++;
    Ac4MetalHandle h = c.srv[stage][slot];
    const Res *slot419 = c.srv_res[stage][slot].get();
    if (ac4_metal_srv_res_nocopy(h,
            c.srv_res_h[stage][slot], slot419 != nullptr,
            slot419 && slot419->kind == RK_VIEW &&
            slot419->resource &&
            !c.srv_owner[stage][slot])) {
        /* nil Res/owner = set before create; re-resolve
         * below instead of serving nil forever. */
        st522.srv_res_cache_hits++;
        st522.srv_res_nocopy++;
        ur = c.srv_res[stage][slot].get();
        uo = c.srv_owner[stage][slot].get();
    } else {
        if (h) { st522.srv_res_cache_miss++;
                 st522.srv_res_nocopy_miss++; }
        c.srv_res[stage][slot] =
            find_res(h); /* phase435 direct */
        c.srv_owner[stage][slot] =
            (c.srv_res[stage][slot] &&
             c.srv_res[stage][slot]->kind == RK_VIEW)
            ? find_res(c.srv_res[stage][slot]->resource)
            : c.srv_res[stage][slot];
        if (ac4_metal_lazy_fill_nocopy(
                c.srv_res[stage][slot] != nullptr))
            st522.lazy_fill_nocopy++;
        else st522.lazy_fill_miss++;
        c.srv_res_h[stage][slot] = h;
        ur = c.srv_res[stage][slot].get();
        uo = c.srv_owner[stage][slot].get();
    }
    return ac4_metal_srv_cache_usable(
        h, uo && uo->kind == RK_VIEW) != 0;
}
id<MTLTexture> srv_tex_of(Ctx &c, int stage, int slot) {
    if (slot < 0 || slot >= 64) return nil;
    Ac4MetalHandle h = c.srv[stage][slot];
    if (!h) return nil;
    Res *ur, *uo; /* phase419 */
    if (!srv_res_of(c, stage, slot, ur, uo)) return tex_of(h);
    if (!ur) return nil;
    return ur->kind == RK_VIEW
        ? (ur->tex ? ur->tex : (uo ? uo->tex : nil)) : ur->tex;
}
void srv_tex_buf(Ctx &c, int stage, int slot, bool want_buf,
                 __strong id<MTLTexture> &t,
                 __strong id<MTLBuffer> &b, /* phase368 ARC */
                 NSUInteger &boff) {
    t = nil; b = nil; boff = 0;
    Ac4MetalHandle h = c.srv[stage][slot];
    if (!h) return;
    Res *ur, *uo; /* phase419 */
    if (!srv_res_of(c, stage, slot, ur, uo)) {
        TbRaw447 tb447 = /* phase447 1 walk */
            tex_buf_raw447(h, 0, want_buf);
        t = tb447.t; b = tb447.b; boff = tb447.boff;
        return;
    }
    if (ur) t = ur->kind == RK_VIEW
        ? (ur->tex ? ur->tex : (uo ? uo->tex : nil)) : ur->tex;
    if (!t && want_buf && uo) {
        b = uo->buf;
        if (b && ur && ur->kind == RK_VIEW &&
            ur->vdesc.dimension == 1) {
            uint32_t stride = uo->bdesc.stride
                ? uo->bdesc.stride
                : bpp_for_mtl(ur->mtl_format);
            uint64_t guest = uo->bdesc.byte_width
                ? std::min<uint64_t>(uo->bdesc.byte_width,
                                     b.length)
                : (uint64_t)b.length;
            { uint64_t voff = (uint64_t)ur->vdesc.a * stride;
              boff = (NSUInteger)(voff >= guest ? 0 : voff); }
            if (ur->vdesc.a && !boff)
                logf_throttled(
                    "buffer view offset oob, bind 0",
                    ur->vdesc.a, stride);
        }
    }
}
/* Phase368: CS UAV Res+owner via per-ctx cache (filled
 * at CT_UAV set; lazy fill covers any missed set path).
 * Same usable/fallback contract as phase366 SRV: owner
 * itself a view falls back to tex_of/buf_of recursion,
 * nil entry re-resolves. Passes kept, sped up. */
bool cs_uav_res_of(Ctx &c, int slot,
                   Res* &ur, Res* &uo) { /* phase422 raw */
    auto &g585 = G; /* phase585: refs once */
    if (ac4_metal_srvuavhot_local_nocopy(1)) g585.stats.srvuavhot_local_nocopy++; else g585.stats.srvuavhot_local_miss++;
    auto &st522 = g585.stats; /* phase522 */
    if (slot < 0 || slot >= 64) { ur = nullptr; uo = nullptr; return false; }
    Ac4MetalHandle h = c.cs_uav[slot];
    const Res *slot422 = c.cs_uav_res[slot].get();
    if (ac4_metal_cs_uav_res_nocopy(h,
            c.cs_uav_res_h[slot], slot422 != nullptr,
            slot422 && slot422->kind == RK_VIEW &&
            slot422->resource &&
            !c.cs_uav_owner[slot])) {
        st522.cs_uav_cache_hits++;
        st522.cs_uav_res_nocopy++;
        ur = c.cs_uav_res[slot].get();
        uo = c.cs_uav_owner[slot].get();
    } else {
        if (h) { st522.cs_uav_cache_miss++;
                 st522.cs_uav_res_nocopy_miss++; }
        c.cs_uav_res[slot] =
            find_res(h); /* phase435 direct */
        c.cs_uav_owner[slot] =
            (c.cs_uav_res[slot] &&
             c.cs_uav_res[slot]->kind == RK_VIEW)
            ? find_res(c.cs_uav_res[slot]->resource)
            : c.cs_uav_res[slot];
        if (ac4_metal_lazy_fill_nocopy(
                c.cs_uav_res[slot] != nullptr))
            st522.lazy_fill_nocopy++;
        else st522.lazy_fill_miss++;
        c.cs_uav_res_h[slot] = h;
        ur = c.cs_uav_res[slot].get();
        uo = c.cs_uav_owner[slot].get();
    }
    return ac4_metal_uav_cache_usable(
        h, uo && uo->kind == RK_VIEW) != 0;
}
id<MTLTexture> cs_uav_tex_of(Ctx &c, int slot) {
    if (slot < 0 || slot >= 64) return nil;
    Ac4MetalHandle h = c.cs_uav[slot];
    if (!h) return nil;
    Res *ur, *uo; /* phase422 */
    if (!cs_uav_res_of(c, slot, ur, uo)) return tex_of(h);
    if (!ur) return nil;
    return ur->kind == RK_VIEW
        ? (ur->tex ? ur->tex : (uo ? uo->tex : nil)) : ur->tex;
}
void cs_uav_tex_buf(Ctx &c, int slot, bool want_buf,
                    __strong id<MTLTexture> &t,
                    __strong id<MTLBuffer> &b,
                    NSUInteger &boff) {
    t = nil; b = nil; boff = 0;
    Ac4MetalHandle h = c.cs_uav[slot];
    if (!h) return;
    Res *ur, *uo; /* phase422 */
    if (!cs_uav_res_of(c, slot, ur, uo)) {
        TbRaw447 tb447 = /* phase447 1 walk */
            tex_buf_raw447(h, 0, want_buf);
        t = tb447.t; b = tb447.b; boff = tb447.boff;
        return;
    }
    if (ur) t = ur->kind == RK_VIEW
        ? (ur->tex ? ur->tex : (uo ? uo->tex : nil)) : ur->tex;
    if (!t && want_buf && uo) {
        b = uo->buf;
        if (b && ur && ur->kind == RK_VIEW &&
            ur->vdesc.dimension == 1) {
            uint32_t stride = uo->bdesc.stride
                ? uo->bdesc.stride
                : bpp_for_mtl(ur->mtl_format);
            uint64_t guest = uo->bdesc.byte_width
                ? std::min<uint64_t>(uo->bdesc.byte_width,
                                     b.length)
                : (uint64_t)b.length;
            { uint64_t voff = (uint64_t)ur->vdesc.a * stride;
              boff = (NSUInteger)(voff >= guest ? 0 : voff); }
            if (ur->vdesc.a && !boff)
                logf_throttled(
                    "buffer view offset oob, bind 0",
                    ur->vdesc.a, stride);
        }
    }
}
/* Phase369 lens/class OM UAV resolution, phase391:
 * the OM UAV Res cache is undone in phase391 (zero
 * counters in 1.20), so resolve fresh exactly as
 * tex_of/buf_of did pre-362; same Res+owner result,
 * same usable/fallback contract (owner itself a view
 * falls back to tex_of/buf_of recursion). */
bool om_uav_res_of(Ctx &c, int slot,
                   Res* &ur, Res* &uo) { /* phase437 raw */
    auto &g585 = G; /* phase585: refs once */
    if (ac4_metal_srvuavhot_local_nocopy(1)) g585.stats.srvuavhot_local_nocopy++; else g585.stats.srvuavhot_local_miss++;
    auto &st522 = g585.stats; /* phase522 */
    if (slot < 0 || slot >= 64) { ur = nullptr; uo = nullptr; return false; }
    Ac4MetalHandle h = c.om_uav[slot];
    ur = find_res_raw(h);
    uo = (ur && ur->kind == RK_VIEW)
        ? find_res_raw(ur->resource) : ur;
    if (ac4_metal_om_uav_res_nocopy(ur != nullptr))
        st522.om_uav_res_nocopy++;
    else st522.om_uav_res_miss++;
    return ac4_metal_uav_cache_usable(
        h, uo && uo->kind == RK_VIEW) != 0;
}
/* phase440: t+b+boff from one raw resolve (see
 * header); unusable exact prior recursion. */
void om_uav_tex_buf(Ctx &c, int slot,
                    __strong id<MTLTexture> &t,
                    __strong id<MTLBuffer> &b,
                    NSUInteger &boff) {
    auto &g585 = G; /* phase585: refs once */
    if (ac4_metal_srvuavhot_local_nocopy(1)) g585.stats.srvuavhot_local_nocopy++; else g585.stats.srvuavhot_local_miss++;
    auto &st522 = g585.stats; /* phase522 */
    t = nil; b = nil; boff = 0;
    Ac4MetalHandle h = c.om_uav[slot];
    if (!h) return;
    Res *ur, *uo;
    if (!om_uav_res_of(c, slot, ur, uo)) {
        st522.om_uav_bind_miss++;
        TbRaw447 tb447 = /* phase447 1 walk */
            tex_buf_raw447(h, 1, true);
        t = tb447.t; b = tb447.b; boff = tb447.boff;
        return;
    }
    if (ac4_metal_om_uav_bind_nocopy(ur != nullptr))
        st522.om_uav_bind_nocopy++;
    else st522.om_uav_bind_miss++;
    if (ur) t = ur->kind == RK_VIEW
        ? (ur->tex ? ur->tex : (uo ? uo->tex : nil)) : ur->tex;
    if (uo) b = uo->buf;
    if (b && ur && ur->kind == RK_VIEW &&
        ur->vdesc.dimension == 1) {
        uint32_t stride = (uo && uo->bdesc.stride)
            ? uo->bdesc.stride
            : bpp_for_mtl(ur->mtl_format);
        uint64_t guest = (uo && uo->bdesc.byte_width)
            ? std::min<uint64_t>(uo->bdesc.byte_width,
                                 b.length)
            : (uint64_t)b.length;
        uint64_t voff = (uint64_t)ur->vdesc.a * stride;
        if (voff >= guest) {
            logf_throttled(
                    "buffer view offset oob, bind 0",
                    ur->vdesc.a, stride);
        } else boff = (NSUInteger)voff;
    }
}
id<MTLTexture> om_uav_tex_of(Ctx &c, int slot) {
    if (slot < 0 || slot >= 64) return nil;
    Ac4MetalHandle h = c.om_uav[slot];
    if (!h) return nil;
    Res *ur, *uo; /* phase437 */
    if (!om_uav_res_of(c, slot, ur, uo)) return tex_of(h);
    if (!ur) return nil;
    return ur->kind == RK_VIEW
        ? (ur->tex ? ur->tex : (uo ? uo->tex : nil)) : ur->tex;
}
/* Phase368: view_len_clamped from cached Res+owner,
 * identical num/stride/guest/offset derivation. */
uint32_t view_len_from_res(const Res *ur, /* 419 */
                           const Res *uo,
                           id<MTLBuffer> b) {
    auto &g585 = G; /* phase585: refs once */
    if (ac4_metal_srvuavhot_local_nocopy(1)) g585.stats.srvuavhot_local_nocopy++; else g585.stats.srvuavhot_local_miss++;
    auto &st527 = g585.stats; /* phase527 */
    uint32_t num = 0, stride = 0;
    if (ur && ur->kind == RK_VIEW && ur->vdesc.dimension == 1) {
        num = ur->vdesc.b;
        stride = (uo && uo->bdesc.stride) ? uo->bdesc.stride
            : bpp_for_mtl(ur->mtl_format);
    }
    uint64_t gl = (uo && uo->bdesc.byte_width)
        ? std::min<uint64_t>(uo->bdesc.byte_width, b.length)
        : (uint64_t)b.length;
    uint64_t voff = (uint64_t)(ur ? ur->vdesc.a : 0) * stride;
    uint64_t off = (ur && ur->kind == RK_VIEW &&
                    ur->vdesc.dimension == 1 && voff < gl)
        ? voff : 0;
    /*1135 alias removed, expression direct*/ if (ac4_metal_viewlenalias1135_known(1)) st527.viewlenalias1135_nocopy++; else st527.viewlenalias1135_miss++;
    if (num && stride && (uint64_t)ac4_metal_view_len_bytes(gl, off, num, stride) < (gl > off ? gl - off : 0))
        st527.cs_lens_view_clamp++;
    return ac4_metal_view_len_bytes(gl, off, num, stride);
}
void bind_srv_sampler(id<MTLRenderCommandEncoder> enc, Ctx &c, int stage, bool vertex,
                      const ResPtr &sh) {
    auto &g575 = G; /* phase575: refs once */
    if (ac4_metal_passphhot_local_nocopy(1)) g575.stats.passphhot_local_nocopy++; else g575.stats.passphhot_local_miss++;
    auto &st522 = g575.stats; /* phase522 */
    /* Phase93: bind only declared texture(slot)/buffer(16+slot)/
     * sampler(slot). 0.90 bound 31 tex + 15 buf + 16 sampler per
     * stage per pass (~124/stage) for shaders declaring ~10.
     * Declared slot with missing/wrong-kind guest binding still
     * gets the placeholder (phase59/63 guard class preserved);
     * undeclared slots are not read by the shader, so leaving
     * prior encoder state there cannot fault. Unparsed shader
     * keeps exact prior full scan. */
    /*1120 alias removed, expression direct*/ if (ac4_metal_parsedalias1120_known(1)) st522.parsedalias1120_nocopy++; else st522.parsedalias1120_miss++;
    /* phase487: masks/placeholders locals once (were
     * sh->slot_*_mask + G.placeholder_* per slot). */
    /*1108 alias removed, expression direct*/ if (ac4_metal_texmask487alias1108_known(1)) st522.texmask487alias1108_nocopy++; else st522.texmask487alias1108_miss++;
    /*1109 alias removed, expression direct*/ if (ac4_metal_bufmask487alias1109_known(1)) st522.bufmask487alias1109_nocopy++; else st522.bufmask487alias1109_miss++;
    /*1110 alias removed, expression direct*/ if (ac4_metal_sampmask487alias1110_known(1)) st522.sampmask487alias1110_nocopy++; else st522.sampmask487alias1110_miss++;
    /*1111 alias removed, expression direct*/ if (ac4_metal_shph487alias1111_known(1)) st522.shph487alias1111_nocopy++; else st522.shph487alias1111_miss++;
    /*1112 alias removed, expression direct*/ if (ac4_metal_phtex487alias1112_known(1)) st522.phtex487alias1112_nocopy++; else st522.phtex487alias1112_miss++;
    /*1113 alias removed, expression direct*/ if (ac4_metal_phbuf487alias1113_known(1)) st522.phbuf487alias1113_nocopy++; else st522.phbuf487alias1113_miss++;
    /*1114 alias removed, expression direct*/ if (ac4_metal_phcmp487alias1114_known(1)) st522.phcmp487alias1114_nocopy++; else st522.phcmp487alias1114_miss++;
    /*1115 alias removed, expression direct*/ if (ac4_metal_defsamp487alias1115_known(1)) st522.defsamp487alias1115_nocopy++; else st522.defsamp487alias1115_miss++;
    const uint32_t *cmask = ensure_class_masks(sh); /* phase376 */
    /* 0.93 bind plan: declared-slot iteration only. */
    /* 0.95: tex bits 16-30 are PS UAVs, owned by the UAV loop
     * below; leaking them here bound placeholder then real UAV
     * every draw and inflated ph_srv ~12k/frame. */
    uint32_t srv_mask = (sh && sh->slots_parsed)
        ? ((((sh && sh->slots_parsed) ? sh->slot_tex_mask : 0) & 0xffffu) |
           ((((sh && sh->slots_parsed) ? sh->slot_buf_mask : 0) >> 16) & 0x7fffu)) & 0x7fffffffu
        : 0x7fffffffu;
    while (srv_mask) {
        int slot = __builtin_ctz(srv_mask);
        srv_mask &= srv_mask - 1;
        /*1121 alias removed, expression direct*/ if (ac4_metal_wanttexalias1121_known(1)) st522.wanttexalias1121_nocopy++; else st522.wanttexalias1121_miss++;
        /*1122 alias removed, expression direct*/ if (ac4_metal_wantbufalias1122_known(1)) st522.wantbufalias1122_nocopy++; else st522.wantbufalias1122_miss++;
        id<MTLTexture> t; id<MTLBuffer> b; NSUInteger boff;
        srv_tex_buf(c, stage, slot, (slot < 15 && (!(sh && sh->slots_parsed) || (((sh && sh->slots_parsed) ? sh->slot_buf_mask : 0) & (1u << (16 + slot))))), t, b, boff);
        /* phase366: cached Res+owner, zero finds on hit */
        if ((!(sh && sh->slots_parsed) || (((sh && sh->slots_parsed) ? sh->slot_tex_mask : 0) & (1u << slot)))) {
            /* 0.97: wrong-class guest tex would be overwritten by
             * class placeholder loop; skip guest bind, same final. */
            bool wrong_class = false;
            if (t && sh && !(sh && sh->placeholder)) {
                /* phase453: properties once (see header) */
                if (ac4_metal_cls_prop_local_nocopy(1))
                    st522.cls_prop_local_nocopy++;
                /*1117 alias removed, expression direct*/ if (ac4_metal_tfmt453alias1117_known(1)) st522.tfmt453alias1117_nocopy++; else st522.tfmt453alias1117_miss++;
                /*1123 alias removed, expression direct*/ if (ac4_metal_tty453alias1123_known(1)) st522.tty453alias1123_nocopy++; else st522.tty453alias1123_miss++;
                if (ac4_metal_class_mask_has(cmask[0], slot) &&
                    !is_depth_fmt(ac4_metal_class_mask_has(cmask[0], slot) ? (uint32_t)t.pixelFormat : 0)) wrong_class = true;
                else if (ac4_metal_class_mask_has(cmask[2], slot) &&
                    ((ac4_metal_class_mask_has(cmask[2], slot) || ac4_metal_class_mask_has(cmask[3], slot) || ac4_metal_class_mask_has(cmask[4], slot) || ac4_metal_class_mask_has(cmask[5], slot)) ? t.textureType : MTLTextureType2D) != MTLTextureType3D) wrong_class = true;
                else if (ac4_metal_class_mask_has(cmask[3], slot) &&
                    ((ac4_metal_class_mask_has(cmask[2], slot) || ac4_metal_class_mask_has(cmask[3], slot) || ac4_metal_class_mask_has(cmask[4], slot) || ac4_metal_class_mask_has(cmask[5], slot)) ? t.textureType : MTLTextureType2D) != MTLTextureType2DMultisample &&
                    ((ac4_metal_class_mask_has(cmask[2], slot) || ac4_metal_class_mask_has(cmask[3], slot) || ac4_metal_class_mask_has(cmask[4], slot) || ac4_metal_class_mask_has(cmask[5], slot)) ? t.textureType : MTLTextureType2D) != MTLTextureType2DMultisampleArray) wrong_class = true;
                else if (ac4_metal_class_mask_has(cmask[4], slot) &&
                    ((ac4_metal_class_mask_has(cmask[2], slot) || ac4_metal_class_mask_has(cmask[3], slot) || ac4_metal_class_mask_has(cmask[4], slot) || ac4_metal_class_mask_has(cmask[5], slot)) ? t.textureType : MTLTextureType2D) != MTLTextureTypeCube &&
                    ((ac4_metal_class_mask_has(cmask[2], slot) || ac4_metal_class_mask_has(cmask[3], slot) || ac4_metal_class_mask_has(cmask[4], slot) || ac4_metal_class_mask_has(cmask[5], slot)) ? t.textureType : MTLTextureType2D) != MTLTextureTypeCubeArray) wrong_class = true;
                else if (ac4_metal_class_mask_has(cmask[5], slot) &&
                    ((ac4_metal_class_mask_has(cmask[2], slot) || ac4_metal_class_mask_has(cmask[3], slot) || ac4_metal_class_mask_has(cmask[4], slot) || ac4_metal_class_mask_has(cmask[5], slot)) ? t.textureType : MTLTextureType2D) != MTLTextureType2DArray &&
                    ((ac4_metal_class_mask_has(cmask[2], slot) || ac4_metal_class_mask_has(cmask[3], slot) || ac4_metal_class_mask_has(cmask[4], slot) || ac4_metal_class_mask_has(cmask[5], slot)) ? t.textureType : MTLTextureType2D) != MTLTextureType2DMultisampleArray) wrong_class = true;
            } else if (!t) st522.cls_prop_local_miss++;
            if (t && !wrong_class) {
                note_tex_read(t); /* 1.00 store-dc */
                bc_set_tex(enc, vertex, t, (NSUInteger)slot);
            } else if (g575.placeholder_tex && !class_tex_owned(sh, slot)) {
                /* 1.00: ph_srv was counted per draw even on
                 * bc-cache hits (3.28M); count actual encodes,
                 * hits separately. Final state identical. */
                if (bc_set_tex(enc, vertex, g575.placeholder_tex,
                               (NSUInteger)slot))
                    st522.placeholder_srv_binds++;
                else st522.ph_srv_cache_hits++;
            }
        }
        if ((slot < 15 && (!(sh && sh->slots_parsed) || (((sh && sh->slots_parsed) ? sh->slot_buf_mask : 0) & (1u << (16 + slot)))))) {
            if (b) bc_set_buf(enc, vertex, b, boff,
                              (NSUInteger)(16 + slot));
            else if (g575.placeholder_buf)
                bc_set_buf(enc, vertex, g575.placeholder_buf, 0,
                           (NSUInteger)(16 + slot));
        }
    }
    uint32_t samp_mask = (sh && sh->slots_parsed) ? (((sh && sh->slots_parsed) ? sh->slot_samp_mask : 0) & 0xffffu)
                                : 0xffffu;
    while (samp_mask) {
        int slot = __builtin_ctz(samp_mask);
        samp_mask &= samp_mask - 1;
        const ResPtr &s = sampler_res_of(c, stage, slot); /* 365/412 */
        /*1118 alias removed, expression direct*/ if (ac4_metal_cmpownedalias1118_known(1)) st522.cmpownedalias1118_nocopy++; else st522.cmpownedalias1118_miss++;
        if (sh && !(sh && sh->placeholder) &&
            ac4_metal_class_mask_has(cmask[1], slot) &&
            g575.placeholder_cmp_sampler &&
            !(s && s->sampler_state && s->sampler_comparison)) continue; /* 0.96 class loop binds it */
        /*1119 alias removed, expression direct*/ if (ac4_metal_ssalias1119_known(1)) st522.ssalias1119_nocopy++; else st522.ssalias1119_miss++;
        if (!((s && s->sampler_state) ? s->sampler_state : g575.default_sampler)) continue;
        bc_set_samp(enc, vertex, (s && s->sampler_state) ? s->sampler_state : g575.default_sampler, (NSUInteger)slot);
    }
}
MTLPrimitiveType primitive_type(uint32_t topo) { /* D3D11_PRIMITIVE_TOPOLOGY */
    switch (topo) {
    case 1: return MTLPrimitiveTypePoint; case 2: return MTLPrimitiveTypeLine;
    case 3: return MTLPrimitiveTypeLineStrip; case 5: return MTLPrimitiveTypeTriangleStrip;
    default: return MTLPrimitiveTypeTriangle;
    }
}
bool gs_hs_ds_bound(Ctx &c) {
    const Ac4MetalHandle *sh489 = c.shader; /* phase489 row local */
    return sh489[AC4_STAGE_GS] || sh489[AC4_STAGE_HS] || sh489[AC4_STAGE_DS];
}
/* Phase77 verdict/class helpers. tex_class_ok: guest texture type
 * matches the shader-declared class (0=ms 1=cube 2=array 3=3d). */
bool tex_class_ok(id<MTLTexture> t, int cls) {
    if (!t) return false;
    /*1132 alias removed, expression direct*/ if (ac4_metal_tyalias1132_known(1)) G.stats.tyalias1132_nocopy++; else G.stats.tyalias1132_miss++;
    switch (cls) {
    case 0: return t.textureType == MTLTextureType2DMultisample ||
                   t.textureType == MTLTextureType2DMultisampleArray;
    case 1: return t.textureType == MTLTextureTypeCube ||
                   t.textureType == MTLTextureTypeCubeArray;
    case 2: return t.textureType == MTLTextureType2DArray ||
                   t.textureType == MTLTextureType2DMultisampleArray;
    default: return t.textureType == MTLTextureType3D;
    }
}
id<MTLTexture> class_placeholder(int cls) {
    auto &g586 = G; /* phase586: refs once */
    if (ac4_metal_classlenshot_local_nocopy(1)) g586.stats.classlenshot_local_nocopy++; else g586.stats.classlenshot_local_miss++;
    auto &g575 = G; /* phase575: refs once */
    if (ac4_metal_passphhot_local_nocopy(1)) g575.stats.passphhot_local_nocopy++; else g575.stats.passphhot_local_miss++;
    switch (cls) {
    case 0: return g575.placeholder_ms_tex;
    case 1: return g575.placeholder_cube_tex;
    case 2: return g575.placeholder_array_tex;
    default: return g575.placeholder_tex3d;
    }
}
void count_class_bind(int cls, bool guest_present) {
    auto &g586 = G; /* phase586: refs once */
    if (ac4_metal_classlenshot_local_nocopy(1)) g586.stats.classlenshot_local_nocopy++; else g586.stats.classlenshot_local_miss++;
    auto &st489 = g586.stats; /* phase489 */
    if (guest_present) st489.wrong_class_binds++;
    switch (cls) {
    case 0: st489.ph_ms++; break;
    case 1: st489.ph_cube++; break;
    case 2: st489.ph_array++; break;
    default: st489.ph_tex3d++; break;
    }
}
/* Phase77: guest byte lengths of structured/raw SRV (16+slot) and
 * UAV (24+slot) buffers, bound per draw/dispatch at buffer(15) via
 * setBytes (no shared mutable buffer, no race between stages).
 * Length is guest-visible bytes minus view offset: D3D OOB loads
 * return 0 / stores drop, exactly what the MSL clamp implements. */
void view_num_stride(Ac4MetalHandle h, uint32_t *num,
                     uint32_t *stride,
                     uint32_t *first = nullptr) {
    auto &g586 = G; /* phase586: refs once */
    if (ac4_metal_classlenshot_local_nocopy(1)) g586.stats.classlenshot_local_nocopy++; else g586.stats.classlenshot_local_miss++;
    Res *r = find_res_raw(h); /* phase429 */
    *num = 0; *stride = 0; if (first) *first = 0;
    if (r && r->kind == RK_VIEW && r->vdesc.dimension == 1) {
        /*1128 alias removed, expression direct*/ if (ac4_metal_vdesc488alias1128_known(1)) g586.stats.vdesc488alias1128_nocopy++; else g586.stats.vdesc488alias1128_miss++;
        *num = r->vdesc.b; if (first) *first = r->vdesc.a;
        Res *o = find_res_raw(r->resource); /* phase429 */
        /*1129 alias removed, expression direct*/ if (ac4_metal_stride488alias1129_known(1)) g586.stats.stride488alias1129_nocopy++; else g586.stats.stride488alias1129_miss++;
        *stride = (o ? o->bdesc.stride : 0) ? (o ? o->bdesc.stride : 0)
            : bpp_for_mtl(r->mtl_format);
    }
}
uint32_t view_len_clamped(Ac4MetalHandle h, id<MTLBuffer> b) {
    auto &g586 = G; /* phase586: refs once */
    if (ac4_metal_classlenshot_local_nocopy(1)) g586.stats.classlenshot_local_nocopy++; else g586.stats.classlenshot_local_miss++;
    auto &st527 = g586.stats; /* phase527 */
    uint32_t num = 0, stride = 0;
    view_num_stride(h, &num, &stride);
    uint64_t gl = guest_buf_len(h, b), off = buf_view_offset(h, b);
    /*1136 alias removed, expression direct*/ if (ac4_metal_viewlenclampalias1136_known(1)) st527.viewlenclampalias1136_nocopy++; else st527.viewlenclampalias1136_miss++;
    if (num && stride && (uint64_t)ac4_metal_view_len_bytes(gl, off, num, stride) < (gl > off ? gl - off : 0))
        st527.cs_lens_view_clamp++;
    return ac4_metal_view_len_bytes(gl, off, num, stride);
}
void fill_buf_lens(Ctx &c, int stage, bool with_uav, uint32_t lens[31],
                   uint32_t buf_mask = 0xffffffffu) {
    auto &g586 = G; /* phase586: refs once */
    if (ac4_metal_classlenshot_local_nocopy(1)) g586.stats.classlenshot_local_nocopy++; else g586.stats.classlenshot_local_miss++;
    /* Round3: only declared structured/UAV buffer slots
     * (mask bits 16..30) can be read; undeclared lens stay 0
     * exactly as before, without ~60 find_res/draw resolving
     * every SRV/UAV slot. Unparsed shader passes all-ones. */
    memset(lens, 0, 31 * sizeof(uint32_t));
    /* phase488: srv row + shifted masks + stats locals
     * once (were c.srv[stage] + 16/24 shifts per slot). */
    auto &st488 = g586.stats;
    if (ac4_metal_lensfill_local_nocopy(buf_mask != 0))
        st488.lensfill_local_nocopy++;
    else st488.lensfill_local_miss++;
    /*1126 alias removed, expression direct*/ if (ac4_metal_srvrow488alias1126_known(1)) st488.srvrow488alias1126_nocopy++; else st488.srvrow488alias1126_miss++;
    /*1124 alias removed, expression direct*/ if (ac4_metal_srvlensmask488alias1124_known(1)) st488.srvlensmask488alias1124_nocopy++; else st488.srvlensmask488alias1124_miss++;
    /*1125 alias removed, expression direct*/ if (ac4_metal_uavlensmask488alias1125_known(1)) st488.uavlensmask488alias1125_nocopy++; else st488.uavlensmask488alias1125_miss++;
    for (int slot = 0; slot < 15; slot++) {
        /*1130 alias removed, expression direct*/ if (ac4_metal_lenshalias1130_known(1)) st488.lenshalias1130_nocopy++; else st488.lenshalias1130_miss++;
        if (c.srv[stage][slot] && 16 + slot < 31 && ((buf_mask >> 16) & (1u << slot))) {
            /* phase369: cached SRV Res+owner (366), zero
             * finds on hit; fallback exact prior. */
            Res *ur, *uo; /* phase419 */
            if (srv_res_of(c, stage, slot, ur, uo) &&
                uo && uo->buf)
                lens[16 + slot] =
                    view_len_from_res(ur, uo, uo->buf);
            else { BufLen447 bl447 = /* phase447 */
                    buf_len_raw447(c.srv[stage][slot]);
                if (bl447.b) lens[16 + slot] = bl447.len; }
        }
        if (with_uav && slot < 7 && ((buf_mask >> 24) & (1u << slot))) {
            if (stage == AC4_STAGE_CS) { /* phase368 */
                Res *ur, *uo; /* phase422 */
                if (c.cs_uav[slot] &&
                    cs_uav_res_of(c, slot, ur, uo) &&
                    uo && uo->buf)
                    lens[24 + slot] =
                        view_len_from_res(ur, uo, uo->buf);
                else if (c.cs_uav[slot]) {
                    BufLen447 bl447 = /* phase447 */
                        buf_len_raw447(c.cs_uav[slot]);
                    if (bl447.b) lens[24 + slot] = bl447.len;
                }
            } else {
                /* phase369/391: fresh OM UAV Res+owner;
                 * fallback exact prior. */
                Res *ur, *uo; /* phase437 */
                if (c.om_uav[slot] &&
                    om_uav_res_of(c, slot, ur, uo) &&
                    uo && uo->buf)
                    lens[24 + slot] =
                        view_len_from_res(ur, uo, uo->buf);
                else if (c.om_uav[slot]) {
                    BufLen447 bl447 = /* phase447 */
                        buf_len_raw447(c.om_uav[slot]);
                    if (bl447.b) lens[24 + slot] = bl447.len;
                }
            }
        }
    }
    st488.lens_binds++;
}
/* Phase374: lazy-fill the layout Res guard/used cache
 * with the exact derivations apply_render_state (used19)
 * and fetch_oob_guard (need_v/need_i/step_i, phase122/123
 * append/slot/step rules) ran per draw. Elems immutable
 * after publish, cache dies with the Res. */
void ensure_layout_guard_cache(Res *layout) { /* phase399 raw */
    auto &g586 = G; /* phase586: refs once */
    if (ac4_metal_classlenshot_local_nocopy(1)) g586.stats.classlenshot_local_nocopy++; else g586.stats.classlenshot_local_miss++;
    auto &st522 = g586.stats; /* phase522 */
    if (!layout) return;
    if (ac4_metal_derived_cache_hit(layout->guard_valid)) {
        st522.guard_cache_hits++; return; }
    st522.guard_cache_miss++;
    uint32_t append_next[32] = {};
    for (auto &e : layout->elems) {
        /*1133 alias removed, expression direct*/ if (ac4_metal_guardbytesalias1133_known(1)) st522.guardbytesalias1133_nocopy++; else st522.guardbytesalias1133_miss++;
        /*1127 alias removed, expression direct*/ if (ac4_metal_guardrawalias1127_known(1)) st522.guardrawalias1127_nocopy++; else st522.guardrawalias1127_miss++;
        uint32_t end = ac4_metal_guard_elem_end(
            e.offset, vertex_format_bytes(vertex_format(e.format)) ? vertex_format_bytes(vertex_format(e.format)) : 16, append_next[e.slot < 32u ? e.slot : 31u]);
        /*1134 alias removed, expression direct*/ if (ac4_metal_guardabytesalias1134_known(1)) st522.guardabytesalias1134_nocopy++; else st522.guardabytesalias1134_miss++;
        append_next[e.slot < 32u ? e.slot : 31u] = ac4_metal_guard_append_next(
            e.offset, ac4_metal_dxgi_vertex_bytes(e.format) ? ac4_metal_dxgi_vertex_bytes(e.format) : 16, append_next[e.slot < 32u ? e.slot : 31u]);
        /*1131 alias removed, expression direct*/ if (ac4_metal_guardslotalias1131_known(1)) st522.guardslotalias1131_nocopy++; else st522.guardslotalias1131_miss++;
        layout->guard_used_mask = ac4_metal_guard_used_update(
            layout->guard_used_mask, e.slot);
        if (e.slot_class == 1) {
            layout->guard_need_i[ac4_metal_guard_slot(e.slot)] =
                ac4_metal_guard_need_update(
                    layout->guard_need_i[ac4_metal_guard_slot(e.slot)], end);
            layout->guard_step_i[ac4_metal_guard_slot(e.slot)] = ac4_metal_guard_step(
                layout->guard_step_i[ac4_metal_guard_slot(e.slot)], e.step_rate);
        } else layout->guard_need_v[ac4_metal_guard_slot(e.slot)] =
            ac4_metal_guard_need_update(
                layout->guard_need_v[ac4_metal_guard_slot(e.slot)], end);
    }
    layout->guard_valid = true;
}
void apply_render_state(id<MTLRenderCommandEncoder> enc, Ctx &c,
                        id<MTLRenderPipelineState> pso,
                        const ResPtr &vsh_in, const ResPtr &psh_in,
                        const EffRT &eff_in) {
    auto &g552 = G; /* phase552 HARDER hot local */
    if (ac4_metal_applyhot2_local_nocopy(1))
        g552.stats.applyhot2_local_nocopy++;
    else g552.stats.applyhot2_local_miss++;
    auto &st503 = g552.stats; /* phase503 */
    auto &bcpso540 = g552.bc_pso; /* phase540 */
    auto &bcsmv540 = g552.bc_sample_mask_valid;
    auto &bcsm540 = g552.bc_sample_mask;
    auto &phv540 = g552.ph1415_valid;
    auto &phb540 = g552.ph1415_buf;
    auto &phr540 = g552.ph1415_ring;
    auto &phog540 = g552.ph1415_ovf_gen;
    auto &ovmg540 = g552.ovf_membership_gen;
    auto &bcv540 = g552.bc_valid;
    auto &ovbc540 = g552.ovf_bind_cache;
    auto &ring540 = g552.ring;
    if (ac4_metal_applybchot_local_nocopy(pso != nil))
        st503.applybchot_local_nocopy++;
    else st503.applybchot_local_miss++;
    auto &fxrp531 = g552.fx_plan_replay; /* phase531 */
    auto &phb531 = g552.placeholder_buf;
    auto &rgen531 = g552.res_gen;
    auto &fxh531 = g552.fx_plan_h;
    auto &fxrh531 = g552.fx_plan_res_h;
    auto &fxr531 = g552.fx_plan_res;
    if (ac4_metal_fxplanhot_local_nocopy(pso != nil))
        st503.fxplanhot_local_nocopy++;
    else st503.fxplanhot_local_miss++;
    if (ac4_metal_applystate_local_nocopy(pso != nil))
        st503.applystate_local_nocopy++;
    else st503.applystate_local_miss++;
    /* Round3: vsh/psh/eff resolved once per draw by caller
     * (was find_res(shader) x6 + effective_rt x3-4 per draw). */
    bc_reset_if_needed(); /* phase86 state cache */
    if (bcpso540 != pso) { bcpso540 = pso;
        [enc setRenderPipelineState:pso]; st503.bind_api_calls++; }
    else st503.red_pso++; /* round13 redundant-state census */
    /* Round13 sample-mask census/cache: guest mask was stored
     * and never applied (Metal render encoders have no dynamic
     * sample-mask state). Cache last-seen per encoder, count
     * changes/redundant re-applies and non-full/zero draws =
     * ignored-mask exposure. No behaviour change. */
    if (!bcsmv540 ||
        bcsm540 != c.sample_mask) {
        bcsm540 = c.sample_mask;
        bcsmv540 = true;
        st503.sample_mask_changes++;
    } else st503.sample_mask_redundant++;
    /*1139 alias removed, expression direct*/ if (ac4_metal_smcalias1139_known(1)) st503.smcalias1139_nocopy++; else st503.smcalias1139_miss++;
    { if (ac4_metal_sample_mask_class(c.sample_mask)) { st503.sample_mask_nonfull++;
          if (ac4_metal_sample_mask_class(c.sample_mask) == 1) st503.sample_mask_zero++; } }
    /* Phase 59 GPU page-fault pre-fix (class, not proven slot):
     * one fault after Present#2 on 0.57. Encoded draws can leave
     * shader-read buffer/texture slots unbound (guest state-cache
     * applies max-size arrays full of NULLs; CB/VB offset-oob
     * binds are skipped). A fetch from a nil binding can fault
     * on A13. Bind a zero placeholder to every slot first; real
     * binds below overwrite their slots. */
    /* Phase86: placeholder-first loops removed. bind_cb /
     * bind_srv_sampler / UAV / VB below are desired-state
     * (real or placeholder per slot, same final state, cache
     * hits encode nothing). 0.83 re-encoded placeholder+real
     * for ~124 slots x ~770 draws/frame. Slots 14/15 are not
     * covered by CB(0-13)/structured(16-30): placeholder here,
     * lens setBytes(15) below overwrites when declared. */
    if (phb531) { /* phase93: declared 14/15 only */
        const ResPtr &vsh = vsh_in;
        const ResPtr &psh = psh_in;
        /* phase400: per-slot plan skip (see header);
         * bc slot must still hold placeholder/0. */
        uintptr_t ph400 = (uintptr_t)
            (__bridge void*)phb531;
        auto &ce400 = ovbc540[
            ac4_metal_ovf_bind_slot(ph400)];
/*1141 alias removed, expression direct*/ if (ac4_metal_ph400samealias1141_known(1)) st503.ph400samealias1141_nocopy++; else st503.ph400samealias1141_miss++;
        bool ph400_hit = ac4_metal_ph1415_plan_hit(
            phv540, (phv540 &&
            phb540 == (const void*)ph400 &&
            phr540[0] ==
                (const void*)(__bridge void*)ring540[0] &&
            phr540[1] ==
                (const void*)(__bridge void*)ring540[1] &&
            phr540[2] ==
                (const void*)(__bridge void*)ring540[2] &&
            ce400.ptr == ph400 && ce400.idx < 0 &&
            ce400.gen == ovmg540 &&
            bcv540),
            phog540, ovmg540);
        for (int i = 0; i < 2; i++) {
            const ResPtr &sh = i ? psh : vsh;
            for (int slot = 14; slot < 16; slot++)
                if (!sh || !sh->slots_parsed ||
                    (sh->slot_buf_mask & (1u << slot))) {
                    id<MTLBuffer> bc400 = i == 0
                        ? g552.bc_vbuf[slot] : g552.bc_fbuf[slot];
                    NSUInteger bo400 = i == 0
                        ? g552.bc_vbuf_off[slot]
                        : g552.bc_fbuf_off[slot];
                    if (ph400_hit &&
                        bc400 == phb531 &&
                        bo400 == 0) {
                        st503.ph1415_plan_skip++;
                        st503.red_bind_buf++;
                        st503.ovf_bind_cache_hits++;
                        continue;
                    }
                    st503.ph1415_plan_miss++;
                    bc_set_buf(enc, i == 0,
                               phb531, 0,
                               (NSUInteger)slot);
                    /* Fill only on proven non-ring +
                     * resident negative ovf verdict. */
                    auto &ce400f = ovbc540[
                        ac4_metal_ovf_bind_slot(ph400)];
                    if (phb531 != ring540[0] &&
                        phb531 != ring540[1] &&
                        phb531 != ring540[2] &&
                        ce400f.ptr == ph400 &&
                        ce400f.idx < 0 &&
                        ce400f.gen ==
                            ovmg540) {
                        phb540 =
                            (const void*)ph400;
                        for (int r400 = 0; r400 < 3; r400++)
                            phr540[r400] =
                                (const void*)
                                (__bridge void*)
                                ring540[r400];
                        phog540 =
                            ovmg540;
                        phv540 = true;
                    } else phv540 = false;
                }
        }
    }
    /* Phase383 fixed-state plan skip: the depth/blend/
     * raster resolves + pass-used learning + stencil/
     * cull/winding/fill/depth-bias/blend-colour/viewport/
     * scissor compares below ran on every draw although
     * bc_* fixed state is written nowhere else in-encoder
     * (grep-proven) and consecutive draws repeat it. Exact
     * input snapshot (state handles + cached Res/slot-h,
     * stencil, blend factor, vp/sc, attachment identity+
     * size, default depth) + res_gen: hit = encoder
     * already holds the exact desired state, pass-used
     * ORs re-applied, repeat census replayed. Any change
     * misses to the exact prior block. Placeholder 14/15
     * above stays outside (VB15/lens overwrite slot 15). */
    { id<MTLTexture> fx_att = eff_first_tex(eff_in);
      /* phase452: attachment size once (see header) */
      /*1137 alias removed, expression direct*/ if (ac4_metal_fxattwalias1137_known(1)) st503.fxattwalias1137_nocopy++; else st503.fxattwalias1137_miss++;
      /*1138 alias removed, expression direct*/ if (ac4_metal_fxatthalias1138_known(1)) st503.fxatthalias1138_nocopy++; else st503.fxatthalias1138_miss++;
      if (ac4_metal_fx_att_local_nocopy(fx_att != nil))
          st503.fx_att_local_nocopy++;
      else st503.fx_att_local_miss++;
      /* phase403: identical ctx/fx-gen/res-gen +
       * attachment/default-depth = identical snapshot
       * (see header); skip the full compare. */
      /*1142 alias removed, expression direct*/ if (ac4_metal_fxattsamealias1142_known(1)) st503.fxattsamealias1142_nocopy++; else st503.fxattsamealias1142_miss++;
      /*1143 alias removed, expression direct*/ if (ac4_metal_fxgenhitalias1143_known(1)) st503.fxgenhitalias1143_nocopy++; else st503.fxgenhitalias1143_miss++;
      if (ac4_metal_fx_gen_hit(
          g552.fx_plan_valid, g552.fx_gen_complete,
          g552.fx_gen_ctx_uid == c.ctx_uid,
          g552.fx_gen_input_gen == c.fx_input_gen,
          (g552.fx_plan_valid &&
          g552.fx_plan_att ==
              (const void*)(__bridge void*)fx_att &&
          g552.fx_plan_att_w == (uint32_t)(fx_att ? fx_att.width : 0) &&
          g552.fx_plan_att_h == (uint32_t)(fx_att ? fx_att.height : 0) &&
          g552.fx_plan_def_depth ==
              (const void*)(__bridge void*)g552.default_depth), g552.fx_plan_gen, rgen531)) st503.fx_gen_skip++;
      else st503.fx_gen_miss++;
      /*1144 alias removed, expression direct*/ if (ac4_metal_fxsamealias1144_known(1)) st503.fxsamealias1144_nocopy++; else st503.fxsamealias1144_miss++;
      if (ac4_metal_fx_plan_hit(g552.fx_plan_valid, ((ac4_metal_fx_gen_hit(
          g552.fx_plan_valid, g552.fx_gen_complete,
          g552.fx_gen_ctx_uid == c.ctx_uid,
          g552.fx_gen_input_gen == c.fx_input_gen,
          (g552.fx_plan_valid &&
          g552.fx_plan_att ==
              (const void*)(__bridge void*)fx_att &&
          g552.fx_plan_att_w == (uint32_t)(fx_att ? fx_att.width : 0) &&
          g552.fx_plan_att_h == (uint32_t)(fx_att ? fx_att.height : 0) &&
          g552.fx_plan_def_depth ==
              (const void*)(__bridge void*)g552.default_depth), g552.fx_plan_gen, rgen531)) || (g552.fx_plan_valid &&
          fxh531[0] == c.depth &&
          fxh531[1] == c.blend &&
          fxh531[2] == c.raster &&
          fxrh531[0] == c.depth_res_h &&
          fxrh531[1] == c.blend_res_h &&
          fxrh531[2] == c.raster_res_h &&
          fxr531[0] == (const void*)c.depth_res.get() &&
          fxr531[1] == (const void*)c.blend_res.get() &&
          fxr531[2] == (const void*)c.raster_res.get() &&
          g552.fx_plan_att ==
              (const void*)(__bridge void*)fx_att &&
          g552.fx_plan_att_w == (uint32_t)(fx_att ? fx_att.width : 0) &&
          g552.fx_plan_att_h == (uint32_t)(fx_att ? fx_att.height : 0) &&
          g552.fx_plan_def_depth ==
              (const void*)(__bridge void*)g552.default_depth &&
          g552.fx_plan_stencil == c.stencil_ref &&
          g552.fx_plan_nvp == c.nvp && g552.fx_plan_nsc == c.nsc &&
          !memcmp(g552.fx_plan_bf, c.blend_factor, sizeof g552.fx_plan_bf) &&
          !memcmp(g552.fx_plan_vp, c.vp[0], sizeof g552.fx_plan_vp) &&
          !memcmp(g552.fx_plan_sc, c.sc[0], sizeof g552.fx_plan_sc))), g552.fx_plan_gen, rgen531)) {
          st503.fx_plan_skip++;
          if (g552.fx_plan_used_stencil) g552.pass_stencil_used = true;
          if (g552.fx_plan_used_depth) g552.pass_depth_used = true;
          st503.res_cache_hits += fxrp531[0];
          st503.red_depth += fxrp531[1];
          st503.red_blend_vp_sc += fxrp531[2];
          st503.red_raster += fxrp531[3];
          st503.depthclip_off_draws += fxrp531[4];
          st503.depth_bias_draws += fxrp531[5];
          st503.vp_multi += fxrp531[6];
          st503.vp_neg += fxrp531[7];
          st503.vp_zpartial += fxrp531[8];
          st503.sc_multi += fxrp531[9];
          st503.sc_partial += fxrp531[10];
      } else {
          st503.fx_plan_miss++;
          uint64_t fx_s[11] = { st503.res_cache_hits,
              st503.red_depth + st503.bind_api_calls,
              st503.red_blend_vp_sc, st503.red_raster,
              st503.depthclip_off_draws,
              st503.depth_bias_draws, st503.vp_multi,
              st503.vp_neg, st503.vp_zpartial,
              st503.sc_multi, st503.sc_partial };
          uint32_t fx_bc_stencil = g552.bc_stencil_ref;
          float fx_bc_blend[4]; double fx_bc_vp[6];
          int64_t fx_bc_sc[4];
          memcpy(fx_bc_blend, g552.bc_blend, sizeof fx_bc_blend);
          memcpy(fx_bc_vp, g552.bc_vp, sizeof fx_bc_vp);
          memcpy(fx_bc_sc, g552.bc_sc, sizeof fx_bc_sc);
    /* phase423: depth Res no-copy (see header);
     * miss exact prior cached_res held in a local. */
    const ResPtr *depth_p; /* phase446 slot */
    if (ac4_metal_fx_res_cached(c.depth_res_h, c.depth)) {
        st503.fx_res_nocopy++;
        st503.res_cache_hits++;
        depth_p = &c.depth_res;
    } else {
        st503.fx_res_nocopy_miss++;
        depth_p = &cached_res(c.depth_res,
            c.depth_res_h, c.depth);
    }
    /*1153 alias removed, expression direct*/ if (ac4_metal_depthalias1153_known(1)) st503.depthalias1153_nocopy++; else st503.depthalias1153_miss++;
    if ((*depth_p) && (*depth_p)->words.size() > 3 && (*depth_p)->words[3])
        g552.pass_stencil_used = true; /* 1.00 stencil sig learn */
    if (!(*depth_p) || (*depth_p)->words.size() <= 2 ||
        ac4_metal_depth_used((*depth_p)->words[0], (*depth_p)->words[1],
                             (*depth_p)->words[2]))
        g552.pass_depth_used = true; /* phase356: unknown = used */
    /*1145 alias removed, expression direct*/ if (ac4_metal_dsalias1145_known(1)) st503.dsalias1145_nocopy++; else st503.dsalias1145_miss++;
    { if (g552.bc_depth != (((*depth_p) && (*depth_p)->depth_state) ? (*depth_p)->depth_state : g552.default_depth)) { g552.bc_depth = (((*depth_p) && (*depth_p)->depth_state) ? (*depth_p)->depth_state : g552.default_depth);
          [enc setDepthStencilState:(((*depth_p) && (*depth_p)->depth_state) ? (*depth_p)->depth_state : g552.default_depth)]; st503.bind_api_calls++; }
      else st503.red_depth++; }
    if (g552.bc_stencil_ref != c.stencil_ref) {
        g552.bc_stencil_ref = c.stencil_ref;
        [enc setStencilReferenceValue:c.stencil_ref]; }
    else st503.red_blend_vp_sc++; /* round13 */
    /* phase423: raster Res no-copy, same as depth. */
    const ResPtr *raster_p; /* phase446 slot */
    if (ac4_metal_fx_res_cached(c.raster_res_h, c.raster)) {
        st503.fx_res_nocopy++;
        st503.res_cache_hits++;
        raster_p = &c.raster_res;
    } else {
        st503.fx_res_nocopy_miss++;
        raster_p = &cached_res(c.raster_res,
            c.raster_res_h, c.raster);
    }
    /*1154 alias removed, expression direct*/ if (ac4_metal_rasteralias1154_known(1)) st503.rasteralias1154_nocopy++; else st503.rasteralias1154_miss++;
    /*1155 alias removed, expression direct*/ if (ac4_metal_rpalias1155_known(1)) st503.rpalias1155_nocopy++; else st503.rpalias1155_miss++;
    if (!((*raster_p) ? (*raster_p)->raster : RasterParsed{}).depth_clip) st503.depthclip_off_draws++; /* round19 */
    /*1146 alias removed, expression direct*/ if (ac4_metal_cullalias1146_known(1)) st503.cullalias1146_nocopy++; else st503.cullalias1146_miss++;
    { if (g552.bc_cull != (((*raster_p) ? (*raster_p)->raster : RasterParsed{}).cull == 1 ? 0 : ((*raster_p) ? (*raster_p)->raster : RasterParsed{}).cull == 2 ? 1 : 2)) { g552.bc_cull = (((*raster_p) ? (*raster_p)->raster : RasterParsed{}).cull == 1 ? 0 : ((*raster_p) ? (*raster_p)->raster : RasterParsed{}).cull == 2 ? 1 : 2);
          [enc setCullMode:(((*raster_p) ? (*raster_p)->raster : RasterParsed{}).cull == 1 ? 0 : ((*raster_p) ? (*raster_p)->raster : RasterParsed{}).cull == 2 ? 1 : 2) == 0 ? MTLCullModeNone
                           : (((*raster_p) ? (*raster_p)->raster : RasterParsed{}).cull == 1 ? 0 : ((*raster_p) ? (*raster_p)->raster : RasterParsed{}).cull == 2 ? 1 : 2) == 1 ? MTLCullModeFront : MTLCullModeBack]; }
      else st503.red_raster++;
      /*1147 alias removed, expression direct*/ if (ac4_metal_windalias1147_known(1)) st503.windalias1147_nocopy++; else st503.windalias1147_miss++;
      if (g552.bc_winding != (((*raster_p) ? (*raster_p)->raster : RasterParsed{}).front_ccw ? 1 : 0)) { g552.bc_winding = (((*raster_p) ? (*raster_p)->raster : RasterParsed{}).front_ccw ? 1 : 0);
          [enc setFrontFacingWinding:(((*raster_p) ? (*raster_p)->raster : RasterParsed{}).front_ccw ? 1 : 0) ? MTLWindingCounterClockwise
                                           : MTLWindingClockwise]; }
      else st503.red_raster++;
      /*1148 alias removed, expression direct*/ if (ac4_metal_fillalias1148_known(1)) st503.fillalias1148_nocopy++; else st503.fillalias1148_miss++;
      if (g552.bc_fill != (((*raster_p) ? (*raster_p)->raster : RasterParsed{}).fill == 2 ? 1 : 0)) { g552.bc_fill = (((*raster_p) ? (*raster_p)->raster : RasterParsed{}).fill == 2 ? 1 : 0);
          [enc setTriangleFillMode:(((*raster_p) ? (*raster_p)->raster : RasterParsed{}).fill == 2 ? 1 : 0) ? MTLTriangleFillModeLines
                                         : MTLTriangleFillModeFill]; }
      else st503.red_raster++;
      /*1149 aliases removed, expressions direct*/ if (ac4_metal_dbiasalias1149_known(1)) st503.dbiasalias1149_nocopy++; else st503.dbiasalias1149_miss++;
      if (finite_or((float)((*raster_p) ? (*raster_p)->raster : RasterParsed{}).depth_bias,0) != 0 || finite_or(((*raster_p) ? (*raster_p)->raster : RasterParsed{}).slope_bias,0) != 0) st503.depth_bias_draws++; /* round8 census; Metal depthBias is r-units (MoltenVK passes Vulkan constant factor through), D3D integer is correct as-is */
      if (finite_or((float)((*raster_p) ? (*raster_p)->raster : RasterParsed{}).depth_bias,0) != g552.bc_dbias || finite_or(((*raster_p) ? (*raster_p)->raster : RasterParsed{}).slope_bias,0) != g552.bc_slope || finite_or(((*raster_p) ? (*raster_p)->raster : RasterParsed{}).depth_bias_clamp,0) != g552.bc_dclamp) {
          g552.bc_dbias = finite_or((float)((*raster_p) ? (*raster_p)->raster : RasterParsed{}).depth_bias,0); g552.bc_slope = finite_or(((*raster_p) ? (*raster_p)->raster : RasterParsed{}).slope_bias,0); g552.bc_dclamp = finite_or(((*raster_p) ? (*raster_p)->raster : RasterParsed{}).depth_bias_clamp,0);
          [enc setDepthBias:finite_or((float)((*raster_p) ? (*raster_p)->raster : RasterParsed{}).depth_bias,0) slopeScale:finite_or(((*raster_p) ? (*raster_p)->raster : RasterParsed{}).slope_bias,0) clamp:finite_or(((*raster_p) ? (*raster_p)->raster : RasterParsed{}).depth_bias_clamp,0)]; }
      else st503.red_raster++;
      float bf[4] = {finite_or(c.blend_factor[0],1),
                     finite_or(c.blend_factor[1],1),
                     finite_or(c.blend_factor[2],1),
                     finite_or(c.blend_factor[3],1)};
      if (memcmp(bf, g552.bc_blend, sizeof bf)) {
          memcpy(g552.bc_blend, bf, sizeof bf);
          [enc setBlendColorRed:bf[0] green:bf[1] blue:bf[2] alpha:bf[3]]; }
      else st503.red_blend_vp_sc++; }
    { /* Round8: stale viewport/scissor persisted in-encoder when
       * guest set none / disabled scissor (clipped-block class).
       * Absent/invalid viewport and scissor-off now reset to the
       * full attachment, cached like every other state. */
      /*1150 alias removed, expression direct*/ if (ac4_metal_att0alias1150_known(1)) st503.att0alias1150_nocopy++; else st503.att0alias1150_miss++;
      MTLViewport vp{0,0,0,0,0,1};
      if (c.nvp > 1) st503.vp_multi++; /* round19: only [0] applied */
      if (c.nvp && (c.vp[0][0] < 0 || c.vp[0][1] < 0))
          st503.vp_neg++;
      if (c.nvp && (c.vp[0][4] > 0 || c.vp[0][5] < 1))
          st503.vp_zpartial++;
      if (c.nvp) {
        vp.originX = finite_or(c.vp[0][0],0); vp.originY = finite_or(c.vp[0][1],0);
        vp.width = finite_or(c.vp[0][2],0); vp.height = finite_or(c.vp[0][3],0);
        vp.znear = std::max(0.0,std::min(1.0,(double)finite_or(c.vp[0][4],0)));
        vp.zfar = std::max(0.0,std::min(1.0,(double)finite_or(c.vp[0][5],1)));
      }
      if (!(vp.width>0 && vp.height>0) && eff_first_tex(eff_in)) {
        vp = MTLViewport{0,0,(double)(fx_att ? fx_att.width : 0),(double)(fx_att ? fx_att.height : 0),0,1}; /* phase452 att0==fx_att */
      }
      if (vp.width>0 && vp.height>0) {
        double vv[6] = {vp.originX,vp.originY,vp.width,vp.height,vp.znear,vp.zfar};
        if (memcmp(vv, g552.bc_vp, sizeof vv)) {
            memcpy(g552.bc_vp, vv, sizeof vv); [enc setViewport:vp]; }
        else st503.red_blend_vp_sc++; }
      if (!((*raster_p) ? (*raster_p)->raster : RasterParsed{}).scissor && eff_first_tex(eff_in)) {
        int64_t sv[4] = {0,0,(int64_t)(fx_att ? fx_att.width : 0),(int64_t)(fx_att ? fx_att.height : 0)};
        if (memcmp(sv, g552.bc_sc, sizeof sv)) {
            memcpy(g552.bc_sc, sv, sizeof sv);
            [enc setScissorRect:MTLScissorRect{0,0,(fx_att ? fx_att.width : 0),(fx_att ? fx_att.height : 0)}]; }
        else st503.red_blend_vp_sc++; }
    }
    if (((*raster_p) ? (*raster_p)->raster : RasterParsed{}).scissor) {
        if (c.nsc > 1) st503.sc_multi++; /* round19: only [0] */
        if (c.nsc) {
            /* Round19 exact intersection (was x=max(0,l),
             * width=r-l: negative left widened the rect;
             * empty/off-target left stale scissor bound.
             * Empty intersection is skipped in impl_draw
             * before encode; here it never rebinds stale
             * as a fallback if reached). */
            /*1152 alias removed, expression direct*/ if (ac4_metal_effalias1152_known(1)) st503.effalias1152_nocopy++; else st503.effalias1152_miss++;
            /*1151 alias removed, expression direct*/ if (ac4_metal_rt0alias1151_known(1)) st503.rt0alias1151_nocopy++; else st503.rt0alias1151_miss++;
            uint32_t xywh[4];
            if (eff_first_tex(eff_in) && ac4_metal_scissor_clip(
                    c.sc[0][0], c.sc[0][1], c.sc[0][2], c.sc[0][3],
                    (uint32_t)(fx_att ? fx_att.width : 0), (uint32_t)(fx_att ? fx_att.height : 0), xywh)) {
                if (xywh[0] || xywh[1] ||
                    xywh[2] != (fx_att ? fx_att.width : 0) || xywh[3] != (fx_att ? fx_att.height : 0))
                    st503.sc_partial++;
                MTLScissorRect sr{xywh[0], xywh[1], xywh[2], xywh[3]};
                int64_t sv[4] = {(int64_t)sr.x,(int64_t)sr.y,
                                 (int64_t)sr.width,(int64_t)sr.height};
                if (memcmp(sv, g552.bc_sc, sizeof sv)) {
                    memcpy(g552.bc_sc, sv, sizeof sv);
                    [enc setScissorRect:sr]; }
                else st503.red_blend_vp_sc++;
            }
        }
    }
          /* phase383 fill: snapshot post-block cache
           * state; replay[1] folds the depth encode into
           * red_depth, replay[2] adds uncounted encodes
           * (bc changed) to the redundant count, replay[3]
           * is the 4 always-performed raster compares. */
          fxrp531[0] = st503.res_cache_hits - fx_s[0];
          fxrp531[1] = st503.red_depth +
              st503.bind_api_calls - fx_s[1];
          fxrp531[2] = st503.red_blend_vp_sc - fx_s[2] +
              (g552.bc_stencil_ref != fx_bc_stencil) +
              !!memcmp(g552.bc_blend, fx_bc_blend, sizeof fx_bc_blend) +
              !!memcmp(g552.bc_vp, fx_bc_vp, sizeof fx_bc_vp) +
              !!memcmp(g552.bc_sc, fx_bc_sc, sizeof fx_bc_sc);
          fxrp531[3] = 4;
          fxrp531[4] =
              st503.depthclip_off_draws - fx_s[4];
          fxrp531[5] = st503.depth_bias_draws - fx_s[5];
          fxrp531[6] = st503.vp_multi - fx_s[6];
          fxrp531[7] = st503.vp_neg - fx_s[7];
          fxrp531[8] = st503.vp_zpartial - fx_s[8];
          fxrp531[9] = st503.sc_multi - fx_s[9];
          fxrp531[10] = st503.sc_partial - fx_s[10];
          fxh531[0] = c.depth; fxh531[1] = c.blend;
          fxh531[2] = c.raster;
          fxrh531[0] = c.depth_res_h;
          fxrh531[1] = c.blend_res_h;
          fxrh531[2] = c.raster_res_h;
          fxr531[0] = (const void*)c.depth_res.get();
          fxr531[1] = (const void*)c.blend_res.get();
          fxr531[2] = (const void*)c.raster_res.get();
          g552.fx_plan_att = (const void*)(__bridge void*)fx_att;
          g552.fx_plan_att_w = (uint32_t)(fx_att ? fx_att.width : 0);
          g552.fx_plan_att_h = (uint32_t)(fx_att ? fx_att.height : 0);
          g552.fx_plan_def_depth =
              (const void*)(__bridge void*)g552.default_depth;
          g552.fx_plan_stencil = c.stencil_ref;
          g552.fx_plan_nvp = c.nvp; g552.fx_plan_nsc = c.nsc;
          memcpy(g552.fx_plan_bf, c.blend_factor, sizeof g552.fx_plan_bf);
          memcpy(g552.fx_plan_vp, c.vp[0], sizeof g552.fx_plan_vp);
          memcpy(g552.fx_plan_sc, c.sc[0], sizeof g552.fx_plan_sc);
          g552.fx_plan_used_stencil = g552.pass_stencil_used;
          g552.fx_plan_used_depth = g552.pass_depth_used;
          g552.fx_plan_gen = rgen531;
          g552.fx_plan_valid = true;
          /* phase403: gen fill only when every bound
           * state handle resolved (see header). */
          g552.fx_gen_ctx_uid = c.ctx_uid;
          g552.fx_gen_input_gen = c.fx_input_gen;
          g552.fx_gen_complete =
              (!c.depth || c.depth_res) &&
              (!c.blend || c.blend_res) &&
              (!c.raster || c.raster_res);
      } }
    /* 1.00 bind-plan skip, phase118 CB split: CB ring slice
     * changes most draws, so including CB in the hash made
     * the plan miss and redo SRV/sampler/class scans. CB is
     * now OUT of the hash and bind_cb always runs below
     * (bc-cache: unchanged slice encodes nothing, changed
     * slice encodes exactly the desired state). Plan skips
     * SRV/sampler (+ class placeholder/lens, whose inputs
     * are the hashed SRV/sampler/shader set; placeholder
     * split not isolated, kept inside the plan). UAV/VB
     * loops below unchanged. No pass reordering.
     * Phase119 exact inputs: hash only what the skipped
     * block reads. VB/layout/all-15-UAV were hashed but
     * are applied outside the plan every draw (VB loop,
     * pipeline, UAV loop + UAV class placeholders), so a
     * mesh-only change missed the plan and redid the
     * SRV/sampler/class scans for identical desired
     * state (1.16 bindplan skip8954/miss214837). Only
     * PS-declared UAV buffer slots feed the skipped lens
     * (ac4_metal_bind_plan_uav_lens_mask). Final encoder
     * state identical by construction; note_tex_read
     * repeats within one encoder are idempotent (the
     * store-track pending entry cannot change mid-pass).
     * Unparsed shaders never skip. Verdict bind_plan_skip. */
    uint64_t bp_hash = 0; bool bp_ok = false, bp_hit = false;
    if (vsh_in && psh_in && vsh_in->slots_parsed &&
        psh_in->slots_parsed && !vsh_in->placeholder &&
        !psh_in->placeholder) {
      /* phase382: generation shortcut, exact prior hash
       * on any mismatch (see metal_backend.h). */
      if (ac4_metal_bp_gen_hit(g552.bind_plan_valid,
              g552.bp_ctx_uid == c.ctx_uid,
              g552.bp_input_gen == c.bind_input_gen,
              g552.bp_vs == (const void*)vsh_in.get() &&
              g552.bp_ps == (const void*)psh_in.get(),
              g552.bind_plan_gen, rgen531)) {
        st503.bp_gen_skip++;
        bp_hash = g552.bind_plan_hash; bp_ok = true;
        bp_hit = true; st503.bind_plan_skip++;
      } else {
        st503.bp_gen_miss++;
        uint64_t h = 1469598103934665603ull;
        auto mix = [&](uint64_t v) {
            h ^= v + 0x9e3779b97f4a7c15ull; h *= 1099511628211ull; };
        mix((uint64_t)(uintptr_t)vsh_in.get());
        mix((uint64_t)(uintptr_t)psh_in.get());
        /* phase119: layout/VB not hashed (outside plan). */
        const ResPtr *shs[2] = {&vsh_in, &psh_in};
        /*1156 alias removed, expression direct*/ if (ac4_metal_stagesalias1156_known(1)) st503.stagesalias1156_nocopy++; else st503.stagesalias1156_miss++;
        for (int si = 0; si < 2; si++) {
            const ResPtr &sh = *shs[si]; int stage = si ? AC4_STAGE_PS : AC4_STAGE_VS;
            /* phase118: CB slots deliberately not hashed. */
            uint32_t txm = sh->slot_tex_mask & 0xffffu;
            while (txm) { int s = __builtin_ctz(txm); txm &= txm - 1;
                mix(c.srv[stage][s]); }
            uint32_t bfm = (sh->slot_buf_mask >> 16) & 0x7fffu;
            while (bfm) { int s = __builtin_ctz(bfm); bfm &= bfm - 1;
                if (s < 15) mix(c.srv[stage][s]); }
            uint32_t smm = sh->slot_samp_mask & 0xffffu;
            while (smm) { int s = __builtin_ctz(smm); smm &= smm - 1;
                mix(c.sampler[stage][s]); }
        }
        /* phase119: only lens-feeding UAV buffer slots. */
        { uint32_t um = ac4_metal_bind_plan_uav_lens_mask(
              psh_in->slot_buf_mask);
          while (um) { int s = __builtin_ctz(um); um &= um - 1;
              mix(c.om_uav[s]); } }
        bp_hash = h; bp_ok = true;
        bp_hit = g552.bind_plan_valid && g552.bind_plan_hash == h &&
                 g552.bind_plan_gen == rgen531;
        if (bp_hit) { st503.bind_plan_skip++;
            /* phase382: declared inputs proven identical
             * by hash; refresh shortcut identity so an
             * undeclared-slot change does not force the
             * hash again next draw. */
            g552.bp_ctx_uid = c.ctx_uid;
            g552.bp_input_gen = c.bind_input_gen;
            g552.bp_vs = (const void*)vsh_in.get();
            g552.bp_ps = (const void*)psh_in.get(); }
        else st503.bind_plan_miss++;
      }
    }
    /* Phase118 always bind CB (bc-cache desired state),
     * plan hit or miss; only SRV/sampler skip on a hit.
     * Phase381: identical CB inputs as the last encoded
     * CB block in this live encoder skip both bind_cb
     * loops exact-state (see header); any input change
     * (incl. ring slice) is the exact prior bind. */
    { const ResPtr *cb_shs[2] = {&vsh_in, &psh_in};
      /*1157 alias removed, expression direct*/ if (ac4_metal_cbstagesalias1157_known(1)) st503.cbstagesalias1157_nocopy++; else st503.cbstagesalias1157_miss++;
      /* phase416: generation shortcut (see header);
       * mismatch runs the exact prior compare below. */
      uint32_t cb_masks[2];
      for (int si = 0; si < 2; si++) {
          const ResPtr &sh = *cb_shs[si];
          cb_masks[si] = (sh && sh->slots_parsed)
              ? (sh->slot_buf_mask & 0x3fffu) : 0x3fffu;
      }
      bool cb_head_same = g552.cb_plan_ph ==
              (const void*)(__bridge void*)phb531 &&
          g552.cb_plan_sh[0] == (const void*)vsh_in.get() &&
          g552.cb_plan_sh[1] == (const void*)psh_in.get() &&
          g552.cb_plan_mask[0] == cb_masks[0] &&
          g552.cb_plan_mask[1] == cb_masks[1];
      bool cb_gen_hit = ac4_metal_cb_gen_hit(
          g552.cb_plan_valid,
          g552.cb_gen_ctx_uid == c.ctx_uid,
          g552.cb_gen_input_gen == c.cb_input_gen,
          cb_head_same, g552.cb_gen_ring_gen, g552.ring_gen,
          g552.cb_plan_gen, rgen531);
      if (cb_gen_hit) st503.cb_gen_skip++;
      else if (g552.cb_plan_valid) st503.cb_gen_miss++;
      bool cb_same = cb_gen_hit || (g552.cb_plan_valid &&
          g552.cb_plan_ph ==
              (const void*)(__bridge void*)phb531);
      bool cb_eligible = true;
      if (!cb_gen_hit) for (int si = 0; si < 2; si++) {
          const ResPtr &sh = *cb_shs[si];
          if (g552.cb_plan_sh[si] != (const void*)sh.get())
              cb_same = false;
          uint32_t m = (sh && sh->slots_parsed)
              ? (sh->slot_buf_mask & 0x3fffu) : 0x3fffu;
          while (m) { int slot = __builtin_ctz(m);
              m &= m - 1;
              const CbBind &b = c.cb[si ? AC4_STAGE_PS : AC4_STAGE_VS][slot];
              if (b.h && !b.res) cb_eligible = false;
              if (!cb_same) continue;
              const ResPtr &r = b.res;
              if (g552.cb_plan_h[si][slot] != b.h ||
                  g552.cb_plan_res[si][slot] !=
                      (const void*)r.get() ||
                  g552.cb_plan_ring[si][slot] !=
                      (r ? (const void*)(__bridge void*)
                               r->ring_buf : nullptr) ||
                  g552.cb_plan_ring_off[si][slot] !=
                      (r ? r->ring_offset : 0) ||
                  g552.cb_plan_ring_valid[si][slot] !=
                      (r && r->ring_valid) ||
                  g552.cb_plan_bind_ring[si][slot] !=
                      (const void*)(__bridge void*)b.ring ||
                  g552.cb_plan_bind_off[si][slot] != b.ring_off ||
                  g552.cb_plan_bind_valid[si][slot] !=
                      b.ring_valid)
                  cb_same = false;
          }
      }
      if (ac4_metal_cb_plan_hit(g552.cb_plan_valid, cb_same,
              g552.cb_plan_gen, rgen531)) {
          st503.cb_plan_skip++;
          st503.res_cache_hits += g552.cb_plan_replay[0];
          st503.cb_stale_resolves += g552.cb_plan_replay[1];
          st503.red_bind_buf += g552.cb_plan_replay[2];
          g552.cb_gen_ctx_uid = c.ctx_uid; /* phase416 */
          g552.cb_gen_input_gen = c.cb_input_gen;
          g552.cb_gen_ring_gen = g552.ring_gen;
          g552.cb_plan_mask[0] = cb_masks[0];
          g552.cb_plan_mask[1] = cb_masks[1];
      } else {
          st503.cb_plan_miss++;
          uint64_t s0 = st503.res_cache_hits,
                   s1 = st503.cb_stale_resolves,
                   s3 = st503.red_bind_buf +
                        st503.bind_api_calls;
          bind_cb(enc, c, AC4_STAGE_VS, true, vsh_in);
          bind_cb(enc, c, AC4_STAGE_PS, false, psh_in);
          if (cb_eligible) {
              g552.cb_plan_replay[0] =
                  st503.res_cache_hits - s0;
              g552.cb_plan_replay[1] =
                  st503.cb_stale_resolves - s1;
              /* bc calls = redundant + encoded (bind_cb
               * touches bind_api only via bc_set_buf);
               * a repeat is all redundant. */
              g552.cb_plan_replay[2] = st503.red_bind_buf +
                  st503.bind_api_calls - s3;
              g552.cb_plan_ph = (const void*)(__bridge void*)
                  phb531;
              for (int si = 0; si < 2; si++) {
                  const ResPtr &sh = *cb_shs[si];
                  g552.cb_plan_sh[si] = (const void*)sh.get();
                  uint32_t m = (sh && sh->slots_parsed)
                      ? (sh->slot_buf_mask & 0x3fffu)
                      : 0x3fffu;
                  while (m) { int slot = __builtin_ctz(m);
                      m &= m - 1;
                      const CbBind &b =
                          c.cb[si ? AC4_STAGE_PS : AC4_STAGE_VS][slot];
                      const ResPtr &r = b.res;
                      g552.cb_plan_h[si][slot] = b.h;
                      g552.cb_plan_res[si][slot] =
                          (const void*)r.get();
                      g552.cb_plan_ring[si][slot] = r
                          ? (const void*)(__bridge void*)
                                r->ring_buf : nullptr;
                      g552.cb_plan_ring_off[si][slot] =
                          r ? r->ring_offset : 0;
                      g552.cb_plan_ring_valid[si][slot] =
                          r && r->ring_valid;
                      g552.cb_plan_bind_ring[si][slot] =
                          (const void*)(__bridge void*)b.ring;
                      g552.cb_plan_bind_off[si][slot] =
                          b.ring_off;
                      g552.cb_plan_bind_valid[si][slot] =
                          b.ring_valid;
                  }
              }
              g552.cb_plan_gen = rgen531;
              g552.cb_plan_valid = true;
              g552.cb_gen_ctx_uid = c.ctx_uid; /* phase416 */
              g552.cb_gen_input_gen = c.cb_input_gen;
              g552.cb_gen_ring_gen = g552.ring_gen;
              g552.cb_plan_mask[0] = cb_masks[0];
              g552.cb_plan_mask[1] = cb_masks[1];
          } else g552.cb_plan_valid = false;
      } }
    if (bp_hit) st503.bind_plan_cb_binds += 2;
    if (!bp_hit) {
    { /*1158 aliases removed, expressions direct*/ if (ac4_metal_vshpshalias1158_known(1)) st503.vshpshalias1158_nocopy++; else st503.vshpshalias1158_miss++;
      bind_srv_sampler(enc, c, AC4_STAGE_VS, true, vsh_in);
      bind_srv_sampler(enc, c, AC4_STAGE_PS, false, psh_in); }
    /* Phase 63: class-correct placeholders for shader-declared
     * depth/comparison slots the guest left unbound or bound with
     * the wrong class (BGRA placeholder tex / non-comparison
     * default sampler there is a validation-abort class at draw
     * time, newly reachable with sample_compare shaders fixed).
     * Guest bindings of the right class are never touched. */
    for (int stage_i = 0; stage_i < 2; stage_i++) {
        /*1161 alias removed, expression direct*/ if (ac4_metal_stagealias1161_known(1)) st503.stagealias1161_nocopy++; else st503.stagealias1161_miss++;
        /*1159 alias removed, expression direct*/ if (ac4_metal_vertexalias1159_known(1)) st503.vertexalias1159_nocopy++; else st503.vertexalias1159_miss++;
        /*1164 alias removed, expression direct*/ if (ac4_metal_shalias1164_known(1)) st503.shalias1164_nocopy++; else st503.shalias1164_miss++;
        if (!(stage_i ? psh_in : vsh_in) || (stage_i ? psh_in : vsh_in)->placeholder) continue;
        for (int slot : (stage_i ? psh_in : vsh_in)->depth_tex_slots) {
            id<MTLTexture> t = srv_tex_of(c, (stage_i ? AC4_STAGE_PS : AC4_STAGE_VS), slot) /* phase366 */;
            /*1162 alias removed, expression direct*/ if (ac4_metal_dtfmt453alias1162_known(1)) st503.dtfmt453alias1162_nocopy++; else st503.dtfmt453alias1162_miss++;
            if (ac4_metal_cls_prop_local_nocopy(t != nil))
                st503.cls_prop_local_nocopy++;
            else st503.cls_prop_local_miss++;
            if (t && is_depth_fmt(t ? (uint32_t)t.pixelFormat : 0)) continue;
            if (!g552.placeholder_depth_tex) continue;
            st503.ph_depth++; if (t) st503.wrong_class_binds++;
            logf_throttled("depth slot placeholder bound", slot,
                           (t ? (uint32_t)t.pixelFormat : 0));
            bc_set_tex(enc, stage_i == 0, g552.placeholder_depth_tex, (NSUInteger)slot);
        }
        for (int slot : (stage_i ? psh_in : vsh_in)->cmp_sampler_slots) {
            const ResPtr &sr = sampler_res_of(c, (stage_i ? AC4_STAGE_PS : AC4_STAGE_VS), slot); /* 365/412 */
            if (sr && sr->sampler_state && sr->sampler_comparison)
                continue;
            if (!g552.placeholder_cmp_sampler) continue;
            st503.ph_cmp++;
            logf_throttled("comparison sampler placeholder bound", slot,
                           sr ? 1 : 0);
            bc_set_samp(enc, stage_i == 0, g552.placeholder_cmp_sampler, (NSUInteger)slot);
        }
        /* Phase 76: texture3d-declared slot (fog composite PS
         * 39d8576f t0) must never see the 2D BGRA placeholder or a
         * 2D guest texture; class mismatch is a GPU-fault class. */
        for (int slot : (stage_i ? psh_in : vsh_in)->tex3d_tex_slots) {
            id<MTLTexture> t = srv_tex_of(c, (stage_i ? AC4_STAGE_PS : AC4_STAGE_VS), slot) /* phase366 */;
            /*1163 alias removed, expression direct*/ if (ac4_metal_tty453alias1163_known(1)) st503.tty453alias1163_nocopy++; else st503.tty453alias1163_miss++;
            if (ac4_metal_cls_prop_local_nocopy(t != nil))
                st503.cls_prop_local_nocopy++;
            else st503.cls_prop_local_miss++;
            if (t && (t ? t.textureType : MTLTextureType2D) == MTLTextureType3D) continue;
            if (!g552.placeholder_tex3d) continue;
            count_class_bind(3, t != nil);
            logf_throttled("tex3d slot placeholder bound", slot,
                           t ? (uint32_t)(t ? t.textureType : MTLTextureType2D) : 0);
            bc_set_tex(enc, stage_i == 0, g552.placeholder_tex3d, (NSUInteger)slot);
        }
        /* Phase77: ms/cube/array classes, same rule. */
        const std::vector<int> *cls_slots[3] = {
            &(stage_i ? psh_in : vsh_in)->ms_tex_slots, &(stage_i ? psh_in : vsh_in)->cube_tex_slots, &(stage_i ? psh_in : vsh_in)->array_tex_slots};
        for (int cls = 0; cls < 3; cls++) {
            id<MTLTexture> ph = class_placeholder(cls);
            if (!ph) continue;
            for (int slot : *cls_slots[cls]) {
                if (slot >= 16) continue; /* UAV tex: guest or 2D ph */
                id<MTLTexture> t = srv_tex_of(c, (stage_i ? AC4_STAGE_PS : AC4_STAGE_VS), slot) /* phase366 */;
                if (tex_class_ok(t, cls)) continue;
                count_class_bind(cls, t != nil);
                logf_throttled("class slot placeholder bound", slot,
                               (uint32_t)cls);
                bc_set_tex(enc, stage_i == 0, ph, (NSUInteger)slot);
            }
        }
        if ((stage_i ? psh_in : vsh_in)->buf_lens) {
            uint32_t lens[31];
            fill_buf_lens(c, (stage_i ? AC4_STAGE_PS : AC4_STAGE_VS), (stage_i ? AC4_STAGE_PS : AC4_STAGE_VS) == AC4_STAGE_PS, lens,
                          (stage_i ? psh_in : vsh_in)->slots_parsed ? (stage_i ? psh_in : vsh_in)->slot_buf_mask
                                           : 0xffffffffu);
            /* Round3: setBytes only on change within the live
             * encoder (binding persists; cache dies with it). */
            /*1165 alias removed, expression direct*/ if (ac4_metal_lialias1165_known(1)) st503.lialias1165_nocopy++; else st503.lialias1165_miss++;
            if (g552.bc_lens_valid[(stage_i == 0) ? 0 : 1] &&
                !memcmp(g552.bc_lens[(stage_i == 0) ? 0 : 1], lens, sizeof lens)) {
                st503.lens_setbytes_skipped++;
            } else {
                memcpy(g552.bc_lens[(stage_i == 0) ? 0 : 1], lens, sizeof lens);
                g552.bc_lens_valid[(stage_i == 0) ? 0 : 1] = true;
                if (stage_i == 0) [enc setVertexBytes:lens length:sizeof(lens) atIndex:15];
                else [enc setFragmentBytes:lens length:sizeof(lens) atIndex:15];
            }
        }
    }
    if (bp_ok) { g552.bind_plan_hash = bp_hash;
        g552.bind_plan_gen = rgen531; g552.bind_plan_valid = true;
        g552.bp_ctx_uid = c.ctx_uid; /* phase382 */
        g552.bp_input_gen = c.bind_input_gen;
        g552.bp_vs = (const void*)vsh_in.get();
        g552.bp_ps = (const void*)psh_in.get(); }
    } /* !bp_hit */
    { /*1166 alias removed, expression direct*/ if (ac4_metal_pshalias1166_known(1)) st503.pshalias1166_nocopy++; else st503.pshalias1166_miss++;
    /* phase379: identical PS + OM UAV handles on a
     * bind-plan hit = encoder already holds these binds;
     * skip the 15-slot loop + class scan exact-state. */
    /* phase405: identical ctx/bind-gen/PS/res-gen on a
     * bind-plan hit = identical handles (see header);
     * skip the 15-handle compare. */
    bool uav_gen_hit = ac4_metal_uav_gen_hit(bp_hit,
        g552.uav_plan_valid,
        g552.uav_gen_ctx_uid == c.ctx_uid,
        g552.uav_gen_input_gen == c.bind_input_gen,
        g552.uav_plan_ps == (const void*)psh_in.get(),
        g552.uav_plan_gen, rgen531);
    if (uav_gen_hit) st503.uav_gen_skip++;
    else st503.uav_gen_miss++;
    bool uav_same = uav_gen_hit || g552.uav_plan_valid;
    if (!uav_gen_hit && uav_same)
        for (int s379 = 0; s379 < 15; s379++)
            if (g552.uav_plan_h[s379] != c.om_uav[s379]) {
                uav_same = false; break; }
    if (ac4_metal_uav_plan_hit(bp_hit, g552.uav_plan_valid,
            g552.uav_plan_ps == (const void*)psh_in.get(),
            uav_same, g552.uav_plan_gen, rgen531)) {
        st503.uav_plan_skip++;
        /* phase405: handles proven identical; refresh
         * identity so the next draw gen-hits. */
        g552.uav_gen_ctx_uid = c.ctx_uid;
        g552.uav_gen_input_gen = c.bind_input_gen;
    } else {
    st503.uav_plan_miss++;
    for (int slot = 0; slot < 15; slot++) { /* PS UAVs: tex idx<31 */
        if (psh_in && psh_in->slots_parsed &&
            !(psh_in->slot_tex_mask & (1u << (16 + slot))) &&
            !(slot < 7 && (psh_in->slot_buf_mask & (1u << (24 + slot)))))
            continue;
        Ac4MetalHandle h = c.om_uav[slot];
        id<MTLTexture> t; id<MTLBuffer> b;
        NSUInteger boff440;
        om_uav_tex_buf(c, slot, t, b, boff440); /* phase440 */
        if (t) { note_tex_read(t);
            bc_set_tex(enc, false, t, (NSUInteger)(16 + slot)); }
        if (b && 24+slot<31) bc_set_buf(enc, false, b,
            boff440, (NSUInteger)(24 + slot));
        /* Round2: declared-but-unbound/wrong-kind PS UAV gets
         * placeholder (was stale encoder binding). Class
         * placeholders below overwrite typed classes. */
        /*1167 alias removed, expression direct*/ if (ac4_metal_parsedalias1167_known(1)) st503.parsedalias1167_nocopy++; else st503.parsedalias1167_miss++;
        if (!t && g552.placeholder_tex && !class_tex_owned(psh_in, 16 + slot) &&
            (!(psh_in && psh_in->slots_parsed) || (psh_in->slot_tex_mask & (1u << (16 + slot)))))
            bc_set_tex(enc, false, g552.placeholder_tex,
                       (NSUInteger)(16 + slot));
        if (!b && 24+slot<31 && phb531 &&
            (!(psh_in && psh_in->slots_parsed) || (slot < 7 &&
                         (psh_in->slot_buf_mask & (1u << (24 + slot))))))
            bc_set_buf(enc, false, phb531, 0,
                       (NSUInteger)(24 + slot));
    }
    /* Phase81: PS typed-UAV texture classes (texture3d/ms/cube/
     * array u<slot> at texture 16+slot) got the 2D BGRA
     * placeholder when the guest UAV was missing/wrong-class --
     * same fault class as CS. Bind class placeholders + count. */
    { /*1168 alias removed, expression direct*/ if (ac4_metal_uavshalias1168_known(1)) st503.uavshalias1168_nocopy++; else st503.uavshalias1168_miss++;
      if (psh_in && !psh_in->placeholder) {
        const std::vector<int> *cls_slots[4] = {
            &psh_in->ms_tex_slots, &psh_in->cube_tex_slots,
            &psh_in->array_tex_slots, &psh_in->tex3d_tex_slots};
        for (int cls = 0; cls < 4; cls++) {
            id<MTLTexture> ph = class_placeholder(cls);
            if (!ph) continue;
            for (int slot : *cls_slots[cls]) {
                if (slot < 16) continue;
                id<MTLTexture> t = om_uav_tex_of(c, slot - 16); /* phase369 */
                if (tex_class_ok(t, cls)) continue;
                count_class_bind(cls, t != nil);
                if (!c.om_uav[slot - 16]) st503.uav_missing_dispatch++;
                logf_throttled("ps uav class placeholder bound", slot, (uint32_t)cls);
                bc_set_tex(enc, false, ph, (NSUInteger)slot);
            }
        }
      } }
    for (int s379 = 0; s379 < 15; s379++)
        g552.uav_plan_h[s379] = c.om_uav[s379];
    g552.uav_plan_ps = (const void*)psh_in.get();
    g552.uav_plan_gen = rgen531;
    g552.uav_plan_valid = true;
    g552.uav_gen_ctx_uid = c.ctx_uid; /* phase405 */
    g552.uav_gen_input_gen = c.bind_input_gen;
    } /* phase379 !uav_plan_hit */
    }
    uint32_t used19 = 0;
    { /* phase380 snapshot compare (layout identity via
       * cached Res ptr; used-mask from its guard cache) */
      Res *layout380; /* phase446 raw miss */
      if (ac4_metal_layout_state_cached(c.layout_res_h,
                                       c.layout)) {
          st503.layout_state_nocopy++;
          layout380 = c.layout_res.get();
      } else {
          st503.layout_state_miss++;
          layout380 = find_res_raw(c.layout);
          if (ac4_metal_miss_raw_nocopy(layout380 != nullptr))
              st503.miss_raw_nocopy++; else st503.miss_raw_miss++;
      }
      ensure_layout_guard_cache(layout380);
      /*1169 alias removed, expression direct*/ if (ac4_metal_used380alias1169_known(1)) st503.used380alias1169_nocopy++; else st503.used380alias1169_miss++;
      bool vb_head = g552.vb_plan_valid &&
          g552.vb_plan_layout == (const void*)layout380 &&
          g552.vb_plan_used == (layout380 ? layout380->guard_used_mask : 0);
      /* phase410 generation shortcut (see header). */
      /*1170 alias removed, expression direct*/ if (ac4_metal_vbgenhitalias1170_known(1)) st503.vbgenhitalias1170_nocopy++; else st503.vbgenhitalias1170_miss++;
      if (vb_head && ac4_metal_vb_gen_hit(g552.vb_plan_valid, g552.vb_gen_ctx_uid == c.ctx_uid, g552.vb_gen_input_gen == c.vb_input_gen, g552.vb_gen_ring_gen, g552.ring_gen, g552.vb_plan_gen, rgen531)) st503.vb_gen_skip++;
      else if (vb_head) st503.vb_gen_miss++;
      bool vb_same = (vb_head && ac4_metal_vb_gen_hit(g552.vb_plan_valid, g552.vb_gen_ctx_uid == c.ctx_uid, g552.vb_gen_input_gen == c.vb_input_gen, g552.vb_gen_ring_gen, g552.ring_gen, g552.vb_plan_gen, rgen531)) || vb_head;
      /*1172 compile fix, expression direct*/ if (ac4_metal_vbgenhitfix1172_known(1)) st503.vbgenhitfix1172_nocopy++; else st503.vbgenhitfix1172_miss++;
      if (vb_same && !(vb_head && ac4_metal_vb_gen_hit(g552.vb_plan_valid, g552.vb_gen_ctx_uid == c.ctx_uid, g552.vb_gen_input_gen == c.vb_input_gen, g552.vb_gen_ring_gen, g552.ring_gen, g552.vb_plan_gen, rgen531)))
          for (int s380 = 0; s380 < 16; s380++) {
          /*1171 alias removed, expression direct*/ if (ac4_metal_vr380alias1171_known(1)) st503.vr380alias1171_nocopy++; else st503.vr380alias1171_miss++;
          if (g552.vb_plan_h[s380] != c.vb[s380].h ||
              g552.vb_plan_off[s380] != c.vb[s380].offset ||
              g552.vb_plan_stride[s380] != c.vb[s380].stride ||
              g552.vb_plan_res[s380] != (const void*)c.vb[s380].res.get() ||
              g552.vb_plan_ring_off[s380] !=
                  (c.vb[s380].res ? c.vb[s380].res->ring_offset : 0)) {
              vb_same = false; break; } }
      if (ac4_metal_vb_plan_hit(bp_hit, g552.vb_plan_valid,
              vb_same, g552.vb_plan_gen, rgen531)) {
          st503.vb_plan_skip++;
          g552.vb_gen_ctx_uid = c.ctx_uid; /* phase410 */
          g552.vb_gen_input_gen = c.vb_input_gen;
          g552.vb_gen_ring_gen = g552.ring_gen;
          return; /* encoder holds exact VB binds */
      }
      st503.vb_plan_miss++;
      for (int s380 = 0; s380 < 16; s380++) {
          g552.vb_plan_h[s380] = c.vb[s380].h;
          g552.vb_plan_off[s380] = c.vb[s380].offset;
          g552.vb_plan_stride[s380] = c.vb[s380].stride;
          g552.vb_plan_res[s380] =
              (const void*)c.vb[s380].res.get();
          g552.vb_plan_ring_off[s380] = c.vb[s380].res
              ? c.vb[s380].res->ring_offset : 0; }
      g552.vb_plan_layout = (const void*)layout380;
      g552.vb_plan_used = (layout380 ? layout380->guard_used_mask : 0);
      g552.vb_plan_gen = rgen531;
      g552.vb_plan_valid = true;
      g552.vb_gen_ctx_uid = c.ctx_uid; /* phase410 */
      g552.vb_gen_input_gen = c.vb_input_gen;
      g552.vb_gen_ring_gen = g552.ring_gen;
    }
    { /* Round19 layout-used VB slots: an unbound/oob slot
       * left the previous draw's buffer bound in the
       * encoder (stale geometry); D3D reads 0. Bind the
       * zero placeholder for used slots with no valid VB. */
      Res *layout19; /* phase446 raw miss */
      if (ac4_metal_layout_state_cached(c.layout_res_h,
                                       c.layout)) {
          st503.layout_state_nocopy++;
          layout19 = c.layout_res.get();
      } else {
          st503.layout_state_miss++;
          layout19 = find_res_raw(c.layout);
          if (ac4_metal_miss_raw_nocopy(layout19 != nullptr))
              st503.miss_raw_nocopy++; else st503.miss_raw_miss++;
      }
      /* Phase374: used-mask cached in layout Res; the
       * phase122 clamp (slot>=16 -> 15) is in the fill. */
      ensure_layout_guard_cache(layout19);
      if (layout19) used19 = layout19->guard_used_mask;
      for (int slot = 0; slot < 16; slot++) {
        if (!(used19 & (1u << slot))) continue;
        if (c.vb[slot].h) continue;
        if (phb531) {
            st503.vb_missing_bind++;
            bc_set_buf(enc, true, phb531, 0,
                       (NSUInteger)ac4_metal_vb_buffer_index(slot)); }
      } }
    for (int slot = 0; slot < 16; slot++) { /* VB stream i -> buffer 30-i */
        if (!c.vb[slot].h) continue;
        /* Round14: renamed dynamic VB binds its latest ring
         * slice (offset added), same latest-contents rule as
         * CB phase71; backing otherwise, exact prior. */
        /*1173 alias removed, expression direct*/ if (ac4_metal_vralias1173_known(1)) st503.vralias1173_nocopy++; else st503.vralias1173_miss++;
        if (ac4_metal_vb_res_nocopy(c.vb[slot].res != nullptr)) {
            st503.vb_res_nocopy++;
            st503.res_cache_hits++;
        } else st503.vb_res_miss++;
        id<MTLBuffer> b = nil; NSUInteger boff = c.vb[slot].offset;
        NSUInteger guest_len = 0;
        NSUInteger blen454 = 0; /* phase454 length once */
        if (c.vb[slot].res && c.vb[slot].res->ring_valid && c.vb[slot].res->ring_buf) {
            b = c.vb[slot].res->ring_buf; boff += c.vb[slot].res->ring_offset;
            blen454 = b.length;
            /* Phase125: cap at allocation/ring avail. */
            guest_len = (NSUInteger)ac4_metal_guest_len(
                c.vb[slot].res->bdesc.byte_width,
                ac4_metal_ring_avail(blen454, c.vb[slot].res->ring_offset));
        } else if (ac4_metal_vb_use_cached_res(c.vb[slot].res != nullptr,
                       c.vb[slot].res && c.vb[slot].res->ring_valid)) {
            /* Phase363: owner Res cached at set; identical
             * buf/guest_len, zero hash finds. */
            b = c.vb[slot].res->buf; st503.vb_res_cache_hits++;
            blen454 = b ? b.length : 0;
            guest_len = b ? (NSUInteger)ac4_metal_guest_len(
                c.vb[slot].res->bdesc.byte_width, blen454) : 0;
        } else {
            Res *owner = nullptr; /* phase447 raw */
            b = buf_owner_raw(c.vb[slot].h, &owner);
            blen454 = b ? b.length : 0;
            guest_len = b ? (NSUInteger)ac4_metal_guest_len(
                owner ? owner->bdesc.byte_width : 0, blen454) : 0;
        }
        if (ac4_metal_key_prop_local_nocopy(b != nil))
            st503.key_prop_local_nocopy++;
        else st503.key_prop_local_miss++;
        if (b && c.vb[slot].offset < guest_len && boff < blen454)
            bc_set_buf(enc, true, b, boff, (NSUInteger)ac4_metal_vb_buffer_index(slot));
        else if (phb531 &&
                 (used19 & (1u << slot))) { /* round19 */
            st503.vb_missing_bind++;
            bc_set_buf(enc, true, phb531, 0,
                       (NSUInteger)ac4_metal_vb_buffer_index(slot));
            logf_throttled("vb offset oob placeholder",slot,c.vb[slot].offset); }
    }
}
id<MTLRenderPipelineState> pipeline_for_ctx(Ctx &c,
        const ResPtr &vs_in, const ResPtr &ps_in, const EffRT &eff_in) {
    auto &g556 = G; /* phase556: refs once */
    if (ac4_metal_pipectx2hot_local_nocopy(vs_in != nullptr)) g556.stats.pipectx2hot_local_nocopy++; else g556.stats.pipectx2hot_local_miss++;
    auto &st505 = g556.stats; /* phase505 */
    auto &psrp533 = g556.pso_plan_replay; /* phase533 */
    auto &psv533 = g556.pso_plan_valid;
    auto &pspso533 = g556.pso_plan_pso;
    auto &psuid533 = g556.pso_plan_ctx_uid;
    auto &pslr533 = g556.pso_plan_layout_res;
    auto &psgvb533 = g556.pso_gen_vb_input_gen;
    auto &psgrt533 = g556.pso_gen_rt_input_gen;
    auto &psgen533 = g556.pso_plan_gen;
    auto &rgen533 = g556.res_gen;
    if (ac4_metal_psoplanhot_local_nocopy(vs_in != nullptr))
        st505.psoplanhot_local_nocopy++;
    else st505.psoplanhot_local_miss++;
    if (ac4_metal_pipectx_local_nocopy(vs_in != nullptr))
        st505.pipectx_local_nocopy++;
    else st505.pipectx_local_miss++;
    /*1174 alias removed, expression direct*/ if (ac4_metal_vsalias1174_known(1)) st505.vsalias1174_nocopy++; else st505.vsalias1174_miss++;
    /*1175 alias removed, expression direct*/ if (ac4_metal_psalias1175_known(1)) st505.psalias1175_nocopy++; else st505.psalias1175_miss++;
    /* phase384: last-PSO plan (see header). Identical
     * pipeline inputs as the last filled draw return the
     * identical PSO; any change misses exact prior. */
    { bool pso_same = psv533 && pspso533 &&
          psuid533 == c.ctx_uid &&
          g556.pso_plan_vs == (const void*)vs_in.get() &&
          g556.pso_plan_ps == (const void*)ps_in.get() &&
          vs_in && vs_in->fn && vs_in->meta_restored_once &&
          g556.pso_plan_vs_fn ==
              (const void*)(__bridge void*)vs_in->fn &&
          (!ps_in || (ps_in->fn && ps_in->meta_restored_once)) &&
          g556.pso_plan_ps_fn == (ps_in
              ? (const void*)(__bridge void*)ps_in->fn : nullptr) &&
          g556.pso_plan_layout_h == c.layout &&
          g556.pso_plan_blend_h == c.blend &&
          g556.pso_plan_layout_res_h == c.layout_res_h &&
          g556.pso_plan_blend_res_h == c.blend_res_h &&
          pslr533 ==
              (const void*)c.layout_res.get() &&
          g556.pso_plan_blend_res ==
              (const void*)c.blend_res.get() &&
          g556.pso_plan_nrtv == eff_in.nrtv &&
          g556.pso_plan_ds_tex ==
              (const void*)(__bridge void*)eff_in.ds_tex;
      /* phase409: head identity + identical ctx/vb-gen/
       * rt-gen/res-gen = identical strides+eff tex
       * (see header); skip both compare loops. */
      bool pso_gen_hit = pso_same &&
          ac4_metal_pso_gen_hit(psv533,
              psuid533 == c.ctx_uid,
              psgvb533 == c.vb_input_gen,
              psgrt533 == c.rt_input_gen,
              psgen533, rgen533);
      if (pso_gen_hit) st505.pso_gen_skip++;
      else st505.pso_gen_miss++;
      if (!pso_gen_hit && pso_same && pslr533)
          for (int i = 0; i < 16; i++)
              if (g556.pso_plan_strides[i] != c.vb[i].stride) {
                  pso_same = false; break; }
      if (!pso_gen_hit && pso_same)
          for (int i = 0; i < 8; i++)
              if (g556.pso_plan_tex[i] !=
                  (const void*)(__bridge void*)eff_in.tex[i]) {
                  pso_same = false; break; }
      if (ac4_metal_pso_plan_hit(psv533, pso_same,
              psgen533, rgen533)) {
          st505.pso_plan_skip++;
          /* phase409: inputs proven identical; refresh
           * gens so the next draw gen-hits. */
          psgvb533 = c.vb_input_gen;
          psgrt533 = c.rt_input_gen;
          st505.res_cache_hits += psrp533[0];
          st505.eff_hash_cache_hits += psrp533[1];
          st505.stride_zero += psrp533[2];
          st505.stride_big += psrp533[3];
          st505.stride_lt_need += psrp533[4];
          st505.pipe_cache_hits += psrp533[5];
          return pspso533;
      }
      st505.pso_plan_miss++; }
    auto pso_finish = [&](id<MTLRenderPipelineState> p)
            -> id<MTLRenderPipelineState> {
        /* phase384 fill: only a repeatable exact state. */
        if (p && vs_in && vs_in->fn && vs_in->meta_restored_once &&
            (!ps_in || (ps_in->fn && ps_in->meta_restored_once)) &&
            (!c.layout_res || c.eff_valid)) {
            pspso533 = p;
            psuid533 = c.ctx_uid;
            g556.pso_plan_vs = (const void*)vs_in.get();
            g556.pso_plan_ps = (const void*)ps_in.get();
            g556.pso_plan_vs_fn =
                (const void*)(__bridge void*)vs_in->fn;
            g556.pso_plan_ps_fn = ps_in
                ? (const void*)(__bridge void*)ps_in->fn : nullptr;
            g556.pso_plan_layout_h = c.layout;
            g556.pso_plan_blend_h = c.blend;
            g556.pso_plan_layout_res_h = c.layout_res_h;
            g556.pso_plan_blend_res_h = c.blend_res_h;
            pslr533 =
                (const void*)c.layout_res.get();
            g556.pso_plan_blend_res =
                (const void*)c.blend_res.get();
            for (int i = 0; i < 16; i++)
                g556.pso_plan_strides[i] = c.vb[i].stride;
            for (int i = 0; i < 8; i++)
                g556.pso_plan_tex[i] =
                    (const void*)(__bridge void*)eff_in.tex[i];
            g556.pso_plan_ds_tex =
                (const void*)(__bridge void*)eff_in.ds_tex;
            g556.pso_plan_nrtv = eff_in.nrtv;
            psrp533[0] =
                (c.layout ? 1 : 0) + (c.blend ? 1 : 0);
            psrp533[1] = c.layout_res ? 1 : 0;
            psrp533[2] =
                c.layout_res ? c.eff_census[0] : 0;
            psrp533[3] =
                c.layout_res ? c.eff_census[1] : 0;
            psrp533[4] =
                c.layout_res ? c.eff_census[2] : 0;
            psrp533[5] = 1; /* pipe_cache_hits */
            psgen533 = rgen533;
            psgvb533 = c.vb_input_gen;
            psgrt533 = c.rt_input_gen;
            psv533 = true;
        }
        return p;
    };
    if (!vs_in || !ensure_shader_fn(vs_in)) return nil;
    if (ps_in) ensure_shader_fn(ps_in);
    Ac4PipelineKey key{};
    key.vs_fnv = vs_in->fnv; key.ps_fnv = ps_in ? ps_in->fnv : 0;
    /* phase406: (*layout_p) Res no-copy (see header);
     * miss exact prior cached_res held in a local. */
    /*1177 compile fix, member direct*/ if (ac4_metal_layoutfix1177_known(1)) st505.layoutfix1177_nocopy++; else st505.layoutfix1177_miss++;
    const ResPtr *layout_p; /* phase446 slot */
    if (ac4_metal_pso_res_cached(c.layout_res_h,
            c.layout)) {
        st505.pso_res_nocopy++;
        st505.res_cache_hits++;
        layout_p = &c.layout_res;
    } else {
        st505.pso_res_miss++;
        layout_p = &cached_res(c.layout_res,
            c.layout_res_h, c.layout);
    }
    /*1176 alias removed, expression direct*/ if (ac4_metal_layoutalias1176_known(1)) st505.layoutalias1176_nocopy++; else st505.layoutalias1176_miss++;
    key.layout_fnv = (*layout_p) ? (*layout_p)->desc_fnv : 0;
    /* Phase 58: pipeline attachment formats must match exactly the
     * attachments ensure_render_encoder will set (valid tex, not
     * depth/ASTC in a color slot, same size/sample as first valid).
     * Before, a nil/mismatched RTV still put its format in the key,
     * so pipeline and pass disagreed (validation class). */
    uint32_t sample_count = 1;
    NSUInteger aw = 0, ah = 0, asc = 0;
    /*1178 alias removed, expression direct*/ if (ac4_metal_effalias1178_known(1)) st505.effalias1178_nocopy++; else st505.effalias1178_miss++;
    for (uint32_t i = 0; i < eff_in.nrtv && i < 8; i++) {
        /*1188 alias removed, expression direct*/ if (ac4_metal_pipecolortexalias1188_known(1)) st505.pipecolortexalias1188_nocopy++; else st505.pipecolortexalias1188_miss++;
        /* phase454: properties once (see header) */
        /*1184 alias removed, expression direct*/ if (ac4_metal_pipefmtalias1184_known(1)) st505.pipefmtalias1184_nocopy++; else st505.pipefmtalias1184_miss++;
        if (ac4_metal_key_prop_local_nocopy(eff_in.tex[i] != nil))
            st505.key_prop_local_nocopy++;
        else st505.key_prop_local_miss++;
        if (!eff_in.tex[i] || !is_color_rt_fmt((uint32_t)eff_in.tex[i].pixelFormat)) continue;
        /*1181 alias removed, expression direct*/ if (ac4_metal_pipetexalias1181_known(1)) st505.pipetexalias1181_nocopy++; else st505.pipetexalias1181_miss++;
        if (!aw) { aw = eff_in.tex[i].width; ah = eff_in.tex[i].height; asc = eff_in.tex[i].sampleCount; }
        else if (eff_in.tex[i].width != aw || eff_in.tex[i].height != ah ||
                 eff_in.tex[i].sampleCount != asc) continue;
        /* Phase 69: pipeline format = actual attachment texture
         * format, never the view label (typeless resource + typed
         * view disagreed with the pass attachment). */
        key.rt_formats[i] = (uint32_t)eff_in.tex[i].pixelFormat;
        if (eff_in.tex[i].sampleCount > sample_count)
            sample_count = (uint32_t)eff_in.tex[i].sampleCount;
    }
    if (eff_in.dsv) {
        /*1189 alias removed, expression direct*/ if (ac4_metal_pipedepthtexalias1189_known(1)) st505.pipedepthtexalias1189_nocopy++; else st505.pipedepthtexalias1189_miss++;
        /*1185 alias removed, expression direct*/ if (ac4_metal_pipedfmtalias1185_known(1)) st505.pipedfmtalias1185_nocopy++; else st505.pipedfmtalias1185_miss++;
        if (ac4_metal_key_prop_local_nocopy(eff_in.ds_tex != nil))
            st505.key_prop_local_nocopy++;
        else st505.key_prop_local_miss++;
        if (eff_in.ds_tex && is_depth_fmt((uint32_t)eff_in.ds_tex.pixelFormat) &&
            (!aw || (eff_in.ds_tex.width == aw && eff_in.ds_tex.height == ah))) {
            /*1183 alias removed, expression direct*/ if (ac4_metal_pipedtscalias1183_known(1)) st505.pipedtscalias1183_nocopy++; else st505.pipedtscalias1183_miss++;
            if (!aw || eff_in.ds_tex.sampleCount == asc) {
                key.ds_format = (uint32_t)eff_in.ds_tex.pixelFormat;
                if (eff_in.ds_tex.sampleCount > sample_count)
                    sample_count = (uint32_t)eff_in.ds_tex.sampleCount;
            }
        }
    }
    /* phase406: blend Res no-copy, same as (*layout_p). */
    const ResPtr *blend_p; /* phase446 slot */
    if (ac4_metal_pso_res_cached(c.blend_res_h,
            c.blend)) {
        st505.pso_res_nocopy++;
        st505.res_cache_hits++;
        blend_p = &c.blend_res;
    } else {
        st505.pso_res_miss++;
        blend_p = &cached_res(c.blend_res,
            c.blend_res_h, c.blend);
    }
    /*1179 alias removed, expression direct*/ if (ac4_metal_blendalias1179_known(1)) st505.blendalias1179_nocopy++; else st505.blendalias1179_miss++;
    uint32_t words_hash = 0;
    VtxLayout vl;
    if ((*layout_p)) {
        vl.elems = &(*layout_p)->elems;
        vl.elem_count = (*layout_p)->elem_count;
        for (int i = 0; i < 16; i++) vl.strides[i] = c.vb[i].stride;
    }
    /* Phase373: identical blend/(*layout_p)/strides repeat
     * across consecutive draws; cached final state_fnv
     * + census deltas, miss path below exact prior. */
    if ((*layout_p) && ac4_metal_eff_hash_hit(c.eff_valid,
            c.eff_blend_res == (*blend_p),
            c.eff_layout_res == (*layout_p),
            !memcmp(c.eff_strides, vl.strides,
                    sizeof vl.strides))) {
        st505.eff_hash_cache_hits++;
        st505.stride_zero += c.eff_census[0];
        st505.stride_big += c.eff_census[1];
        st505.stride_lt_need += c.eff_census[2];
        key.state_fnv = c.eff_state_fnv;
        return pso_finish(render_pipeline(key, vs_in->fn,
                               ps_in ? ps_in->fn : nil,
                               (*blend_p) ? &(*blend_p)->blend : nullptr,
                               sample_count, &vl));
    }
    if ((*layout_p)) st505.eff_hash_cache_miss++;
    uint64_t census0[3] = { st505.stride_zero,
        st505.stride_big, st505.stride_lt_need };
    if ((*blend_p)) { /* phase372: identical hash, cached in Res */
        if (ac4_metal_derived_cache_hit(
                (*blend_p)->blend_words_hash_valid)) {
            st505.pipe_hash_cache_hits++;
        } else {
            st505.pipe_hash_cache_miss++;
            (*blend_p)->blend_words_hash = hash_words(
                (*blend_p)->words.data(), (*blend_p)->words.size(),
                words_hash ^ 0xB1);
            (*blend_p)->blend_words_hash_valid = true;
        }
        words_hash = (*blend_p)->blend_words_hash;
    }
    /* Phase 74 key dedup (proven 0.72: same vs_in/ps_in created 4x in
     * one frame, pipes 151->382): depth/raster state are separate
     * encoder state, NOT part of the pipeline descriptor, so
     * hashing them minted duplicate pipelines. Likewise only
     * (*layout_p)-used VB slots enter the vertex descriptor; hashing
     * all 16 (stale guest strides in unused slots) did the same.
     * Hash exactly the effective descriptor inputs. */
    if ((*layout_p)) {
        /* phase372: need[16] derived once per (*layout_p) Res,
         * identical values; phase373 caches the eff
         * result in Ctx, this miss path exact prior. */
        if (ac4_metal_derived_cache_hit(
                (*layout_p)->layout_need_valid)) {
            st505.pipe_hash_cache_hits++;
        } else {
            st505.pipe_hash_cache_miss++;
            for (auto &e : (*layout_p)->elems) {
                /*1187 alias removed, expression direct*/ if (ac4_metal_pipeslotalias1187_known(1)) st505.pipeslotalias1187_nocopy++; else st505.pipeslotalias1187_miss++;
                (*layout_p)->layout_need[std::min(e.slot, 15u)] =
                    ac4_metal_layout_need_update(
                        (*layout_p)->layout_need[std::min(e.slot, 15u)], e.offset,
                        vertex_format_bytes(
                            vertex_format(e.format)));
            }
            (*layout_p)->layout_need_valid = true;
        }
        /*1180 alias removed, expression direct*/ if (ac4_metal_needalias1180_known(1)) st505.needalias1180_nocopy++; else st505.needalias1180_miss++;
        uint32_t eff[16] = {};
        for (int i = 0; i < 16; i++) if ((*layout_p)->layout_need[i]) {
            /*1186 alias removed, expression direct*/ if (ac4_metal_pipestalias1186_known(1)) st505.pipestalias1186_nocopy++; else st505.pipestalias1186_miss++;
            /* Round19 stride census: 0 (descriptor raises
             * to need: constant-vertex semantics lost),
             * >2048 (Metal stride clamp), <need (raised). */
            if (!vl.strides[i]) st505.stride_zero++;
            else if (vl.strides[i] > 2048) st505.stride_big++;
            else if (vl.strides[i] < (*layout_p)->layout_need[i])
                st505.stride_lt_need++;
            eff[i] = std::min(2048u, std::max(vl.strides[i] ? vl.strides[i] : (*layout_p)->layout_need[i], (*layout_p)->layout_need[i]));
        }
        words_hash = hash_words(eff, 16, words_hash ^ 0x58);
        /* phase373 fill: held ResPtr identity, exact
         * strides, census deltas of this miss. */
        c.eff_blend_res = (*blend_p); c.eff_layout_res = (*layout_p);
        memcpy(c.eff_strides, vl.strides, sizeof vl.strides);
        c.eff_state_fnv = words_hash;
        c.eff_census[0] = st505.stride_zero - census0[0];
        c.eff_census[1] = st505.stride_big - census0[1];
        c.eff_census[2] = st505.stride_lt_need - census0[2];
        c.eff_valid = true;
    }
    key.state_fnv = words_hash;
    return pso_finish(render_pipeline(key, vs_in->fn,
                           ps_in ? ps_in->fn : nil,
                           (*blend_p) ? &(*blend_p)->blend : nullptr, sample_count,
                           (*layout_p) ? &vl : nullptr));
}

/* ---- context command implementations (mutex held; also replayed) ---- */
enum CmdType { CT_SHADER, CT_CB, CT_SRV, CT_SAMPLER, CT_UAV, CT_LAYOUT, CT_VB,
    CT_IB, CT_TOPO, CT_RT, CT_BLEND, CT_DEPTH, CT_RASTER, CT_VP, CT_SC,
    CT_CLEAR_RTV, CT_CLEAR_DSV, CT_DRAW, CT_DRAW_IDX, CT_DRAW_INST,
    CT_DRAW_IDX_INST, CT_DISPATCH, CT_COPY, CT_UPDATE,
    CT_COPY_REGION, CT_RESOLVE, CT_GEN_MIPS, CT_CLEAR_UAV, CT_RT_UAV,
    CT_CLEAR_STATE };
void record(Ctx &c, Cmd cmd) {
    auto &g587 = G; /* phase587: refs once */
    if (ac4_metal_lastghot_local_nocopy(1)) g587.stats.lastghot_local_nocopy++; else g587.stats.lastghot_local_miss++;
    auto &st501 = g587.stats; /* phase501 */
    if (ac4_metal_recordhot_local_nocopy(!c.log.empty()))
        st501.recordhot_local_nocopy++;
    else st501.recordhot_local_miss++;
    /*1190 alias removed, expression direct*/ if (ac4_metal_logalias1190_known(1)) st501.logalias1190_nocopy++; else st501.logalias1190_miss++;
    if (c.log.size() > 262144) { c.log.clear();
        st501.def_log_trunc++; } /* bounded; round20 counted
        (was silent: Execute replayed only the tail) */
    if (ac4_metal_logemplacehot_local_nocopy(1)) st501.logemplacehot_local_nocopy++; else st501.logemplacehot_local_miss++; /*767*/
    if (ac4_metal_logemplacehot_maybe(1)) c.log.emplace_back(std::move(cmd));
    else c.log.push_back(std::move(cmd)); /*767 in-place move-construct, identical command/order*/
    st501.commands++;
}
void flush_pending_clears_for(const Ac4MetalHandle *hs, int n); /* round2 fwd */
/* Round13 per-draw pass census note (counters only): quad
 * shape, pass max verts/instances for post-quad judgement,
 * and first-draw full-viewport/unscissored shape for the
 * DontCare candidate. Raster lookup only on a pass's first
 * encoded draw. */
void note_pass_draw(Ctx &c, uint32_t verts_or_indices,
                    uint32_t instances, bool indexed = false) {
    auto &g560 = G; /* phase560 */
    if (ac4_metal_drawnotehot_local_nocopy(1))
        g560.stats.drawnotehot_local_nocopy++;
    else g560.stats.drawnotehot_local_miss++;
    auto &st482 = g560.stats; /*482*/
    /*1191 alias removed, expression direct*/ if (ac4_metal_idx482alias1191_known(1)) st482.idx482alias1191_nocopy++; else st482.idx482alias1191_miss++;
    if (ac4_metal_notescene_local_nocopy((uint64_t)verts_or_indices * instances != 0))
        st482.notescene_local_nocopy++;
    else st482.notescene_local_miss++;
    /* Round14 geometry census (encoded draws only). */
    if (!indexed) st482.geo_verts += (uint64_t)verts_or_indices * instances;
    st482.geo_instances += instances;
    if (instances > 1) st482.geo_instanced++;
    switch (ac4_metal_topo_bucket(c.topology)) {
    case 0: st482.topo_point++; break;
    case 1: st482.topo_line++; break;
    case 2: st482.topo_strip++; break;
    case 3: st482.topo_tri++; break;
    default: st482.topo_other++; break; }
    if (verts_or_indices > 0 && verts_or_indices <= 6 &&
        instances <= 1)
        st482.quad_draws++;
    if (verts_or_indices > g560.pass_max_verts)
        g560.pass_max_verts = verts_or_indices;
    if (instances > g560.pass_max_inst) g560.pass_max_inst = instances;
    g560.pass_indices += (uint64_t)verts_or_indices * instances;
    if (g560.pass_first_seen) return;
    g560.pass_first_seen = true;
    g560.pass_first_verts = verts_or_indices;
    /*1192 alias removed, expression direct*/ if (ac4_metal_passwhalias1192_known(1)) st482.passwhalias1192_nocopy++; else st482.passwhalias1192_miss++;
    g560.pass_first_vp_full = !c.nvp ||
        (c.vp[0][0] == 0 && c.vp[0][1] == 0 &&
         c.vp[0][2] == (float)g560.pass_w &&
         c.vp[0][3] == (float)g560.pass_h);
    /* phase426: pass-first Res no-copy (see header);
     * miss exact prior find_res held in a local. */
    const Res *raster; /* phase446 raw miss */
    if (ac4_metal_pass_first_res_cached(c.raster_res_h,
                                        c.raster)) {
        st482.pass_first_res_nocopy++;
        raster = c.raster_res.get();
    } else {
        st482.pass_first_res_miss++;
        raster = find_res_raw(c.raster);
        if (ac4_metal_miss_raw_nocopy(raster != nullptr))
            st482.miss_raw_nocopy++; else st482.miss_raw_miss++;
    }
    /*1193 alias removed, expression direct*/ if (ac4_metal_scissoralias1193_known(1)) st482.scissoralias1193_nocopy++; else st482.scissoralias1193_miss++;
    { /* 0.99 DontCare learn inputs (first draw only) */
      const Res *bl; /* phase446 raw miss */
      if (ac4_metal_pass_first_res_cached(c.blend_res_h,
                                          c.blend)) {
          st482.pass_first_res_nocopy++;
          bl = c.blend_res.get();
      } else {
          st482.pass_first_res_miss++;
          bl = find_res_raw(c.blend);
          if (ac4_metal_miss_raw_nocopy(bl != nullptr))
              st482.miss_raw_nocopy++; else st482.miss_raw_miss++;
      }
      bool boff = !c.blend || (bl && !bl->blend.alpha_to_coverage);
      if (boff && bl) for (uint32_t i = 0; i < g560.pass_ncolor && i < 8; i++)
          if (bl->blend.rt[i].enable || bl->blend.rt[i].mask != 0xf)
              boff = false;
      const Res *psh99; /* phase446 raw miss */
      if (ac4_metal_pass_first_res_cached(
              c.shader_res_h[AC4_STAGE_PS],
              c.shader[AC4_STAGE_PS])) {
          st482.pass_first_res_nocopy++;
          psh99 = c.shader_res[AC4_STAGE_PS].get();
      } else {
          st482.pass_first_res_miss++;
          psh99 = find_res_raw(c.shader[AC4_STAGE_PS]);
          if (ac4_metal_miss_raw_nocopy(psh99 != nullptr))
              st482.miss_raw_nocopy++; else st482.miss_raw_miss++;
      }
      if (psh99 && (psh99->class_flags & 0x10000u)) boff = false;
      g560.pass_first_ps = psh99 ? psh99->fnv : 0;
      g560.pass_first_blend_off = boff;
      bool doff = !g560.pass_has_ds;
      if (!doff) {
          const Res *dp; /* phase446 raw miss */
          if (ac4_metal_pass_first_res_cached(
                  c.depth_res_h, c.depth)) {
              st482.pass_first_res_nocopy++;
              dp = c.depth_res.get();
          } else {
              st482.pass_first_res_miss++;
              dp = find_res_raw(c.depth);
              if (ac4_metal_miss_raw_nocopy(dp != nullptr))
                  st482.miss_raw_nocopy++; else st482.miss_raw_miss++;
          }
          if (dp && dp->words.size() > 3)
              doff = (!dp->words[0] || dp->words[2] == 8) &&
                     !dp->words[3];
      }
      g560.pass_first_depth_off = doff;
    }
    g560.pass_first_sc_full = !(raster && raster->raster.scissor) || !c.nsc ||
        (c.sc[0][0] <= 0 && c.sc[0][1] <= 0 &&
         c.sc[0][2] >= (int32_t)g560.pass_w &&
         c.sc[0][3] >= (int32_t)g560.pass_h);
}
/* Round16 scene census (encoded draws only, counters only):
 * shader class (VS|PS RDEF flags), PS MRT outputs vs bound
 * RTs, draw-size/instance buckets, cull/depth/blend state.
 * State Res via the round14 handle-checked caches. */
void note_scene_draw(Ctx &c, const ResPtr &vsh, const ResPtr &psh,
                     const EffRT &eff, uint32_t verts_or_indices,
                     uint32_t instances) {
    auto &g560 = G; /* phase560 */
    if (ac4_metal_drawnotehot_local_nocopy(1))
        g560.stats.drawnotehot_local_nocopy++;
    else g560.stats.drawnotehot_local_miss++;
    auto &st482 = g560.stats; /*482*/
    /*1194 alias removed, expression direct*/ if (ac4_metal_sceneidxalias1194_known(1)) st482.sceneidxalias1194_nocopy++; else st482.sceneidxalias1194_miss++;
    auto &svh537 = g560.scene_verdict_h; /* phase537 */
    auto &svrh537 = g560.scene_verdict_res_h;
    auto &svr537 = g560.scene_verdict_res;
    auto &pscg537 = g560.ps_census_gen;
    auto &svrp537 = g560.scene_verdict_replay;
    auto &psi537 = g560.ps_indices;
    auto &psp537 = g560.ps_pixels;
    auto &svv537 = g560.scene_verdict_valid;
    if (ac4_metal_scenehot_local_nocopy(vsh != nullptr))
        st482.scenehot_local_nocopy++;
    else st482.scenehot_local_miss++;
    const Res *v482 = vsh.get(), *p482 = psh.get(); /*482*/
    uint32_t cls = (v482 ? v482->class_flags : 0) |
                   (p482 ? p482->class_flags : 0);
    if (cls & AC4_CLS_WATER) { st482.cls_water_draws++;
        st482.cls_water_indices += (uint64_t)verts_or_indices * instances; }
    if (cls & AC4_CLS_CLUTTER) { st482.cls_clutter_draws++;
        st482.cls_clutter_indices += (uint64_t)verts_or_indices * instances; }
    if (cls & AC4_CLS_PARTICLE) { st482.cls_particle_draws++;
        st482.cls_particle_indices += (uint64_t)verts_or_indices * instances; }
    if (cls & AC4_CLS_REFLECT) { st482.cls_reflect_draws++;
        st482.cls_reflect_indices += (uint64_t)verts_or_indices * instances; }
    if (cls & AC4_CLS_GBUFFER) { st482.cls_gbuffer_draws++;
        st482.cls_gbuffer_indices += (uint64_t)verts_or_indices * instances; }
    if (cls & AC4_CLS_TERRAIN) { st482.cls_terrain_draws++;
        st482.cls_terrain_indices += (uint64_t)verts_or_indices * instances; }
    /*1195 alias removed, expression direct*/ if (ac4_metal_outsalias1195_known(1)) st482.outsalias1195_nocopy++; else st482.outsalias1195_miss++;
    /*1196 alias removed, expression direct*/ if (ac4_metal_pfnvalias1196_known(1)) st482.pfnvalias1196_nocopy++; else st482.pfnvalias1196_miss++;
    if ((p482 ? p482->color_outputs : 0) == 1) st482.ps_out1_draws++;
    else if ((p482 ? p482->color_outputs : 0) == 2) st482.ps_out2_draws++;
    else if ((p482 ? p482->color_outputs : 0) >= 3) st482.ps_out34_draws++;
    if (ac4_metal_mrt_mismatch(p482 ? p482->color_outputs : 0, eff.nrtv)) {
        st482.mrt_mismatch_draws++;
        if (eff.fallback) st482.mrt_mismatch_fallback++;
    }
    switch (ac4_metal_draw_size_bucket(verts_or_indices)) {
    case 1: st482.draw_sz_le100++; break;
    case 2: st482.draw_sz_le1k++; break;
    case 3: st482.draw_sz_le10k++; break;
    case 4: st482.draw_sz_big++; break;
    default: break; /* quad already counted round13 */
    }
    switch (ac4_metal_instance_bucket(instances)) {
    case 1: st482.inst_2_16++; break;
    case 2: st482.inst_17_256++; break;
    case 3: st482.inst_big++; break;
    default: break;
    }
    /* phase417: identical raster/depth/blend identity
     * + res_gen = identical cull/depth/blend verdicts
     * (see header); hit replays verdict + scene_state
     * census delta, miss exact prior below. */
    { bool sv_same = svv537 &&
          svh537[0] == c.raster &&
          svh537[1] == c.depth &&
          svh537[2] == c.blend &&
          svrh537[0] == c.raster_res_h &&
          svrh537[1] == c.depth_res_h &&
          svrh537[2] == c.blend_res_h &&
          svr537[0] ==
              (const void*)c.raster_res.get() &&
          svr537[1] ==
              (const void*)c.depth_res.get() &&
          svr537[2] ==
              (const void*)c.blend_res.get();
      int sv_cull, sv_depth; bool sv_blend_on;
      if (ac4_metal_scene_verdict_hit(
              svv537, sv_same,
              g560.scene_verdict_gen, g560.res_gen)) {
          st482.scene_verdict_skip++;
          st482.scene_state_nocopy +=
              svrp537[0];
          st482.scene_state_miss +=
              svrp537[1];
          sv_cull = g560.scene_verdict_cull;
          sv_depth = g560.scene_verdict_depth;
          sv_blend_on = g560.scene_verdict_blend_on;
      } else {
          st482.scene_verdict_miss++;
          uint64_t sv_nc0 = st482.scene_state_nocopy;
          uint64_t sv_mi0 = st482.scene_state_miss;
    /* Direct slot reads: cached_res would inflate the
     * round14 res_cache_hits counter three times per draw.
     * phase396: matching cached handle reads the Res in
     * place (no shared_ptr copy); mismatch exact prior
     * find_res held in the *_store local. */
    const Res *raster; /* phase446 raw miss */
    if (ac4_metal_scene_state_cached(c.raster_res_h,
                                     c.raster)) {
        st482.scene_state_nocopy++;
        raster = c.raster_res.get();
    } else {
        st482.scene_state_miss++;
        raster = find_res_raw(c.raster);
        if (ac4_metal_miss_raw_nocopy(raster != nullptr))
            st482.miss_raw_nocopy++; else st482.miss_raw_miss++;
    }
    sv_cull = ac4_metal_cull_bucket(raster
        ? raster->raster.cull : 3);
    const Res *depth; /* phase396 no-copy, see above */
    if (ac4_metal_scene_state_cached(c.depth_res_h,
                                     c.depth)) {
        st482.scene_state_nocopy++;
        depth = c.depth_res.get();
    } else {
        st482.scene_state_miss++;
        depth = find_res_raw(c.depth);
        if (ac4_metal_miss_raw_nocopy(depth != nullptr))
            st482.miss_raw_nocopy++; else st482.miss_raw_miss++;
    }
    /*1198 alias removed, expression direct*/ if (ac4_metal_dendwralias1198_known(1)) st482.dendwralias1198_nocopy++; else st482.dendwralias1198_miss++;
    sv_depth = ac4_metal_depth_class(
        (depth && depth->words.size() > 1) ? depth->words[0] : 1,
        (depth && depth->words.size() > 1) ? depth->words[1] : 1);
    const Res *blend; /* phase396 no-copy, see above */
    if (ac4_metal_scene_state_cached(c.blend_res_h,
                                     c.blend)) {
        st482.scene_state_nocopy++;
        blend = c.blend_res.get();
    } else {
        st482.scene_state_miss++;
        blend = find_res_raw(c.blend);
        if (ac4_metal_miss_raw_nocopy(blend != nullptr))
            st482.miss_raw_nocopy++; else st482.miss_raw_miss++;
    }
    sv_blend_on = blend && blend->blend.rt[0].enable;
          svh537[0] = c.raster;
          svh537[1] = c.depth;
          svh537[2] = c.blend;
          svrh537[0] = c.raster_res_h;
          svrh537[1] = c.depth_res_h;
          svrh537[2] = c.blend_res_h;
          svr537[0] =
              (const void*)c.raster_res.get();
          svr537[1] =
              (const void*)c.depth_res.get();
          svr537[2] =
              (const void*)c.blend_res.get();
          g560.scene_verdict_cull = sv_cull;
          g560.scene_verdict_depth = sv_depth;
          g560.scene_verdict_blend_on = sv_blend_on;
          svrp537[0] =
              st482.scene_state_nocopy - sv_nc0;
          svrp537[1] =
              st482.scene_state_miss - sv_mi0;
          g560.scene_verdict_gen = g560.res_gen;
          svv537 = true;
      }
      switch (sv_cull) {
      case 0: st482.cull_none_draws++; break;
      case 1: st482.cull_front_draws++; break;
      case 2: st482.cull_back_draws++; break;
      default: break;
      }
      switch (sv_depth) {
      case 1: st482.depth_nowrite_draws++; break;
      case 2: st482.depth_off_draws++; break;
      default: break;
      }
      if (sv_blend_on) st482.blend_on_draws++;
    }
    if (psh && (uint64_t)verts_or_indices * instances) { /* phase104 per-PS drawn indices */
        /* Phase378: cached node pointer in the shader Res
         * (was unordered_map operator[] hash find on every
         * encoded draw); miss exact prior + fill. The
         * >8192 clear bumps gen first, exact prior order
         * of clear-then-add preserved on the miss path. */
        if (ac4_metal_ps_census_cache_hit(
                psh->ps_indices_slot != nullptr,
                psh->ps_census_fnv, (p482 ? p482->fnv : 0),
                psh->ps_census_gen, pscg537) &&
            psi537.size() <= 8192) {
            st482.ps_census_cache_hits++;
            *psh->ps_indices_slot += (uint64_t)verts_or_indices * instances;
        } else {
            st482.ps_census_cache_miss++;
            if (psi537.size() > 8192) {
                pscg537++; psi537.clear(); }
            uint64_t &slot = psi537[(p482 ? p482->fnv : 0)];
            slot += (uint64_t)verts_or_indices * instances; /* idx incl instances */
            psh->ps_indices_slot = &slot;
            psh->ps_census_fnv = (p482 ? p482->fnv : 0);
            psh->ps_census_gen = pscg537;
        }
    }
    if (verts_or_indices > 0 && verts_or_indices <= 6 &&
        instances <= 1) { /* 0.99 quad fragment census */
        /*1199 alias removed, expression direct*/ if (ac4_metal_qtalias1199_known(1)) st482.qtalias1199_nocopy++; else st482.qtalias1199_miss++;
        if (eff_first_tex(eff)) {
            /*1197 alias removed, expression direct*/ if (ac4_metal_pixalias1197_known(1)) st482.pixalias1197_nocopy++; else st482.pixalias1197_miss++;
            st482.quad_pixels += (uint64_t)eff_first_tex(eff).width * eff_first_tex(eff).height;
            if (psh) { /* phase378: same slot cache */
                if (ac4_metal_ps_census_cache_hit(
                        psh->ps_pixels_slot != nullptr,
                        psh->ps_census_fnv, (p482 ? p482->fnv : 0),
                        psh->ps_census_gen, pscg537) &&
                    psp537.size() <= 8192) {
                    st482.ps_census_cache_hits++;
                    *psh->ps_pixels_slot += (uint64_t)eff_first_tex(eff).width * eff_first_tex(eff).height;
                } else {
                    st482.ps_census_cache_miss++;
                    if (psp537.size() > 8192) {
                        pscg537++; psp537.clear(); }
                    uint64_t &slot = psp537[(p482 ? p482->fnv : 0)];
                    slot += (uint64_t)eff_first_tex(eff).width * eff_first_tex(eff).height;
                    psh->ps_pixels_slot = &slot;
                    psh->ps_census_fnv = (p482 ? p482->fnv : 0);
                    psh->ps_census_gen = pscg537;
                }
            }
        }
    }
}
/* Phase103 vertex-fetch OOB guard (see metal_backend.h).
 * Returns true = skip this draw. lo/hi = vertex span the
 * draw will fetch (hi exclusive). Layout-less draws stay
 * unguarded exact prior; bound VB slots cap at guest
 * size, unbound slots at the 16MB placeholder (phase121),
 * elem geometry mirrors the descriptor (phase122). */
bool fetch_oob_guard(Ctx &c, int64_t lo, int64_t hi,
                     uint32_t instances, uint32_t start_instance,
                     const ResPtr &vsh) {
    auto &g557 = G; /* phase557: refs once */
    if (ac4_metal_guard2hot_local_nocopy(vsh != nullptr)) g557.stats.guard2hot_local_nocopy++; else g557.stats.guard2hot_local_miss++;
    auto &st502 = g557.stats; /* phase502 */
    auto &gpv538 = g557.guard_plan_valid; /* phase538 */
    auto &gguid538 = g557.guard_gen_ctx_uid;
    auto &ggig538 = g557.guard_gen_input_gen;
    auto &ggrg538 = g557.guard_gen_ring_gen;
    auto &rgg538 = g557.ring_gen;
    auto &gpgen538 = g557.guard_plan_gen;
    auto &rgen538 = g557.res_gen;
    auto &gprp538 = g557.guard_plan_replay;
    auto &gpsi538 = g557.guard_plan_step_i;
    auto &gpri538 = g557.guard_plan_replay_i;
    if (ac4_metal_guardplanhot_local_nocopy(vsh != nullptr))
        st502.guardplanhot_local_nocopy++;
    else st502.guardplanhot_local_miss++;
    if (ac4_metal_guardhot_local_nocopy(vsh != nullptr))
        st502.guardhot_local_nocopy++;
    else st502.guardhot_local_miss++;
    Res *layout; /* phase446 raw miss */
    if (ac4_metal_layout_state_cached(c.layout_res_h,
                                     c.layout)) {
        st502.layout_state_nocopy++;
        layout = c.layout_res.get();
    } else {
        st502.layout_state_miss++;
        layout = find_res_raw(c.layout);
        if (ac4_metal_miss_raw_nocopy(layout != nullptr))
            st502.miss_raw_nocopy++; else st502.miss_raw_miss++;
    }
    /* phase385 cap plan (see header): identical layout/
     * VS/VB inputs = identical caps, re-check spans only. */
    { bool gp_head = gpv538 &&
          g557.guard_plan_layout_h == c.layout &&
          g557.guard_plan_layout == (const void*)layout &&
          (!g557.guard_plan_generic ||
           g557.guard_plan_generic_from_layout ||
           (g557.guard_plan_vs == (const void*)vsh.get() &&
            g557.guard_plan_vs_fn ==
                (const void*)(vsh
                    ? (__bridge void*)vsh->fn : nullptr)));
      /* phase413 generation shortcut (see header). */
      bool gp_gen_hit = gp_head &&
          ac4_metal_guard_gen_hit(gpv538,
              gguid538 == c.ctx_uid,
              ggig538 == c.vb_input_gen,
              ggrg538, rgg538,
              gpgen538, rgen538);
      if (gp_gen_hit) st502.guard_gen_skip++;
      else if (gp_head) st502.guard_gen_miss++;
      bool gp_same = gp_gen_hit || gp_head;
      if (gp_same && !gp_gen_hit)
          for (int s385 = 0; s385 < 16; s385++) {
          const auto &vb502 = c.vb[s385]; /* phase502 */
          const ResPtr &vr385 = vb502.res;
          if (g557.guard_plan_vb_h[s385] != vb502.h ||
              g557.guard_plan_vb_off[s385] != vb502.offset ||
              g557.guard_plan_vb_stride[s385] !=
                  vb502.stride ||
              g557.guard_plan_vb_res[s385] !=
                  (const void*)vr385.get() ||
              g557.guard_plan_vb_ring[s385] !=
                  (vr385 ? (const void*)(__bridge void*)
                               vr385->ring_buf : nullptr) ||
              g557.guard_plan_vb_buf[s385] !=
                  (vr385 ? (const void*)(__bridge void*)
                               vr385->buf : nullptr) ||
              g557.guard_plan_vb_ring_off[s385] !=
                  (vr385 ? vr385->ring_offset : 0) ||
              g557.guard_plan_vb_bytes[s385] !=
                  (vr385 ? vr385->bdesc.byte_width : 0) ||
              g557.guard_plan_vb_ring_valid[s385] !=
                  (vr385 && vr385->ring_valid)) {
              gp_same = false; break; } }
      if (ac4_metal_guard_plan_hit(gpv538,
              gp_same, gpgen538, rgen538)) {
          st502.guard_plan_skip++;
          gguid538 = c.ctx_uid; /* phase413 */
          ggig538 = c.vb_input_gen;
          ggrg538 = rgg538;
          st502.guard_cache_hits += gprp538[0];
          st502.vb_res_cache_hits += gprp538[1];
          /*1200 alias removed, expression direct*/ if (ac4_metal_cap385alias1200_known(1)) st502.cap385alias1200_nocopy++; else st502.cap385alias1200_miss++;
          if (ac4_metal_fetch_oob(lo, hi, g557.guard_plan_cap_v)) {
              st502.vb_oob_skip++;
              if (hi > (int64_t)g557.guard_plan_cap_v)
                  st502.vb_oob_excess +=
                      (uint64_t)(hi - (int64_t)g557.guard_plan_cap_v);
              logf_throttled("vb fetch oob draw skipped",
                             (uint32_t)hi, (uint32_t)g557.guard_plan_cap_v);
              return true;
          }
          for (int s385 = 0; s385 < 16; s385++) {
              /*1201 alias removed, expression direct*/ if (ac4_metal_sc385alias1201_known(1)) st502.sc385alias1201_nocopy++; else st502.sc385alias1201_miss++;
              if (g557.guard_plan_cap_i[s385] == AC4_VB_UNGUARDED) continue;
              uint32_t step385 = gpsi538[s385]
                  ? gpsi538[s385] : 1;
              int64_t ihi385 = (int64_t)start_instance +
                  (instances + step385 - 1) / step385;
              if (ac4_metal_fetch_oob(
                      (int64_t)start_instance, ihi385, g557.guard_plan_cap_i[s385])) {
                  st502.vb_res_cache_hits +=
                      gpri538[s385];
                  st502.inst_oob_skip++;
                  logf_throttled(
                      "instance fetch oob draw skipped",
                      (uint32_t)ihi385, (uint32_t)g557.guard_plan_cap_i[s385]);
                  return true;
              }
          }
          st502.vb_res_cache_hits +=
              gpri538[15];
          return false;
      }
      st502.guard_plan_miss++; }
    auto guard_fill385 = [&](bool generic385,
            bool from_layout385,
            uint64_t cap_v385, const uint64_t *cap_i385,
            const uint32_t *step_i385,
            const uint64_t *replay385,
            const uint64_t *replay_i385) {
        g557.guard_plan_layout_h = c.layout;
        g557.guard_plan_layout = (const void*)layout;
        g557.guard_plan_vs = (const void*)vsh.get();
        g557.guard_plan_vs_fn = vsh
            ? (const void*)(__bridge void*)vsh->fn : nullptr;
        g557.guard_plan_generic = generic385;
        g557.guard_plan_generic_from_layout = from_layout385;
        for (int s385 = 0; s385 < 16; s385++) {
            const ResPtr &vr385 = c.vb[s385].res;
            g557.guard_plan_vb_h[s385] = c.vb[s385].h;
            g557.guard_plan_vb_off[s385] = c.vb[s385].offset;
            g557.guard_plan_vb_stride[s385] = c.vb[s385].stride;
            g557.guard_plan_vb_res[s385] =
                (const void*)vr385.get();
            g557.guard_plan_vb_ring[s385] = vr385
                ? (const void*)(__bridge void*)vr385->ring_buf
                : nullptr;
            g557.guard_plan_vb_buf[s385] = vr385
                ? (const void*)(__bridge void*)vr385->buf
                : nullptr;
            g557.guard_plan_vb_ring_off[s385] =
                vr385 ? vr385->ring_offset : 0;
            g557.guard_plan_vb_bytes[s385] =
                vr385 ? vr385->bdesc.byte_width : 0;
            g557.guard_plan_vb_ring_valid[s385] =
                vr385 && vr385->ring_valid;
            g557.guard_plan_cap_i[s385] = cap_i385[s385];
            gpsi538[s385] = step_i385[s385];
            gpri538[s385] = replay_i385[s385];
        }
        g557.guard_plan_cap_v = cap_v385;
        for (int i385 = 0; i385 < 2; i385++)
            gprp538[i385] = replay385[i385];
        gpgen538 = rgen538;
        gpv538 = true;
        gguid538 = c.ctx_uid; /* phase413 */
        ggig538 = c.vb_input_gen;
        ggrg538 = rgg538;
    };
    uint32_t zero16[16] = {};
    const uint32_t *need_v = zero16, *need_i = zero16,
                   *step_i = zero16; /* phase374 */
    bool generic385 = false, from_layout385 = false;
    if (!layout || layout->elems.empty()) {
        /* Phase391: layout-less draw unguarded exact
         * pre-359 (generic descriptor fetch not capped);
         * phase385 plan still caches the unguarded
         * verdict for identical inputs. */
        from_layout385 = layout && layout->elem_count;
        uint64_t cap_i385[16], replay385[2] = {};
        uint64_t replay_i385[16] = {};
        uint32_t step385[16] = {};
        for (int s385 = 0; s385 < 16; s385++)
            cap_i385[s385] = AC4_VB_UNGUARDED;
        guard_fill385(true, from_layout385,
            AC4_VB_UNGUARDED, cap_i385, step385,
            replay385, replay_i385);
        return false;
    }
    /* Phase374: need_v/need_i/step_i cached in the
     * layout Res (phase122/123 derivations in the
     * fill); slot caps below still per draw exact. */
    ensure_layout_guard_cache(layout);
    need_v = layout->guard_need_v;
    need_i = layout->guard_need_i;
    step_i = layout->guard_step_i;
    /* phase385 fill eligibility: every needed bound slot
     * resolves via its cached Res (ring or backing), never
     * the buf_of hash path whose owner is not snapshot. */
    bool eligible385 = true;
    for (int s385 = 0; s385 < 16; s385++) {
        if (!need_v[s385] && !need_i[s385]) continue;
        if (!c.vb[s385].h) continue;
        const ResPtr &vr385 = c.vb[s385].res;
        if (!vr385 || (vr385->ring_valid && !vr385->ring_buf))
            eligible385 = false;
    }
    uint64_t replay385[2] = {
        1ull, /* guard-cache hit repeat */
        0};
    uint64_t cap_i385[16], replay_i385[16] = {};
    uint32_t step385[16];
    for (int s385 = 0; s385 < 16; s385++) {
        cap_i385[s385] = AC4_VB_UNGUARDED;
        step385[s385] = step_i[s385]; }
    uint64_t vb_res0_385 = st502.vb_res_cache_hits;
    auto slot_cap = [&](int slot, uint32_t need) -> uint64_t {
        if (!need) return AC4_VB_UNGUARDED;
        uint32_t stride = c.vb[slot].stride
            ? std::min(2048u, std::max(c.vb[slot].stride, need))
            : need;
        /* Phase121: missing/failed VB binds the 16MB zero
         * placeholder (round19); cap fetch at its capacity
         * instead of unguarded (see header). */
        if (!c.vb[slot].h)
            return ac4_metal_placeholder_vb_capacity(stride, need);
        const ResPtr &vr = c.vb[slot].res; /* phase410 */
        if (ac4_metal_vb_res_nocopy(vr != nullptr))
            st502.vb_res_nocopy++;
        else st502.vb_res_miss++;
        uint64_t guest_len = 0;
        if (vr && vr->ring_valid && vr->ring_buf)
            /* Phase125: cap at ring avail (see header). */
            guest_len = ac4_metal_guest_len(
                vr->bdesc.byte_width,
                ac4_metal_ring_avail(vr->ring_buf.length,
                                     vr->ring_offset));
        else if (ac4_metal_vb_use_cached_res(vr != nullptr,
                       vr && vr->ring_valid)) {
            /* Phase363: cached owner, identical cap. */
            id<MTLBuffer> b = vr->buf;
            st502.vb_res_cache_hits++;
            if (!b)
                return ac4_metal_placeholder_vb_capacity(
                    stride, need);
            guest_len = ac4_metal_guest_len(
                vr->bdesc.byte_width, b.length);
        } else {
            Res *owner = nullptr; /* phase447 raw */
            id<MTLBuffer> b =
                buf_owner_raw(c.vb[slot].h, &owner);
            if (!b)
                return ac4_metal_placeholder_vb_capacity(
                    stride, need);
            /* Phase125: allocation clamped 256MB at create;
             * raw byte_width overstates capacity past it. */
            guest_len = ac4_metal_guest_len(
                owner ? owner->bdesc.byte_width : 0, b.length);
        }
        return ac4_metal_vb_capacity(guest_len,
            c.vb[slot].offset, stride, need);
    };
    uint64_t cap = AC4_VB_UNGUARDED;
    for (int s = 0; s < 16; s++) {
        uint64_t sc = slot_cap(s, need_v[s]);
        if (sc < cap) cap = sc;
    }
    replay385[1] = st502.vb_res_cache_hits - vb_res0_385;
    uint64_t inst_vb0_385 = st502.vb_res_cache_hits;
    if (ac4_metal_fetch_oob(lo, hi, cap)) {
        st502.vb_oob_skip++;
        if (hi > (int64_t)cap)
            st502.vb_oob_excess += (uint64_t)(hi - (int64_t)cap);
        logf_throttled("vb fetch oob draw skipped",
                       (uint32_t)hi, (uint32_t)cap);
        return true;
    }
    for (int s = 0; s < 16; s++) {
        /* Phase123: descriptor stepFunction is per-slot:
         * any per-instance elem makes the whole slot fetch
         * per instance, incl. its per-vertex elems, so
         * the instance span caps by max(need_v, need_i).
         * Pure per-instance slot: need_v 0, exact prior.
         * Pure per-vertex slot: need_i 0, still skipped
         * below via UNGUARDED... need_v alone must not
         * cap the instance span (no instance fetch). */
        if (!need_i[s]) { replay_i385[s] =
            st502.vb_res_cache_hits - inst_vb0_385;
            continue; }
        uint64_t sc = slot_cap(s, std::max(need_v[s], need_i[s]));
        cap_i385[s] = sc; /* phase385 */
        replay_i385[s] =
            st502.vb_res_cache_hits - inst_vb0_385;
        if (sc == AC4_VB_UNGUARDED) continue;
        uint32_t step = step_i[s] ? step_i[s] : 1;
        int64_t ihi = (int64_t)start_instance +
            (instances + step - 1) / step;
        if (ac4_metal_fetch_oob((int64_t)start_instance, ihi, sc)) {
            st502.inst_oob_skip++;
            logf_throttled("instance fetch oob draw skipped",
                           (uint32_t)ihi, (uint32_t)sc);
            return true;
        }
    }
    if (eligible385) /* phase385: full-pass fill only */
        guard_fill385(generic385, from_layout385,
            cap, cap_i385, step385,
            replay385, replay_i385);
    return false;
}
struct EncodeTimer113 { /* phase114: 1.12 encode_calls_pf874
     * with 2 clock reads/draw = logging itself in encode_us.
     * Sample 1/32 draws, scale x32: same estimate, ~32x
     * cheaper. Counter name kept; v114 tells sampling. */
    uint64_t t0 = 0; bool on = false;
    EncodeTimer113() { static std::atomic<uint64_t> seq{0};
        on = (seq.fetch_add(1) & 31) == 0;
        if (on) t0 = mono_us_now(); }
    ~EncodeTimer113() { auto &g587 = G; /* phase587: refs once */
        auto &st528 = g587.stats; /* phase528 */
        if (on) {
        if (ac4_metal_lastghot_local_nocopy(1)) g587.stats.lastghot_local_nocopy++; else g587.stats.lastghot_local_miss++;
        st528.log113_encode_us += (mono_us_now() - t0) * 32;
        st528.log113_encode_calls += 32; } } };
void impl_draw(Ctx &c, uint32_t verts, uint32_t start, uint32_t instances,
               uint32_t start_instance, bool indexed, uint32_t indices,
               uint32_t start_index, int32_t base_vertex) {
    auto &g560 = G; /* phase560 */
    auto &skip_encode545 = g560.skip_encode; /* 1.23 CI fix: phase545 aliases */
    auto &clear_rtv545 = g560.clear_rtv;
    auto &clear_dsv545 = g560.clear_dsv;
    auto &clear_gen545 = g560.clear_gen;
    if (ac4_metal_drawnotehot_local_nocopy(1))
        g560.stats.drawnotehot_local_nocopy++;
    else g560.stats.drawnotehot_local_miss++;
    auto &st500 = g560.stats; /* phase500 */
    auto &cscu542 = g560.clr_scan_ctx_uid; /* phase542 */
    auto &csig542 = g560.clr_scan_input_gen;
    auto &cscg542 = g560.clr_scan_clear_gen;
    auto &clrg542 = clear_gen545;
    auto &csrg542 = g560.clr_scan_res_gen;
    auto &csrp542 = g560.clr_scan_replay;
    auto &sccu542 = g560.sc19_ctx_uid;
    auto &scra542 = g560.sc19_raster;
    auto &scrrh542 = g560.sc19_raster_res_h;
    auto &scrr542 = g560.sc19_raster_res;
    auto &scn542 = g560.sc19_nsc;
    auto &sctx542 = g560.sc19_tex;
    auto &scrg542 = g560.sc19_res_gen;
    auto &scv542 = g560.sc19_value;
    auto &vbcu542 = g560.vbmin_plan_ctx_uid;
    auto &vbig542 = g560.vbmin_plan_input_gen;
    auto &vbrg542 = g560.vbmin_plan_res_gen;
    auto &vbv542 = g560.vbmin_plan_value;
    auto &ibch542 = g560.ib_cache_h;
    auto &ibcgl542 = g560.ib_cache_guest_len;
    auto &ibsf542 = g560.ib_span_front;
    if (ac4_metal_drawplanhot_local_nocopy(indexed))
        st500.drawplanhot_local_nocopy++;
    else st500.drawplanhot_local_miss++;
    auto &rgen535 = g560.res_gen; /* phase535 */
    auto &clrv535 = g560.clr_scan_valid;
    auto &ibsp535 = g560.ib_span_cache;
    auto &scv535 = g560.sc19_valid;
    auto &scsc535 = g560.sc19_sc;
    auto &ibsg535 = g560.ib_span_cache_gen;
    auto &vbv535 = g560.vbmin_plan_valid;
    auto &ibcb535 = g560.ib_cache_buf;
    if (ac4_metal_drawscanhot_local_nocopy(indexed))
        st500.drawscanhot_local_nocopy++;
    else st500.drawscanhot_local_miss++;
    if (ac4_metal_drawhot_local_nocopy(indexed))
        st500.drawhot_local_nocopy++;
    else st500.drawhot_local_miss++;
    auto topo500 = c.topology; /* phase500: read-only in draw */
    EncodeTimer113 enc113; (void)enc113;
    if (skip_encode545) { st500.skip_draws++; return; } /* 0.99 */
    if (instances > (1u<<20)) { /* phase74 garbage-count guard */
        logf_throttled("draw instances clamped", instances, verts);
        instances = 1u<<20;
    }
    if (!(indexed ? indices : verts) || !instances) {
        st500.geo_zero++; /* round14 */
        /* Round19: D3D zero-count draw is a no-op; was
         * pipeline compile + 0-count Metal encode. */
        st500.zero_draw_skip++; return; }
    if (start_instance) st500.start_inst_nz++; /* round19 */
    if (indexed && base_vertex < 0) st500.base_vtx_neg++;
    if (indexed) { static uint64_t idx_attempts;
        if (++idx_attempts <= 3) {
            AC4Marker("[ac4-metal] stage indexed attempt #%llu "
                    "indices=%u presents=%llu draws=%llu indexed=%llu\n",
                    (unsigned long long)idx_attempts, indices,
                    (unsigned long long)st500.presents,
                    (unsigned long long)st500.draws,
                    (unsigned long long)st500.draw_indexed); } }
    if (gs_hs_ds_bound(c)) { st500.skipped_gs_hs_ds++;
        /* Phase 74 GS fallback: 0.72 skipped 5000 GS-bound draws
         * (first at presents=2499, scene entry). Metal has no GS,
         * but drawing VS/PS without it (points/triangles as bound)
         * renders the scene content instead of dropping it whole;
         * particle/vegetation expansion is degraded, not black.
         * HS/DS tessellation likewise falls back to the base mesh. */
        const ResPtr &gs = stage_res_of(c, AC4_STAGE_GS);
        const ResPtr &hs = stage_res_of(c, AC4_STAGE_HS);
        /* Round10: split fallback counters + first fnv (the old
         * skipped_gs_hs_ds name claimed a skip; draws proceed). */
        if (gs) { st500.gs_fallback_draws++;
            if (!st500.first_gs_fnv) st500.first_gs_fnv = gs->fnv;
            /* Round19 GS fallback shape: point GS (particle
             * expansion lost) vs line/triangle input. */
            if (topo500 == 1) st500.gs_point_draws++;
            else if (topo500 == 2 || topo500 == 3)
                st500.gs_line_draws++;
            else if (topo500 == 4 || topo500 == 5)
                st500.gs_tri_draws++; }
        if (hs || c.shader[AC4_STAGE_DS]) {
            st500.hs_ds_fallback_draws++;
            if (!st500.first_hs_ds_fnv)
                st500.first_hs_ds_fnv = hs ? hs->fnv : 0; }
        logf_throttled("draw GS/HS/DS fallback (no GS stage)",
                       gs ? gs->fnv : (hs ? hs->fnv : 0), topo500);
    }
    /* Round8: adjacency indices need the GS to interpret and
     * patch indices are tessellation control points; drawing
     * either as plain triangles in the fallback is garbage
     * geometry (streaks/blocks), worse than missing content. */
    { int tc = ac4_metal_topology_class(topo500);
      /* Round19: adjacency without GS was drawn as plain
       * triangles (primitive_type default) = garbage;
       * adjacency primitives require the GS in D3D11. */
      if (tc == 2 || tc == 1) {
        st500.adj_patch_skipped++;
        if (tc == 2) { st500.patch_skip++;
            st500.patch_ctrl_pts +=
                ac4_metal_patch_ctrl_pts(topo500); }
        else st500.adj_skip19++;
        logf_throttled("adjacency/patch draw skipped", topo500, (uint32_t)tc);
        return;
      } }
    /* Phase93 round2: draw reading/writing a pending-cleared
     * resource as SRV/UAV must see the clear first. Resource-
     * keyed (round1 exact view handle almost never matched);
     * VS/PS SRV + OM UAV are the encoded readers. */
    if (!clear_rtv545.empty() || !clear_dsv545.empty()) {
      /* phase390: identical scan inputs + clear/res
       * gens as a prior complete no-hit scan = still
       * no hit (see header); skip 192-slot scan. */
      bool clr_same = clrv535 &&
          cscu542 == c.ctx_uid &&
          csig542 == c.bind_input_gen;
      if (ac4_metal_clr_scan_hit(clrv535,
              clr_same, cscg542, clrg542,
              csrg542, rgen535)) {
          st500.clr_scan_skip++;
          st500.clear_res_cache_hits +=
              csrp542;
      } else {
        st500.clr_scan_miss++;
        Ac4MetalHandle hits[16]; int nh = 0;
        bool clr_complete = true;
        uint64_t clr_bound = 0;
        auto scan = [&](Ac4MetalHandle h, Ac4MetalHandle ch,
                        const ResPtr &r) {
            if (!h || nh >= 16) return;
            if (!ac4_metal_clr_slot_ok(h, ch, r != nullptr))
                clr_complete = false;
            else clr_bound++;
            /* phase371: cached Res key, miss exact prior */
            Ac4MetalHandle k = cached_res_key(ch, h, r);
            if (any_clear_for_res(k)) hits[nh++] = k; /* round8 */
        };
        /* phase391: OM UAV has no cached Res (362
         * undone); resolve fresh for completeness/key,
         * not counted in the clear_res_cache_hits
         * replay (no cache hit happened). */
        auto scan_om = [&](Ac4MetalHandle h) {
            if (!h || nh >= 16) return;
            Res *r = find_res_raw(h); /* phase438 raw */
            if (ac4_metal_clr_om_res_nocopy(r != nullptr))
                st500.clr_om_res_nocopy++;
            else st500.clr_om_res_miss++;
            if (!r) clr_complete = false;
            Ac4MetalHandle k = (r && r->kind == RK_VIEW &&
                                r->resource)
                ? r->resource : h;
            if (any_clear_for_res(k)) hits[nh++] = k;
        };
        for (int i = 0; i < 64; i++) {
            scan(c.srv[AC4_STAGE_VS][i],
                 c.srv_res_h[AC4_STAGE_VS][i],
                 c.srv_res[AC4_STAGE_VS][i]);
            scan(c.srv[AC4_STAGE_PS][i],
                 c.srv_res_h[AC4_STAGE_PS][i],
                 c.srv_res[AC4_STAGE_PS][i]);
            scan_om(c.om_uav[i]);
        }
        if (nh) { flush_pending_clears_for(hits, nh);
                  clrv535 = false; }
        else if (clr_complete) {
            cscu542 = c.ctx_uid;
            csig542 = c.bind_input_gen;
            cscg542 = clrg542;
            csrg542 = rgen535;
            csrp542 = clr_bound;
            clrv535 = true;
        } else clrv535 = false;
      }
    }
    /* phase404: VS/PS shader Res no-copy (see header);
     * miss exact prior cached_res held in a local. */
    const ResPtr *vsh_p, *psh_p; /* phase446 slot */
    if (ac4_metal_shader_res_cached(
            c.shader_res_h[AC4_STAGE_VS],
            c.shader[AC4_STAGE_VS])) {
        st500.sh_res_nocopy++;
        st500.res_cache_hits++;
        vsh_p = &c.shader_res[AC4_STAGE_VS];
    } else {
        st500.sh_res_miss++;
        vsh_p = &cached_res(c.shader_res[AC4_STAGE_VS],
            c.shader_res_h[AC4_STAGE_VS],
            c.shader[AC4_STAGE_VS]);
    }
    if (ac4_metal_shader_res_cached(
            c.shader_res_h[AC4_STAGE_PS],
            c.shader[AC4_STAGE_PS])) {
        st500.sh_res_nocopy++;
        st500.res_cache_hits++;
        psh_p = &c.shader_res[AC4_STAGE_PS];
    } else {
        st500.sh_res_miss++;
        psh_p = &cached_res(c.shader_res[AC4_STAGE_PS],
            c.shader_res_h[AC4_STAGE_PS],
            c.shader[AC4_STAGE_PS]);
    }
    const ResPtr &vsh = *vsh_p;
    const ResPtr &psh = *psh_p;
    EffRT eff = effective_rt(c);
    { /* Round19: scissor-on with an explicit empty/
       * off-target rect clips every fragment in D3D;
       * was stale scissor + drawn content. Skip exact.
       * No rects set (nsc==0) keeps prior behaviour,
       * counted only via sc_multi/vp census shape. */
      /* phase398: identical inputs + res_gen =
       * identical verdict (see header); skip copy. */
      id<MTLTexture> rt19 = eff_first_tex(eff);
      bool sc19_same = scv535 &&
          sccu542 == c.ctx_uid &&
          scra542 == c.raster &&
          scrrh542 == c.raster_res_h &&
          scrr542 ==
              (const void*)c.raster_res.get() &&
          scn542 == c.nsc &&
          !memcmp(scsc535, c.sc[0], sizeof scsc535) &&
          sctx542 ==
              (const void*)(__bridge void*)rt19;
      if (ac4_metal_sc19_plan_hit(scv535,
              sc19_same, scrg542, rgen535)) {
          st500.sc19_plan_skip++;
          if (scv542) {
              st500.sc_empty_skip++; return; }
      } else {
          st500.sc19_plan_miss++;
          const Res *raster19 = /* phase439 raw */
              (c.raster_res_h == c.raster)
              ? c.raster_res.get()
              : find_res_raw(c.raster);
          if (ac4_metal_sc19_res_nocopy(raster19 != nullptr))
              st500.sc19_res_nocopy++;
          else st500.sc19_res_miss++;
          bool sc19_skip = false;
          if (raster19 && raster19->raster.scissor &&
              c.nsc) {
              uint32_t xywh[4];
              if (rt19 && !ac4_metal_scissor_clip(
                      c.sc[0][0], c.sc[0][1], c.sc[0][2],
                      c.sc[0][3], (uint32_t)rt19.width,
                      (uint32_t)rt19.height, xywh))
                  sc19_skip = true;
          }
          if (c.raster_res_h == c.raster) {
              sccu542 = c.ctx_uid;
              scra542 = c.raster;
              scrrh542 = c.raster_res_h;
              scrr542 =
                  (const void*)c.raster_res.get();
              scn542 = c.nsc;
              memcpy(scsc535, c.sc[0],
                     sizeof scsc535);
              sctx542 =
                  (const void*)(__bridge void*)rt19;
              scrg542 = rgen535;
              scv542 = sc19_skip;
              scv535 = true;
          } else scv535 = false;
          if (sc19_skip) {
              st500.sc_empty_skip++; return; }
      } }
    /* Round3 big-PS census counter (top16 CSM shadow-resolve
     * PS, round4 RDEF); counter only, no skip. */
    if (psh && ac4_metal_is_big_ps(psh->fnv)) {
        st500.big_ps_draws++;
        st500.big_ps_indices += indexed
            ? (uint64_t)indices * instances : verts;
        /* round4: quad shape = fullscreen shadow-resolve;
         * geometry shape = per-object shadow sampling. */
        if ((indexed ? indices : verts) <= 6)
            st500.big_ps_quad_draws++;
        else st500.big_ps_geo_draws++;
    }
    { uint64_t qk = ((uint64_t)(vsh?vsh->fnv:0) << 32) |
                     (psh?psh->fnv:0);
      if (quarantined(qk)) { st500.quarantine_skips++; return; } }
    id<MTLRenderPipelineState> pso = pipeline_for_ctx(c, vsh, psh, eff);
    if (!pso) { st500.skipped_no_pipeline++;
        logf_throttled("draw skipped: no pipeline",
                       c.shader[AC4_STAGE_VS], c.shader[AC4_STAGE_PS]);
        return; }
    id<MTLRenderCommandEncoder> enc = ensure_render_encoder(c, eff);
    if (!enc) { st500.skipped_no_rt++;
        logf_throttled("draw skipped: no render target",
                       c.nrtv, c.nrtv ? c.rtv[0] : 0);
        return; }
    if (eff.fallback) st500.fallback_rt_draws++; /* round3 */
    /* Phase 69 green verdict: first YUV draws log bound SRV sizes. */
    { const ResPtr &psr = psh; /* round3 hoist */
      static unsigned yuv_draws = 0;
      if (psr && (psr->fnv == 0xa2bbb1b2u || psr->fnv == 0xe8ca4134u) &&
          ++yuv_draws <= 6) {
          fprintf(stderr, "[ac4-metal] yuv draw ps=%08x presents=%llu",
                  psr->fnv, (unsigned long long)st500.presents);
          for (int slot = 0; slot < 4; slot++) {
              id<MTLTexture> t = tex_of(c.srv[AC4_STAGE_PS][slot]);
              fprintf(stderr, " t%d=%lux%lu/%u", slot,
                      t ? (unsigned long)t.width : 0,
                      t ? (unsigned long)t.height : 0,
                      t ? (uint32_t)t.pixelFormat : 0);
          }
          fprintf(stderr, " x%u\n", yuv_draws);
      } }
    /* Phase 63 log-not-abort: a Metal validation NSException while
     * encoding must skip this draw and discard the command buffer,
     * never kill the process at a scene transition. */
    @try {
    apply_render_state(enc, c, pso, vsh, psh, eff);
    { const ResPtr &vsr = vsh; /* round3 hoist */
      const ResPtr &psr2 = psh;
      g560.last_op_kind.store(1);
      g560.last_op_a.store(vsr ? vsr->fnv : 0);
      g560.last_op_b.store(psr2 ? psr2->fnv : 0);
      g560.last_op_presents.store(st500.presents);
      uint32_t vbmin121 = 0;
      /* phase395: identical VB inputs + res_gen =
       * identical vbmin (see header); skip scan. */
      bool vbmin_same = vbv535 &&
          vbcu542 == c.ctx_uid &&
          vbig542 == c.vb_input_gen;
      if (ac4_metal_vbmin_plan_hit(vbv535,
              vbmin_same, vbrg542,
              rgen535)) {
          st500.vbmin_plan_skip++;
          vbmin121 = vbv542;
      } else {
          st500.vbmin_plan_miss++;
          for (int s121 = 0; s121 < 16; s121++)
              if (c.vb[s121].h && c.vb[s121].res &&
                  c.vb[s121].res->bdesc.byte_width &&
                  (!vbmin121 ||
                   c.vb[s121].res->bdesc.byte_width <
                       vbmin121))
                  vbmin121 =
                      c.vb[s121].res->bdesc.byte_width;
          vbcu542 = c.ctx_uid;
          vbig542 = c.vb_input_gen;
          vbrg542 = rgen535;
          vbv542 = vbmin121;
          vbv535 = true;
      }
      uint64_t n121 = (uint64_t)(indexed ? indices : verts) * instances;
      note_op(1, vsr ? vsr->fnv : 0, psr2 ? psr2->fnv : 0,
              n121 > 0xffffffffull ? 0xffffffffu : (uint32_t)n121,
              vbmin121); }
    MTLPrimitiveType prim = primitive_type(topo500);
    if (indexed) {
        /* Round13 IB resolution cache (exact handle; release/
         * alias/shutdown invalidate). Round14: renamed dynamic
         * IB binds its latest ring slice via cached Res (slice
         * changes under the same handle, so the handle cache
         * alone would serve the stale backing). */
        id<MTLBuffer> ib = nil;
        NSUInteger slice_off = 0, guest_len = 0;
        NSUInteger iblen454 = 0; /* phase454 length once */
        /* phase408: matching slot reads in place, no
         * ResPtr copy; mismatch exact prior nullptr. */
        const Res *ibr;
        if (ac4_metal_ib_res_cached(c.ib_res_h, c.ib)) {
            st500.ib_res_nocopy++;
            ibr = c.ib_res.get();
        } else {
            st500.ib_res_miss++;
            ibr = nullptr;
        }
        if (ibr && ibr->ring_valid && ibr->ring_buf) {
            ib = ibr->ring_buf; slice_off = ibr->ring_offset;
            iblen454 = ib.length;
            /* Phase125: cap at ring avail (see header). */
            guest_len = (NSUInteger)ac4_metal_guest_len(
                ibr->bdesc.byte_width,
                ac4_metal_ring_avail(iblen454, slice_off));
            st500.res_cache_hits++;
        } else if (ac4_metal_ib_cache_hit(ibch542, c.ib) &&
            ibcb535) {
            ib = ibcb535; st500.ib_cache_hits++;
            iblen454 = ib.length; /* phase454: was guard read */
            /* Phase126: guest len, not pad-inclusive length. */
            guest_len = ibcgl542;
        } else {
            Res *ib_owner = nullptr; /* phase447 */
            ib = buf_owner_raw(c.ib, &ib_owner);
            st500.ib_cache_misses++;
            ibch542 = ib ? c.ib : 0;
            g560.ib_cache_res = ib ? res_key(c.ib) : 0;
            ibcb535 = ib;
            iblen454 = ib ? ib.length : 0;
            guest_len = ib ? (NSUInteger)ac4_metal_guest_len(
                ib_owner ? ib_owner->bdesc.byte_width : 0,
                iblen454) : 0;
            ibcgl542 = guest_len;
        }
        if (!ib) { st500.skipped_no_ib++;
            logf_throttled("drawIndexed skipped: no index buffer", c.ib);
            return; }
        MTLIndexType it = (c.ib_format == 57) ? MTLIndexTypeUInt16 : MTLIndexTypeUInt32;
        if (c.ib_format == 57) st500.ib16_draws++; /* round19 */
        else if (c.ib_format == 42) st500.ib32_draws++;
        else st500.ib_other_draws++;
        NSUInteger isz = (it == MTLIndexTypeUInt16 ? 2 : 4);
        NSUInteger guest_off = c.ib_offset + (NSUInteger)start_index * isz;
        NSUInteger off = slice_off + guest_off;
        if (ac4_metal_key_prop_local_nocopy(ib != nil))
            st500.key_prop_local_nocopy++;
        else st500.key_prop_local_miss++;
        if (guest_off >= guest_len || off >= iblen454) {
            st500.skipped_no_ib++;
            logf_throttled("index offset oob skipped",(uint32_t)off);
            return; }
        indices = (uint32_t)std::min<NSUInteger>(indices,
            (guest_len - guest_off)/isz);
        if (!indices) return;
        bool strip_top = (topo500 == 5 || topo500 == 3);
        bool ib_priv461 = ib.storageMode == MTLStorageModePrivate;
        void *ib_contents461 = ib_priv461 ? nullptr : ib.contents;
        if (ac4_metal_buf_prop_local_nocopy(ib != nil))
            st500.buf_prop_local_nocopy++; /* phase461 */
        else st500.buf_prop_local_miss++;
        bool ib_has_cut = false, ib_span_known = false;
        { /* phase103 scan + phase105 cache: 1.03 rescanned
           * 303M indices (65M in one 10s interval) plus a
           * second strip-cut pass, every draw every frame.
           * One merged pass, cached per IB content gen;
           * exact same mn/mx/has_cut guard result. */
          if (!ib_priv461 && ib_contents461) {
              /* phase408: ibr already the exact owner
               * identity; only a null owner re-resolves
               * via the exact prior buf_of local. */
              const Res *ib_owner = ibr; /* phase446 */
              if (!ib_owner) { /* raw buf_of owner walk,
                   * res_raw owner census exact per level */
                  Res *cur446 = find_res_raw(c.ib);
                  while (cur446) {
                      st500.res_raw_owner++;
                      if (cur446->kind != RK_VIEW) break;
                      cur446 = find_res_raw(cur446->resource);
                  }
                  ib_owner = cur446;
                  if (ac4_metal_miss_raw_nocopy(
                          ib_owner != nullptr))
                      st500.miss_raw_nocopy++; else st500.miss_raw_miss++;
              }
              uint64_t key = 0; bool use_cache = ib_owner && ib_owner->uid;
              if (use_cache) {
                  key = ib_owner->uid * 0x9e3779b97f4a7c15ull;
                  key ^= ib_owner->content_gen * 0x9e3779b97f4a7c15ull;
                  key ^= (guest_off + 0x9e3779b97f4a7c15ull) +
                         (key << 6) + (key >> 2);
                  key ^= ((uint64_t)indices << 8) | isz |
                         (strip_top ? 1ull << 40 : 0);
              }
              uint32_t mn = 0xffffffffu, mx = 0; bool any = false;
              bool hit = false;
              if (use_cache) {
                  /* phase392: front cache first, exact
                   * fields; miss = exact prior map find. */
                  Global::IbSpanFront &fr = ibsf542[
                      ac4_metal_ib_span_front_slot(key)];
                  if (ac4_metal_ib_span_front_hit(fr.valid,
                          fr.cache_gen, ibsg535,
                          fr.key, key, fr.e.uid,
                          ib_owner->uid, fr.e.gen,
                          ib_owner->content_gen,
                          fr.e.guest_off, guest_off,
                          fr.e.indices, indices,
                          fr.e.isz, (uint32_t)isz,
                          fr.e.strip, strip_top)) {
                      st500.ib_span_front_hits++;
                      mn = fr.e.mn; mx = fr.e.mx;
                      any = fr.e.any;
                      ib_has_cut = fr.e.has_cut;
                      hit = true;
                  } else {
                      st500.ib_span_front_miss++;
                      if (ac4_metal_ibspanfindhot_local_nocopy(1)) st500.ibspanfindhot_local_nocopy++; else st500.ibspanfindhot_local_miss++; auto it = ac4_metal_ibspan_find_maybe(ibsp535.empty() ? 1 : 0) ? ibsp535.find(key) : ibsp535.end(); /*709*/
                      if (it != ibsp535.end() &&
                          it->second.uid == ib_owner->uid &&
                          it->second.gen ==
                              ib_owner->content_gen &&
                          it->second.guest_off == guest_off &&
                          it->second.indices == indices &&
                          it->second.isz == isz &&
                          it->second.strip == strip_top) {
                          mn = it->second.mn;
                          mx = it->second.mx;
                          any = it->second.any;
                          ib_has_cut = it->second.has_cut;
                          hit = true;
                          fr.valid = true; fr.key = key;
                          fr.cache_gen =
                              ibsg535;
                          fr.e = it->second;
                      }
                  }
              }
              if (hit) {
                  st500.ib_span_hit++;
                  st500.ib_span_saved += indices;
              } else {
                  const uint8_t *src =
                      (const uint8_t *)ib_contents461 + off;
                  if (ac4_metal_ibscanhot_local_nocopy(1)) st500.ibscanhot_local_nocopy++; else st500.ibscanhot_local_miss++; /*671*/
                  if (ac4_metal_ib_scan_is16((uint32_t)isz)) {
                      const uint16_t *src16 = (const uint16_t *)src;
                      for (uint32_t i = 0; i < indices; i++) {
                          uint32_t v = src16[i];
                          if (strip_top && v == 0xffffu) {
                              ib_has_cut = true; continue; }
                          any = true;
                          if (v < mn) mn = v;
                          if (v > mx) mx = v;
                      }
                  } else {
                      const uint32_t *src32 = (const uint32_t *)src;
                      for (uint32_t i = 0; i < indices; i++) {
                          uint32_t v = src32[i];
                          if (strip_top && v == 0xffffffffu) {
                              ib_has_cut = true; continue; }
                          any = true;
                          if (v < mn) mn = v;
                          if (v > mx) mx = v;
                      }
                  }
                  st500.ib_scan_indices += indices;
                  if (use_cache) {
                      st500.ib_span_miss++;
                      if (ac4_metal_ib_span_cache_clear(
                              ibsp535.size())) { /*681*/
                          ibsp535.clear();
                          ibsg535++; /* 392 */
                      }
                      Global::IbSpan e;
                      e.uid = ib_owner->uid;
                      e.gen = ib_owner->content_gen;
                      e.guest_off = guest_off;
                      e.indices = indices; e.isz = isz;
                      e.strip = strip_top; e.any = any;
                      e.has_cut = ib_has_cut;
                      e.mn = mn; e.mx = mx;
                      if (ac4_metal_ibspaninserthot_local_nocopy(1)) st500.ibspaninserthot_local_nocopy++; else st500.ibspaninserthot_local_miss++; /*681*/
                      if (ac4_metal_ibspanassignhot_local_nocopy(1)) st500.ibspanassignhot_local_nocopy++; else st500.ibspanassignhot_local_miss++; if (ac4_metal_ibspanassignhot_maybe(1)) ibsp535[key] = e; else ibsp535.insert_or_assign(key, e); /*681*/ /*870 identical copy store*/
                      Global::IbSpanFront &fr =
                          ibsf542[
                          ac4_metal_ib_span_front_slot(key)];
                      fr.valid = true; fr.key = key;
                      fr.cache_gen = ibsg535;
                      fr.e = e;
                  }
              }
              ib_span_known = true;
              if (any && fetch_oob_guard(c,
                      (int64_t)base_vertex + mn,
                      (int64_t)base_vertex + mx + 1,
                      instances, start_instance, vsh))
                  return;
          } else st500.ib_unscanned++;
        }
        note_ring_bind(ib); /* phase102: IB slice read by CB */
        note_pass_draw(c, indices, instances, true); /* round13/14 */
        note_scene_draw(c, vsh, psh, eff, indices, instances);
        if (!st500.draw_indexed) {
            AC4Marker("[ac4-metal] stage first indexed encode "
                    "indices=%u off=%lu ib_len=%lu presents=%llu\n",
                    indices, (unsigned long)off, (unsigned long)iblen454,
                    (unsigned long long)st500.presents); }
        st500.indices_total += (uint64_t)indices * instances; /* phase86 */
        /* Round8 strip-cut: Metal has no primitive restart, a
         * 0xFFFF/0xFFFFFFFF cut index drew connecting garbage
         * triangles. Scan shared IB, split into runs. Private
         * IB / huge strip: count only, exact prior draw. */
        bool strip = strip_top; /* phase461: same expr */
        uint32_t ranges_stack[2*AC4_STRIP_RANGE_STACK_CAP];
        std::unique_ptr<uint32_t[]> ranges_heap; if (ac4_metal_striprangehot_local_nocopy(1)) st500.striprangehot_local_nocopy++; else st500.striprangehot_local_miss++; /*756*/
        const uint32_t *ranges = nullptr; size_t ranges_n = 0;
        if (strip && indices > (1u<<20)) st500.strip_huge++;
        if (strip && !ib_priv461 &&
            ib_contents461 && indices <= (1u<<20)) {
            /* Round14: scan in place first. Round8 allocated
             * + copied the whole index run on every strip
             * draw even when no cut existed; clean strips now
             * cost one read pass, no alloc/copy, and encode
             * the exact prior single draw. Only a real cut
             * builds ranges (same helper, same splits). */
            const uint8_t *src = (const uint8_t *)ib_contents461 + off;
            uint32_t cut = ac4_metal_strip_cut_value(
                (uint32_t)isz); /*679*/
            /* phase105: has_cut from the merged cached span
             * pass above (strip_top == strip here); the old
             * second full scan is gone. Fallback scan only
             * if the span pass did not run. */
            bool has_cut = ib_has_cut;
            if (!ib_span_known) {
                if (ac4_metal_stripscanhot_local_nocopy(1)) st500.stripscanhot_local_nocopy++; else st500.stripscanhot_local_miss++; /*679*/
                if (ac4_metal_ib_scan_is16((uint32_t)isz)) {
                    const uint16_t *src16 = (const uint16_t *)src;
                    for (uint32_t i = 0; i < indices; i++)
                        if (src16[i] == cut) {
                            has_cut = true; break; }
                } else {
                    const uint32_t *src32 = (const uint32_t *)src;
                    for (uint32_t i = 0; i < indices; i++)
                        if (src32[i] == cut) {
                            has_cut = true; break; }
                }
                st500.strip_scan_indices += indices;
            }
            if (!has_cut) st500.strip_scan_clean++;
            else {
                /* phase420: range IB contents in place
                 * (was alloc + widening copy of the whole
                 * run into a uint32 vector per strip-cut
                 * draw); identical ranges/splits. */
                /* phase421: stack-first (was heap alloc +
                 * zero-fill of ~indices uint32 per cut
                 * draw); identical ranges/splits. */
                uint32_t nr = isz == 2
                    ? ac4_metal_strip_ranges16(
                          (const uint16_t *)src, indices,
                          topo500 == 5 ? 3 : 2,
                          ranges_stack,
                          AC4_STRIP_RANGE_STACK_CAP)
                    : ac4_metal_strip_ranges(
                          (const uint32_t *)src, indices,
                          cut, topo500 == 5 ? 3 : 2,
                          ranges_stack,
                          AC4_STRIP_RANGE_STACK_CAP);
                if (ac4_metal_strip_ranges_fit(nr,
                        AC4_STRIP_RANGE_STACK_CAP)) {
                    ranges = ranges_stack; ranges_n = 2*nr;
                    st500.strip_range_stack++;
                } else {
                    if (ac4_metal_striprangehot_maybe(1)) ranges_heap.reset(new uint32_t[2*nr]); /*756 helper writes read ranges*/
                    nr = isz == 2
                        ? ac4_metal_strip_ranges16(
                              (const uint16_t *)src, indices,
                              topo500 == 5 ? 3 : 2,
                              ranges_heap.get(), nr)
                        : ac4_metal_strip_ranges(
                              (const uint32_t *)src, indices,
                              cut, topo500 == 5 ? 3 : 2,
                              ranges_heap.get(), nr);
                    ranges = ranges_heap.get();
                    ranges_n = 2*nr;
                    st500.strip_range_heap++;
                }
                st500.strip_nocopy++;
                st500.strip_nocopy_idx += indices;
                st500.strip_cut_draws++;
                st500.strip_cut_splits += nr;
            }
        }
        if (ranges_n) {
            for (size_t ri = 0; ri + 1 < ranges_n; ri += 2)
                [enc drawIndexedPrimitives:prim
                    indexCount:ranges[ri+1] indexType:it
                    indexBuffer:ib
                    indexBufferOffset:off + (NSUInteger)ranges[ri] * isz
                    instanceCount:instances baseVertex:base_vertex
                    baseInstance:start_instance];
        } else {
        [enc drawIndexedPrimitives:prim indexCount:indices indexType:it
                       indexBuffer:ib indexBufferOffset:off
                     instanceCount:instances baseVertex:base_vertex
                      baseInstance:start_instance];
        }
        if (!st500.draw_indexed) { AC4Marker("[ac4-metal] stage first indexed draw presents=%llu\n", (unsigned long long)st500.presents); }
        st500.draw_indexed++; g560.pass_draws++; g560.encode_epoch++; /* phase93+118 */
    } else {
        if (fetch_oob_guard(c, start, (int64_t)start + verts,
                            instances, start_instance, vsh))
            return;
        note_pass_draw(c, verts, instances); /* round13 */
        note_scene_draw(c, vsh, psh, eff, verts, instances);
        [enc drawPrimitives:prim vertexStart:start vertexCount:verts
              instanceCount:instances baseInstance:start_instance];
        st500.draws++; g560.pass_draws++; /* phase93 */
        g560.encode_epoch++; /* phase118 map-coalesce epoch */
    }
    } @catch (NSException *e) {
        fprintf(stderr, "[ac4-metal] draw encode exception skipped "
                "presents=%llu draws=%llu: %s\n",
                (unsigned long long)st500.presents,
                (unsigned long long)st500.draws,
                e.reason ? e.reason.UTF8String : "?");
        st500.skipped_no_pipeline++;
        end_encoders();
        if (g560.cb) { g560.cb = nil; st500.background_discards++; }
    }
}
/* Phase360 desired-state compute binds (see Global cc_*).
 * Return true on an actual encode. note_ring only for CB
 * binds, exactly as the uncached code did (phase102: the
 * slice is read by this CB even on a cache hit). */
void cc_reset_if_needed() {
    auto &g578 = G; /* phase578: refs once */
    if (ac4_metal_ccupdhot_local_nocopy(1)) g578.stats.ccupdhot_local_nocopy++; else g578.stats.ccupdhot_local_miss++;
    /* phase548: cc bind-cache arrays/flags refs once. */
    auto &cc_buf548 = g578.cc_buf;
    auto &cc_buf_off548 = g578.cc_buf_off;
    auto &cc_tex548 = g578.cc_tex;
    auto &cc_samp548 = g578.cc_samp;
    auto &cc_valid548 = g578.cc_valid;
    auto &st548 = g578.stats;
    if (ac4_metal_ccbindhot_local_nocopy(1))
        st548.ccbindhot_local_nocopy++;
    else st548.ccbindhot_local_miss++;
    if (cc_valid548) return;
    for (int i = 0; i < 31; i++) {
        cc_buf548[i] = nil; cc_buf_off548[i] = ~(NSUInteger)0;
        cc_tex548[i] = nil;
    }
    for (int i = 0; i < 16; i++) cc_samp548[i] = nil;
    g578.cc_pso = nil;
    g578.cc_lens_valid = g578.cc_bufinfo_valid = false;
    cc_valid548 = true;
}
bool cc_set_buf(id<MTLComputeCommandEncoder> enc,
                id<MTLBuffer> buf, NSUInteger off, NSUInteger idx,
                bool note_ring = false) {
    auto &g578 = G; /* phase578: refs once */
    if (ac4_metal_ccupdhot_local_nocopy(1)) g578.stats.ccupdhot_local_nocopy++; else g578.stats.ccupdhot_local_miss++;
    auto &st500 = g578.stats; /* phase500 */
    if (note_ring) note_ring_bind(buf); /* phase102 */
    cc_reset_if_needed();
    auto &cc_buf548 = g578.cc_buf; /* phase548 */
    auto &cc_buf_off548 = g578.cc_buf_off;
    if (cc_buf548[idx] == buf && cc_buf_off548[idx] == off) {
        st500.cs_bind_hits++; return false; }
    cc_buf548[idx] = buf; cc_buf_off548[idx] = off;
    if (idx == 15) g578.cc_lens_valid = false; /* setBytes slot */
    if (idx == 30) g578.cc_bufinfo_valid = false;
    st500.cs_bind_encodes++;
    [enc setBuffer:buf offset:off atIndex:idx];
    return true;
}
bool cc_set_tex(id<MTLComputeCommandEncoder> enc,
                id<MTLTexture> tex, NSUInteger idx) {
    auto &g579 = G; /* phase579: refs once */
    if (ac4_metal_tailbindhot_local_nocopy(1)) g579.stats.tailbindhot_local_nocopy++; else g579.stats.tailbindhot_local_miss++;
    auto &st500 = g579.stats; /* phase500 */
    cc_reset_if_needed();
    auto &cc_tex548 = g579.cc_tex; /* phase548 */
    if (cc_tex548[idx] == tex) {
        st500.cs_bind_hits++; return false; }
    cc_tex548[idx] = tex; st500.cs_bind_encodes++;
    [enc setTexture:tex atIndex:idx];
    return true;
}
bool cc_set_samp(id<MTLComputeCommandEncoder> enc,
                 id<MTLSamplerState> ss, NSUInteger idx) {
    auto &g579 = G; /* phase579: refs once */
    if (ac4_metal_tailbindhot_local_nocopy(1)) g579.stats.tailbindhot_local_nocopy++; else g579.stats.tailbindhot_local_miss++;
    auto &st500 = g579.stats; /* phase500 */
    cc_reset_if_needed();
    auto &cc_samp548 = g579.cc_samp; /* phase548 */
    if (cc_samp548[idx] == ss) {
        st500.cs_bind_hits++; return false; }
    cc_samp548[idx] = ss; st500.cs_bind_encodes++;
    [enc setSamplerState:ss atIndex:idx];
    return true;
}

/* Phase388 CS bind-plan helpers (see header). Derived
 * tex/buf read straight from the held Res/owner fields
 * (srv_tex_buf/cs_uav_tex_buf/cb_latest derivation, no
 * ResPtr copies, no hash finds); identity compare
 * catches Res->tex/buf mutation under the same Res. */
static id<MTLTexture> cs_plan_derived_tex(const Res *ur,
        const Res *uo) {
    if (!ur) return nil;
    return ur->kind == RK_VIEW
        ? (ur->tex ? ur->tex : (uo ? uo->tex : nil))
        : ur->tex;
}
static id<MTLBuffer> cs_plan_cb_derived_buf(
        const CbBind &b, NSUInteger *off_out) {
    const Res *r = b.res.get();
    if (r && r->ring_valid && r->ring_buf) {
        *off_out = r->ring_offset; return r->ring_buf; }
    *off_out = b.ring_valid ? b.ring_off : 0;
    if (b.ring_valid) return b.ring;
    /* buf_of(b.h) field form; view Res excluded by the
     * fill eligibility (recursion not field-derivable). */
    return (r && r->kind != RK_VIEW) ? r->buf : nil;
}
static bool cs_plan_res_slot_ok(Ac4MetalHandle h,
        Ac4MetalHandle res_h, const Res *ur,
        const Res *uo) {
    int vno = ur && ur->kind == RK_VIEW && ur->resource &&
        !uo;
    return ac4_metal_cs_plan_slot_ok(h, res_h,
        ur != nullptr, vno,
        uo && uo->kind == RK_VIEW) != 0;
}
static bool cs_plan_res_slot_same(Ac4MetalHandle h,
        Ac4MetalHandle res_h, const Res *ur,
        const Res *uo, Ac4MetalHandle snap_h,
        Ac4MetalHandle snap_res_h, const void *snap_res,
        const void *snap_owner, id<MTLTexture> snap_tex,
        id<MTLBuffer> snap_buf, uint32_t snap_stride,
        uint32_t snap_bytes, uint32_t snap_va,
        uint32_t snap_vdim, uint32_t snap_fmt,
        uint32_t snap_kind) {
    if (!cs_plan_res_slot_ok(h, res_h, ur, uo))
        return false;
    return snap_h == h && snap_res_h == res_h &&
        snap_res == (const void*)ur &&
        snap_owner == (const void*)uo &&
        snap_tex == (h ? cs_plan_derived_tex(ur, uo)
                       : nil) &&
        snap_buf == (uo ? uo->buf : nil) &&
        snap_stride == (uo ? uo->bdesc.stride : 0) &&
        snap_bytes == (uo ? uo->bdesc.byte_width : 0) &&
        snap_va == (ur ? ur->vdesc.a : 0) &&
        snap_vdim == (ur ? ur->vdesc.dimension : 0) &&
        snap_fmt == (ur ? ur->mtl_format : 0) &&
        snap_kind == (ur ? (uint32_t)ur->kind : 0);
}
static bool cs_plan_inputs_same(Ctx &c,
        const ResPtr &cs) {
    auto &g550 = G; /* phase550 HARDER hot local */
    if (ac4_metal_csplanhot_local_nocopy(1))
        g550.stats.csplanhot_local_nocopy++;
    else g550.stats.csplanhot_local_miss++;
    if (!g550.cs_plan_valid ||
        g550.cs_plan_ctx_uid != c.ctx_uid ||
        g550.cs_plan_cs != (const void*)cs.get() ||
        g550.cs_plan_ph_buf !=
            (const void*)(__bridge void*)g550.placeholder_buf ||
        g550.cs_plan_def_samp !=
            (const void*)(__bridge void*)g550.default_sampler)
        return false;
    for (int slot = 0; slot < 14; slot++) {
        const CbBind &b = c.cb[AC4_STAGE_CS][slot];
        const Res *r = b.res.get();
        if (b.h && !r) return false;
        NSUInteger off = 0;
        if (g550.cs_plan_cb_h[slot] != b.h ||
            g550.cs_plan_cb_res[slot] != (const void*)r ||
            g550.cs_plan_cb_ring[slot] != (r
                ? (const void*)(__bridge void*)r->ring_buf
                : nullptr) ||
            g550.cs_plan_cb_ring_off[slot] !=
                (r ? r->ring_offset : 0) ||
            g550.cs_plan_cb_ring_valid[slot] !=
                (r && r->ring_valid) ||
            g550.cs_plan_cb_bind_ring[slot] !=
                (const void*)(__bridge void*)b.ring ||
            g550.cs_plan_cb_bind_off[slot] != b.ring_off ||
            g550.cs_plan_cb_bind_valid[slot] != b.ring_valid ||
            g550.cs_plan_cb_buf[slot] !=
                cs_plan_cb_derived_buf(b, &off))
            return false;
    }
    for (int slot = 0; slot < 31; slot++)
        if (!cs_plan_res_slot_same(
                c.srv[AC4_STAGE_CS][slot],
                c.srv_res_h[AC4_STAGE_CS][slot],
                c.srv_res[AC4_STAGE_CS][slot].get(),
                c.srv_owner[AC4_STAGE_CS][slot].get(),
                g550.cs_plan_srv_h[slot],
                g550.cs_plan_srv_res_h[slot],
                g550.cs_plan_srv_res[slot],
                g550.cs_plan_srv_owner[slot],
                g550.cs_plan_srv_tex[slot],
                g550.cs_plan_srv_buf[slot],
                g550.cs_plan_srv_stride[slot],
                g550.cs_plan_srv_bytes[slot],
                g550.cs_plan_srv_va[slot],
                g550.cs_plan_srv_vdim[slot],
                g550.cs_plan_srv_fmt[slot],
                g550.cs_plan_srv_kind[slot]))
            return false;
    for (int slot = 0; slot < 15; slot++)
        if (!cs_plan_res_slot_same(c.cs_uav[slot],
                c.cs_uav_res_h[slot],
                c.cs_uav_res[slot].get(),
                c.cs_uav_owner[slot].get(),
                g550.cs_plan_uav_h[slot],
                g550.cs_plan_uav_res_h[slot],
                g550.cs_plan_uav_res[slot],
                g550.cs_plan_uav_owner[slot],
                g550.cs_plan_uav_tex[slot],
                g550.cs_plan_uav_buf[slot],
                g550.cs_plan_uav_stride[slot],
                g550.cs_plan_uav_bytes[slot],
                g550.cs_plan_uav_va[slot],
                g550.cs_plan_uav_vdim[slot],
                g550.cs_plan_uav_fmt[slot],
                g550.cs_plan_uav_kind[slot]))
            return false;
    for (int slot = 0; slot < 16; slot++) {
        const Res *sr =
            c.sampler_res[AC4_STAGE_CS][slot].get();
        if (c.sampler_res_h[AC4_STAGE_CS][slot] !=
                c.sampler[AC4_STAGE_CS][slot])
            return false;
        id<MTLSamplerState> ss = (sr && sr->sampler_state)
            ? sr->sampler_state : g550.default_sampler;
        if (g550.cs_plan_samp_h[slot] !=
                c.sampler[AC4_STAGE_CS][slot] ||
            g550.cs_plan_samp_res_h[slot] !=
                c.sampler_res_h[AC4_STAGE_CS][slot] ||
            g550.cs_plan_samp_res[slot] != (const void*)sr ||
            g550.cs_plan_samp_state[slot] != ss)
            return false;
    }
    return true;
}
/* Phase388 fill: only a complete-resolution dispatch
 * (see header); anything else leaves the plan invalid
 * and every dispatch re-resolves exact prior. */
static void cs_plan_fill(Ctx &c, const ResPtr &cs,
        uint32_t buf_bound, uint32_t tex_bound,
        uint32_t samp_bound, const uint64_t replay[8]) {
    auto &g550 = G; /* phase550 HARDER hot local */
    bool ok = true;
    for (int slot = 0; slot < 14 && ok; slot++) {
        const CbBind &b = c.cb[AC4_STAGE_CS][slot];
        const Res *r = b.res.get();
        ok = !b.h || (r && ((r->ring_valid &&
                r->ring_buf) || b.ring_valid ||
                r->kind != RK_VIEW));
    }
    for (int slot = 0; slot < 31 && ok; slot++)
        ok = cs_plan_res_slot_ok(
            c.srv[AC4_STAGE_CS][slot],
            c.srv_res_h[AC4_STAGE_CS][slot],
            c.srv_res[AC4_STAGE_CS][slot].get(),
            c.srv_owner[AC4_STAGE_CS][slot].get());
    for (int slot = 0; slot < 15 && ok; slot++)
        ok = cs_plan_res_slot_ok(c.cs_uav[slot],
            c.cs_uav_res_h[slot],
            c.cs_uav_res[slot].get(),
            c.cs_uav_owner[slot].get());
    for (int slot = 0; slot < 16 && ok; slot++)
        ok = c.sampler_res_h[AC4_STAGE_CS][slot] ==
            c.sampler[AC4_STAGE_CS][slot];
    if (!ok) { g550.cs_plan_valid = false; return; }
    g550.cs_plan_ctx_uid = c.ctx_uid;
    g550.cs_plan_cs = (const void*)cs.get();
    g550.cs_plan_ph_buf =
        (const void*)(__bridge void*)g550.placeholder_buf;
    g550.cs_plan_def_samp =
        (const void*)(__bridge void*)g550.default_sampler;
    for (int slot = 0; slot < 14; slot++) {
        const CbBind &b = c.cb[AC4_STAGE_CS][slot];
        const Res *r = b.res.get();
        NSUInteger off = 0;
        id<MTLBuffer> buf =
            cs_plan_cb_derived_buf(b, &off);
        g550.cs_plan_cb_h[slot] = b.h;
        g550.cs_plan_cb_res[slot] = (const void*)r;
        g550.cs_plan_cb_ring[slot] = r
            ? (const void*)(__bridge void*)r->ring_buf
            : nullptr;
        g550.cs_plan_cb_ring_off[slot] =
            r ? r->ring_offset : 0;
        g550.cs_plan_cb_ring_valid[slot] =
            r && r->ring_valid;
        g550.cs_plan_cb_bind_ring[slot] =
            (const void*)(__bridge void*)b.ring;
        g550.cs_plan_cb_bind_off[slot] = b.ring_off;
        g550.cs_plan_cb_bind_valid[slot] = b.ring_valid;
        g550.cs_plan_cb_buf[slot] = buf;
        /* note_ring_bind'ed iff the loop took the
         * real-bind branch (in bounds). */
        g550.cs_plan_cb_note[slot] = (b.h && buf &&
            off + 16 <= buf.length) ? buf : nil;
    }
    for (int slot = 0; slot < 31; slot++) {
        const Res *ur =
            c.srv_res[AC4_STAGE_CS][slot].get();
        const Res *uo =
            c.srv_owner[AC4_STAGE_CS][slot].get();
        g550.cs_plan_srv_h[slot] = c.srv[AC4_STAGE_CS][slot];
        g550.cs_plan_srv_res_h[slot] =
            c.srv_res_h[AC4_STAGE_CS][slot];
        g550.cs_plan_srv_res[slot] = (const void*)ur;
        g550.cs_plan_srv_owner[slot] = (const void*)uo;
        g550.cs_plan_srv_tex[slot] =
            g550.cs_plan_srv_h[slot]
                ? cs_plan_derived_tex(ur, uo) : nil;
        g550.cs_plan_srv_buf[slot] = uo ? uo->buf : nil;
        g550.cs_plan_srv_stride[slot] =
            uo ? uo->bdesc.stride : 0;
        g550.cs_plan_srv_bytes[slot] =
            uo ? uo->bdesc.byte_width : 0;
        g550.cs_plan_srv_va[slot] = ur ? ur->vdesc.a : 0;
        g550.cs_plan_srv_vdim[slot] =
            ur ? ur->vdesc.dimension : 0;
        g550.cs_plan_srv_fmt[slot] =
            ur ? ur->mtl_format : 0;
        g550.cs_plan_srv_kind[slot] =
            ur ? (uint32_t)ur->kind : 0;
    }
    for (int slot = 0; slot < 15; slot++) {
        const Res *ur = c.cs_uav_res[slot].get();
        const Res *uo = c.cs_uav_owner[slot].get();
        g550.cs_plan_uav_h[slot] = c.cs_uav[slot];
        g550.cs_plan_uav_res_h[slot] = c.cs_uav_res_h[slot];
        g550.cs_plan_uav_res[slot] = (const void*)ur;
        g550.cs_plan_uav_owner[slot] = (const void*)uo;
        g550.cs_plan_uav_tex[slot] =
            g550.cs_plan_uav_h[slot]
                ? cs_plan_derived_tex(ur, uo) : nil;
        g550.cs_plan_uav_buf[slot] = uo ? uo->buf : nil;
        g550.cs_plan_uav_stride[slot] =
            uo ? uo->bdesc.stride : 0;
        g550.cs_plan_uav_bytes[slot] =
            uo ? uo->bdesc.byte_width : 0;
        g550.cs_plan_uav_va[slot] = ur ? ur->vdesc.a : 0;
        g550.cs_plan_uav_vdim[slot] =
            ur ? ur->vdesc.dimension : 0;
        g550.cs_plan_uav_fmt[slot] =
            ur ? ur->mtl_format : 0;
        g550.cs_plan_uav_kind[slot] =
            ur ? (uint32_t)ur->kind : 0;
    }
    for (int slot = 0; slot < 16; slot++) {
        const Res *sr =
            c.sampler_res[AC4_STAGE_CS][slot].get();
        g550.cs_plan_samp_h[slot] =
            c.sampler[AC4_STAGE_CS][slot];
        g550.cs_plan_samp_res_h[slot] =
            c.sampler_res_h[AC4_STAGE_CS][slot];
        g550.cs_plan_samp_res[slot] = (const void*)sr;
        g550.cs_plan_samp_state[slot] =
            (sr && sr->sampler_state)
                ? sr->sampler_state : g550.default_sampler;
    }
    g550.cs_plan_bound[0] = buf_bound;
    g550.cs_plan_bound[1] = tex_bound;
    g550.cs_plan_bound[2] = samp_bound;
    memcpy(g550.cs_plan_replay, replay,
           sizeof g550.cs_plan_replay);
    g550.cs_plan_gen = g550.res_gen;
    g550.cs_gen_input_gen = c.cs_input_gen; /* phase418 */
    g550.cs_gen_ring_gen = g550.ring_gen;
    g550.cs_plan_valid = true;
}
void impl_dispatch(Ctx &c, uint32_t x, uint32_t y, uint32_t z) {
    auto &g551 = G; /* phase551 HARDER hot local */
    auto &skip_encode545 = g551.skip_encode; /* 1.23 CI fix */
    auto &clear_rtv545 = g551.clear_rtv;
    auto &clear_dsv545 = g551.clear_dsv;
    auto &clear_gen545 = g551.clear_gen;
    if (ac4_metal_dispatchhot2_local_nocopy(1))
        g551.stats.dispatchhot2_local_nocopy++;
    else g551.stats.dispatchhot2_local_miss++;
    auto &cstrp532 = g551.cstail_replay; /* phase532 */
    auto &cstph532 = g551.cstail_ph;
    auto &csprev532 = g551.cs_prev_uav_res;
    auto &rgen532 = g551.res_gen;
    auto &csrp532 = g551.cs_plan_replay;
    auto &cstm532 = g551.cstail_masks;
    auto &st483 = g551.stats; /*483*/
    auto &cenc541 = g551.cenc; /* phase541 */
    auto &defs541 = g551.default_sampler;
    auto &pht541 = g551.placeholder_tex;
    auto &phdt541 = g551.placeholder_depth_tex;
    auto &phcs541 = g551.placeholder_cmp_sampler;
    auto &pht3d541 = g551.placeholder_tex3d;
    auto &phb541 = g551.placeholder_buf;
    auto &phms541 = g551.placeholder_ms_tex;
    auto &phcube541 = g551.placeholder_cube_tex;
    auto &pharr541 = g551.placeholder_array_tex;
    if (ac4_metal_csphhot_local_nocopy((x|y|z) != 0))
        st483.csphhot_local_nocopy++;
    else st483.csphhot_local_miss++;
    if (ac4_metal_cstailhot_local_nocopy((x|y|z) != 0))
        st483.cstailhot_local_nocopy++;
    else st483.cstailhot_local_miss++;
    if (skip_encode545) { st483.skip_draws++; return; } /* 0.99 */
    /* phase424: CS shader Res no-copy (see header);
     * miss exact prior cached_res held in a local. */
    const ResPtr *cs_p; /* phase446 slot */
    if (ac4_metal_cs_shader_res_cached(
            c.shader_res_h[AC4_STAGE_CS],
            c.shader[AC4_STAGE_CS])) {
        st483.cs_res_nocopy++;
        st483.res_cache_hits++;
        cs_p = &c.shader_res[AC4_STAGE_CS];
    } else {
        st483.cs_res_nocopy_miss++;
        cs_p = &cached_res(c.shader_res[AC4_STAGE_CS],
            c.shader_res_h[AC4_STAGE_CS],
            c.shader[AC4_STAGE_CS]);
    }
    const ResPtr &cs = *cs_p;
    const Res *csr483 = cs.get(); /*483*/
    uint32_t csfnv483 = csr483 ? csr483->fnv : 0;
    int fxq483 = g551.cfg.effects_quality;
    if (ac4_metal_dispatch_local_nocopy(csr483 != nullptr))
        st483.dispatch_local_nocopy++;
    else st483.dispatch_local_miss++;
    /* Round17: zero-dimension Dispatch is a D3D11 no-op
     * (was max(1,x): one group ran with stale constants). */
    if (ac4_metal_dispatch_zero(x, y, z)) {
        st483.cs_zero_groups++; return; }
    /* Phase85 low-fx preset: volumetric fog CS pair skipped.
     * 0.82 proof: u0 never bound (fog_uav=0/390, om_clobber=0),
     * placeholder writes + GPU hang/tout every present, white
     * blocks from unwritten volume. fx>=1 keeps exact prior path. */
    /* Round17: skip ALL 8 volumetric-fog CS (census:
     * 6 injection + 2 integration, every one u0 tex3d
     * volume writer); phase85 listed only 721a1299/
     * 34051fcf, so 6 variants still dispatched at fx0
     * into the placeholder/real volume. */
    if (csr483 && fxq483 == 0 &&
        ac4_metal_cs_class(csfnv483) == 1) {
        st483.fog_skipped_fx++; return; }
    /* Phase92 low-fx preset: rain CS class skipped (all 19
     * RainDropSystemConstantscb/RainDrops/RainBlocking CS
     * variants in the 14194 census, not only the 4 seen).
     * 0.89 proof: scene collapse at first dispatch
     * presents4744, GPU hang seq4610 presents4746,
     * gpu_ms_avg ~8s, err5, black title-only frame;
     * 16d7116c x8/frame loops cb2.v[27].x/128 per thread
     * with atomics, 16e02f5c/e0b3729e/ec9cee57 loop on the
     * same rain constants -- a stale/huge loop count hangs
     * the whole frame CB for seconds (presentDrawable
     * discarded with it = black). fx>=1 keeps exact prior
     * path. rain_loop samples cb2.v[27].x before skipping
     * so the verdict proves/refutes the huge-loop cause;
     * rain_skip>0 with err_new=0/fps up = fix judged. */
    if (csr483 && fxq483 == 0 &&
        ac4_metal_cs_class(csfnv483) == 2) {
        {
            if (csfnv483 == 0x16d7116cu) {
                const CbBind &b2 = c.cb[AC4_STAGE_CS][2];
                NSUInteger off2 = 0;
                id<MTLBuffer> buf2 = b2.h ? cb_latest(b2, &off2) : nil;
                void *buf2_c461 = (buf2 &&
                    buf2.storageMode != MTLStorageModePrivate)
                    ? buf2.contents : nullptr;
                if (buf2_c461 && off2 + 27*16 + 4 <= buf2.length) {
                    int32_t v; memcpy(&v,
                        (const char *)buf2_c461 + off2 + 27*16, 4);
                    st483.last_rain_cb2_loop = v;
                }
            }
            st483.rain_skipped_fx++; return; }
    }
    if (!cs || !ensure_shader_fn(cs)) {
        st483.skipped_no_pipeline++;
        logf_throttled("dispatch skipped: no CS", c.shader[AC4_STAGE_CS]);
        return; }
    if (!clear_rtv545.empty() || !clear_dsv545.empty()) {
      /* phase393: identical scan inputs + clear/res
       * gens as a prior complete no-hit scan = still
       * no hit (see header); skip 128-slot scan. */
      bool cs_clr_same = g551.cs_clr_scan_valid &&
          g551.cs_clr_scan_ctx_uid == c.ctx_uid &&
          g551.cs_clr_scan_input_gen == c.cs_input_gen;
      if (ac4_metal_cs_clr_scan_hit(
              g551.cs_clr_scan_valid, cs_clr_same,
              g551.cs_clr_scan_clear_gen, clear_gen545,
              g551.cs_clr_scan_res_gen, rgen532)) {
          st483.cs_clr_scan_skip++;
          st483.clear_res_cache_hits +=
              g551.cs_clr_scan_replay;
      } else {
        st483.cs_clr_scan_miss++;
        Ac4MetalHandle hits[16]; int nh = 0;
        bool cs_clr_complete = true;
        uint64_t cs_clr_bound = 0;
        for (int i = 0; i < 64 && nh < 16; i++) {
            Ac4MetalHandle a = c.srv[AC4_STAGE_CS][i];
            Ac4MetalHandle b = c.cs_uav[i];
            /* phase371: cached key once/slot (was res_key
             * twice per hit), miss exact prior */
            if (a) {
                if (!ac4_metal_clr_slot_ok(a,
                        c.srv_res_h[AC4_STAGE_CS][i],
                        c.srv_res[AC4_STAGE_CS][i] !=
                            nullptr))
                    cs_clr_complete = false;
                else cs_clr_bound++;
                Ac4MetalHandle k = cached_res_key(
                    c.srv_res_h[AC4_STAGE_CS][i], a,
                    c.srv_res[AC4_STAGE_CS][i]);
                if (any_clear_for_res(k)) hits[nh++] = k; }
            if (b && nh < 16) {
                if (!ac4_metal_clr_slot_ok(b,
                        c.cs_uav_res_h[i],
                        c.cs_uav_res[i] != nullptr))
                    cs_clr_complete = false;
                else cs_clr_bound++;
                Ac4MetalHandle k =
                    cached_res_key(c.cs_uav_res_h[i], b,
                                   c.cs_uav_res[i]);
                if (any_clear_for_res(k)) hits[nh++] = k; }
        }
        if (nh) { flush_pending_clears_for(hits, nh);
                  g551.cs_clr_scan_valid = false; }
        else if (cs_clr_complete) {
            g551.cs_clr_scan_ctx_uid = c.ctx_uid;
            g551.cs_clr_scan_input_gen = c.cs_input_gen;
            g551.cs_clr_scan_clear_gen = clear_gen545;
            g551.cs_clr_scan_res_gen = rgen532;
            g551.cs_clr_scan_replay = cs_clr_bound;
            g551.cs_clr_scan_valid = true;
        } else g551.cs_clr_scan_valid = false;
      }
    }
    if (quarantined(0x8000000000000000ull | csfnv483)) {
        st483.quarantine_skips++; return; }
    id<MTLComputePipelineState> pso = compute_pipeline(csfnv483, csr483->fn);
    if (!pso) { st483.skipped_no_pipeline++; return; }
    if (!cenc541) maybe_commit_segment(); /* 0.97 */
    if (!cenc541) { if (g551.renc) st483.pass_break_dispatch++; /* round2 */
                   end_encoders(); id<MTLCommandBuffer> cb = ensure_cb();
                   if (!cb) return;
                   @try { cenc541 = [cb computeCommandEncoder]; }
                   @catch (NSException *e) {
                       discard_cb_after_exception("computeEncoder", e);
                       return; }
                   if (!cenc541) return; }
    id<MTLComputeCommandEncoder> enc = cenc541;
    @try {
    cc_reset_if_needed(); /* phase360 */
    auto &cc_pso548 = g551.cc_pso; /* phase548 */
    if (cc_pso548 != pso) { cc_pso548 = pso;
        [enc setComputePipelineState:pso];
        st483.cs_bind_encodes++; }
    else st483.cs_bind_hits++;
    /* Phase64: same unbound-slot guard as render (phase59); a CS
     * fetch from a nil binding is a GPU-fault/validation class.
     * Real binds below overwrite their slots. */
    /* Phase93: placeholders only at declared slots (was
     * 31+31+16 encoder calls per dispatch). */
    /* 0.97 desired-state: placeholders only where guest bind
     * missing/wrong-kind (below, after real binds); was
     * placeholder-first triple-bind every dispatch. */
    st483.cs_bind_calls++;
    /* Phase360: bound masks filled by the bind loops
     * themselves; the old placeholder scan re-resolved
     * every CB/SRV/UAV/sampler handle a second time per
     * dispatch (tex_of/buf_of/find_res x~90). Same bound
     * verdicts, one resolve. */
    uint32_t buf_bound = 0, tex_bound = 0, samp_bound = 0;
    /* Phase388 CS bind-plan skip (see header): identical
     * main-loop inputs as the last dispatch in this live
     * compute encoder = encoder already holds the exact
     * binds; skip the four loops, reuse bound masks,
     * replay repeat census + ring/tex-read side effects.
     * Placeholder/bufinfo/class/lens/hazard below still
     * run exact prior. Any change misses exact prior. */
    bool cs_plan_hit389 = false; /* phase389 tail gate */
    /* phase418: generation shortcut (see header);
     * mismatch runs the exact prior compare below. */
    bool cs_head_same418 = g551.cs_plan_valid &&
        g551.cs_plan_ctx_uid == c.ctx_uid &&
        g551.cs_plan_cs == (const void*)cs.get() &&
        g551.cs_plan_ph_buf ==
            (const void*)(__bridge void*)phb541 &&
        g551.cs_plan_def_samp ==
            (const void*)(__bridge void*)defs541;
    bool cs_gen_hit418 = ac4_metal_cs_gen_hit(
        g551.cs_plan_valid, cs_head_same418,
        g551.cs_gen_input_gen == c.cs_input_gen,
        g551.cs_gen_ring_gen, g551.ring_gen,
        g551.cs_plan_gen, rgen532);
    if (cs_gen_hit418) st483.cs_gen_skip++;
    else if (g551.cs_plan_valid) st483.cs_gen_miss++;
    if (ac4_metal_cs_plan_hit(g551.cs_plan_valid,
            cs_gen_hit418 || cs_plan_inputs_same(c, cs),
            g551.cs_plan_gen, rgen532)) {
        cs_plan_hit389 = true;
        st483.cs_plan_skip++;
        g551.cs_gen_input_gen = c.cs_input_gen; /* 418 */
        g551.cs_gen_ring_gen = g551.ring_gen;
        st483.res_cache_hits += csrp532[0];
        st483.cb_stale_resolves += csrp532[1];
        st483.srv_res_cache_hits += csrp532[2];
        st483.samp_res_cache_hits += csrp532[3];
        st483.cs_uav_cache_hits += csrp532[4];
        st483.cs_srv_buf_binds += csrp532[5];
        st483.cs_uav_tex_binds += csrp532[6];
        st483.cs_uav_buf_binds += csrp532[7];
        for (int slot = 0; slot < 14; slot++)
            if (g551.cs_plan_cb_note[slot])
                note_ring_bind(g551.cs_plan_cb_note[slot]);
        for (int slot = 0; slot < 31; slot++)
            if (g551.cs_plan_srv_tex[slot])
                note_tex_read(g551.cs_plan_srv_tex[slot]);
        for (int slot = 0; slot < 15; slot++)
            if (g551.cs_plan_uav_tex[slot])
                note_tex_read(g551.cs_plan_uav_tex[slot]);
        buf_bound = g551.cs_plan_bound[0];
        tex_bound = g551.cs_plan_bound[1];
        samp_bound = g551.cs_plan_bound[2];
    } else {
    st483.cs_plan_miss++;
    uint64_t cs388_s1 = st483.cb_stale_resolves,
             cs388_s6 = st483.cs_srv_buf_binds,
             cs388_s7 = st483.cs_uav_tex_binds,
             cs388_s8 = st483.cs_uav_buf_binds;
    uint64_t fill455[4] = {}; /* phase455 counts */
    for (int slot = 0; slot < 14; slot++) {
        const CbBind &b = c.cb[AC4_STAGE_CS][slot];
        if (b.h && b.res) fill455[0]++;
        if (!b.h) continue;
        NSUInteger off = 0;
        id<MTLBuffer> buf = cb_latest(b, &off); /* phase71: latest */
        if (buf && off + 16 <= buf.length) {
            buf_bound |= (1u << slot);
            cc_set_buf(enc, buf, off, (NSUInteger)slot,
                       true); /* phase102 ring note */ }
    }
    for (int slot = 0; slot < 31; slot++) {
        if (!c.srv[AC4_STAGE_CS][slot]) continue;
        fill455[1]++;
        id<MTLTexture> t; id<MTLBuffer> b; NSUInteger boff;
        srv_tex_buf(c, AC4_STAGE_CS, slot, 16+slot<31,
                    t, b, boff); /* phase366 */
        if (t) { note_tex_read(t);
            tex_bound |= (1u << slot);
            cc_set_tex(enc, t, (NSUInteger)slot); }
        else if (b) { st483.cs_srv_buf_binds++; buf_bound |= (1u << (16 + slot)); cc_set_buf(enc, b, boff, (NSUInteger)(16 + slot)); }
    }
    for (int slot = 0; slot < 16; slot++) {
        if (c.sampler[AC4_STAGE_CS][slot]) fill455[2]++;
        const ResPtr &s = sampler_res_of(c, AC4_STAGE_CS, slot); /* 365/412 */
        id<MTLSamplerState> ss = (s && s->sampler_state) ? s->sampler_state : defs541;
        if (ss) { samp_bound |= (1u << slot);
            cc_set_samp(enc, ss, (NSUInteger)slot); }
    }
    for (int slot = 0; slot < 15; slot++) { /* phase368 */
        if (!c.cs_uav[slot]) continue;
        fill455[3]++;
        id<MTLTexture> t; id<MTLBuffer> b; NSUInteger boff;
        cs_uav_tex_buf(c, slot, 24 + slot < 31, t, b, boff);
        if (t) { note_tex_read(t);
            st483.cs_uav_tex_binds++; tex_bound |= (1u << (16 + slot));
            cc_set_tex(enc, t, (NSUInteger)(16 + slot)); }
        else if (b)
            if (24+slot<31) { st483.cs_uav_buf_binds++; buf_bound |= (1u << (24 + slot)); cc_set_buf(enc, b, boff, (NSUInteger)(24 + slot)); }
    }
    { /* phase388 fill: repeat census (cache hits a
       * repeat would produce + logical bind deltas) */
      uint64_t replay388[8] = {};
      if (ac4_metal_cs_fill_nocopy(1))
          st483.cs_fill_nocopy++;
      replay388[0] = fill455[0]; /* phase455 */
      replay388[1] = st483.cb_stale_resolves - cs388_s1;
      replay388[2] = fill455[1];
      replay388[3] = fill455[2];
      replay388[4] = fill455[3];
      replay388[5] = st483.cs_srv_buf_binds - cs388_s6;
      replay388[6] = st483.cs_uav_tex_binds - cs388_s7;
      replay388[7] = st483.cs_uav_buf_binds - cs388_s8;
      cs_plan_fill(c, cs, buf_bound, tex_bound,
                   samp_bound, replay388);
    }
    } /* phase388 !cs_plan_hit */
    /* Phase389 CS tail-plan skip (see header): on a
     * cs-plan hit with an exact tail snapshot the live
     * encoder already holds the placeholder/bufinfo/
     * class/lens state; skip the tail blocks below and
     * replay the repeat census. Any change misses to
     * the exact prior tail (fill at its end). */
    { bool tail_same389 = g551.cstail_valid &&
          g551.cstail_cs == (const void*)cs.get() &&
          cstm532[0] == csr483->slot_buf_mask &&
          cstm532[1] == csr483->slot_tex_mask &&
          cstm532[2] == csr483->slot_samp_mask &&
          g551.cstail_parsed == csr483->slots_parsed &&
          g551.cstail_bufinfo == csr483->bufinfo_count &&
          g551.cstail_bufinfo_slot == csr483->bufinfo_slot &&
          g551.cstail_lens == csr483->buf_lens &&
          g551.cstail_placeholder == csr483->placeholder &&
          csr483->class_mask_valid &&
          !memcmp(g551.cstail_class_masks, csr483->class_slot_mask,
                  sizeof g551.cstail_class_masks) &&
          cstph532[0] ==
              (const void*)(__bridge void*)pht541 &&
          cstph532[1] == (const void*)(__bridge void*)
              phdt541 &&
          cstph532[2] == (const void*)(__bridge void*)
              phcs541 &&
          cstph532[3] == (const void*)(__bridge void*)
              pht3d541 &&
          cstph532[4] == (const void*)(__bridge void*)
              phms541 &&
          cstph532[5] == (const void*)(__bridge void*)
              phcube541 &&
          cstph532[6] == (const void*)(__bridge void*)
              pharr541 &&
          g551.cstail_bound[0] == buf_bound &&
          g551.cstail_bound[1] == tex_bound &&
          g551.cstail_bound[2] == samp_bound;
      if (tail_same389) for (int i389 = 0; i389 < 15; i389++) {
          const Res *sr389 = c.srv_res[AC4_STAGE_CS][i389].get();
          const Res *ur389 = c.cs_uav_res[i389].get();
          if (g551.cstail_srv_vb[i389] !=
                  (sr389 ? sr389->vdesc.b : 0) ||
              g551.cstail_uav_vb[i389] !=
                  (ur389 ? ur389->vdesc.b : 0)) {
              tail_same389 = false; break; } }
      if (tail_same389) for (int i389 = 0; i389 < 16; i389++) {
          const Res *sr389 =
              c.sampler_res[AC4_STAGE_CS][i389].get();
          if (g551.cstail_samp_cmp[i389] !=
                  (sr389 && sr389->sampler_comparison)) {
              tail_same389 = false; break; } }
      if (ac4_metal_cstail_plan_hit(g551.cstail_valid,
              cs_plan_hit389, tail_same389,
              g551.cstail_gen, rgen532)) {
          st483.cstail_plan_skip++;
          st483.cs_bind_hits += cstrp532[0];
          st483.cs_bind_encodes += cstrp532[1];
          st483.cs_ph_binds += cstrp532[2];
          st483.cs_bind_calls += cstrp532[3];
          st483.cs_bufinfo_real += cstrp532[4];
          st483.ph_depth += cstrp532[5];
          st483.ph_cmp += cstrp532[6];
          st483.ph_tex3d += cstrp532[7];
          st483.ph_ms += cstrp532[8];
          st483.ph_cube += cstrp532[9];
          st483.ph_array += cstrp532[10];
          st483.wrong_class_binds += cstrp532[11];
          st483.uav_missing_dispatch += cstrp532[12];
          st483.srv_res_cache_hits += cstrp532[13];
          st483.srv_res_cache_miss += cstrp532[14];
          st483.samp_res_cache_hits += cstrp532[15];
          st483.samp_res_cache_miss += cstrp532[16];
          st483.cs_uav_cache_hits += cstrp532[17];
          st483.cs_uav_cache_miss += cstrp532[18];
          st483.class_mask_cache_hits += cstrp532[19];
          st483.class_mask_cache_miss += cstrp532[20];
          st483.cs_lens_view_clamp += cstrp532[21];
      } else {
      st483.cstail_plan_miss++;
      uint64_t tail_s389[22] = {
          st483.cs_bind_hits, st483.cs_bind_encodes,
          st483.cs_ph_binds, st483.cs_bind_calls,
          st483.cs_bufinfo_real, st483.ph_depth,
          st483.ph_cmp, st483.ph_tex3d, st483.ph_ms,
          st483.ph_cube, st483.ph_array,
          st483.wrong_class_binds,
          st483.uav_missing_dispatch,
          st483.srv_res_cache_hits,
          st483.srv_res_cache_miss,
          st483.samp_res_cache_hits,
          st483.samp_res_cache_miss,
          st483.cs_uav_cache_hits,
          st483.cs_uav_cache_miss,
          st483.class_mask_cache_hits,
          st483.class_mask_cache_miss,
          st483.cs_lens_view_clamp };
      uint32_t tail_bound389[3] = { buf_bound, tex_bound,
                                    samp_bound };
    /* 0.97 missing-only placeholders, identical final state.
     * Phase360: cs_ph_binds counts actual encodes only
     * (1.00 ph_srv lesson); cache hits are cs_bind_hits. */
    {
        if (csr483->bufinfo_count) buf_bound |= (1u << 30);
        if (csr483->buf_lens) buf_bound |= (1u << 15);
        const uint32_t *cmask = ensure_class_masks(cs);
        auto class_owned = [&](int slot)->bool{ /* phase376 */
            return ac4_metal_class_mask_has(cmask[0], slot) ||
                   ac4_metal_class_mask_has(cmask[2], slot) ||
                   ac4_metal_class_mask_has(cmask[3], slot) ||
                   ac4_metal_class_mask_has(cmask[4], slot) ||
                   ac4_metal_class_mask_has(cmask[5], slot); };
        if (phb541) {
            uint32_t m = ac4_metal_cs_placeholder_mask(
                csr483->slot_buf_mask, buf_bound, csr483->slots_parsed,
                0x7fffffffu);
            while (m) { int i = __builtin_ctz(m); m &= m - 1;
                if (cc_set_buf(enc, phb541, 0,
                               (NSUInteger)i)) {
                    st483.cs_ph_binds++;
                    st483.cs_bind_calls++; } } }
        if (pht541) {
            uint32_t m = ac4_metal_cs_placeholder_mask(
                csr483->slot_tex_mask, tex_bound, csr483->slots_parsed,
                0x7fffffffu);
            while (m) { int i = __builtin_ctz(m); m &= m - 1;
                if (class_owned(i)) continue;
                if (cc_set_tex(enc, pht541,
                               (NSUInteger)i)) {
                    st483.cs_ph_binds++;
                    st483.cs_bind_calls++; } } }
        if (defs541) {
            uint32_t m = ac4_metal_cs_placeholder_mask(
                csr483->slot_samp_mask, samp_bound,
                csr483->slots_parsed, 0xffffu);
            while (m) { int i = __builtin_ctz(m); m &= m - 1;
                if (ac4_metal_class_mask_has(cmask[1], i)) continue;
                if (cc_set_samp(enc, defs541,
                                (NSUInteger)i)) {
                    st483.cs_ph_binds++;
                    st483.cs_bind_calls++; } } }
    }
    /* Phase64: bufinfo count uniform at buffer(30) (was illegal
     * 31); bind placeholder (zero count) only for shaders that
     * declare it, after real binds so UAV6/SRV14 users keep 30. */
    if (csr483->bufinfo_count) {
        /* Round17: real element count (was zero placeholder:
         * count-bounded loops ran zero times). View
         * NumElements, else clamped view bytes / stride. */
        uint32_t cnt = 0;
        Ac4MetalHandle uh = (csr483->bufinfo_slot >= 0 &&
            csr483->bufinfo_slot < 64) ? c.cs_uav[csr483->bufinfo_slot] : 0;
        if (uh) { /* phase368 cached Res+owner */
            Res *r, *o; /* phase422 */
            if (cs_uav_res_of(c, csr483->bufinfo_slot, r, o) &&
                o && o->buf) {
                uint32_t num = 0, stride = 0;
                if (r && r->kind == RK_VIEW &&
                    r->vdesc.dimension == 1) {
                    num = r->vdesc.b;
                    stride = o->bdesc.stride ? o->bdesc.stride
                        : bpp_for_mtl(r->mtl_format);
                }
                cnt = ac4_metal_bufinfo_count(num,
                    view_len_from_res(r, o, o->buf), stride);
            } else { BufLen447 bl447 = /* phase447 */
                    buf_len_raw447(uh);
                if (bl447.b)
                    cnt = ac4_metal_bufinfo_count(
                        bl447.num, bl447.len,
                        bl447.stride);
            }
        }
        cc_reset_if_needed(); /* phase360 value cache */
        auto &cc_bufinfo548 = g551.cc_bufinfo; /* phase548 */
        auto &cc_bufinfo_valid548 = g551.cc_bufinfo_valid;
        auto &cc_buf548 = g551.cc_buf;
        auto &cc_buf_off548 = g551.cc_buf_off;
        if (!cc_bufinfo_valid548 || cc_bufinfo548 != cnt) {
            cc_bufinfo548 = cnt; cc_bufinfo_valid548 = true;
            cc_buf548[30] = nil; /* setBytes owns slot 30 */
            cc_buf_off548[30] = ~(NSUInteger)0;
            [enc setBytes:&cnt length:sizeof(cnt) atIndex:30];
            st483.cs_bind_encodes++;
        } else st483.cs_bind_hits++;
        st483.cs_bufinfo_real++;
    }
    /* Phase 76: compute path never got the phase63 class-correct
     * placeholders. 0.74 first dispatches: ec9cee57 declares
     * depth2d t15 + comparison sampler s15, fog 721a1299/34051fcf
     * declare texture3d u0 with NO UAV bound in the dispatch log,
     * so those slots held the 2D BGRA placeholder / default
     * sampler -- the same validation/GPU-fault class phase63 fixed
     * for render, in the exact cb stream that page-faulted x17.
     * Bind class-correct placeholders when the guest binding is
     * missing or the wrong class; right-class guest binds (real
     * depth tex, comparison sampler, 3D UAV/SRV) are untouched. */
    if (!csr483->placeholder) {
        for (int slot : cs->depth_tex_slots) {
            id<MTLTexture> t = srv_tex_of(c, AC4_STAGE_CS, slot) /* phase366 */;
            uint32_t t_fmt453 = t ? (uint32_t)t.pixelFormat : 0;
            if (ac4_metal_cls_prop_local_nocopy(t != nil))
                st483.cls_prop_local_nocopy++;
            else st483.cls_prop_local_miss++;
            if (t && is_depth_fmt(t_fmt453)) continue;
            if (!phdt541) continue;
            st483.ph_depth++; if (t) st483.wrong_class_binds++;
            logf_throttled("cs depth slot placeholder bound", slot,
                           t_fmt453);
            cc_set_tex(enc, phdt541, (NSUInteger)slot);
        }
        for (int slot : cs->cmp_sampler_slots) {
            const ResPtr &sr = sampler_res_of(c, AC4_STAGE_CS, slot); /* 365/412 */
            if (sr && sr->sampler_state && sr->sampler_comparison) continue;
            if (!phcs541) continue;
            st483.ph_cmp++;
            logf_throttled("cs comparison sampler placeholder bound", slot,
                           sr ? 1 : 0);
            cc_set_samp(enc, phcs541, (NSUInteger)slot);
        }
        for (int slot : cs->tex3d_tex_slots) {
            id<MTLTexture> t = nil;
            if (slot >= 16) t = cs_uav_tex_of(c, slot - 16); /* phase368 */
            else t = srv_tex_of(c, AC4_STAGE_CS, slot) /* phase366 */;
            MTLTextureType t_ty453 = t ? t.textureType
                : MTLTextureType2D;
            if (ac4_metal_cls_prop_local_nocopy(t != nil))
                st483.cls_prop_local_nocopy++;
            else st483.cls_prop_local_miss++;
            if (t && t_ty453 == MTLTextureType3D) continue;
            if (!pht3d541) continue;
            count_class_bind(3, t != nil);
            if (slot >= 16 && !c.cs_uav[slot - 16])
                st483.uav_missing_dispatch++;
            logf_throttled("cs tex3d slot placeholder bound", slot,
                           t ? (uint32_t)t_ty453 : 0);
            cc_set_tex(enc, pht3d541, (NSUInteger)slot);
        }
        /* Phase77: ms/cube/array compute classes + lens bind. */
        const std::vector<int> *cls_slots[3] = {
            &cs->ms_tex_slots, &cs->cube_tex_slots, &cs->array_tex_slots};
        for (int cls = 0; cls < 3; cls++) {
            id<MTLTexture> ph = class_placeholder(cls);
            if (!ph) continue;
            for (int slot : *cls_slots[cls]) {
                id<MTLTexture> t = nil;
                if (slot >= 16) t = cs_uav_tex_of(c, slot - 16); /* phase368 */
                else t = srv_tex_of(c, AC4_STAGE_CS, slot) /* phase366 */;
                if (tex_class_ok(t, cls)) continue;
                count_class_bind(cls, t != nil);
                if (slot >= 16 && !c.cs_uav[slot - 16])
                    st483.uav_missing_dispatch++;
                logf_throttled("cs class slot placeholder bound", slot,
                               (uint32_t)cls);
                cc_set_tex(enc, ph, (NSUInteger)slot);
            }
        }
    }
    if (csr483->buf_lens) {
        uint32_t lens[31];
        fill_buf_lens(c, AC4_STAGE_CS, true, lens,
                      csr483->slots_parsed ? csr483->slot_buf_mask
                                       : 0xffffffffu);
        cc_reset_if_needed(); /* phase360 value cache */
        auto &cc_lens548 = g551.cc_lens; /* phase548 */
        auto &cc_lens_valid548 = g551.cc_lens_valid;
        auto &cc_buf548 = g551.cc_buf;
        auto &cc_buf_off548 = g551.cc_buf_off;
        if (cc_lens_valid548 &&
            !memcmp(cc_lens548, lens, sizeof lens)) {
            st483.cs_bind_hits++;
        } else {
            memcpy(cc_lens548, lens, sizeof lens);
            cc_lens_valid548 = true;
            cc_buf548[15] = nil; /* setBytes owns slot 15 */
            cc_buf_off548[15] = ~(NSUInteger)0;
            [enc setBytes:lens length:sizeof(lens) atIndex:15];
            st483.cs_bind_encodes++;
        }
    }
      /* phase389 fill: only a cs-plan-hit dispatch whose
       * tail was pure desired-state hits, all class/
       * bufinfo slots cs-plan-covered, bufinfo/lens
       * resolved via cached owner+buf (see header). */
      { uint64_t tail_d389[22] = {
            st483.cs_bind_hits, st483.cs_bind_encodes,
            st483.cs_ph_binds, st483.cs_bind_calls,
            st483.cs_bufinfo_real, st483.ph_depth,
            st483.ph_cmp, st483.ph_tex3d, st483.ph_ms,
            st483.ph_cube, st483.ph_array,
            st483.wrong_class_binds,
            st483.uav_missing_dispatch,
            st483.srv_res_cache_hits,
            st483.srv_res_cache_miss,
            st483.samp_res_cache_hits,
            st483.samp_res_cache_miss,
            st483.cs_uav_cache_hits,
            st483.cs_uav_cache_miss,
            st483.class_mask_cache_hits,
            st483.class_mask_cache_miss,
            st483.cs_lens_view_clamp };
        for (int i389 = 0; i389 < 22; i389++)
            tail_d389[i389] -= tail_s389[i389];
        bool ok389 = cs_plan_hit389 && csr483->class_mask_valid &&
            !tail_d389[1] && !tail_d389[2] && !tail_d389[3] &&
            !tail_d389[14] && !tail_d389[16] &&
            !tail_d389[18] && !tail_d389[20];
        const std::vector<int> *vecs389[4] = {
            &cs->depth_tex_slots, &cs->tex3d_tex_slots,
            &cs->ms_tex_slots, &cs->cube_tex_slots };
        /* array slots checked with the same limit below */
        for (int v389 = 0; v389 < 4 && ok389; v389++)
            for (int slot389 : *vecs389[v389])
                if (!ac4_metal_cstail_covered(slot389, 31))
                    ok389 = false;
        if (ok389) for (int slot389 : cs->array_tex_slots)
            if (!ac4_metal_cstail_covered(slot389, 31))
                ok389 = false;
        if (ok389) for (int slot389 : cs->cmp_sampler_slots)
            if (!ac4_metal_cstail_covered(slot389, 16))
                ok389 = false;
        if (ok389 && csr483->bufinfo_count) {
            if (!ac4_metal_cstail_covered(
                    csr483->bufinfo_slot, 15))
                ok389 = false;
            else if (c.cs_uav[csr483->bufinfo_slot] &&
                     !(c.cs_uav_owner[csr483->bufinfo_slot] &&
                       c.cs_uav_owner[csr483->bufinfo_slot]->buf))
                ok389 = false; }
        if (ok389 && csr483->buf_lens) {
            uint32_t mask389 = csr483->slots_parsed
                ? csr483->slot_buf_mask : 0xffffffffu;
            for (int i389 = 0; i389 < 15 && ok389; i389++) {
                if (c.srv[AC4_STAGE_CS][i389] &&
                    (mask389 & (1u << (16 + i389))) &&
                    !(c.srv_owner[AC4_STAGE_CS][i389] &&
                      c.srv_owner[AC4_STAGE_CS][i389]->buf))
                    ok389 = false;
                if (i389 < 7 && c.cs_uav[i389] &&
                    (mask389 & (1u << (24 + i389))) &&
                    !(c.cs_uav_owner[i389] &&
                      c.cs_uav_owner[i389]->buf))
                    ok389 = false; } }
        if (ok389) {
            g551.cstail_cs = (const void*)cs.get();
            cstm532[0] = csr483->slot_buf_mask;
            cstm532[1] = csr483->slot_tex_mask;
            cstm532[2] = csr483->slot_samp_mask;
            g551.cstail_parsed = csr483->slots_parsed;
            g551.cstail_bufinfo = csr483->bufinfo_count;
            g551.cstail_bufinfo_slot = csr483->bufinfo_slot;
            g551.cstail_lens = csr483->buf_lens;
            g551.cstail_placeholder = csr483->placeholder;
            memcpy(g551.cstail_class_masks, csr483->class_slot_mask,
                   sizeof g551.cstail_class_masks);
            cstph532[0] =
                (const void*)(__bridge void*)pht541;
            cstph532[1] = (const void*)(__bridge void*)
                phdt541;
            cstph532[2] = (const void*)(__bridge void*)
                phcs541;
            cstph532[3] = (const void*)(__bridge void*)
                pht3d541;
            cstph532[4] = (const void*)(__bridge void*)
                phms541;
            cstph532[5] = (const void*)(__bridge void*)
                phcube541;
            cstph532[6] = (const void*)(__bridge void*)
                pharr541;
            for (int i389 = 0; i389 < 3; i389++)
                g551.cstail_bound[i389] = tail_bound389[i389];
            for (int i389 = 0; i389 < 15; i389++) {
                const Res *sr389 =
                    c.srv_res[AC4_STAGE_CS][i389].get();
                const Res *ur389 = c.cs_uav_res[i389].get();
                g551.cstail_srv_vb[i389] =
                    sr389 ? sr389->vdesc.b : 0;
                g551.cstail_uav_vb[i389] =
                    ur389 ? ur389->vdesc.b : 0; }
            for (int i389 = 0; i389 < 16; i389++) {
                const Res *sr389 =
                    c.sampler_res[AC4_STAGE_CS][i389].get();
                g551.cstail_samp_cmp[i389] =
                    sr389 && sr389->sampler_comparison; }
            for (int i389 = 0; i389 < 22; i389++)
                cstrp532[i389] = tail_d389[i389];
            g551.cstail_gen = rgen532;
            g551.cstail_valid = true;
        } else g551.cstail_valid = false;
      }
      } /* phase389 !cstail_hit */
    } /* phase389 tail plan */
    note_op(2, cs->fnv, 0);
    g551.last_op_kind.store(2); g551.last_op_a.store(cs->fnv);
    g551.last_op_b.store(0); g551.last_op_presents.store(st483.presents);
    if (!st483.dispatches)
        { AC4Marker("[ac4-metal] stage first dispatch cs=%08x presents=%llu\n", cs->fnv, (unsigned long long)st483.presents); }
    /* Phase 74: D3D11 dispatch group limit is 65535/dim; a
     * garbage count would fault/timeout the GPU queue. */
    if (x > 65535 || y > 65535 || z > 65535) {
        logf_throttled("dispatch groups clamped", x, y);
        st483.cs_groups_clamped++; }
    x = std::min(x, 65535u); y = std::min(y, 65535u);
    z = std::min(z, 65535u);
    MTLSize groups = MTLSizeMake(x, y, z); /* round17 zero handled above */
    /* Phase84 discriminator: fog CS u0 real vs placeholder and
     * cb2.v[17].w loop count (721a1299 breaks at r1.w>=that,
     * indexes cb2.v[i+22]/[i+38] of 55). Sampled from the exact
     * shared buffer+offset bound above; private/nil = -999999. */
    bool fog_cs = cs->fnv == 0x721a1299u || cs->fnv == 0x34051fcfu;
    if (fog_cs) {
        id<MTLTexture> fu = cs_uav_tex_of(c, 0); /* phase368 */
        if (fu && fu.textureType == MTLTextureType3D)
            st483.fog_dispatch_uav_ok++;
        else st483.fog_dispatch_uav_missing++;
        int64_t loopv = -999999;
        const CbBind &b2 = c.cb[AC4_STAGE_CS][2];
        NSUInteger off2 = 0; id<MTLBuffer> buf2 = b2.h ? cb_latest(b2, &off2) : nil;
        void *buf2_c461 = (buf2 &&
            buf2.storageMode != MTLStorageModePrivate)
            ? buf2.contents : nullptr;
        NSUInteger buf2_len461 = buf2 ? buf2.length : 0;
        if (buf2_c461 && off2 + 17*16 + 16 <= buf2_len461) {
            int32_t v; memcpy(&v, (const char *)buf2_c461 + off2 + 17*16 + 12, 4);
            loopv = v;
        }
        st483.last_fog_cb2_loop = loopv;
        static unsigned fog_logs = 0;
        if (++fog_logs <= 4 || fog_logs % 120 == 0)
            fprintf(stderr, "[ac4-metal] fog cs=%08x u0=%s cb2h=%x "
                    "cb2off=%lu cb2len=%lu loop=%lld presents=%llu\n",
                    cs->fnv, fu ? "tex3d" : (c.cs_uav[0] ? "wrong" : "missing"),
                    b2.h, (unsigned long)off2,
                    (unsigned long)buf2_len461,
                    (long long)loopv,
                    (unsigned long long)st483.presents);
    }
    { static unsigned disp_logs = 0;
      if (++disp_logs <= 16) {
          fprintf(stderr, "[ac4-metal] dispatch #%u cs=%08x "
                  "groups=%u,%u,%u tg=%u,%u,%u presents=%llu uav:",
                  disp_logs, cs->fnv, x, y, z, cs->tg[0], cs->tg[1],
                  cs->tg[2], (unsigned long long)st483.presents);
          for (int slot = 0; slot < 16; slot++) {
              Ac4MetalHandle uh = c.cs_uav[slot]; if (!uh) continue;
              TbRaw447 tb447 = /* phase447 */
                  tex_buf_raw447(uh, 0, true);
              id<MTLTexture> t = tb447.t;
              id<MTLBuffer> b = tb447.b;
              fprintf(stderr, " u%d=%s", slot, t ? "tex" : "buf");
              if (t) fprintf(stderr, "%lux%lux%lu ty%lu", (unsigned long)t.width,
                             (unsigned long)t.height, (unsigned long)t.depth,
                             (unsigned long)t.textureType);
              else if (b) fprintf(stderr, "%luB@%lu",
                                  (unsigned long)guest_buf_len(uh, b),
                                  (unsigned long)buf_view_offset(uh, b));
          }
          fprintf(stderr, " srv:");
          for (int slot = 0; slot < 16; slot++) {
              Ac4MetalHandle sh = c.srv[AC4_STAGE_CS][slot];
              if (!sh) continue;
              TbRaw447 tb447 = /* phase447 */
                  tex_buf_raw447(sh, 0, true);
              id<MTLTexture> t = tb447.t;
              id<MTLBuffer> b = tb447.b;
              if (t) fprintf(stderr, " t%d=tex%lux%lux%lu ty%lu", slot,
                             (unsigned long)t.width,
                             (unsigned long)t.height, (unsigned long)t.depth,
                             (unsigned long)t.textureType);
              else if (b) fprintf(stderr, " t%d=buf%luB@%lu", slot,
                                  (unsigned long)guest_buf_len(sh, b),
                                  (unsigned long)buf_view_offset(sh, b));
          }
          fprintf(stderr, "\n");
      } }
    uint32_t tx=std::max(1u,cs->tg[0]),ty=std::max(1u,cs->tg[1]),tz=std::max(1u,cs->tg[2]);
    NSUInteger maxtg = pso.maxTotalThreadsPerThreadgroup ? pso.maxTotalThreadsPerThreadgroup : 1024;
    while ((uint64_t)tx*ty*tz > maxtg) { if (tz>1) tz--; else if (ty>1) ty--; else if (tx>1) tx--; else break; }
    if (tx != cs->tg[0] || ty != cs->tg[1] || tz != cs->tg[2])
        st483.cs_tg_shrunk++; /* round17 exposure: coverage/TGSM shape changed */
    MTLSize tg = MTLSizeMake(tx,ty,tz);
    /* Round17 UAV hazard barrier: D3D11 dispatches are
     * sequential, Metal dispatches in one compute encoder
     * are not ordered for dependent UAV->SRV/UAV access
     * without memoryBarrierWithScope. Barrier only on a
     * proven resource overlap with the previous dispatch
     * in this encoder (fog integrate, rain cluster,
     * blur/depth chains); independent dispatches pay 0.
     * Encoder boundaries already order CS->render. */
    {
        /* phase401: identical ctx/CS inputs + res_gen +
         * exact prev-UAV set = identical verdict and
         * next prev set (see header); skip derivation
         * and overlap scan, replay census. Single
         * barrier encode site below, hit or miss. */
        bool hz_same = g551.hz_valid &&
            g551.hz_ctx_uid == c.ctx_uid &&
            g551.hz_input_gen == c.cs_input_gen &&
            g551.hz_nprev == csprev532.size();
        for (uint32_t i = 0; hz_same && i < g551.hz_nprev; i++)
            if (g551.hz_prev[i] != csprev532[i])
                hz_same = false;
        int hz_verdict_new = 0;
        uint32_t hz_next_new[16] = {};
        uint32_t hz_nnext_new = 0;
        bool hz_fill = false;
        uint32_t hz_prev_snap[16] = {};
        uint32_t hz_nprev_snap = 0;
        uint64_t hz_replay_new = 0;
        if (ac4_metal_hz_plan_hit(g551.hz_valid, hz_same,
                g551.hz_res_gen, rgen532)) {
            st483.hz_plan_skip++;
            st483.clear_res_cache_hits += g551.hz_replay;
            hz_verdict_new = g551.hz_verdict;
            hz_nnext_new = g551.hz_nnext;
            for (uint32_t i = 0; i < hz_nnext_new; i++)
                hz_next_new[i] = g551.hz_next[i];
        } else {
            st483.hz_plan_miss++;
            uint64_t hz_hits0 =
                st483.clear_res_cache_hits;
            bool hz_complete = true;
            hz_nprev_snap =
                (uint32_t)csprev532.size();
            for (uint32_t i = 0;
                 i < hz_nprev_snap && i < 16; i++)
                hz_prev_snap[i] = csprev532[i];
            if (hz_nprev_snap > 16) hz_complete = false;
            uint32_t cur[80]; unsigned ncur = 0;
            for (int i = 0; i < 64 && ncur < 80; i++) {
                if (c.srv[AC4_STAGE_CS][i]) { /* phase371 */
                    if (!ac4_metal_clr_slot_ok(
                            c.srv[AC4_STAGE_CS][i],
                            c.srv_res_h[AC4_STAGE_CS][i],
                            c.srv_res[AC4_STAGE_CS][i] !=
                                nullptr))
                        hz_complete = false;
                    cur[ncur++] = cached_res_key(
                        c.srv_res_h[AC4_STAGE_CS][i],
                        c.srv[AC4_STAGE_CS][i],
                        c.srv_res[AC4_STAGE_CS][i]); }
                if (i < 16 && c.cs_uav[i] && ncur < 80) {
                    if (!ac4_metal_clr_slot_ok(c.cs_uav[i],
                            c.cs_uav_res_h[i],
                            c.cs_uav_res[i] != nullptr))
                        hz_complete = false;
                    cur[ncur++] = cached_res_key(
                        c.cs_uav_res_h[i], c.cs_uav[i],
                        c.cs_uav_res[i]); }
            }
            if (!csprev532.empty())
                hz_verdict_new =
                    ac4_metal_hazard_overlap(
                        csprev532.data(),
                        (unsigned)csprev532.size(),
                        cur, ncur) ? 1 : 2;
            for (int i = 0; i < 16; i++)
                if (c.cs_uav[i]) { /* phase371 */
                    if (!ac4_metal_clr_slot_ok(c.cs_uav[i],
                            c.cs_uav_res_h[i],
                            c.cs_uav_res[i] != nullptr))
                        hz_complete = false;
                    hz_next_new[hz_nnext_new++] =
                        cached_res_key(c.cs_uav_res_h[i],
                            c.cs_uav[i], c.cs_uav_res[i]); }
            hz_replay_new =
                st483.clear_res_cache_hits - hz_hits0;
            hz_fill = hz_complete;
            if (!hz_complete) g551.hz_valid = false;
        }
        if (hz_verdict_new == 1) {
            [enc memoryBarrierWithScope:
                MTLBarrierScopeBuffers | MTLBarrierScopeTextures];
            st483.cs_hazard_barriers++;
        } else if (hz_verdict_new == 2)
            st483.cs_hazard_none++;
        bool hz_next_same =
            hz_nnext_new == csprev532.size();
        for (uint32_t i = 0;
             hz_next_same && i < hz_nnext_new; i++)
            if (hz_next_new[i] != csprev532[i])
                hz_next_same = false;
        if (!hz_next_same) { /* phase591: assign reuses cap */
            if (ac4_metal_vecassignhot_local_nocopy(1)) st483.vecassignhot_local_nocopy++; else st483.vecassignhot_local_miss++;
            if (ac4_metal_csprevcpyhot_local_nocopy(1)) st483.csprevcpyhot_local_nocopy++; else st483.csprevcpyhot_local_miss++; if (ac4_metal_csprevcpyhot_maybe(1)) { if (ac4_metal_csprevresizehot_local_nocopy(1)) st483.csprevresizehot_local_nocopy++; else st483.csprevresizehot_local_miss++; if (ac4_metal_csprevresizehot_maybe(csprev532.size() != hz_nnext_new ? 1 : 0)) csprev532.resize(hz_nnext_new); /*884 same-size skip*/ if (hz_nnext_new) memcpy(csprev532.data(), hz_next_new, (size_t)hz_nnext_new * 4); } /*735*/
        }
        if (hz_fill) {
            g551.hz_ctx_uid = c.ctx_uid;
            g551.hz_input_gen = c.cs_input_gen;
            g551.hz_res_gen = rgen532;
            g551.hz_replay = hz_replay_new;
            g551.hz_nprev = hz_nprev_snap;
            for (uint32_t i = 0; i < hz_nprev_snap; i++)
                g551.hz_prev[i] = hz_prev_snap[i];
            g551.hz_nnext = hz_nnext_new;
            for (uint32_t i = 0; i < hz_nnext_new; i++)
                g551.hz_next[i] = hz_next_new[i];
            g551.hz_verdict = hz_verdict_new;
            g551.hz_valid = true;
        }
    }
    [enc dispatchThreadgroups:groups threadsPerThreadgroup:tg];
    { /* round17 census: encoded dispatch shape + class */
        uint64_t ng = (uint64_t)x * y * z;
        uint64_t nt = ng * tx * ty * tz;
        st483.cs_groups_total += ng;
        st483.cs_threads_total += nt;
        switch (ac4_metal_tg_bucket(tx * ty * tz)) {
        case 0: st483.cs_tg_le64++; break;
        case 1: st483.cs_tg_le256++; break;
        case 2: st483.cs_tg_le512++; break;
        default: st483.cs_tg_big++; break; }
        switch (ac4_metal_cs_class(cs->fnv)) {
        case 1: st483.cs_fog_disp++;
                st483.cs_fog_threads += nt; break;
        case 2: st483.cs_rain_disp++;
                st483.cs_rain_threads += nt; break;
        case 3: st483.cs_ssr_disp++; break;
        case 4: st483.cs_blur_disp++; break;
        case 5: st483.cs_depthdown_disp++; break;
        case 6: st483.cs_shadow_disp++; break;
        default: st483.cs_other_disp++;
                 st483.cs_other_threads += nt; break; }
    }
    if (!st483.dispatches) {
        AC4Marker("[ac4-metal] stage first dispatch encoded "
                "cs=%08x presents=%llu\n", cs->fnv,
                (unsigned long long)st483.presents); }
    st483.dispatches++; g551.encode_epoch++; /* phase118 */
    } @catch (NSException *e) {
        fprintf(stderr, "[ac4-metal] dispatch encode exception skipped "
                "presents=%llu: %s\n",
                (unsigned long long)st483.presents,
                e.reason ? e.reason.UTF8String : "?");
        end_encoders();
        if (g551.cb) { g551.cb = nil; st483.background_discards++; }
    }
}
void impl_clear_rtv(Ctx &c, Ac4MetalHandle rtv, const float rgba[4]) {
    auto &g574 = G; /* phase574: refs once */
    auto &skip_encode545 = g574.skip_encode; /* 1.23 CI fix */
    auto &clear_rtv545 = g574.clear_rtv;
    auto &clear_gen545 = g574.clear_gen;
    if (ac4_metal_clear2hot_local_nocopy(1)) g574.stats.clear2hot_local_nocopy++; else g574.stats.clear2hot_local_miss++;
    if (ac4_metal_uavstagehot_local_nocopy(1)) g574.stats.uavstagehot_local_nocopy++; else g574.stats.uavstagehot_local_miss++; /*624*/
    auto &st523 = g574.stats; /* phase523 */
    if (ac4_metal_clearhot_local_nocopy(rtv != 0))
        st523.clearhot_local_nocopy++;
    else st523.clearhot_local_miss++;
    /* Phase 59: guest clears NULL RTV before the video draw; that
     * clear belongs to the fallback swapchain attachment. */
    Ac4MetalHandle clr_h = rtv; /* phase444 */
    auto &st481 = g574.stats; /*481*/
    float cr481 = rgba[0], cg481 = rgba[1]; /*481*/
    float cb481 = rgba[2], ca481 = rgba[3];
    Res *clr_r = find_res_raw(rtv);
    if (ac4_metal_clear_res_nocopy(clr_r != nullptr))
        st523.clear_res_nocopy++;
    else st523.clear_res_miss++;
    id<MTLTexture> ct = tex_of_raw(clr_r);
    uint32_t cfmt481 = ct ? (uint32_t)ct.pixelFormat : 0; /*481*/
    if (ac4_metal_clearflush_local_nocopy(ct != nil))
        st481.clearflush_local_nocopy++;
    else st481.clearflush_local_miss++;
    /* Round8: fallback only for NULL/invalid RTV (phase59).
     * A depth/ASTC-format RTV clear redirected to swapchain
     * painted the whole screen the clear colour. */
    Ac4MetalHandle swh481 = g574.swapchain_h; /*481*/
    if (!ct && swh481 && tex_of(swh481)) {
        rtv = swh481; st481.fallback_rt_clears++;
        logf_throttled("clearRTV fallback to swapchain", rtv);
    } else if (ct && (is_depth_fmt(cfmt481) ||
               is_astc_fmt(cfmt481))) {
        st481.clear_dropped++;
        logf_throttled("clearRTV non-color dropped", rtv, cfmt481);
        return;
    }
    /* Phase83 red probe: 0.80 solid red has no red placeholder/
     * clear in our code (placeholder PS + ASTC fill are grey),
     * so count guest red-dominant clears; verdict clear_red
     * separates guest-clear-visible (discarded frames) from
     * shader-output red. */
    if (cr481 > 0.5f && cg481 < 0.1f && cb481 < 0.1f)
        st481.clear_red++;
    /* Round8 clear-colour census vs Video_38 segments. */
    if (cr481>0.9f&&cg481>0.9f&&cb481>0.9f) st481.clear_white++;
    else if (cb481>0.5f&&cr481<0.2f&&cg481<0.4f) st481.clear_blue++;
    else if (cr481<0.05f&&cg481<0.05f&&cb481<0.05f) st481.clear_black++;
    /* phase444: same Res as tex walk unless the
     * fallback above repointed rtv to swapchain. */
    uint64_t key;
    if (rtv == clr_h) {
        if (ac4_metal_clear_key_nocopy(clr_r != nullptr))
            st523.clear_key_nocopy++;
        else st523.clear_key_miss++;
        key = clear_key_of_res(rtv, clr_r);
    } else key = clear_key_of(rtv); /* round8 */
    clear_gen545++; if (ac4_metal_clrrtvinserthot_local_nocopy(ac4_metal_clear_rtv_key_present(key))) st481.clrrtvinserthot_local_nocopy++; else st481.clrrtvinserthot_local_miss++; if (ac4_metal_clrrtvassignhot_local_nocopy(1)) st481.clrrtvassignhot_local_nocopy++; else st481.clrrtvassignhot_local_miss++; if (ac4_metal_clrrtvassignhot_maybe(1)) clear_rtv545[key] = std::array<double,4>{(double)cr481, (double)cg481, (double)cb481, (double)ca481}; else clear_rtv545.insert_or_assign(key, std::array<double,4>{(double)cr481, (double)cg481, (double)cb481, (double)ca481}); /*690*/ /*877 identical store*/
    bool in_pass = false;
    auto renc481 = g574.renc; uint32_t pnrtv481 = g574.pass_nrtv; /*481*/
    if (renc481) for (uint32_t i = 0; i < pnrtv481 && i < 8; i++)
        if (g574.pass_rtv[i] && clear_key_of(g574.pass_rtv[i]) == key) in_pass = true;
    /* Round2: round1 coalesced only at pass_draws==0, but the
     * guest clears the NEXT RT while the live pass (other RT,
     * draws>0) is still drawing: pend without ending the
     * encoder, next binding loadClears, alias readers flush. */
    if (skip_encode545) { /* phase112: pend, next real pass loadClears */
        st481.clear_pended++; st481.skip_clear_pended++; return; }
    switch (ac4_metal_clear_action(in_pass && renc481, g574.pass_draws)) {
    case 0: st481.clear_pended++; break;
    case 1: end_encoders(); st481.clear_coalesced++; break;
    default: { Ctx saved = c; saved.rtv[0] = rtv; saved.nrtv = 1;
               saved.dsv = 0;
               end_encoders(); ensure_render_encoder(saved, effective_rt(saved));
               end_encoders(); st481.clear_passes++; } break;
    }
}
void impl_clear_dsv(Ctx &c, Ac4MetalHandle dsv, uint32_t flags, float depth, uint32_t stencil) {
    auto &g574 = G; /* phase574: refs once */
    auto &skip_encode545 = g574.skip_encode; /* 1.23 CI fix */
    auto &clear_dsv545 = g574.clear_dsv;
    auto &clear_gen545 = g574.clear_gen;
    if (ac4_metal_clear2hot_local_nocopy(1)) g574.stats.clear2hot_local_nocopy++; else g574.stats.clear2hot_local_miss++;
    auto &st481 = g574.stats; /*481*/
    uint64_t key = clear_key_of(dsv); /* round8 */
    clear_gen545++; if (ac4_metal_clrdsvinserthot_local_nocopy(ac4_metal_clear_dsv_key_present(key))) st481.clrdsvinserthot_local_nocopy++; else st481.clrdsvinserthot_local_miss++; if (ac4_metal_clrdsvassignhot_local_nocopy(1)) st481.clrdsvassignhot_local_nocopy++; else st481.clrdsvassignhot_local_miss++; if (ac4_metal_clrdsvassignhot_maybe(1)) clear_dsv545[key] = std::array<float,3>{depth, (float)stencil, (float)(flags ? flags : 3u)}; else clear_dsv545.insert_or_assign(key, std::array<float,3>{depth, (float)stencil, (float)(flags ? flags : 3u)}); /*691*/ /*878 identical store*/
    Ac4MetalHandle pdsv481 = g574.pass_dsv; /*481*/
    bool in_pass = g574.renc && pdsv481 &&
                   clear_key_of(pdsv481) == key;
    if (skip_encode545) { /* phase112 */
        st481.clear_pended++; st481.skip_clear_pended++; return; }
    switch (ac4_metal_clear_action(in_pass, g574.pass_draws)) {
    case 0: st481.clear_pended++; break;
    case 1: end_encoders(); st481.clear_coalesced++; break;
    default: { Ctx saved = c; saved.nrtv = 0; saved.dsv = dsv;
               end_encoders(); ensure_render_encoder(saved, effective_rt(saved));
               end_encoders(); st481.clear_passes++; } break;
    }
}
/* Phase 68 wrappers below (before replay): copy/copyRegion/mips/
 * clearUAV/update encode log-not-abort, same as draw/dispatch. */
void impl_copy(Ac4MetalHandle dst_h, Ac4MetalHandle src_h);
void impl_copy_region(Ac4MetalHandle dst_h, uint32_t dst_sub,
                      uint32_t dx, uint32_t dy, uint32_t dz,
                      Ac4MetalHandle src_h, uint32_t src_sub,
                      const uint32_t box[6], bool has_box);
void impl_generate_mips(Ac4MetalHandle srv);
void impl_clear_uav(Ac4MetalHandle uav, const uint32_t v[4], bool is_float);
void impl_update(Ac4MetalHandle dst_h, uint32_t sub, const void *data,
                 size_t bytes, uint32_t row_pitch);
/* Phase 69: cube textures report arrayLength 1 in Metal but have
 * 6 slices; guest cube staging copies (dst_sub 1..5) were skipped
 * by the slice bound (device copyRegion skipped x3 early). */
NSUInteger tex_slice_count(id<MTLTexture> t) {
    if (!t) return 0;
    MTLTextureType ty460 = t.textureType; /* phase460 */
    if (ty460 == MTLTextureTypeCube) return 6;
    NSUInteger al460 = t.arrayLength;
    if (ty460 == MTLTextureTypeCubeArray)
        return (al460 ? al460 : 1) * 6; /* round8 */
    return al460 ? al460 : 1;
}
/* Same-bpp format-family copy (D3D typeless families: R8<->A8,
 * RGBA8<->BGRA8, UNORM<->SNORM...): Metal blit needs identical
 * formats, so view the source in the destination format. */
id<MTLTexture> tex_reinterpret(id<MTLTexture> t, uint32_t fmt) {
    auto &g587 = G; /* phase587: refs once */
    if (ac4_metal_lastghot_local_nocopy(1)) g587.stats.lastghot_local_nocopy++; else g587.stats.lastghot_local_miss++;
    auto &st523 = g587.stats; /* phase523 */
    /* Round8: same-format depth copy is legal D3D + Metal blit;
     * it was skipped, leaving stale depth for post/shadow. */
    uint32_t t_fmt458 = t ? (uint32_t)t.pixelFormat : 0;
    if (ac4_metal_copy_fmt_local_nocopy(t != nil))
        st523.copy_fmt_local_nocopy++;
    else st523.copy_fmt_local_miss++;
    if (!t || t_fmt458 == fmt) return t; /* phase458 */
    if (is_depth_fmt(fmt) || is_depth_fmt(t_fmt458) ||
        is_astc_fmt(fmt) || is_astc_fmt(t_fmt458) ||
        bpp_for_mtl(fmt) != bpp_for_mtl(t_fmt458) ||
        t.sampleCount > 1)
        return nil;
    id<MTLTexture> v = nil;
    @try { v = [t newTextureViewWithPixelFormat:(MTLPixelFormat)fmt]; }
    @catch (NSException *e) { v = nil; }
    return v;
}
/* Phase93: apply pending clears as clear-only passes before a
 * copy/dispatch reads the cleared resource (coalesced clears
 * otherwise wait for the next render pass). No-op when empty,
 * which is the common case after guest draws. */
void flush_pending_clears_for(const Ac4MetalHandle *hs, int n) {
    auto &g574 = G; /* phase574: refs once */
    if (ac4_metal_clear2hot_local_nocopy(1)) g574.stats.clear2hot_local_nocopy++; else g574.stats.clear2hot_local_miss++;
    auto &st512 = g574.stats; /* phase512 */
    auto &skip_encode545 = g574.skip_encode;
    auto &clear_rtv545 = g574.clear_rtv;
    auto &clear_dsv545 = g574.clear_dsv;
    auto &clear_gen545 = g574.clear_gen;
    auto &res545 = g574.res;
    if (ac4_metal_clearflushhot_local_nocopy(n > 0))
        st512.clearflushhot_local_nocopy++;
    else st512.clearflushhot_local_miss++;
    if (skip_encode545) { /* phase112: draws skipped, no reader;
        * pending clear applies on next real pass/present */
        if (!clear_rtv545.empty() || !clear_dsv545.empty())
            st512.skip_clear_pended++;
        return; }
    if (clear_rtv545.empty() && clear_dsv545.empty()) return;
    /* Round2: flush only resources the caller touches. Round8:
     * entries keyed resource+mip+slice; flush every pending
     * level/slice of a touched resource via its own subset
     * view identity reconstructed from the key. Invalid
     * entries drop instead of retrying forever. */
    bool any = false;
    if (ac4_metal_clearanybreakhot_local_nocopy(1)) st512.clearanybreakhot_local_nocopy++; else st512.clearanybreakhot_local_miss++; /*670*/
    for (int i = 0; i < n && ac4_metal_clear_any_scan_needed(any ? 1 : 0, (uint32_t)i, (uint32_t)n); i++)
        if (any_clear_for_res(res_key(hs[i]))) any = true;
    if (!any) return;
    end_encoders();
    /* phase658: one keys vector for all touched handles, was
     * construct+reserve alloc per handle; cleared per use. */
    std::vector<uint64_t> keys;
    keys.reserve(clear_rtv545.size() > clear_dsv545.size()
                 ? clear_rtv545.size()
                 : clear_dsv545.size());
    if (ac4_metal_clearkeyvechot_local_nocopy(1)) st512.clearkeyvechot_local_nocopy++; else st512.clearkeyvechot_local_miss++;
    for (int i = 0; i < n; i++) {
        Ac4MetalHandle hi481 = hs[i]; /*481*/
        Ac4MetalHandle res = res_key(hi481);
        if (ac4_metal_clrkeyclearhot_local_nocopy(1)) st512.clrkeyclearhot_local_nocopy++; else st512.clrkeyclearhot_local_miss++; /*720*/
        if (ac4_metal_clrkey_clear_maybe(keys.empty() ? 1 : 0)) keys.clear(); /*720*/
        if (ac4_metal_vecassignhot_local_nocopy(1)) st512.vecassignhot_local_nocopy++; else st512.vecassignhot_local_miss++;
        if (ac4_metal_clrkeyemplacehot_local_nocopy(1)) st512.clrkeyemplacehot_local_nocopy++; else st512.clrkeyemplacehot_local_miss++; /*777*/
        for (auto &kv : clear_rtv545)
            if (ac4_metal_clear_key_res(kv.first) == res)
                { if (ac4_metal_clrkeyemplacehot_maybe(1)) keys.emplace_back(kv.first); else keys.push_back(kv.first); }
        for (uint64_t k : keys) {
            /* Attachment must be the cleared mip/slice: bind a
             * view handle whose subset matches when the caller
             * handle does not; simplest exact route is a clear
             * pass on the resource with the pending entry
             * re-keyed to the bound view below. */
            Ac4MetalHandle bind = hi481; /*481*/
            if (clear_key_of(bind) != k) {
                /* Find any live view of res with this subset. */
                bind = 0;
                for (auto &rv : res545) {
                    const Res *rvr481 = rv.second.get(); /*481*/
                    if (rvr481->kind == RK_VIEW &&
                        rvr481->resource == res &&
                        clear_key_of(rv.first) == k) {
                        bind = rv.first; break;
                    }
                }
            }
            if (ac4_metal_clrflusherasehot_local_nocopy(1)) st512.clrflusherasehot_local_nocopy++; else st512.clrflusherasehot_local_miss++; /*716*/
            if (!bind) { if (ac4_metal_clrflush_erase_maybe(clear_rtv545.empty() ? 1 : 0)) clear_rtv545.erase(k); clear_gen545++;
                         st512.clear_dropped++; continue; }
            id<MTLTexture> t = tex_of(bind);
            if (!t || !is_color_rt_fmt((uint32_t)t.pixelFormat)) {
                if (ac4_metal_clrflush_erase_maybe(clear_rtv545.empty() ? 1 : 0)) clear_rtv545.erase(k); clear_gen545++; st512.clear_dropped++; /*716*/
            } else {
                Ctx saved; saved.rtv[0] = bind; saved.nrtv = 1;
                ensure_render_encoder(saved, effective_rt(saved)); end_encoders();
                clear_gen545++; if (ac4_metal_clrflush_erase_maybe(clear_rtv545.empty() ? 1 : 0) && clear_rtv545.erase(k)) st512.clear_dropped++; /*716*/
                else st512.clear_passes++;
            }
        }
        if (ac4_metal_clrkey_clear_maybe(keys.empty() ? 1 : 0)) keys.clear(); /*720*/
        for (auto &kv : clear_dsv545)
            if (ac4_metal_clear_key_res(kv.first) == res)
                { if (ac4_metal_clrdsvkeyemplacehot_local_nocopy(1)) st512.clrdsvkeyemplacehot_local_nocopy++; else st512.clrdsvkeyemplacehot_local_miss++; if (ac4_metal_clrdsvkeyemplacehot_maybe(1)) keys.emplace_back(kv.first); else keys.push_back(kv.first); } /*837 777*/
        for (uint64_t k : keys) {
            Ac4MetalHandle bind = hi481; /*481*/
            if (clear_key_of(bind) != k) {
                bind = 0;
                for (auto &rv : res545) {
                    const Res *rvr481 = rv.second.get(); /*481*/
                    if (rvr481->kind == RK_VIEW &&
                        rvr481->resource == res &&
                        clear_key_of(rv.first) == k) {
                        bind = rv.first; break;
                    }
                }
            }
            if (!bind) { if (ac4_metal_clrflush_erase_maybe(clear_dsv545.empty() ? 1 : 0)) clear_dsv545.erase(k); clear_gen545++; /*716*/
                         st512.clear_dropped++; continue; }
            id<MTLTexture> t = tex_of(bind);
            if (!t || !is_depth_fmt((uint32_t)t.pixelFormat)) {
                if (ac4_metal_clrflush_erase_maybe(clear_dsv545.empty() ? 1 : 0)) clear_dsv545.erase(k); clear_gen545++; st512.clear_dropped++; /*716*/
            } else {
                Ctx saved; saved.nrtv = 0; saved.dsv = bind;
                ensure_render_encoder(saved, effective_rt(saved)); end_encoders();
                clear_gen545++; if (ac4_metal_clrflush_erase_maybe(clear_dsv545.empty() ? 1 : 0) && clear_dsv545.erase(k)) st512.clear_dropped++; /*716*/
                else st512.clear_passes++;
            }
        }
    }
}
void impl_copy_inner(Ac4MetalHandle dst_h, Ac4MetalHandle src_h) {
    auto &g581 = G; /* phase581: refs once */
    if (ac4_metal_copyreshot_local_nocopy(1)) g581.stats.copyreshot_local_nocopy++; else g581.stats.copyreshot_local_miss++;
    auto &st497 = g581.stats; /* phase497 */
    if (ac4_metal_copyhot_local_nocopy(dst_h != 0))
        st497.copyhot_local_nocopy++;
    else st497.copyhot_local_miss++;
    bump_content_gen_raw(dst_h); /* phase441 */
    TexBufRes d442 = tex_buf_of(dst_h, false); /* phase442 */
    TexBufRes s442 = tex_buf_of(src_h, false);
    id<MTLBuffer> db = d442.buf, sb = s442.buf;
    id<MTLTexture> dt = d442.tex, st = s442.tex;
    note_tex_read(st); /* 1.00 */
    /* 0.97 validate before ensure_blit: skipped copy must not
     * break render pass (Store+Load+rebind). */
    id<MTLTexture> sv = nil;
    if (!(db && sb)) {
        if (dt && st) {
            sv = tex_reinterpret(st, (uint32_t)dt.pixelFormat);
            NSUInteger dt_sc460 = dt.sampleCount; /* phase460 */
            if (ac4_metal_tex_prop_local_nocopy(dt != nil))
                st497.tex_prop_local_nocopy++;
            else st497.tex_prop_local_miss++;
            if (!sv || dt_sc460!=st.sampleCount || dt_sc460>1) {
                st497.copy_break_skipped++;
                logf_throttled("copyResource format/sample skipped",dst_h,src_h);
                return; }
        } else { st497.copy_break_skipped++;
                 logf_throttled("copyResource: mismatched kinds", dst_h, src_h);
                 return; }
    }
    id<MTLBlitCommandEncoder> enc = ensure_blit(); if (!enc) return;
    if (db && sb) {
        NSUInteger n = std::min(guest_buf_len(dst_h, db),
                                guest_buf_len(src_h, sb));
        st497.copy_bytes += n; /* round3: was uncounted */
        note_ring_bind(sb); note_ring_bind(db); /* phase102 */
        [enc copyFromBuffer:sb sourceOffset:0 toBuffer:db destinationOffset:0 size:n];
    } else if (dt && st) {
        uint32_t dt_fmt458 = (uint32_t)dt.pixelFormat;
        if (is_depth_fmt(dt_fmt458)) st497.depth_copies++;
        NSUInteger slices = std::min(tex_slice_count(dt),
                                     tex_slice_count(st));
        NSUInteger mips = std::min(dt.mipmapLevelCount,
                                   st.mipmapLevelCount);
        /* phase458: size/bpp getters once, not per
         * slice x mip iteration */
        NSUInteger min_w458 = std::min(st.width, dt.width);
        NSUInteger min_h458 = std::min(st.height, dt.height);
        NSUInteger bpp458 = bpp_for_mtl(dt_fmt458);
        for (NSUInteger sl = 0; sl < slices; sl++)
          for (NSUInteger mip = 0; mip < mips; mip++) {
            NSUInteger w = std::max<NSUInteger>(1,
                min_w458 >> mip);
            NSUInteger h = std::max<NSUInteger>(1,
                min_h458 >> mip);
            st497.copy_bytes += (uint64_t)w * h *
                bpp458; /* round3 */
            [enc copyFromTexture:sv sourceSlice:sl sourceLevel:mip
                    sourceOrigin:MTLOriginMake(0,0,0)
                      sourceSize:MTLSizeMake(w, h, 1)
                       toTexture:dt destinationSlice:sl
                destinationLevel:mip
               destinationOrigin:MTLOriginMake(0,0,0)];
          }
    } else logf_throttled("copyResource: mismatched kinds", dst_h, src_h);
}
/* Phase 58: subresource index -> mip/slice for copy/resolve/update. */
void sub_mip_slice(const Res *owner, /* phase432/442 */
                   id<MTLTexture> t, uint32_t sub,
                   uint32_t *mip, uint32_t *slice) {
    auto &g581 = G; /* phase581: refs once */
    if (ac4_metal_copyreshot_local_nocopy(1)) g581.stats.copyreshot_local_nocopy++; else g581.stats.copyreshot_local_miss++;
    auto &st497 = g581.stats; /* phase497 */
    if (ac4_metal_sub_mip_nocopy(owner != nullptr))
        st497.sub_mip_nocopy++;
    else st497.sub_mip_miss++;
    uint32_t mips = 1;
    if (owner && owner->kind == RK_TEXTURE)
        mips = owner->tdesc.mip_levels ? owner->tdesc.mip_levels
               : (t ? (uint32_t)t.mipmapLevelCount : 1);
    if (!mips) mips = 1;
    *mip = sub % mips; *slice = sub / mips;
}
bool impl_resolve_tex(id<MTLTexture> dt, uint32_t dmip, uint32_t dslice,
                      id<MTLTexture> st) {
    auto &g581 = G; /* phase581: refs once */
    if (ac4_metal_copyreshot_local_nocopy(1)) g581.stats.copyreshot_local_nocopy++; else g581.stats.copyreshot_local_miss++;
    auto &st497 = g581.stats; /* phase497 */
    if (!dt || !st || st.sampleCount <= 1 || dt.sampleCount > 1)
        return false;
    if (!ac4_metal_resolve_range_ok(dmip,
            (uint32_t)dt.mipmapLevelCount, dslice,
            (uint32_t)tex_slice_count(dt))) {
        logf_throttled("resolve mip/slice oob skipped",
                       dmip, dslice); /* phase131 */
        return false; }
    uint32_t dt_fmt458 = (uint32_t)dt.pixelFormat;
    uint32_t st_fmt458 = (uint32_t)st.pixelFormat;
    if (dt_fmt458 != st_fmt458) { /* phase458 */
        logf_throttled("resolve format skipped",
                       st_fmt458, dt_fmt458);
        return false;
    }
    if (is_depth_fmt(st_fmt458)) {
        /* Round8 depth resolve via depth attachment (was skipped). */
        end_encoders();
        id<MTLCommandBuffer> cb = ensure_cb(); if (!cb) return false;
        MTLRenderPassDescriptor *pd = pass_desc_template(); /* 0.93 reuse */
        auto *da456 = pd.depthAttachment; /* phase456 */
        auto *sa456 = pd.stencilAttachment;
        da456.texture = st;
        da456.resolveTexture = dt;
        da456.resolveLevel = dmip;
        da456.resolveSlice = dslice;
        da456.loadAction = MTLLoadActionLoad;
        da456.storeAction = MTLStoreActionMultisampleResolve;
        if (is_stencil_fmt(st_fmt458)) { /* phase458 */
            sa456.texture = st;
            sa456.loadAction = MTLLoadActionLoad;
            sa456.storeAction = MTLStoreActionStore;
        }
        @try {
            id<MTLRenderCommandEncoder> enc =
                [cb renderCommandEncoderWithDescriptor:pd];
            if (enc) [enc endEncoding];
        } @catch (NSException *e) { return false; }
        st497.resolves++; st497.depth_copies++;
        return true;
    }
    end_encoders();
    id<MTLCommandBuffer> cb = ensure_cb(); if (!cb) return false;
    MTLRenderPassDescriptor *pd = pass_desc_template(); /* 0.93 reuse */
    auto *att = pd.colorAttachments[0];
    att.texture = st;
    att.resolveTexture = dt;
    att.resolveLevel = dmip; att.resolveSlice = dslice;
    att.loadAction = MTLLoadActionLoad;
    att.storeAction = MTLStoreActionMultisampleResolve;
    @try {
        id<MTLRenderCommandEncoder> enc =
            [cb renderCommandEncoderWithDescriptor:pd];
        if (enc) [enc endEncoding];
    } @catch (NSException *e) {
        fprintf(stderr, "[metal] resolve exception %s\n",
                e.reason ? e.reason.UTF8String : "?");
        return false;
    }
    st497.resolves++;
    return true;
}
void impl_copy_region_inner(Ac4MetalHandle dst_h, uint32_t dst_sub,
                      uint32_t dx, uint32_t dy, uint32_t dz,
                      Ac4MetalHandle src_h, uint32_t src_sub,
                      const uint32_t box[6], bool has_box) {
    auto &g581 = G; /* phase581: refs once */
    if (ac4_metal_copyreshot_local_nocopy(1)) g581.stats.copyreshot_local_nocopy++; else g581.stats.copyreshot_local_miss++;
    auto &st497 = g581.stats; /* phase497 */
    bump_content_gen_raw(dst_h); /* phase441 */
    st497.copy_regions++;
    TexBufRes d442 = tex_buf_of(dst_h, true); /* phase442 */
    TexBufRes s442 = tex_buf_of(src_h, true);
    Res *downer = d442.owner, *sowner = s442.owner;
    id<MTLTexture> dt = d442.tex, st = s442.tex;
    note_tex_read(st); /* 1.00 copy/resolve source */
    id<MTLBuffer> db = d442.buf, sb = s442.buf;
    if (dt && st) {
        uint32_t dmip, dslice, smip, sslice;
        sub_mip_slice(downer, dt, dst_sub, &dmip, &dslice);
        sub_mip_slice(sowner, st, src_sub, &smip, &sslice);
        NSUInteger dt_sc460 = dt.sampleCount; /* phase460 */
        NSUInteger st_sc460 = st.sampleCount;
        if (st_sc460 > 1 && dt_sc460 == 1) {
            impl_resolve_tex(dt, dmip, dslice, st); return;
        }
        uint32_t dt_fmt459 = (uint32_t)dt.pixelFormat;
        if (ac4_metal_region_fmt_local_nocopy(dt != nil))
            st497.region_fmt_local_nocopy++;
        else st497.region_fmt_local_miss++;
        id<MTLTexture> sv = tex_reinterpret(st, dt_fmt459);
        if (!sv ||
            dt_sc460 != st_sc460 || dt_sc460 > 1 ||
            is_astc_fmt(dt_fmt459) ||
            dmip >= dt.mipmapLevelCount || smip >= st.mipmapLevelCount ||
            dslice >= tex_slice_count(dt) ||
            sslice >= tex_slice_count(st)) {
            logf_throttled("copyRegion format/sample/depth skipped",
                           dst_h, src_h);
            return;
        }
        NSUInteger sw = std::max<NSUInteger>(1, st.width >> smip);
        NSUInteger sh = std::max<NSUInteger>(1, st.height >> smip);
        NSUInteger dw = std::max<NSUInteger>(1, dt.width >> dmip);
        NSUInteger dh = std::max<NSUInteger>(1, dt.height >> dmip);
        uint32_t x0 = has_box ? box[0] : 0, y0 = has_box ? box[1] : 0;
        uint32_t z0 = has_box ? box[2] : 0;
        uint32_t x1 = has_box ? box[3] : (uint32_t)sw;
        uint32_t y1 = has_box ? box[4] : (uint32_t)sh;
        uint32_t z1 = has_box ? box[5] : z0 + 1;
        if (x0 >= sw || y0 >= sh || dx >= dw || dy >= dh) return;
        NSUInteger w = std::min<NSUInteger>(
            std::min<uint32_t>(x1 > x0 ? x1 - x0 : 0, (uint32_t)sw - x0),
            dw - dx);
        NSUInteger h = std::min<NSUInteger>(
            std::min<uint32_t>(y1 > y0 ? y1 - y0 : 0, (uint32_t)sh - y0),
            dh - dy);
        if (is_depth_fmt(dt_fmt459)) st497.depth_copies++;
        /* phase129: depth/origins clamped to mip depths;
         * non-3D origins forced 0 (guest box z is 0 there,
         * exact prior; nonzero was a validation discard). */
        NSUInteger depth;
        MTLTextureType dt_ty497 = dt.textureType; /* phase497 */
        MTLTextureType st_ty497 = st.textureType;
        if (dt_ty497 != MTLTextureType3D &&
            st_ty497 != MTLTextureType3D) {
            depth = 1; z0 = 0; dz = 0;
        } else {
            uint32_t sd = (uint32_t)std::max<NSUInteger>(
                1, st.depth >> smip);
            uint32_t dd = (uint32_t)std::max<NSUInteger>(
                1, dt.depth >> dmip);
            depth = ac4_metal_copy_depth(sd, dd, z0, dz, z1);
        }
        if (!w || !h || !depth) return;
        id<MTLBlitCommandEncoder> enc = ensure_blit(); if (!enc) return;
        st497.copy_bytes += (uint64_t)w * h * depth *
            bpp_for_mtl(dt_fmt459); /* phase93 */
        [enc copyFromTexture:sv sourceSlice:sslice sourceLevel:smip
                sourceOrigin:MTLOriginMake(x0, y0, z0)
                  sourceSize:MTLSizeMake(w, h, depth)
                   toTexture:dt destinationSlice:dslice
            destinationLevel:dmip
           destinationOrigin:MTLOriginMake(dx, dy, dz)];
        return;
    }
    if (db && sb) {
        uint32_t x0 = has_box ? box[0] : 0;
        NSUInteger sl = guest_buf_len(src_h, sb);
        NSUInteger dl = guest_buf_len(dst_h, db);
        NSUInteger n = ac4_metal_copy_extent(has_box, x0,
            has_box ? box[3] : 0,
            (uint32_t)(sl - std::min<NSUInteger>(x0, sl)));
        if (!n || x0 >= sl || dx >= dl) return; /* phase130 */
        n = std::min(n, std::min(sl - x0, dl - dx));
        id<MTLBlitCommandEncoder> enc = ensure_blit(); if (!enc) return;
        st497.copy_bytes += n; /* phase93 */
        note_ring_bind(sb); note_ring_bind(db); /* phase102 */
        [enc copyFromBuffer:sb sourceOffset:x0 toBuffer:db
          destinationOffset:dx size:n];
        return;
    }
    if (dt && sb) { /* buffer -> texture; round8 box/offset honoured
                     * (was always full texture at origin) */
        uint32_t dmip, dslice; sub_mip_slice(downer, dt, dst_sub, &dmip, &dslice);
        uint32_t dt_fmt459 = (uint32_t)dt.pixelFormat;
        if (dt.sampleCount > 1 || is_depth_fmt(dt_fmt459) ||
            is_astc_fmt(dt_fmt459) ||
            dmip >= dt.mipmapLevelCount ||
            dslice >= tex_slice_count(dt)) { /* phase130 */
            logf_throttled("copyRegion buf->tex skipped", dst_h, src_h);
            return;
        }
        NSUInteger tw = std::max<NSUInteger>(1, dt.width >> dmip);
        NSUInteger th = std::max<NSUInteger>(1, dt.height >> dmip);
        NSUInteger w = ac4_metal_copy_extent(has_box,
            has_box ? box[0] : 0, has_box ? box[3] : 0, (uint32_t)tw);
        NSUInteger h = ac4_metal_copy_extent(has_box,
            has_box ? box[1] : 0, has_box ? box[4] : 0, (uint32_t)th);
        if (!w || !h || dx >= tw || dy >= th) return; /* phase130 */
        if (dt.textureType != MTLTextureType3D) dz = 0; /* phase130 */
        else if (dz >= std::max<NSUInteger>(1, dt.depth >> dmip))
            return; /* phase130 */
        w = std::min(w, tw - dx); h = std::min(h, th - dy);
        NSUInteger bpp = bpp_for_mtl(dt_fmt459); /* 459 */
        NSUInteger pitch = w * bpp;
        NSUInteger pitch_h497 = pitch * h; /* phase497 */
        NSUInteger soff = has_box ? (NSUInteger)box[0] : 0;
        if (soff + pitch_h497 > guest_buf_len(src_h, sb)) {
            logf_throttled("copyRegion buf too small", dst_h, src_h);
            return;
        }
        id<MTLBlitCommandEncoder> enc = ensure_blit(); if (!enc) return;
        st497.copy_bytes += pitch_h497;
        [enc copyFromBuffer:sb sourceOffset:soff sourceBytesPerRow:pitch
            sourceBytesPerImage:pitch_h497
                      sourceSize:MTLSizeMake(w, h, 1)
                       toTexture:dt destinationSlice:dslice
                destinationLevel:dmip
               destinationOrigin:MTLOriginMake(dx, dy, dz)];
        return;
    }
    if (db && st) { /* texture -> buffer; round8 box/offset */
        uint32_t smip, sslice; sub_mip_slice(sowner, st, src_sub, &smip, &sslice);
        uint32_t st_fmt459 = (uint32_t)st.pixelFormat;
        if (st.sampleCount > 1 || is_depth_fmt(st_fmt459) ||
            is_astc_fmt(st_fmt459) ||
            smip >= st.mipmapLevelCount ||
            sslice >= tex_slice_count(st)) { /* phase130 */
            logf_throttled("copyRegion tex->buf skipped", dst_h, src_h);
            return;
        }
        NSUInteger tw = std::max<NSUInteger>(1, st.width >> smip);
        NSUInteger th = std::max<NSUInteger>(1, st.height >> smip);
        uint32_t x0 = has_box ? box[0] : 0, y0 = has_box ? box[1] : 0;
        NSUInteger w = ac4_metal_copy_extent(has_box, x0,
            has_box ? box[3] : 0, (uint32_t)tw);
        NSUInteger h = ac4_metal_copy_extent(has_box, y0,
            has_box ? box[4] : 0, (uint32_t)th);
        if (!w || !h || x0 >= tw || y0 >= th) return; /* phase130 */
        MTLTextureType st_ty460 = st.textureType; /* phase460 */
        if (st_ty460 == MTLTextureType3D && has_box &&
            box[2] >= std::max<NSUInteger>(1, st.depth >> smip))
            return; /* phase130 */
        w = std::min<NSUInteger>(w, tw - x0);
        h = std::min<NSUInteger>(h, th - y0);
        NSUInteger pitch = w * bpp_for_mtl(st_fmt459);
        NSUInteger pitch_h497 = pitch * h; /* phase497 */
        if ((NSUInteger)dx + pitch_h497 > guest_buf_len(dst_h, db)) {
            logf_throttled("copyRegion dst buf too small", dst_h, src_h);
            return;
        }
        id<MTLBlitCommandEncoder> enc = ensure_blit(); if (!enc) return;
        st497.copy_bytes += pitch_h497;
        [enc copyFromTexture:st sourceSlice:sslice sourceLevel:smip
                sourceOrigin:MTLOriginMake(x0, y0,
                    st_ty460 == MTLTextureType3D && has_box
                        ? box[2] : 0) /* phase130 */
                  sourceSize:MTLSizeMake(w, h, 1)
                    toBuffer:db destinationOffset:dx
        destinationBytesPerRow:pitch
      destinationBytesPerImage:pitch_h497];
        return;
    }
    logf_throttled("copyRegion: mismatched kinds", dst_h, src_h);
}
void impl_resolve(Ac4MetalHandle dst_h, uint32_t dst_sub,
                  Ac4MetalHandle src_h, uint32_t src_sub) {
    { Ac4MetalHandle hs[2] = {dst_h, src_h};
      flush_pending_clears_for(hs, 2); } /* round2 */
    Res *downer = nullptr, *sowner = nullptr;
    id<MTLTexture> dt = /* phase447 raw owner */
        tex_owner_raw(dst_h, &downer);
    id<MTLTexture> st = tex_owner_raw(src_h, &sowner);
    if (!dt || !st) {
        logf_throttled("resolve: no texture", dst_h, src_h); return;
    }
    uint32_t dmip, dslice, smip, sslice;
    sub_mip_slice(downer, dt, dst_sub, &dmip, &dslice);
    sub_mip_slice(sowner, st, src_sub, &smip, &sslice);
    if (impl_resolve_tex(dt, dmip, dslice, st)) return;
    /* Non-MSAA resolve = plain copy in D3D11 terms. */
    impl_copy_region(dst_h, dst_sub, 0, 0, 0, src_h, src_sub,
                     nullptr, false);
}
void impl_generate_mips_inner(Ac4MetalHandle srv) {
    auto &g581 = G; /* phase581: refs once */
    if (ac4_metal_copyreshot_local_nocopy(1)) g581.stats.copyreshot_local_nocopy++; else g581.stats.copyreshot_local_miss++;
    auto &st513 = g581.stats; /* phase513 */
    if (ac4_metal_genmipshot_local_nocopy(srv != 0))
        st513.genmipshot_local_nocopy++;
    else st513.genmipshot_local_miss++;
    /* Round18: outcome census (was silent) + integer-format
     * guard (blit mip generation on UINT/SINT is a Metal
     * validation exception that discarded the whole CB). */
    st513.genmips_calls++;
    /* phase443: one raw walk, no owner/view ResPtr
     * copies (see header); t/owner/vr exact prior. */
    Res *vr = find_res_raw(srv);
    Res *owner = nullptr; id<MTLTexture> t = nil;
    if (ac4_metal_genmip_res_nocopy(vr != nullptr)) {
        st513.genmip_res_nocopy++;
        Res *cur = vr; uint64_t levels = 1;
        while (cur->kind == RK_VIEW && !cur->tex) {
            cur = find_res_raw(cur->resource);
            if (!cur) break;
            levels++;
        }
        st513.res_raw_owner += levels;
        if (cur) { t = cur->tex;
            owner = cur->kind == RK_VIEW
                ? find_res_raw(cur->resource) : cur; }
    } else st513.genmip_res_miss++;
    note_tex_read(t); /* 1.00 */
    if (vr && vr->kind == RK_VIEW && vr->tex && owner && owner->tex) {
        id<MTLTexture> vt460 = vr->tex, ot460 = owner->tex;
        if (vt460.mipmapLevelCount < ot460.mipmapLevelCount ||
            vt460.width < ot460.width)
            st513.genmips_view_subset++; }
    uint32_t t_fmt460 = t ? (uint32_t)t.pixelFormat : 0;
    NSUInteger t_mip485 = t ? t.mipmapLevelCount : 0;
    NSUInteger t_samp485 = t ? t.sampleCount : 0;
    if (ac4_metal_resolveclear_local_nocopy(t != nil))
        st513.resolveclear_local_nocopy++;
    else st513.resolveclear_local_miss++;
    if (!t || t_mip485 <= 1 || t_samp485 > 1 ||
        is_depth_fmt(t_fmt460) ||
        is_astc_fmt(t_fmt460) ||
        ac4_metal_mtl_is_integer(t_fmt460)) {
        st513.genmips_skip++; return; }
    if (t_fmt460 == AC4_MTL_RGBA8_UNORM_SRGB ||
        t_fmt460 == AC4_MTL_BGRA8_UNORM_SRGB)
        st513.genmips_srgb++;
    id<MTLBlitCommandEncoder> enc = ensure_blit();
    if (!enc) { st513.genmips_skip++; return; }
    [enc generateMipmapsForTexture:t];
    st513.genmips_encoded++;
}
void impl_clear_uav_inner(Ac4MetalHandle uav, const uint32_t v[4], bool is_float) {
    auto &g574 = G; /* phase574: refs once */
    if (ac4_metal_clear2hot_local_nocopy(1)) g574.stats.clear2hot_local_nocopy++; else g574.stats.clear2hot_local_miss++;
    auto &st523 = g574.stats; /* phase523 */
    bump_content_gen_raw(uav); /* phase441 */
    Res *clr_r = find_res_raw(uav); /* phase444 */
    if (ac4_metal_clear_res_nocopy(clr_r != nullptr))
        st523.clear_res_nocopy++;
    else st523.clear_res_miss++;
    id<MTLTexture> t = tex_of_raw(clr_r);
    uint32_t t_fmt460 = t ? (uint32_t)t.pixelFormat : 0;
    if (t && !is_depth_fmt(t_fmt460) &&
        !is_astc_fmt(t_fmt460) && (t ? t.sampleCount : 0) == 1) {
        /* Round8: double keeps UINT clear values exact (float
         * lost bits above 2^24). */
        double f[4];
        for (int i = 0; i < 4; i++)
            if (is_float) { float x; memcpy(&x, &v[i], 4); f[i] = x; }
            else f[i] = (double)v[i];
        Ctx saved; saved.rtv[0] = uav; saved.nrtv = 1;
        if (ac4_metal_clear_key_nocopy(clr_r != nullptr))
            st523.clear_key_nocopy++;
        else st523.clear_key_miss++;
        uint64_t clr_key690 = clear_key_of_res(uav, clr_r); g574.clear_gen++; if (ac4_metal_clrrtvinserthot_local_nocopy(ac4_metal_clear_rtv_key_present(clr_key690))) st523.clrrtvinserthot_local_nocopy++; else st523.clrrtvinserthot_local_miss++; if (ac4_metal_clrrtvassignhot_local_nocopy(1)) st523.clrrtvassignhot_local_nocopy++; else st523.clrrtvassignhot_local_miss++; if (ac4_metal_clrrtvassignhot_maybe(1)) g574.clear_rtv[clr_key690] = std::array<double,4>{f[0], f[1], f[2], f[3]}; else g574.clear_rtv.insert_or_assign(clr_key690, std::array<double,4>{f[0], f[1], f[2], f[3]}); /*690*/ /*877 identical store*/
        if (g574.skip_encode) { /* phase112 */
            st523.skip_clear_pended++; return; }
        end_encoders(); ensure_render_encoder(saved, effective_rt(saved)); end_encoders();
        return;
    }
    BufLen447 bl447 = buf_len_raw447(uav); /* 447 */
    if (id<MTLBuffer> b = bl447.b) {
        /* Round8: byte-fill wrote v[0]&0xff everywhere (float
         * 1.0 clear became 0). Pattern-fill via staging chunks;
         * view offset honoured, guest length only.
         * Phase128: clear length is the VIEW length
         * (NumElements*stride), not guest-end: a subrange
         * UAV clear overwrote everything past the view
         * (and fill/copied the whole tail = traffic).
         * Full view / NumElements 0 exact prior. */
        NSUInteger off = bl447.off; /* phase447 */
        uint32_t num = bl447.num, stride = bl447.stride,
                 first = bl447.first;
        NSUInteger len = ac4_metal_view_clear_len(
            bl447.guest, first, num, stride);
        if (!len) return;
        uint8_t pat[16]; memcpy(pat, v, 16);
        uint8_t pat0_485 = pat[0];
        bool byte_pat = true;
        for (int i = 1; i < 16; i++) if (pat[i] != pat0_485) byte_pat = false;
        id<MTLBlitCommandEncoder> enc = ensure_blit(); if (!enc) return;
        if (byte_pat) {
            [enc fillBuffer:b range:NSMakeRange(off, len) value:pat0_485];
            return;
        }
        NSUInteger chunk = std::min<NSUInteger>(len, 256u << 10);
        chunk -= chunk % 16; if (!chunk) chunk = std::min<NSUInteger>(len, 16);
        std::unique_ptr<uint8_t[]> stage; if (ac4_metal_uavstage2hot_local_nocopy(1)) st523.uavstage2hot_local_nocopy++; else st523.uavstage2hot_local_miss++; if (ac4_metal_uavstage2hot_maybe(1)) stage.reset(new uint8_t[chunk]); /*753 fill overwrites all chunk bytes*/
        { NSUInteger filled624 = chunk < 16 ? chunk : 16;
          memcpy(stage.get(), pat, filled624);
          while (filled624 < chunk) { /*624 doubling fill*/
              NSUInteger take624 = filled624 < chunk - filled624
                  ? filled624 : chunk - filled624;
              memcpy(stage.get() + filled624, stage.get(),
                     take624);
              filled624 += take624; } }
        id<MTLBuffer> sb = [g574.device newBufferWithBytes:stage.get()
            length:chunk options:MTLResourceStorageModeShared];
        if (!sb) return;
        for (NSUInteger done = 0; done < len; ) {
            NSUInteger n = std::min(chunk, len - done);
            [enc copyFromBuffer:sb sourceOffset:0 toBuffer:b
              destinationOffset:off + done size:n];
            done += n;
        }
        return;
    }
    logf_throttled("clearUAV: no resource", uav);
}
/* Round14: ring/overflow slice allocator shared by Map
 * (CB + dynamic VB/IB discard) and UpdateSubresource
 * renaming. Exact prior Map allocation policy: current
 * segment, switch to a non-in-flight segment when full,
 * round2 overflow pool (2MB chunks, 32MB cap, recycle
 * after commit-gen completion + 3 presents), else fail
 * and the caller falls back to the backing store. */
bool alloc_ring_slice(uint32_t bytes, id<MTLBuffer> *out_buf,
                      uint32_t *out_off, uint32_t *out_seg,
                      bool *out_is_seg) {
    auto &g548 = G; /* phase548 HARDER hot local */
    if (ac4_metal_ringalloc2hot_local_nocopy(1))
        g548.stats.ringalloc2hot_local_nocopy++;
    else g548.stats.ringalloc2hot_local_miss++;
    auto &st484 = g548.stats; /*484*/
    if (!g548.ring[g548.ring_seg]) return false;
    uint32_t aligned = ac4_metal_ring_align(bytes);
    uint32_t need484 = aligned + 65536; /*485 fix 484 self-init*/
    if (ac4_metal_ringalloc_local_nocopy(aligned != 0))
        st484.ringalloc_local_nocopy++;
    else st484.ringalloc_local_miss++;
    uint64_t csn484 = g548.commit_seq_next;
    if (ac4_metal_ringupd_local_nocopy(need484 != 0))
        st484.ringupd_local_nocopy++;
    else st484.ringupd_local_miss++;
    if (g548.ring_cursor + need484 > g548.ring_seg_bytes) { /* 0.96 end guard */
        uint32_t mask = 0;
        for (int i = 0; i < 3; i++)
            if (g548.ring_inflight[i].load() > 0) mask |= (1u << i);
        int pick = ac4_metal_ring_pick_seg((int)g548.ring_seg, mask);
        if (pick != (int)g548.ring_seg) {
            g548.ring_seg = (uint32_t)pick; g548.ring_cursor = 0;
            st484.ring_seg_switches++;
        }
    }
    if (g548.ring_cursor + need484 <= g548.ring_seg_bytes) { /* 0.96: shader struct/VB fetch may read past guest size (D3D OOB=0); backing stores have +64KB pad, ring slices had none -> segment-end page fault */
        *out_off = g548.ring_cursor; g548.ring_cursor += aligned; /* phase587 */
        g548.ring_touched_mask |= (1u << g548.ring_seg);
        *out_buf = g548.ring[g548.ring_seg];
        *out_seg = g548.ring_seg; *out_is_seg = true;
        st484.ring_alloc_bytes += aligned;
        return true;
    }
    st484.ring_full_maps++; /* phase93 */
    uint64_t done = g548.cb_done_upto.load();
    Global::OvfChunk *chunk = nullptr;
    for (auto &ch : g548.ovf_chunks) {
        if (ch.gen == csn484 &&
            ch.cursor + need484 <= ch.cap) { chunk = &ch; break; } /* 0.96 */
    }
    if (!chunk) for (auto &ch : g548.ovf_chunks) {
        if (ch.gen < csn484 && ch.gen <= done &&
            st484.presents >= ch.last_present + 3 &&
            need484 <= ch.cap) { /* 0.96 */
            ch.cursor = 0; ch.gen = csn484;
            chunk = &ch; break;
        }
    }
    /* 0.92: overflow cap 32->64MB (0.91 ring-full x620000
     * backing maps; see AC4Settings cbRingMB). */
    if (!chunk && g548.ovf_live_bytes < (64ull << 20)) {
        uint32_t cap = std::max(2u << 20, need484); /* 0.96 */
        id<MTLBuffer> nb = [g548.device newBufferWithLength:cap
            options:MTLResourceStorageModeShared |
                    MTLResourceHazardTrackingModeUntracked]; /* phase114 */
        if (nb && ac4_metal_ovf_chunk_ok(cap)) { /*696*/
            Global::OvfChunk ch; ch.buf = nb; ch.cap = cap;
            ch.gen = csn484;
            if (ac4_metal_ovfmovehot_local_nocopy(1)) st484.ovfmovehot_local_nocopy++; else st484.ovfmovehot_local_miss++; /*696*/
            if (ac4_metal_ovfchunkemplacehot_local_nocopy(1)) st484.ovfchunkemplacehot_local_nocopy++; else st484.ovfchunkemplacehot_local_miss++; if (ac4_metal_ovfchunkemplacehot_maybe(1)) g548.ovf_chunks.emplace_back(std::move(ch)); else g548.ovf_chunks.push_back(std::move(ch)); /*780*/
            g548.ovf_membership_gen++; /* phase377 */
            g548.ovf_live_bytes += cap;
            chunk = &g548.ovf_chunks.back();
        }
    }
    if (chunk && chunk->cursor + need484 <= chunk->cap) { /* 0.96 */
        *out_off = chunk->cursor;
        chunk->cursor += aligned;
        chunk->last_present = st484.presents;
        *out_buf = chunk->buf; *out_seg = 0; *out_is_seg = false;
        st484.ring_overflow_maps++;
        st484.ring_alloc_bytes += aligned;
        return true;
    }
    return false;
}
void impl_update_inner(Ac4MetalHandle dst_h, uint32_t sub, const void *data,
                 size_t bytes, uint32_t row_pitch) {
    auto &g578 = G; /* phase578: refs once */
    if (ac4_metal_ccupdhot_local_nocopy(1)) g578.stats.ccupdhot_local_nocopy++; else g578.stats.ccupdhot_local_miss++;
    auto &st484 = g578.stats; /*484*/
    if (!data || !bytes) return;
    /* phase445: one raw walk, no owner ResPtr copy
     * (see header); b/t/owner exact prior. */
    UpdRes u445 = upd_res_of(dst_h);
    Res *owner = u445.owner; id<MTLBuffer> b = u445.buf;
    if (b) {
        if (owner) owner->content_gen++; /* phase105 */
        st484.upd_buf++; st484.upd_buf_bytes += bytes;
        size_t n = std::min(bytes, (size_t)guest_buf_len(dst_h, b));
        /* Round14 rename: whole-buffer forwarded bytes, so a
         * fresh ring slice is content-exact, in-flight draws
         * keep their slice, and a CB updated after Map no
         * longer writes backing while draws bind the stale
         * ring slice (lost update). Fallback exact prior. */
        if (owner && n >= owner->bdesc.byte_width &&
            ac4_metal_update_rename(
                owner->bdesc.bind_flags, (uint32_t)n)) {
            id<MTLBuffer> sb = nil; uint32_t soff = 0, sseg = 0;
            bool is_seg = false;
            if (alloc_ring_slice((uint32_t)n, &sb, &soff, &sseg,
                                 &is_seg) && sb && sb.contents) {
                memcpy((uint8_t *)sb.contents + soff, data, n);
                owner->ring_buf = sb; owner->ring_offset = soff;
                owner->ring_valid = true; g578.ring_gen++; /*410*/
                st484.upd_rename++;
                return;
            }
            st484.upd_backing++;
        }
        memcpy(b.contents, data, n);
        if (owner) { owner->ring_valid = false;
                     g578.ring_gen++; } /* phase410 */
        return; }
    id<MTLTexture> t = u445.tex; /* phase445 */
    if (t) { st484.upd_tex++; st484.upd_tex_bytes += bytes; }
    if (!t || !owner || owner->astc_placeholder) return;
    if (owner->tdesc.astc_mtl_format_override) {
        /* Real ASTC texture: guest UpdateSubresource carries BC
         * bytes, which must never be written into ASTC blocks.
         * No sidecar re-lookup on this path yet; log + drop. */
        logf_throttled("updateSubresource on ASTC texture dropped",
                       dst_h, sub);
        return;
    }
    uint32_t mip, slice;
    sub_mip_slice(owner, t, sub, &mip, &slice); /*445*/
    if (slice >= tex_slice_count(t)) {
        logf_throttled("update slice oob skipped", dst_h, sub); return; }
    /* phase135: mip_dim, guest mip_levels raw (shift UB) */
    uint32_t tw484=(uint32_t)t.width, th484=(uint32_t)t.height; /*484*/
    uint32_t w = std::min<uint32_t>(ac4_metal_mip_dim(owner->tdesc.width, mip),
                                    ac4_metal_mip_dim(tw484, mip));
    uint32_t hgt = std::min<uint32_t>(ac4_metal_mip_dim(owner->tdesc.height, mip),
                                      ac4_metal_mip_dim(th484, mip));
    if (t.sampleCount>1 || is_depth_fmt((uint32_t)t.pixelFormat) || mip>=t.mipmapLevelCount) { logf_throttled("update msaa/depth/mip skipped",dst_h,sub); return; }
    uint32_t bpp460 = bpp_for_mtl(owner->mtl_format); /* phase460 */
    uint32_t wb484 = w * bpp460; /*484*/
    uint32_t pitch = row_pitch ? row_pitch : wb484;
    if (pitch < wb484 ||
        bytes < (size_t)pitch*(hgt-1)+(size_t)wb484) { logf_throttled("update pitch/bytes skipped",dst_h,sub); return; }
    MTLRegion region = MTLRegionMake2D(0, 0, w, hgt);
    if (t.storageMode == MTLStorageModePrivate) {
        id<MTLBuffer> staging = [g578.device newBufferWithBytes:data length:bytes
            options:MTLResourceStorageModeShared];
        id<MTLBlitCommandEncoder> enc = ensure_blit();
        if (enc && staging)
            [enc copyFromBuffer:staging sourceOffset:0 sourceBytesPerRow:pitch
                sourceBytesPerImage:(NSUInteger)ac4_metal_update_image_bytes(pitch, hgt, bytes) /* phase132 */
                sourceSize:MTLSizeMake(w, hgt, 1)
                          toTexture:t destinationSlice:slice destinationLevel:mip
                  destinationOrigin:MTLOriginMake(0,0,0)];
    } else {
        [t replaceRegion:region mipmapLevel:mip slice:slice
               withBytes:data bytesPerRow:pitch
               bytesPerImage:(NSUInteger)ac4_metal_update_image_bytes(pitch, hgt, bytes)]; /* phase132 */
    }
}
void impl_copy(Ac4MetalHandle dst_h, Ac4MetalHandle src_h) {
    { Ac4MetalHandle hs[2] = {dst_h, src_h};
      flush_pending_clears_for(hs, 2); } /* round2 */
    @try { impl_copy_inner(dst_h, src_h); }
    @catch (NSException *e) { discard_cb_after_exception("copy", e); } }
void impl_copy_region(Ac4MetalHandle dst_h, uint32_t dst_sub,
                      uint32_t dx, uint32_t dy, uint32_t dz,
                      Ac4MetalHandle src_h, uint32_t src_sub,
                      const uint32_t box[6], bool has_box) {
    { Ac4MetalHandle hs[2] = {dst_h, src_h};
      flush_pending_clears_for(hs, 2); } /* round2 */
    @try { impl_copy_region_inner(dst_h, dst_sub, dx, dy, dz,
                                  src_h, src_sub, box, has_box); }
    @catch (NSException *e) { discard_cb_after_exception("copyRegion", e); } }
void impl_generate_mips(Ac4MetalHandle srv) {
    flush_pending_clears_for(&srv, 1); /* round2 */
    @try { impl_generate_mips_inner(srv); }
    @catch (NSException *e) { discard_cb_after_exception("generateMips", e); } }
void impl_clear_uav(Ac4MetalHandle uav, const uint32_t v[4], bool is_float) {
    flush_pending_clears_for(&uav, 1); /* round2 order */
    @try { impl_clear_uav_inner(uav, v, is_float); }
    @catch (NSException *e) { discard_cb_after_exception("clearUAV", e); } }
void impl_update(Ac4MetalHandle dst_h, uint32_t sub, const void *data,
                 size_t bytes, uint32_t row_pitch) {
    flush_pending_clears_for(&dst_h, 1); /* round2 order */
    @try { impl_update_inner(dst_h, sub, data, bytes, row_pitch); }
    @catch (NSException *e) { discard_cb_after_exception("update", e); } }
void replay(Ctx &c, const Cmd &cmd, bool encode = true) {
    auto &g581 = G; /* phase581: refs once */
    if (ac4_metal_copyreshot_local_nocopy(1)) g581.stats.copyreshot_local_nocopy++; else g581.stats.copyreshot_local_miss++;
    auto &st506 = g581.stats; /* phase506 */
    if (ac4_metal_replayhot_local_nocopy(encode))
        st506.replayhot_local_nocopy++;
    else st506.replayhot_local_miss++;
    /* Phase 58: deferred contexts record state only; encoding
     * happens at ExecuteCommandList. Before, deferred draws encoded
     * at record time AND the list handle was read from the wrong
     * FinishCommandList argument, so Execute found no list. */
    /* phase467 HARDER replay locals: cmd.type/stage/
     * slot re-read per bind slot, cmd.hs[i] up to
     * ~12x per slot, hs/words .size() per loop test
     * and per VP/SC/RT element. Hoist once; cmd is
     * const and unmutated during replay. */
    const int type467 = cmd.type;
    const int stage467 = cmd.stage;
    const uint32_t slot467 = cmd.slot;
    const size_t nhs467 = cmd.hs.size();
    const size_t nwords467 = cmd.words.size();
    if (ac4_metal_replay_local_nocopy(
            nhs467 || nwords467))
        st506.replay_local_nocopy++;
    else st506.replay_local_miss++;
    switch (type467) {
    case CT_SHADER: if (stage467>=0 && stage467<6) c.shader[stage467] = cmd.hs.empty()?0:cmd.hs[0]; break;
    case CT_CB: case CT_SRV: case CT_SAMPLER: case CT_UAV: {
        for (size_t i = 0; i < nhs467; i++) {
            const Ac4MetalHandle h467 = cmd.hs[i]; /*467*/
            uint32_t slot = slot467 + (uint32_t)i;
            if (type467 == CT_CB && stage467>=0 && stage467<6 && slot < 14) {
                CbBind &cur = c.cb[stage467][slot];
                /* phase386: identical handle already resolved
                 * = keep Res, refresh ring fields only. */
                if (ac4_metal_set_res_skip(cur.h == h467,
                        cur.res != nullptr ||
                            (!h467 && !cur.res), 1)) {
                    st506.set_res_skip++;
                    { id<MTLBuffer> nr416 = nil;
                      uint32_t no416 = 0; bool nv416 = false;
                      if (cur.res && cur.res->ring_valid) {
                          nr416 = cur.res->ring_buf;
                          no416 = cur.res->ring_offset;
                          nv416 = true; }
                      /* phase416: bump only on an actual
                       * VS/PS ring-snapshot change. */
                      if ((stage467 == AC4_STAGE_VS ||
                           stage467 == AC4_STAGE_PS) &&
                          (cur.ring != nr416 ||
                           cur.ring_off != no416 ||
                           cur.ring_valid != nv416))
                          c.cb_input_gen++;
                      /* phase418: CS twin for cs plan. */
                      if (stage467 == AC4_STAGE_CS &&
                          (cur.ring != nr416 ||
                           cur.ring_off != no416 ||
                           cur.ring_valid != nv416))
                          c.cs_input_gen++;
                      cur.ring = nr416; cur.ring_off = no416;
                      cur.ring_valid = nv416; }
                    continue;
                }
                st506.set_res_miss++;
                if (stage467 == AC4_STAGE_VS ||
                    stage467 == AC4_STAGE_PS)
                    c.cb_input_gen++; /* phase416 */
                if (stage467 == AC4_STAGE_CS)
                    c.cs_input_gen++; /* phase418 */
                CbBind b; b.h = h467;
                b.res = find_res(b.h); /* phase434 direct */
                if (ac4_metal_set_fill_nocopy(b.res != nullptr))
                    st506.set_fill_nocopy++;
                else st506.set_fill_miss++;
                if (b.res && b.res->ring_valid) { b.ring=b.res->ring_buf; b.ring_off=b.res->ring_offset; b.ring_valid=true; }
                cur = std::move(b);
            } else if (type467 == CT_SRV && stage467>=0 && stage467<6 && slot < 64) {
                if ((stage467 == AC4_STAGE_VS ||
                     stage467 == AC4_STAGE_PS) &&
                    c.srv[stage467][slot] != h467)
                    c.bind_input_gen++; /* phase382 */
                if (stage467 == AC4_STAGE_CS &&
                    c.srv[stage467][slot] != h467)
                    c.cs_input_gen++; /* phase393 */
                /* phase386: identical handle, complete cached
                 * Res+owner = no re-resolve (see header). */
                { const ResPtr &ur0 = c.srv_res[stage467][slot];
                  if (ac4_metal_set_res_skip(
                          c.srv[stage467][slot] == h467 &&
                              c.srv_res_h[stage467][slot] ==
                                  h467,
                          ur0 != nullptr ||
                              (!h467 && !ur0 &&
                               !c.srv_owner[stage467][slot]),
                          !ur0 || ur0->kind != RK_VIEW ||
                              c.srv_owner[stage467][slot] ||
                              !ur0->resource)) {
                      st506.set_res_skip++; continue; } }
                st506.set_res_miss++;
                if (stage467 == AC4_STAGE_CS)
                    c.cs_input_gen++; /* phase418 */
                c.srv[stage467][slot] = h467;
                c.srv_res[stage467][slot] = /* phase434 */
                    h467 ? find_res(h467) : nullptr;
                { const Res *ur = c.srv_res[stage467][slot].get();
                  if (ac4_metal_set_fill_nocopy(ur != nullptr))
                      st506.set_fill_nocopy++;
                  else st506.set_fill_miss++;
                  c.srv_owner[stage467][slot] =
                      (ur && ur->kind == RK_VIEW)
                          ? find_res(ur->resource)
                          : c.srv_res[stage467][slot]; }
                c.srv_res_h[stage467][slot] = h467;
            }
            else if (type467 == CT_SAMPLER && stage467>=0 && stage467<6 && slot < 16) {
                if ((stage467 == AC4_STAGE_VS ||
                     stage467 == AC4_STAGE_PS) &&
                    c.sampler[stage467][slot] != h467)
                    c.bind_input_gen++; /* phase382 */
                if (stage467 == AC4_STAGE_CS &&
                    c.sampler[stage467][slot] != h467)
                    c.cs_input_gen++; /* phase418 */
                if (ac4_metal_set_res_skip( /* phase386 */
                        c.sampler[stage467][slot] == h467 &&
                            c.sampler_res_h[stage467][slot] ==
                                h467,
                        c.sampler_res[stage467][slot] != nullptr ||
                            (!h467 &&
                             !c.sampler_res[stage467][slot]), 1)) {
                    st506.set_res_skip++; continue; }
                st506.set_res_miss++;
                if (stage467 == AC4_STAGE_CS)
                    c.cs_input_gen++; /* phase418 */
                c.sampler[stage467][slot] = h467;
                c.sampler_res[stage467][slot] = /* phase365 */
                    h467 ? find_res(h467) : nullptr;
                c.sampler_res_h[stage467][slot] = h467;
            }
            else if (type467 == CT_UAV && slot < 64) {
                if (c.cs_uav[slot] != h467)
                    c.cs_input_gen++; /* phase393 */
                { const ResPtr &ur0 = c.cs_uav_res[slot];
                  if (ac4_metal_set_res_skip( /* phase386 */
                          c.cs_uav[slot] == h467 &&
                              c.cs_uav_res_h[slot] == h467,
                          ur0 != nullptr ||
                              (!h467 && !ur0 &&
                               !c.cs_uav_owner[slot]),
                          !ur0 || ur0->kind != RK_VIEW ||
                              c.cs_uav_owner[slot] ||
                              !ur0->resource)) {
                      st506.set_res_skip++; continue; } }
                st506.set_res_miss++;
                c.cs_input_gen++; /* phase418 re-resolve */
                c.cs_uav[slot] = h467;
                c.cs_uav_res[slot] = /* phase434 */
                    h467 ? find_res(h467) : nullptr;
                { const Res *ur = c.cs_uav_res[slot].get();
                  if (ac4_metal_set_fill_nocopy(ur != nullptr))
                      st506.set_fill_nocopy++;
                  else st506.set_fill_miss++;
                  c.cs_uav_owner[slot] =
                      (ur && ur->kind == RK_VIEW)
                          ? find_res(ur->resource)
                          : c.cs_uav_res[slot]; }
                c.cs_uav_res_h[slot] = h467;
            }
        } break; }
    case CT_LAYOUT: c.layout = cmd.hs.empty()?0:cmd.hs[0]; break;
    case CT_VB:
        for (size_t i = 0; i < nhs467 && slot467 + i < 16; i++) {
            const Ac4MetalHandle h467 = cmd.hs[i]; /*467v*/
            const uint32_t vslot467 = slot467 + (uint32_t)i;
            /* phase386: identical handle + held owner Res =
             * keep Res, stride/offset still write below. */
            if (ac4_metal_set_res_skip(
                    c.vb[vslot467].h == h467,
                    c.vb[vslot467].res != nullptr ||
                        (!h467 && !c.vb[vslot467].res), 1))
                st506.set_res_skip++;
            else { st506.set_res_miss++;
                c.vb_input_gen++; /* phase395 */
                c.vb[vslot467].h = h467;
                c.vb[vslot467].res.reset(); /* phase436 */
                buf_of(h467, &c.vb[vslot467].res);
                if (ac4_metal_vb_ib_fill_nocopy(
                        c.vb[vslot467].res != nullptr))
                    st506.vb_ib_fill_nocopy++;
                else st506.vb_ib_fill_miss++; }
            { uint32_t ns409 = i < nwords467/2
                  ? cmd.words[i] : 0;
              if (c.vb[vslot467].stride != ns409)
                  c.vb_input_gen++; /* phase409 */
              c.vb[vslot467].stride = ns409; }
            { uint32_t no410 = nwords467/2 + i <
                      nwords467
                  ? cmd.words[nwords467/2 + i] : 0;
              if (c.vb[vslot467].offset != no410)
                  c.vb_input_gen++; /* phase410 */
              c.vb[vslot467].offset = no410; }
        } break;
    case CT_IB: { Ac4MetalHandle nih = cmd.hs.empty()?0:cmd.hs[0];
        /* phase386: identical handle + held owner Res. */
        if (ac4_metal_set_res_skip(c.ib == nih &&
                c.ib_res_h == nih,
                c.ib_res != nullptr || (!nih && !c.ib_res), 1))
            st506.set_res_skip++;
        else { st506.set_res_miss++;
            c.ib = nih;
            c.ib_res.reset(); /* phase436 direct fill */
            buf_of(c.ib, &c.ib_res);
            if (ac4_metal_vb_ib_fill_nocopy(
                    c.ib_res != nullptr))
                st506.vb_ib_fill_nocopy++;
            else st506.vb_ib_fill_miss++;
            c.ib_res_h = c.ib; }
        c.ib_format = cmd.a[0]; c.ib_offset = cmd.a[1]; } break;
    case CT_TOPO: c.topology = cmd.a[0]; break;
    case CT_RT: {
        /* Round3 OM dedup: guest re-sets identical targets
         * (0.90 OMSet #202000); unchanged = no state write. */
        uint32_t nn = std::min<uint32_t>(cmd.a[0], 8);
        Ac4MetalHandle nd = nhs467 > 8 ? cmd.hs[8] : 0;
        bool same = nn == c.nrtv && nd == c.dsv;
        for (uint32_t i = 0; same && i < 8; i++)
            if (c.rtv[i] != (i < nhs467 ? cmd.hs[i] : 0))
                same = false;
        if (same) { st506.om_dedup++; break; }
        c.rt_input_gen++; /* phase407 */
        c.nrtv = nn;
        for (uint32_t i = 0; i < 8; i++) c.rtv[i] = i < nhs467 ? cmd.hs[i] : 0;
        c.dsv = nd; break; }
    case CT_BLEND: { /* phase403 fx-gen bump on change */
        Ac4MetalHandle nb403 = cmd.hs.empty()?0:cmd.hs[0];
        if (c.blend != nb403 ||
            memcmp(c.blend_factor, cmd.f.data(),
                   sizeof c.blend_factor))
            c.fx_input_gen++;
        c.blend = nb403; c.sample_mask = cmd.a[0];
        for (int i=0;i<4;i++) c.blend_factor[i] = cmd.f[i]; break; }
    case CT_DEPTH: { /* phase403 */
        Ac4MetalHandle nd403 = cmd.hs.empty()?0:cmd.hs[0];
        if (c.depth != nd403 || c.stencil_ref != cmd.a[0])
            c.fx_input_gen++;
        c.depth = nd403; c.stencil_ref = cmd.a[0]; break; }
    case CT_RASTER: { /* phase403 */
        Ac4MetalHandle nr403 = cmd.hs.empty()?0:cmd.hs[0];
        if (c.raster != nr403) c.fx_input_gen++;
        c.raster = nr403; break; }
    case CT_VP: { /* floats bit-cast into words */
        uint32_t nn403 = std::min<uint32_t>(cmd.a[0], 16);
        /* phase403: fx reads nvp + vp[0] only; a zero
         * count leaves vp[0] stale exact prior. */
        bool ch403 = nn403 != c.nvp;
        for (int j=0;j<6 && nn403 && !ch403;j++) {
            uint32_t u = (uint32_t)j < nwords467
                ? cmd.words[j] : 0, old403;
            memcpy(&old403, &c.vp[0][j], 4);
            if (u != old403) ch403 = true;
        }
        if (ch403) c.fx_input_gen++;
        c.nvp = nn403;
        for (uint32_t i=0;i<c.nvp;i++) for (int j=0;j<6;j++) {
            uint32_t u = (i*6+j) < nwords467 ? cmd.words[i*6+j] : 0;
            memcpy(&c.vp[i][j], &u, 4);
        }
        break; }
    case CT_SC: { /* phase403: fx reads nsc + sc[0] */
        uint32_t nn403 = std::min<uint32_t>(cmd.a[0], 16);
        bool ch403 = nn403 != c.nsc;
        for (int j=0;j<4 && nn403 && !ch403;j++) {
            int32_t v = (uint32_t)j < nwords467
                ? (int32_t)cmd.words[j] : 0;
            if (v != c.sc[0][j]) ch403 = true;
        }
        if (ch403) c.fx_input_gen++;
        c.nsc = nn403;
        for (uint32_t i=0;i<c.nsc;i++) for (int j=0;j<4;j++)
            c.sc[i][j] = (i*4+j) < nwords467 ? (int32_t)cmd.words[i*4+j] : 0;
        break; }
    case CT_CLEAR_RTV: if (encode) impl_clear_rtv(c, cmd.hs.empty()?0:cmd.hs[0], cmd.f.data()); break;
    case CT_CLEAR_DSV: if (encode) impl_clear_dsv(c, cmd.hs.empty()?0:cmd.hs[0], cmd.a[0], cmd.f[0], cmd.a[1]); break;
    case CT_DRAW: if (encode) impl_draw(c, cmd.a[0], cmd.a[1], 1, 0, false, 0, 0, 0); break;
    case CT_DRAW_IDX: if (encode) impl_draw(c, 0, 0, 1, 0, true, cmd.a[0], cmd.a[1], cmd.i0); break;
    case CT_DRAW_INST: if (encode) impl_draw(c, cmd.a[0], cmd.a[2], cmd.a[1], cmd.a[3], false, 0, 0, 0); break;
    case CT_DRAW_IDX_INST: if (encode) impl_draw(c, 0, 0, cmd.a[1], cmd.a[3], true, cmd.a[0], cmd.a[2], cmd.i0); break;
    case CT_DISPATCH: if (encode) impl_dispatch(c, cmd.a[0], cmd.a[1], cmd.a[2]); break;
    case CT_COPY: if (encode && nhs467>=2) impl_copy(cmd.hs[0], cmd.hs[1]); break;
    case CT_UPDATE:
        if (encode && !cmd.hs.empty())
            impl_update(cmd.hs[0], cmd.a[0], cmd.bytes.data(),
                        cmd.bytes.size(), cmd.a[1]);
        break;
    case CT_COPY_REGION:
        if (encode && nhs467 >= 2 && nwords467 >= 12)
            impl_copy_region(cmd.hs[0], cmd.words[0], cmd.words[1],
                             cmd.words[2], cmd.words[3], cmd.hs[1],
                             cmd.words[4], &cmd.words[6],
                             cmd.words[5] != 0);
        break;
    case CT_RESOLVE:
        if (encode && nhs467 >= 2 && nwords467 >= 2)
            impl_resolve(cmd.hs[0], cmd.words[0], cmd.hs[1], cmd.words[1]);
        break;
    case CT_GEN_MIPS:
        if (encode && !cmd.hs.empty()) impl_generate_mips(cmd.hs[0]);
        break;
    case CT_CLEAR_UAV:
        if (encode && !cmd.hs.empty() && nwords467 >= 4)
            impl_clear_uav(cmd.hs[0], cmd.words.data(), cmd.a[0] != 0);
        break;
    case CT_RT_UAV: {
        if (!cmd.a[3]) { /* not KEEP_RENDER_TARGETS */
            /* phase407: bump only on an actual change. */
            { uint32_t nn407 =
                  std::min<uint32_t>(cmd.a[0], 8);
              Ac4MetalHandle nd407 =
                  nhs467 > 8 ? cmd.hs[8] : 0;
              bool ch407 = nn407 != c.nrtv ||
                  nd407 != c.dsv;
              for (uint32_t i = 0; !ch407 && i < 8; i++)
                  if (c.rtv[i] !=
                      (i < nhs467 ? cmd.hs[i] : 0))
                      ch407 = true;
              if (ch407) c.rt_input_gen++; }
            c.nrtv = std::min<uint32_t>(cmd.a[0], 8);
            for (uint32_t i = 0; i < 8; i++)
                c.rtv[i] = i < nhs467 ? cmd.hs[i] : 0;
            c.dsv = nhs467 > 8 ? cmd.hs[8] : 0;
        }
        for (uint32_t i = 0; i < cmd.a[2] && cmd.a[1] + i < 64; i++) {
            Ac4MetalHandle nu = 9 + i < nhs467 ? cmd.hs[9 + i] : 0;
            /* Phase84 verdict: would this OM bind have clobbered
             * a live CS UAV in the old shared array? */
            if (c.cs_uav[cmd.a[1] + i] && c.cs_uav[cmd.a[1] + i] != nu)
                st506.om_uav_would_clobber_cs++;
            if (c.om_uav[cmd.a[1] + i] != nu)
                c.bind_input_gen++; /* phase382 */
            /* phase386/391: same handle already bound
             * = no state change (no OM Res cache to
             * refill after the 362 undo). */
            if (c.om_uav[cmd.a[1] + i] == nu) {
                st506.set_res_skip++; continue; }
            st506.set_res_miss++;
            c.om_uav[cmd.a[1] + i] = nu;
        }
        break; }
    case CT_CLEAR_STATE: {
        bool def = c.deferred;
        std::vector<Cmd> log = std::move(c.log);
        c = Ctx{}; c.deferred = def; c.log = std::move(log);
        break; }
    }
}
Cmd make_cmd(int type, int stage, uint32_t slot,
             const Ac4MetalHandle *hs, uint32_t n) {
    Cmd cmd; cmd.type = type; cmd.stage = stage; cmd.slot = slot;
    if (hs && n) { if (ac4_metal_cmdhshot_local_nocopy(1)) G.stats.cmdhshot_local_nocopy++; else G.stats.cmdhshot_local_miss++; if (ac4_metal_cmdhshot_maybe(1)) { if (ac4_metal_cmdhsresizehot_local_nocopy(1)) G.stats.cmdhsresizehot_local_nocopy++; else G.stats.cmdhsresizehot_local_miss++; if (ac4_metal_cmdhsresizehot_maybe(cmd.hs.size() != n ? 1 : 0)) cmd.hs.resize(n); /*888 same-size skip*/ memcpy(cmd.hs.data(), hs, (size_t)n * sizeof(Ac4MetalHandle)); } } /*734*/
    return cmd;
}
void apply_and_record(Ac4MetalHandle ctx_h, Cmd cmd) {
    auto &g587 = G; /* phase587: refs once */
    if (ac4_metal_lastghot_local_nocopy(1)) g587.stats.lastghot_local_nocopy++; else g587.stats.lastghot_local_miss++;
    auto &st523 = g587.stats; /* phase523 */
    Ctx *c = find_ctx_raw(ctx_h); /* phase433 */
    if (c->deferred) {
        replay(*c, cmd, false);
        if (cmd.type == CT_DRAW || cmd.type == CT_DRAW_IDX ||
            cmd.type == CT_DRAW_INST || cmd.type == CT_DRAW_IDX_INST ||
            cmd.type == CT_DISPATCH)
            st523.deferred_recorded++;
        record(*c, std::move(cmd));
        return;
    }
    replay(*c, cmd, true);
    /* Phase93: immediate commands are encoded now and the log
     * was cleared at every present/flush without ever being
     * replayed (only deferred FinishCommandList consumes a
     * log; D3D11 immediate contexts cannot finish lists).
     * Recording allocated a Cmd+vectors per D3D call for
     * nothing at ~10k calls/frame scene. Deferred unchanged. */
}
} /* namespace */

extern "C" {

uint64_t ac4_metal_pipeline_key_hash(const Ac4PipelineKey *k) {
    if (!k) return 0;
    uint64_t h = 1469598103934665603ull; /* FNV-1a 64, word-wise
     * (round3: was byte loop, 56 iter/draw; hash is internal
     * only -- recipes store the key, hash recomputed). */
    auto mix = [&h](uint32_t v) { h ^= v; h *= 1099511628211ull;
                                  h ^= h >> 29; };
    mix(k->vs_fnv); mix(k->ps_fnv); mix(k->cs_fnv); mix(k->layout_fnv);
    for (int i = 0; i < 8; i++) mix(k->rt_formats[i]);
    mix(k->ds_format); mix(k->state_fnv);
    return h ? h : 1;
}
int ac4_metal_is_apple(void) { return 1; }

int ac4_metal_init(const Ac4MetalConfig *cfg) {
    auto &g568 = G; /* phase568: refs once */
    if (ac4_metal_initshuthot_local_nocopy(cfg != nullptr)) g568.stats.initshuthot_local_nocopy++; else g568.stats.initshuthot_local_miss++;
    auto &st523 = g568.stats; /* phase523 */
    AC4_LOCK();
    if (g568.inited) return 0;
    g568.cfg = cfg ? *cfg : Ac4MetalConfig{};
    uint32_t maxlive480 = g568.cfg.max_live_pipelines; /*480*/
    if (!maxlive480) maxlive480 = g568.cfg.max_live_pipelines = 4096;
    st523.pipe_cap = maxlive480;
    uint32_t cbring480 = g568.cfg.cb_ring_mb;
    if (!cbring480) cbring480 = g568.cfg.cb_ring_mb = 32;
    g568.archive_path = g568.cfg.archive_path ? g568.cfg.archive_path : "";
    g568.msl_dir = g568.cfg.msl_dir ? g568.cfg.msl_dir : "";
    g568.recipes_seed_path = g568.cfg.recipes_seed_path
        ? g568.cfg.recipes_seed_path : ""; /* phase88 */
    auto dev480 = MTLCreateSystemDefaultDevice(); /*480*/
    g568.device = dev480;
    if (!dev480) { ac4_bake_log("Metal device nil"); fprintf(stderr, "[ac4-metal] no Metal device\n"); return -1; }
    g568.queue = [dev480 newCommandQueue];
    if (!g568.queue) return -1;
    for (int i = 0; i < 3; i++) g568.ring_inflight[i].store(0);
    uint32_t ringseg480 = std::max(1u, cbring480 / 3) * 1024u * 1024u;
    g568.ring_seg_bytes = ringseg480; /*480*/
    for (int i = 0; i < 3; i++)
        /* phase114: ring slices are manually lifetime-tracked
         * (segment rotation + ring_inflight + completion
         * watermark; overflow recycle after done+3 presents).
         * Hazard tracking on top serializes every CB that
         * touches a segment behind prior CBs (1.12 scene CB
         * gpu 3.8-7.1s, binds~10k, maps_pf3102). Untracked:
         * manual tracking is the guard, exact prior slices. */
        g568.ring[i] = [dev480 newBufferWithLength:ringseg480
            options:MTLResourceStorageModeShared |
                    MTLResourceHazardTrackingModeUntracked];
    /* Phase 74: 64KB placeholder = 4096 float4. CS rain/fog
     * shaders write u*_buf[thread/cb index]; an unbound or
     * mis-slotted UAV landing on the placeholder writes past
     * 64KB = GPU page fault (0.72 first fault = first dispatch
     * frame presents=2499, then queue poisoned/black). 16MB
     * zero guard absorbs those indices; real binds overwrite. */
    auto phbuf480 = [dev480 newBufferWithLength:(16u<<20)
        options:MTLResourceStorageModeShared]; /*480*/
    g568.placeholder_buf = phbuf480;
    if (phbuf480) memset(phbuf480.contents, 0, 16u<<20);
    { MTLTextureDescriptor *ptd = [MTLTextureDescriptor
          texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm
          width:512 height:512 mipmapped:NO];
      ptd.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
      ptd.storageMode = MTLStorageModeShared;
      @try { g568.placeholder_tex = [dev480 newTextureWithDescriptor:ptd]; }
      @catch (NSException *e) { g568.placeholder_tex = nil; }
      /* zero-filled by allocation; no replaceRegion needed */ }
    { /* Phase 76: 3D placeholder sized to the fog volume grid
       * (160x96x128 dispatch extent in 0.74 log) so unbound/wrong-
       * class texture3d writes stay in-bounds. BGRA8, ~7.9MB. */
      MTLTextureDescriptor *vtd = [[MTLTextureDescriptor alloc] init];
      vtd.textureType = MTLTextureType3D;
      vtd.pixelFormat = MTLPixelFormatBGRA8Unorm;
      vtd.width = 160; vtd.height = 96; vtd.depth = 128; /* phase84: 0.81 fog dispatch threads 160x92x128, real volume 160x90x128; depth64 left z64..127 writes OOB */
      vtd.mipmapLevelCount = 1; vtd.arrayLength = 1; vtd.sampleCount = 1;
      vtd.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
      vtd.storageMode = MTLStorageModeShared;
      @try { g568.placeholder_tex3d = [dev480 newTextureWithDescriptor:vtd]; }
      @catch (NSException *e) { g568.placeholder_tex3d = nil; } }
    { /* Phase77 ms/cube/array placeholders (4x4, zero). */
      MTLTextureDescriptor *md = [[MTLTextureDescriptor alloc] init];
      md.textureType = MTLTextureType2DMultisample;
      md.pixelFormat = MTLPixelFormatBGRA8Unorm;
      md.width = 4; md.height = 4; md.mipmapLevelCount = 1;
      md.arrayLength = 1; md.sampleCount = 4;
      md.usage = MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget;
      md.storageMode = MTLStorageModePrivate;
      @try { g568.placeholder_ms_tex = [dev480 newTextureWithDescriptor:md]; }
      @catch (NSException *e) { g568.placeholder_ms_tex = nil; }
      MTLTextureDescriptor *cd = [[MTLTextureDescriptor alloc] init];
      cd.textureType = MTLTextureTypeCube;
      cd.pixelFormat = MTLPixelFormatBGRA8Unorm;
      cd.width = 4; cd.height = 4; cd.mipmapLevelCount = 1;
      cd.arrayLength = 1; cd.sampleCount = 1;
      cd.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
      cd.storageMode = MTLStorageModeShared;
      @try { g568.placeholder_cube_tex = [dev480 newTextureWithDescriptor:cd]; }
      @catch (NSException *e) { g568.placeholder_cube_tex = nil; }
      MTLTextureDescriptor *ad2 = [[MTLTextureDescriptor alloc] init];
      ad2.textureType = MTLTextureType2DArray;
      ad2.pixelFormat = MTLPixelFormatBGRA8Unorm;
      ad2.width = 4; ad2.height = 4; ad2.mipmapLevelCount = 1;
      ad2.arrayLength = 1; ad2.sampleCount = 1;
      ad2.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
      ad2.storageMode = MTLStorageModeShared;
      @try { g568.placeholder_array_tex = [dev480 newTextureWithDescriptor:ad2]; }
      @catch (NSException *e) { g568.placeholder_array_tex = nil; } }
    std::vector<uint32_t> dw; if (ac4_metal_defstatewordshot_local_nocopy(1)) g568.stats.defstatewordshot_local_nocopy++; else g568.stats.defstatewordshot_local_miss++; if (ac4_metal_defstatewordshot_maybe(1)) { static const uint32_t dw750t[14] = {1,1,2,0,0xff,0xff,1,1,1,8,1,1,1,8}; if (ac4_metal_defdwresizehot_local_nocopy(1)) g568.stats.defdwresizehot_local_nocopy++; else g568.stats.defdwresizehot_local_miss++; if (ac4_metal_defdwresizehot_maybe(dw.size() != 14 ? 1 : 0)) dw.resize(14); /*893 same-size skip*/ memcpy(dw.data(), dw750t, sizeof dw750t); } /*750 identical words*/
    g568.default_depth = make_depth_state(dw);
    std::vector<uint32_t> sw; if (ac4_metal_defstatewordshot_maybe(1)) { static const uint32_t sw750t[13] = {0x15,3,3,3,0,1,2,0,0,0,0,0,0x7f7fffff}; if (ac4_metal_defswresizehot_local_nocopy(1)) g568.stats.defswresizehot_local_nocopy++; else g568.stats.defswresizehot_local_miss++; if (ac4_metal_defswresizehot_maybe(sw.size() != 13 ? 1 : 0)) sw.resize(13); /*894 same-size skip*/ memcpy(sw.data(), sw750t, sizeof sw750t); } /*750 identical words*/
    g568.default_sampler = make_sampler_state(sw);
    { /* Phase 63 class-correct placeholders (see load_shader_function) */
      MTLTextureDescriptor *dtd = [MTLTextureDescriptor
          texture2DDescriptorWithPixelFormat:(MTLPixelFormat)AC4_MTL_DEPTH32_FLOAT
          width:1 height:1 mipmapped:NO];
      dtd.usage = MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget;
      dtd.storageMode = MTLStorageModePrivate;
      @try { g568.placeholder_depth_tex = [dev480 newTextureWithDescriptor:dtd]; }
      @catch (NSException *e) { g568.placeholder_depth_tex = nil; }
      MTLSamplerDescriptor *csd = [[MTLSamplerDescriptor alloc] init];
      csd.minFilter = MTLSamplerMinMagFilterLinear;
      csd.magFilter = MTLSamplerMinMagFilterLinear;
      csd.mipFilter = MTLSamplerMipFilterNearest;
      csd.sAddressMode = MTLSamplerAddressModeClampToEdge;
      csd.tAddressMode = MTLSamplerAddressModeClampToEdge;
      csd.compareFunction = MTLCompareFunctionLessEqual;
      @try { g568.placeholder_cmp_sampler =
                 [dev480 newSamplerStateWithDescriptor:csd]; }
      @catch (NSException *e) { g568.placeholder_cmp_sampler = nil; } }
    if (!g568.archive_path.empty()) {
        if (@available(iOS 14.0, macOS 11.0, *)) {
            MTLBinaryArchiveDescriptor *ad = [[MTLBinaryArchiveDescriptor alloc] init];
            if (ac4_metal_archloadpathstrhot_local_nocopy(1)) st523.archloadpathstrhot_local_nocopy++; else st523.archloadpathstrhot_local_miss++; NSString *path = ac4_metal_archloadpathstrhot_maybe(1) ? [[NSString alloc] initWithBytes:g568.archive_path.data() length:g568.archive_path.size() encoding:NSUTF8StringEncoding] : [NSString stringWithUTF8String:g568.archive_path.c_str()]; /*832 known length, identical path*/
            NSFileManager *fm480 = [NSFileManager defaultManager]; /*480*/
            if (::access(g568.archive_path.c_str(), F_OK) == 0) /*598*/
                ad.url = [NSURL fileURLWithPath:path];
            NSError *err = nil;
            g568.archive = [dev480 newBinaryArchiveWithDescriptor:ad error:&err];
            if (!g568.archive) { ac4_bake_log("binary archive failed err=%s",err?err.localizedDescription.UTF8String:"?");
                [fm480 removeItemAtPath:path error:nil];
                ad.url=nil; err=nil;
                @try { g568.archive=[dev480 newBinaryArchiveWithDescriptor:ad error:&err]; } @catch(NSException*e){ g568.archive=nil; }
                logf_throttled("binary archive load failed; fresh archive"); }
            /* Round10 archive size model: log bytes at load so
             * serialize cost (whole-file write) is judgeable. */
            uint64_t archbytes480 = 0; /*598 stat, was attrs dict*/
            { struct stat sb598; if (::stat(g568.archive_path.c_str(),
                  &sb598) == 0) archbytes480 =
                  (uint64_t)sb598.st_size; }
            st523.archive_bytes = archbytes480;
            if (!archbytes480) g568.archive_dirty.store(1);
            ac4_bake_log("binary archive bytes=%llu",
                (unsigned long long)archbytes480);
        }
    }
    g568.inited = true;
    fprintf(stderr, "[ac4-metal] init device=%s ring=%uMBx3 pipelines<=%u "
            "ph_buf=%d ph_tex=%d ph_depth=%d ph_cmp=%d\n",
            dev480.name.UTF8String, ringseg480 >> 20, maxlive480, /*480*/
            g568.placeholder_buf?1:0, g568.placeholder_tex?1:0,
            g568.placeholder_depth_tex?1:0, g568.placeholder_cmp_sampler?1:0);
    return 0;
}
void ac4_metal_shutdown(void) {
    auto &g568 = G; /* phase568: refs once */
    if (ac4_metal_initshuthot_local_nocopy(1)) g568.stats.initshuthot_local_nocopy++; else g568.stats.initshuthot_local_miss++;
    AC4_LOCK();
    if (!g568.inited) return;
    commit_cb(true);
    archive_serialize();
    if (ac4_metal_shutclearhot_local_nocopy(1)) g568.stats.shutclearhot_local_nocopy++; else g568.stats.shutclearhot_local_miss++; if (ac4_metal_shutclearhot_maybe(g568.res.empty() ? 1 : 0)) g568.res.clear(); if (ac4_metal_shutclearhot_maybe(g568.ctxs.empty() ? 1 : 0)) g568.ctxs.clear(); if (ac4_metal_shutclearhot_maybe(g568.lists.empty() ? 1 : 0)) g568.lists.clear(); if (ac4_metal_shutclearhot_maybe(g568.pipelines.empty() ? 1 : 0)) g568.pipelines.clear(); /*725*/
    g568.pso_plan_valid = false; g568.pso_plan_pso = nil; /* phase384 */
    g568.guard_plan_valid = false; /* phase385 */
    g568.eff_plan_valid = false; /* phase387 */
    for (int i = 0; i < 8; i++) g568.eff_plan_tex[i] = nil;
    g568.eff_plan_ds_tex = nil;
    g568.cs_plan_valid = false; /* phase388 */
    g568.cstail_valid = false; /* phase389 */
    g568.clr_scan_valid = false; /* phase390 */
    g568.cs_clr_scan_valid = false; /* phase393 */
    g568.vbmin_plan_valid = false; /* phase395 */
    g568.eff_clr_valid = false; /* phase397 */
    g568.hz_valid = false; /* phase401 */
    g568.scene_verdict_valid = false; /* phase417 */
    for (int i = 0; i < 14; i++)
        g568.cs_plan_cb_buf[i] = g568.cs_plan_cb_note[i] = nil;
    for (int i = 0; i < 31; i++)
        g568.cs_plan_srv_tex[i] = nil, g568.cs_plan_srv_buf[i] = nil;
    for (int i = 0; i < 15; i++)
        g568.cs_plan_uav_tex[i] = nil, g568.cs_plan_uav_buf[i] = nil;
    for (int i = 0; i < 16; i++)
        g568.cs_plan_samp_state[i] = nil;
    if (ac4_metal_shutclearhot_maybe(g568.state_cache.empty() ? 1 : 0)) g568.state_cache.clear(); /*725 round20*/
    g568.ib_cache_h = 0; g568.ib_cache_res = 0; g568.ib_cache_buf = nil;
    g568.ib_cache_guest_len = 0; /* phase126 */
    find_ctx_cache_clear();
    if (ac4_metal_shutclearhot_maybe(g568.fn_by_fnv.empty() ? 1 : 0)) g568.fn_by_fnv.clear(); g568.archive = nil; /*725*/ g568.layer = nil;
    for (int i = 0; i < 3; i++) g568.ring[i] = nil;
    g568.queue = nil; g568.device = nil; g568.inited = false;
}
void ac4_metal_set_drawable_source(void *cametal_layer) {
    auto &g579 = G; /* phase579: refs once */
    AC4_LOCK();
    if (ac4_metal_tailbindhot_local_nocopy(1)) g579.stats.tailbindhot_local_nocopy++; else g579.stats.tailbindhot_local_miss++;
    CAMetalLayer *layer471 =
        (__bridge CAMetalLayer *)cametal_layer; /*471*/
    g579.layer = layer471;
    if (layer471) {
        /* Phase 58 present lifetime: 2 drawables max and a timeout
         * so nextDrawable can never park the guest thread forever
         * when the GPU/compositor stalls (crash-after-presents
         * class). Nil drawable = skip blit, still commit. */
        /* Round7: round6 present bound 2 assumed the default
         * 3-drawable pool (one spare); pool was capped 2 here,
         * so 2 queued blits + compositor hold could block
         * nextDrawable (timeout) holding g_mu. Pool 3 restores
         * the modelled spare (+~3MB at 1152x648). */
        layer471.maximumDrawableCount = 3;
        layer471.allowsNextDrawableTimeout = YES;
        auto dev480 = g579.device; if (dev480) layer471.device = dev480; /*480*/
        if (!layer471.pixelFormat) layer471.pixelFormat = MTLPixelFormatBGRA8Unorm;
    }
}
void ac4_metal_set_background(int background) {
    auto &g587 = G; /* phase587: refs once */
    if (ac4_metal_lastghot_local_nocopy(1)) g587.stats.lastghot_local_nocopy++; else g587.stats.lastghot_local_miss++;
    auto &st523 = g587.stats; /* phase523 */
    int bg480 = background ? 1 : 0; /*480: was x3*/
    int was = g587.background.exchange(bg480);
    if (was != bg480)
        fprintf(stderr, "[ac4-metal] background=%d presents=%llu\n",
                bg480,
                (unsigned long long)st523.presents);
    /* Phase 61: flag only, never AC4_LOCK from the main thread.
     * Guest present holds the lock across nextDrawable; main
     * blocking on it during resign-active can stall the very
     * runloop the compositor needs. Guest commit/present check
     * the flag and discard encoded work themselves. */
}
void ac4_metal_create_swapchain(Ac4MetalHandle h, const Ac4SwapDesc *d) {
    auto &g578 = G; /* phase578: refs once */
    auto &st523 = g578.stats; /* phase523 */
    AC4_LOCK(); if (!g578.inited || !d) return;
    if (ac4_metal_ccupdhot_local_nocopy(1)) g578.stats.ccupdhot_local_nocopy++; else g578.stats.ccupdhot_local_miss++;
    auto r = std::make_shared<Res>(); r->kind = RK_SWAP; r->sdesc = *d;
    int astc = 0;
    /* phase471: d->width/height 3x each and
     * r->mtl_format 4x -> locals once. */
    uint32_t dw471 = d->width, dh471 = d->height;
    uint32_t fmt471 = ac4_metal_format_map(d->format, &astc);
    if (!fmt471) fmt471 = AC4_MTL_BGRA8_UNORM;
    r->mtl_format = fmt471;
    uint32_t w = std::min(4096u, std::max(1u, dw471));
    uint32_t ht = std::min(4096u, std::max(1u, dh471));
    if (w != dw471 || ht != dh471)
        logf_throttled("swapchain size clamped", dw471, dh471);
    MTLTextureDescriptor *td = [MTLTextureDescriptor
        texture2DDescriptorWithPixelFormat:(MTLPixelFormat)fmt471
        width:w height:ht mipmapped:NO];
    td.textureType = MTLTextureType2D; td.sampleCount = 1;
    td.mipmapLevelCount = 1; td.arrayLength = 1;
    td.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
    td.storageMode = MTLStorageModeShared;
    @try { r->tex = [g578.device newTextureWithDescriptor:td]; }
    @catch (NSException *e) {
        fprintf(stderr, "[metal] swapchain tex exception: %s\n",
                e.reason ? e.reason.UTF8String : "?");
        r->tex = nil;
    }
    CAMetalLayer *layer471 = g578.layer; /* phase471 */
    if (ac4_metal_swap_local_nocopy(layer471 != nil))
        st523.swap_local_nocopy++;
    else st523.swap_local_miss++;
    if (layer471) {
        layer471.pixelFormat = (MTLPixelFormat)fmt471;
        layer471.drawableSize = CGSizeMake(w, ht);
    }
    g578.swapchain_h = h; /* phase59 */
    st523.swap_w = w; st523.swap_h = ht; /* phase85 preset proof */
    note_res_replace(h, r); if (ac4_metal_resassignhot_local_nocopy(1)) g578.stats.resassignhot_local_nocopy++; else g578.stats.resassignhot_local_miss++; if (ac4_metal_resstoreassignhot_local_nocopy(1)) g578.stats.resstoreassignhot_local_nocopy++; else g578.stats.resstoreassignhot_local_miss++; if (ac4_metal_resstoreassignhot_maybe(1)) g578.res[h] = r; else g578.res.insert_or_assign(h, r); /*882 identical store*/ /*797*/
}
void ac4_metal_swapchain_resize(Ac4MetalHandle h, uint32_t w, uint32_t ht) {
    AC4_LOCK();
    ResPtr r = find_res(h);
    /* phase471: kind/view_kind/resource locals. */
    int kind471 = r ? (int)r->kind : -1;
    if (r && kind471 == RK_VIEW && r->view_kind == 4) {
        h = r->resource; r = find_res(h);
        kind471 = r ? (int)r->kind : -1;
    }
    if (!r || kind471 != RK_SWAP) return;
    Ac4SwapDesc d = r->sdesc; d.width = w; d.height = ht;
    end_encoders();
    ac4_metal_create_swapchain(h, &d); /* recursive mutex: safe */
}
void ac4_metal_swapchain_resize2(Ac4MetalHandle h, uint32_t w,
    uint32_t ht, uint32_t format, uint32_t buffer_count,
    uint32_t flags) {
    AC4_LOCK();
    ResPtr r = find_res(h);
    /* phase471: kind/view_kind/resource locals. */
    int kind471 = r ? (int)r->kind : -1;
    if (r && kind471 == RK_VIEW && r->view_kind == 4) {
        h = r->resource; r = find_res(h);
        kind471 = r ? (int)r->kind : -1;
    }
    if (!r || kind471 != RK_SWAP) return;
    Ac4SwapDesc d = r->sdesc; d.width = w; d.height = ht;
    if (format) d.format = format;
    if (buffer_count) d.buffer_count = buffer_count;
    d.flags = flags;
    end_encoders();
    ac4_metal_create_swapchain(h, &d); /* recursive mutex: safe */
}
int ac4_metal_is_background(void) { auto &g587 = G; return g587.background.load(); } /* phase587 */
void ac4_metal_alias_resource(Ac4MetalHandle alias, Ac4MetalHandle target) {
    auto &g578 = G; /* phase578: refs once */
    AC4_LOCK(); if (!ac4_metal_alias_ok(alias, target)) return; /*688*/
    if (ac4_metal_ccupdhot_local_nocopy(1)) g578.stats.ccupdhot_local_nocopy++; else g578.stats.ccupdhot_local_miss++;
    ResPtr t = find_res(target);
    if (!t) { logf_throttled("alias of unknown resource", alias, target);
              return; }
    auto r = std::make_shared<Res>();
    r->kind = RK_VIEW; r->resource = target; r->view_kind = 4;
    r->mtl_format = t->mtl_format; /* phase471 t once */
    note_res_replace(alias, r); if (ac4_metal_aliasinserthot_local_nocopy(1)) g578.stats.aliasinserthot_local_nocopy++; else g578.stats.aliasinserthot_local_miss++; if (ac4_metal_resaliasassignhot_local_nocopy(1)) g578.stats.resaliasassignhot_local_nocopy++; else g578.stats.resaliasassignhot_local_miss++; if (ac4_metal_resaliasassignhot_maybe(1)) g578.res[alias] = r; else g578.res.insert_or_assign(alias, r); /*688*/ /*875 identical store*/
    if (g578.ib_cache_h == alias) { /* round13 repoint */
        g578.ib_cache_h = 0; g578.ib_cache_res = 0; g578.ib_cache_buf = nil;
    g578.ib_cache_guest_len = 0; /* phase126 */ }
}
void ac4_metal_alias_context(Ac4MetalHandle alias, Ac4MetalHandle target) {
    auto &g578 = G; /* phase578: refs once */
    AC4_LOCK(); if (!ac4_metal_alias_ok(alias, target)) return; /*688*/
    if (ac4_metal_ccupdhot_local_nocopy(1)) g578.stats.ccupdhot_local_nocopy++; else g578.stats.ccupdhot_local_miss++;
    if (ac4_metal_aliasinserthot_local_nocopy(1)) g578.stats.aliasinserthot_local_nocopy++; else g578.stats.aliasinserthot_local_miss++; /*688*/
    if (ac4_metal_ctxaliasassignhot_local_nocopy(1)) g578.stats.ctxaliasassignhot_local_nocopy++; else g578.stats.ctxaliasassignhot_local_miss++; if (ac4_metal_ctxaliasassignhot_maybe(1)) g578.ctxs[alias] = find_ctx(target); else g578.ctxs.insert_or_assign(alias, find_ctx(target)); find_ctx_cache_clear(); /*688*/ /*871 identical store*/
}
void ac4_metal_ctx_set_deferred(Ac4MetalHandle ctx, int deferred) {
    AC4_LOCK(); find_ctx_raw(ctx)->deferred = deferred != 0;
}
/* Phase93 round2: rotate to a segment the GPU is not reading;
 * round1 rotated unconditionally, overwriting slices in
 * seconds-long in-flight CBs. All busy: keep appending to the
 * current segment (overflow pool takes the excess). */
void rotate_ring() {
    auto &g578 = G; /* phase578: refs once */
    if (ac4_metal_ccupdhot_local_nocopy(1)) g578.stats.ccupdhot_local_nocopy++; else g578.stats.ccupdhot_local_miss++;
    uint32_t mask = 0;
    auto *inflight492 = g578.ring_inflight; /* phase492 */
    for (int i = 0; i < 3; i++)
        if (inflight492[i].load() > 0) mask |= (1u << i);
    int seg492 = (int)g578.ring_seg;
    int pick = ac4_metal_ring_pick_seg(seg492, mask);
    if (pick != seg492) {
        g578.ring_seg = (uint32_t)pick; g578.ring_cursor = 0;
    }
}
/* Phase391 present-source logging (logging only, no
 * behaviour change, every pass kept): name exactly
 * which RT/texture this present blits (guest handle,
 * Res/owner uid+kind, Metal format/size/samples, tex
 * identity, content gen) at the present index, with
 * frame-commit/torn-skip outcome and err/disc state
 * (cb_errors, seg_discards, torn skips, present CB
 * errors, first-error present/code/topkey, fault top
 * key/repeat/distinct) so glyph/cyan/staircase frames
 * in pics/logs can be tied to a source + fault state.
 * Bounded by ac4_metal_present_src_reason (sample /
 * source-change / torn / first-error, rate-limited);
 * last-source identity also lands in census pres391. */
void note_present_src(Ac4MetalHandle h, id<MTLTexture> tex,
                      const char *outcome, uint64_t dw,
                      uint64_t dh, uint64_t dfmt, bool torn) {
    auto &g563 = G; /* phase563: refs once */
    if (ac4_metal_pressrc2hot_local_nocopy(tex != nil)) g563.stats.pressrc2hot_local_nocopy++; else g563.stats.pressrc2hot_local_miss++;
    auto &st494 = g563.stats; /* phase494 */
    if (ac4_metal_pressrc_local_nocopy(tex != nil))
        st494.pressrc_local_nocopy++;
    else st494.pressrc_local_miss++;
    uint64_t present = st494.presents;
    ResPtr r = find_res(h);
    ResPtr owner = (r && r->kind == RK_VIEW)
        ? find_res(r->resource) : r;
    uint64_t uid = owner ? owner->uid : (r ? r->uid : 0);
    uint64_t fmt = tex ? (uint64_t)tex.pixelFormat : 0;
    uint64_t w = tex ? (uint64_t)tex.width : 0;
    uint64_t hgt = tex ? (uint64_t)tex.height : 0;
    const void *texp = tex
        ? (const void*)(__bridge void*)tex : nullptr;
    bool changed = g563.pres_src_h != h ||
        g563.pres_src_uid != uid || g563.pres_src_tex != texp ||
        g563.pres_src_fmt != fmt || g563.pres_src_w != w ||
        g563.pres_src_hgt != hgt;
    if (changed) st494.pres_src_changes++;
    g563.pres_src_h = h; g563.pres_src_uid = uid;
    g563.pres_src_tex = texp; g563.pres_src_fmt = fmt;
    g563.pres_src_w = w; g563.pres_src_hgt = hgt;
    st494.pres_src_last_h = h;
    st494.pres_src_last_uid = uid;
    st494.pres_src_last_fmt = fmt;
    st494.pres_src_last_w = w;
    st494.pres_src_last_hgt = hgt;
    if (torn) st494.pres_src_torn_presents++;
    uint64_t first_err494 = st494.log113_first_err_present;
    bool first_err_new = first_err494 &&
        first_err494 != g563.pres_src_first_err;
    if (first_err_new)
        g563.pres_src_first_err = first_err494;
    uint64_t since = g563.pres_src_logged
        ? present - g563.pres_src_last_log : 9999;
    uint32_t reason = ac4_metal_present_src_reason(
        present, changed, torn, first_err_new, since);
    if (!reason) return;
    g563.pres_src_logged = true;
    g563.pres_src_last_log = present;
    st494.pres_src_logs++;
    AC4Marker("[ac4-metal] AC4PRES391 present=%llu "
        "reason=%u outcome=%s h=%llu swap_h=%llu uid=%llu "
        "kind=%d resource=%llu fmt=%llu size=%llux%llu "
        "samples=%llu tex=%p content_gen=%llu "
        "drawable=%llux%llu/%llu frame_state=%d dirty=%d "
        "inflight=%d err=%llu disc=%llu tornskip=%llu "
        "perr=%llu firsterr=%llu/%llu/%016llx "
        "faulttop=%016llx/%llu/%llu lastblit=%llu\n",
        (unsigned long long)present, reason, outcome,
        (unsigned long long)h,
        (unsigned long long)g563.swapchain_h,
        (unsigned long long)uid,
        r ? (int)r->kind : -1,
        (unsigned long long)(r ? r->resource : 0),
        (unsigned long long)fmt,
        (unsigned long long)w, (unsigned long long)hgt,
        (unsigned long long)(tex ? tex.sampleCount : 0),
        texp,
        (unsigned long long)(owner ? owner->content_gen
                                   : 0),
        (unsigned long long)dw, (unsigned long long)dh,
        (unsigned long long)dfmt,
        g563.frame_commit_state, g563.present_dirty ? 1 : 0,
        g563.present_cb_inflight.load(),
        (unsigned long long)st494.cb_errors,
        (unsigned long long)st494.seg_discards,
        (unsigned long long)st494.log113_torn_blit_skipped,
        (unsigned long long)st494.present_cb_errors,
        (unsigned long long)first_err494,
        (unsigned long long)st494.log113_first_err_code,
        (unsigned long long)st494.log113_first_err_topkey,
        (unsigned long long)st494.fault_top_key,
        (unsigned long long)st494.fault_top_repeat,
        (unsigned long long)st494.fault_distinct,
        (unsigned long long)st494.log113_last_blit_present);
}
void ac4_metal_present(Ac4MetalHandle h, uint32_t sync_interval) {
    ac4_metal_present_ex(h, sync_interval, 0);
}
void ac4_metal_present_ex(Ac4MetalHandle h, uint32_t sync_interval,
                          uint32_t present_flags) {
    /* Guest threads have no autorelease pool; without this, ObjC
     * temporaries from every present/create accumulate for the
     * life of the thread (RAM climb class). */
    @autoreleasepool {
    AC4_LOCK(); (void)sync_interval;
    auto &g567 = G; /* phase567: refs once */
    if (ac4_metal_pres2hot_local_nocopy(h != 0)) g567.stats.pres2hot_local_nocopy++; else g567.stats.pres2hot_local_miss++;
    auto &st499 = g567.stats; /* phase499 */
    auto &pd547 = g567.present_dirty; /* phase547 */
    auto &pci547 = g567.present_cb_inflight;
    auto &rk547 = g567.rec_keys;
    auto &lpt547 = g567.last_present_t;
    auto &fh547 = g567.frame_head;
    auto &s415fp547 = g567.swap415_frame_passes;
    auto &fn547 = g567.frame_n;
    auto &qg547 = g567.queue_gen;
    auto &s415ld547 = g567.swap415_last_dc;
    auto &sts547 = g567.skip_timeout_seen;
    auto &ad547 = g567.archive_dirty;
    if (ac4_metal_presdirtyhot_local_nocopy(h != 0))
        st499.presdirtyhot_local_nocopy++;
    else st499.presdirtyhot_local_miss++;
    auto &skh534 = g567.skip_held; /* phase534 */
    auto &ske534 = g567.skip_encode;
    auto &skho534 = g567.skip_hold;
    auto &fcs534 = g567.frame_commit_state;
    auto &sks534 = g567.skip_streak;
    if (ac4_metal_preskiphot_local_nocopy(h != 0))
        st499.preskiphot_local_nocopy++;
    else st499.preskiphot_local_miss++;
    if (ac4_metal_preshot_local_nocopy(h != 0))
        st499.preshot_local_nocopy++;
    else st499.preshot_local_miss++;
    /* Round21: DO_NOT_WAIT would have returned
     * DXGI_ERROR_WAS_STILL_DRAWING when the guarded present
     * bound (2 inflight blit CBs) is full. Counted only:
     * returning it unproven could make the guest drop/retry
     * frames against the dirty-retry path that works. */
    if ((present_flags & 0x8u) &&
        pci547.load() >= 2)
        st499.pres_would_still++;
    { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
      double now = ts.tv_sec + ts.tv_nsec / 1e9;
      if (lpt547 > 0) {
          uint32_t ms = (uint32_t)((now - lpt547) * 1000.0);
          if (ms > 5000) ms = 5000;
          g567.frame_ms[fh547] = ms;
          if (ac4_metal_frameheadhot_local_nocopy(1)) st499.frameheadhot_local_nocopy++; else st499.frameheadhot_local_miss++; /*667*/
          fh547 = ac4_metal_frame_head_next(fh547);
          if (fn547 < 120) fn547++; }
      lpt547 = now; } /* vsync is the layer's displaySync */
    if (g567.background.load()) {
        /* Phase 60: no nextDrawable/blit/presentDrawable and no
         * GPU submission while backgrounded. */
        end_encoders();
        if (g567.cb) { g567.cb = nil; st499.background_discards++; }
        note_present_src(h, tex_of(h), "background",
                         0, 0, 0, false); /* phase391 */
        st499.presents++; st499.background_presents++;
        /* Phase 72: pace background presents to ~30fps. Without a
         * drawable there is no vsync block, so the guest spun
         * presenting/discarding as fast as it could encode (0.70
         * log bg 7->246 while blits froze at 1419). */
        usleep(33000);
        rotate_ring(); /* round2 */
        for (auto &kv : g567.ctxs)
            if (!kv.second->deferred && ac4_metal_ctxlog_clear_maybe(kv.second->log.empty() ? 1 : 0)) kv.second->log.clear(); /*721*/
        return;
    }
    end_encoders();
    /* phase660: tex_of(h) hash find + view walk ran twice per
     * present -> one lookup, identical swapchain/swap verdicts. */
    id<MTLTexture> swap_tex = h ? tex_of(h) : nil;
    if (ac4_metal_prestexhot_local_nocopy(1)) st499.prestexhot_local_nocopy++; else st499.prestexhot_local_miss++;
    if (swap_tex) g567.swapchain_h = h; /* phase59 authoritative */
    if (swap_tex) g567.swap_tex_cached = swap_tex; /* phase415 */
    /* Phase93 decoupled present: 0.90 encoded the blit into the
     * frame CB, so the 200ms commit bound discarded blit+frame
     * together (disc_new>presents) and the inflight>=2 guard
     * skipped blit encode entirely (blits_new~0, video screen
     * frozen 53.5s). Commit the frame first (may discard), then
     * blit in its own tiny CB queued after it: queue order
     * makes the copy read the newest completed frame, screen
     * updates at GPU completion rate instead of ~never, and a
     * discarded frame never takes a drawable with it (phase84
     * leak class closed by construction). Present CB bound is
     * 2 inflight (round6 cadence model), no cb_sem slot,
     * never blocks the guest; dirty flag retries next
     * present until a blit encodes. */
    note_tex_read(swap_tex); /* 1.00 present reads swapchain */
    flush_pending_clears_for(&h, 1); /* round2 clear+present */
    pd547 = true;
    fcs534 = 0;
    const char *pres_outcome391 =
        swap_tex ? "retry" : "notex"; /* phase391 */
    uint64_t pres_dw391 = 0, pres_dh391 = 0,
             pres_dfmt391 = 0;
    commit_cb();
    if (fcs534 == 2) {
        /* phase113: frame CB timeout-discarded/faulted path;
         * blitting now reads a partially written swapchain
         * (Video_70 magenta/grey staircase). Freeze last
         * good frame; next committed frame blits. Skip
         * frames (state 0) still blit last good. */
        pd547 = false;
        pres_outcome391 = "tornskip"; /* phase391 */
        st499.log113_torn_blit_skipped++; }
    int diag1203_taint = g567.swap910_tainted.load(); /*1203 logging only snapshot*/
    uint64_t diag1203_holds = g567.swap910_holds;
    int diag1203_pd = pd547 ? 1 : 0;
    uint64_t diag1204_cap_before = st499.swap910_cap; /*1204*/
    { /* phase910 fault-tainted swap hold, passes kept */
      int t910 = g567.swap910_tainted.load();
      if (ac4_metal_swap910_recover(t910,
              g567.swap910_frame_clears, fcs534)) {
          g567.swap910_tainted.store(0);
          g567.swap910_holds = 0;
          st499.swap910_recover++;
      } else if (pd547 && ac4_metal_swap910_hold(t910,
              s415fp547, g567.swap910_frame_clears,
              fcs534, g567.swap910_holds)) {
          pd547 = false; /* last drawable stays */
          pres_outcome391 = "faulthold";
          g567.swap910_holds++;
          st499.swap910_hold++;
      } else if (pd547 && t910 && fcs534 == 1 &&
              s415fp547 > 0 &&
              g567.swap910_frame_clears == 0) {
          /* hold cap reached: blit, never freeze */
          g567.swap910_tainted.store(0);
          g567.swap910_holds = 0;
          st499.swap910_cap++;
      }
    }
    if (pd547 && ac4_metal_swap911_hold(s415fp547,
            fcs534)) { /* phase911 nowrite hold */
        pd547 = false;
        pres_outcome391 = "nowritehold";
        st499.swap911_hold++;
    } else if (pd547 && s415fp547 == 0 &&
            fcs534 == 0) st499.swap911_keep++;
    auto layer499 = g567.layer; /* phase499 */
    if (pd547 && layer499 && swap_tex &&
        pci547.load() < 2) {
        /* phase464: swap/layer props once per present
         * (swap width/height 4x each, pixelFormat 4x,
         * layer drawableSize 2x, pixelFormat 2x). */
        NSUInteger sw464 = swap_tex.width;
        NSUInteger sh464 = swap_tex.height;
        MTLPixelFormat sfmt464 = swap_tex.pixelFormat;
        if (ac4_metal_present_local_nocopy(swap_tex != nil))
            st499.present_local_nocopy++;
        else st499.present_local_miss++;
        CGSize lds464 = layer499.drawableSize;
        if (lds464.width != sw464 || lds464.height != sh464)
            layer499.drawableSize = CGSizeMake(sw464, sh464);
        if (layer499.pixelFormat != sfmt464)
            layer499.pixelFormat = sfmt464;
        id<CAMetalDrawable> drawable = nil;
        uint64_t dw_t0 = mono_us_now(); /* round7 */
        /* Round8: round7 stat_time between @try/@catch broke
         * CI 50925140051 compile; timing after the pair. */
        @try { drawable = [layer499 nextDrawable]; }
        @catch (NSException *e) {
            logf_throttled("nextDrawable exception");
            drawable = nil;
        }
        stat_time_add(st499.drawable_wait_us,
                      st499.drawable_wait_max_us,
                      mono_us_now() - dw_t0);
        id<MTLTexture> dtex464 = drawable
            ? drawable.texture : nil; /* phase464 */
        if (dtex464) { /* phase391 */
            pres_dw391 = dtex464.width;
            pres_dh391 = dtex464.height;
            pres_dfmt391 = (uint64_t)dtex464.pixelFormat; }
        if (!drawable) { st499.drawable_skips++;
                         pres_outcome391 = "nodrawable";
                         st499.present_blit_retries++; }
        else if (pres_dfmt391 != (uint64_t)sfmt464) {
            st499.drawable_fmt_mismatch++; /* round21 */
            pres_outcome391 = "fmtmismatch"; /* phase391 */
            logf_throttled("present format mismatch copy skipped",
                (uint32_t)pres_dfmt391, (uint32_t)sfmt464);
            pd547 = false; /* permanent, no retry storm */
        } else {
            recover_queue_if_poisoned(); /* 0.97 */
            uint64_t pcb_gen = qg547.load();
            id<MTLCommandBuffer> pcb = nil;
            @try { pcb = [g567.queue commandBuffer]; }
            @catch (NSException *e) { pcb = nil; }
            id<MTLBlitCommandEncoder> enc = nil;
            if (pcb) @try { enc = [pcb blitCommandEncoder]; }
                     @catch (NSException *e) { enc = nil; }
            if (enc) {
                id<MTLTexture> dt = dtex464;
                if (pres_dw391 != sw464 ||
                    pres_dh391 != sh464)
                    st499.drawable_crop++; /* round21 min-copy */
                bool pcb_counted = false, pcb_committed = false;
                @try {
                [enc copyFromTexture:swap_tex sourceSlice:0 sourceLevel:0
                        sourceOrigin:MTLOriginMake(0,0,0)
                          sourceSize:MTLSizeMake(
                              std::min<NSUInteger>(sw464,
                                  (NSUInteger)pres_dw391),
                              std::min<NSUInteger>(sh464,
                                  (NSUInteger)pres_dh391), 1)
                           toTexture:dt destinationSlice:0 destinationLevel:0
                   destinationOrigin:MTLOriginMake(0,0,0)];
                [enc endEncoding];
                [pcb presentDrawable:drawable];
                st499.present_blits++;
                pres_outcome391 = "blit"; /* phase391 */
                st499.log113_last_blit_present = st499.presents;
                pd547 = false;
                pci547.fetch_add(1);
                pcb_counted = true;
                id<CAMetalDrawable> keep = drawable;
                [pcb addCompletedHandler:^(id<MTLCommandBuffer> bb) {
                    auto &g587 = G; /* phase587: refs once in-handler */
                    auto &st530 = g587.stats; /* phase530 in-handler */
                    if (ac4_metal_lastghot_local_nocopy(1)) g587.stats.lastghot_local_nocopy++; else g587.stats.lastghot_local_miss++;
                    (void)keep;
                    if (bb.error) { /* 0.97 counted, gen rule */
                        st530.present_cb_errors++;
                        if (pcb_gen == g587.queue_gen.load())
                            g587.queue_poisoned.store(1);
                        else st530.poison_stale_ignored++;
                        g587.present_dirty = true; }
                    g587.present_cb_inflight.fetch_sub(1);
                }];
                [pcb commit];
                pcb_committed = true;
                } @catch (NSException *e) {
                    /* Decrement only our own counted slot, and
                     * only if commit did not happen (the
                     * completion handler owns it after commit). */
                    if (pcb_counted && !pcb_committed) {
                        pd547 = true;
                        pci547.fetch_sub(1);
                    }
                    st499.present_blit_retries++;
                    fprintf(stderr, "[ac4-metal] present blit exception "
                            "presents=%llu: %s\n",
                            (unsigned long long)st499.presents,
                            e.reason ? e.reason.UTF8String : "?");
                }
            } else { st499.present_blit_retries++;
                     pres_outcome391 = "noenc"; }
        }
    } else if (pd547) st499.present_blit_retries++;
    note_present_src(h, swap_tex, pres_outcome391,
                     pres_dw391, pres_dh391, pres_dfmt391,
                     fcs534 == 2); /* phase391 */
    { /* phase415 logging only, every pass kept */
      uint64_t lf = g567.swap415_last_fault_pres.load();
      uint64_t presents499 = st499.presents; /* phase499 */
      int fault_near = lf && presents499 >= lf &&
          presents499 - lf <= 2;
      uint32_t m = ac4_metal_swap415_class(
          s415fp547, s415ld547,
          pres_outcome391[0] == 'b' &&
              pres_outcome391[1] == 'l',
          fcs534 == 2, fault_near);
      if (m & 1u) st499.swap415_blit_dc++;
      if (m & 2u) st499.swap415_blit_nowrite++;
      if (m & 4u) st499.swap415_blit_faultnear++;
      if (m & 8u) st499.swap415_torn_dc++;
      { uint32_t c912 = ac4_metal_swap912_class(
            pres_outcome391[0] == 'b' &&
                pres_outcome391[1] == 'l',
            s415fp547, g567.swap910_frame_clears);
        if (c912 == 1u) st499.swap912_blit_clear++;
        else if (c912 == 2u)
            st499.swap912_blit_loadonly++; }
      { /*1203 nowrite diagnostic, logging only: why 911 missed.
         * 911 holds only pd && fcs==1 && passes==0; a nowrite
         * blit (m&2) therefore names its fcs/taint/pd/holds. */
        if (!s415fp547) {
            if (fcs534 == 0) st499.nw1203all0fcs_a++;
            else if (fcs534 == 1) st499.nw1203all0fcs_b++;
            else if (fcs534 == 2) st499.nw1203all0fcsx_a++;
            else st499.nw1203all0fcsx_b++; }
        if (m & 2u) {
            if (fcs534 == 0) st499.nw1203fcs_a++;
            else if (fcs534 == 1) st499.nw1203fcs_b++;
            else if (fcs534 == 2) st499.nw1203fcsx_a++;
            else st499.nw1203fcsx_b++;
            if (diag1203_taint) st499.nw1203taint_a++;
            else st499.nw1203taint_b++;
            if (diag1203_pd) st499.nw1203pd_a++;
            else st499.nw1203pd_b++;
            if (!diag1203_holds) st499.nw1203holds_a++;
            else st499.nw1203holds_b++; } }
      int diag1204_cap = st499.swap910_cap > diag1204_cap_before;
      { /*1204 taint/cap diagnostic, logging only: recover0 +
         * cap12 in 1.27 means taint episodes ended at the cap;
         * name tainted presents by fcs/clears/passes and cap
         * expiries by holds/passes/fault-age/outcome. */
        if (diag1203_taint) {
            if (fcs534 == 0) st499.taint1204fcs_a++;
            else if (fcs534 == 1) st499.taint1204fcs_b++;
            else if (fcs534 == 2) st499.taint1204fcsx_a++;
            else st499.taint1204fcsx_b++;
            if (g567.swap910_frame_clears) st499.taint1204clear_a++;
            else st499.taint1204clear_b++;
            if (!s415fp547) st499.taint1204pass_a++;
            else st499.taint1204pass_b++; }
        if (diag1204_cap) {
            if (diag1203_holds == 3) st499.cap1204holds_a++;
            else st499.cap1204holds_b++;
            if (s415fp547 == 1) st499.cap1204pass_a++;
            else st499.cap1204pass_b++;
            if (lf && presents499 >= lf && presents499 - lf <= 2)
                st499.cap1204age_a++;
            else st499.cap1204age_b++;
            if (pres_outcome391[0] == 'b') st499.cap1204out_a++;
            else st499.cap1204out_b++; } }
      { /*1205 following-frame diagnostic, logging only: the
         * 2 presents after a nowrite blit / cap expiry, split
         * by swap passes, clear vs load-only, load vs DontCare
         * load actions. Recorded before re-arming on a new
         * event this present, so an event never counts itself. */
        if (g567.diag1205_after_nw > 0) {
            if (!s415fp547) st499.fol1205nwpass_a++;
            else st499.fol1205nwpass_b++;
            if (g567.swap910_frame_clears) st499.fol1205nwclear_a++;
            else if (s415fp547) st499.fol1205nwclear_b++;
            if (g567.swap415_frame_loads) st499.fol1205nwload_a++;
            if (g567.swap415_frame_dcs) st499.fol1205nwload_b++;
            g567.diag1205_after_nw--; }
        if (g567.diag1205_after_cap > 0) {
            if (!s415fp547) st499.fol1205cappass_a++;
            else st499.fol1205cappass_b++;
            if (g567.swap910_frame_clears) st499.fol1205capclear_a++;
            else if (s415fp547) st499.fol1205capclear_b++;
            if (g567.swap415_frame_loads) st499.fol1205capload_a++;
            if (g567.swap415_frame_dcs) st499.fol1205capload_b++;
            g567.diag1205_after_cap--; }
        if (m & 2u) g567.diag1205_after_nw = 2;
        if (diag1204_cap) g567.diag1205_after_cap = 2; }
      { /*1211 event-gap diagnostic, logging only*/
        if (m & 2u) {
            if (g567.diag1211_last_nw && presents499 - g567.diag1211_last_nw <= 2) st499.gap1211nwle2_a++;
            else st499.gap1211nwle2_b++;
            if (fault_near) st499.gap1211nwfault_a++;
            else st499.gap1211nwfault_b++;
            if (g567.diag1211_last_cap && presents499 - g567.diag1211_last_cap <= 5) st499.gap1211nwcap5_a++;
            else st499.gap1211nwcap5_b++;
            if (!g567.diag1211_last_nw) st499.gap1211first_a++; }
        if (diag1204_cap) {
            if (g567.diag1211_last_cap && presents499 - g567.diag1211_last_cap <= 2) st499.gap1211caple2_a++;
            else st499.gap1211caple2_b++;
            if (g567.diag1211_last_nw && presents499 - g567.diag1211_last_nw <= 5) st499.gap1211capnw5_a++;
            else st499.gap1211capnw5_b++;
            if (!g567.diag1211_last_cap) st499.gap1211first_b++; }
        if (m & 2u) g567.diag1211_last_nw = presents499 ? presents499 : 1;
        if (diag1204_cap) g567.diag1211_last_cap = presents499 ? presents499 : 1; }
      { /*1212 hold-outcome diagnostic, logging only*/
        if (pres_outcome391[0] == 'f') {
            if (g567.swap910_frame_clears) st499.hold1212faultclear_a++;
            else st499.hold1212faultclear_b++;
            if (s415fp547 == 1) st499.hold1212faultpass_a++;
            else st499.hold1212faultpass_b++;
            if (fcs534 == 1) st499.hold1212faultfcs_a++;
            else st499.hold1212faultfcs_b++; }
        if (pres_outcome391[0] == 'n') {
            if (g567.diag1209_prev_outcome == 'b') st499.hold1212nwprev_a++;
            else st499.hold1212nwprev_b++; }
        if (pres_outcome391[0] == 't') {
            if (diag1203_taint) st499.hold1212torntaint_a++;
            else st499.hold1212torntaint_b++;
            if (!s415fp547) st499.hold1212tornpass_a++;
            else st499.hold1212tornpass_b++; } }
      { /*1213 blit-composition diagnostic, logging only*/
        if (pres_outcome391[0] == 'b' && pres_outcome391[1] == 'l') {
            if (g567.swap910_frame_clears) {
                if (diag1203_taint) st499.blit1213cleartaint_a++;
                else st499.blit1213cleartaint_b++; }
            else if (s415fp547) {
                if (diag1203_taint) st499.blit1213loadtaint_a++;
                else st499.blit1213loadtaint_b++; }
            if (fcs534 == 0) st499.blit1213fcs_a++;
            else st499.blit1213fcs_b++;
            if (g567.diag1209_prev_outcome == 'f' ||
                g567.diag1209_prev_outcome == 'n') st499.blit1213prevhold_a++;
            else st499.blit1213prevhold_b++;
            if (fault_near) st499.blit1213fault_a++;
            else st499.blit1213fault_b++;
            if (diag1203_holds) st499.blit1213holds_a++;
            else st499.blit1213holds_b++; } }
      { /*1214 non-blit outcome diagnostic, logging only*/
        if (!(pres_outcome391[0] == 'b' &&
              pres_outcome391[1] == 'l')) {
            if (diag1203_pd) st499.nonblit1214pd_a++;
            else st499.nonblit1214pd_b++;
            if (diag1203_taint) st499.nonblit1214taint_a++;
            else st499.nonblit1214taint_b++;
            if (fcs534 == 2) st499.nonblit1214fcs_a++;
            else st499.nonblit1214fcs_b++;
            if (!s415fp547) st499.nonblit1214pass_a++;
            else st499.nonblit1214pass_b++;
            if (g567.swap910_frame_clears)
                st499.nonblit1214clear_a++;
            else if (s415fp547) st499.nonblit1214clear_b++;
            if (g567.diag1209_prev_outcome == 'f' ||
                g567.diag1209_prev_outcome == 'n')
                st499.nonblit1214prevhold_a++;
            else st499.nonblit1214prevhold_b++; } }
      { /*1216 recover-miss diagnostic, logging only*/
        if (diag1203_taint) {
            if (g567.swap910_frame_clears)
                st499.rec1216clear_a++;
            else st499.rec1216clear_b++;
            if (fcs534 == 1) st499.rec1216fcs_a++;
            else st499.rec1216fcs_b++;
            if (!s415fp547) st499.rec1216pass_a++;
            else st499.rec1216pass_b++;
            if (!diag1203_holds) st499.rec1216holds_a++;
            else st499.rec1216holds_b++;
            if (pres_outcome391[0] == 'b' &&
                pres_outcome391[1] == 'l')
                st499.rec1216out_a++;
            else st499.rec1216out_b++;
            if (g567.diag1207_prev_clears)
                st499.rec1216prevclear_a++;
            else st499.rec1216prevclear_b++; } }
      { /*1217 present-dirty retry diagnostic, logging only*/
        if (pd547) {
            if (diag1203_taint) st499.pdf1217taint_a++;
            else st499.pdf1217taint_b++;
            if (fcs534 == 0) st499.pdf1217fcs_a++;
            else if (fcs534 == 1) st499.pdf1217fcs_b++;
            else if (fcs534 == 2) st499.pdf1217fcsx_a++;
            else st499.pdf1217fcsx_b++;
            if (!s415fp547) st499.pdf1217pass_a++;
            else st499.pdf1217pass_b++;
            if (g567.swap910_frame_clears)
                st499.pdf1217clear_a++;
            else if (s415fp547) st499.pdf1217clear_b++;
            if (g567.diag1209_prev_outcome == 'f' ||
                g567.diag1209_prev_outcome == 'n')
                st499.pdf1217prevhold_a++;
            else st499.pdf1217prevhold_b++; } }
      { /*1218 Cap-load composition diagnostic, logging only*/
        if (diag1204_cap) {
            if (g567.swap415_frame_loads) st499.capload1218load_a++;
            else st499.capload1218load_b++;
            if (g567.swap415_frame_dcs) st499.capload1218dc_a++;
            else st499.capload1218dc_b++;
            if (g567.swap415_frame_loads == s415fp547) st499.capload1218eq_a++;
            else st499.capload1218eq_b++;
            if (g567.diag1207_prev_clears) st499.capload1218prevclear_a++;
            else st499.capload1218prevclear_b++;
            if (!g567.diag1207_prev_passes) st499.capload1218prevpass_a++;
            else st499.capload1218prevpass_b++;
            if (fault_near) st499.capload1218fault_a++;
            else st499.capload1218fault_b++;
        } }
      { /*1220 Nowrite-load composition diagnostic, logging only*/
        if (m & 2u) {
            if (g567.diag1207_prev_loads) st499.nwload1220prevload_a++;
            else st499.nwload1220prevload_b++;
            if (g567.diag1207_prev_dcs) st499.nwload1220prevdc_a++;
            else st499.nwload1220prevdc_b++;
            if (g567.diag1207_prev_fcs == 1) st499.nwload1220prevfcs_a++;
            else st499.nwload1220prevfcs_b++;
            if (!diag1203_holds) st499.nwload1220holds_a++;
            else st499.nwload1220holds_b++;
            if (!g567.diag1208_taint_age) st499.nwload1220age_a++;
            else st499.nwload1220age_b++;
            if (diag1203_pd) st499.nwload1220pd_a++;
            else st499.nwload1220pd_b++;
        } }
      { /*1221 Recover-frame composition diagnostic, logging only*/
        if (diag1203_taint) {
            if (g567.swap415_frame_loads) st499.recframe1221load_a++;
            else st499.recframe1221load_b++;
            if (g567.swap415_frame_dcs) st499.recframe1221dc_a++;
            else st499.recframe1221dc_b++;
            if (g567.swap415_frame_loads == s415fp547) st499.recframe1221eq_a++;
            else st499.recframe1221eq_b++;
            if (g567.diag1207_prev_loads) st499.recframe1221prevload_a++;
            else st499.recframe1221prevload_b++;
            if (g567.diag1207_prev_dcs) st499.recframe1221prevdc_a++;
            else st499.recframe1221prevdc_b++;
            if (diag1203_holds == 3) st499.recframe1221holds_a++;
            else st499.recframe1221holds_b++;
        } }
      { /*1222 Nowrite-skip composition diagnostic, logging only*/
        if (m & 2u) {
            if (ske534) st499.nwskip1222skip_a++;
            else st499.nwskip1222skip_b++;
            if (skho534) st499.nwskip1222hold_a++;
            else st499.nwskip1222hold_b++;
            if (sks534>0) st499.nwskip1222streak_a++;
            else st499.nwskip1222streak_b++;
            if (pci547.load()>0) st499.nwskip1222pci_a++;
            else st499.nwskip1222pci_b++;
            if (g567.cb_inflight.load()>0) st499.nwskip1222cbi_a++;
            else st499.nwskip1222cbi_b++;
            if (g567.queue_poisoned.load()) st499.nwskip1222poison_a++;
            else st499.nwskip1222poison_b++;
        } }
      { /*1224 Cap-skip composition diagnostic, logging only*/
        if (diag1204_cap) {
            if (ske534) st499.capskip1224skip_a++;
            else st499.capskip1224skip_b++;
            if (skho534) st499.capskip1224hold_a++;
            else st499.capskip1224hold_b++;
            if (sks534>0) st499.capskip1224streak_a++;
            else st499.capskip1224streak_b++;
            if (pci547.load()>0) st499.capskip1224pci_a++;
            else st499.capskip1224pci_b++;
            if (g567.cb_inflight.load()>0) st499.capskip1224cbi_a++;
            else st499.capskip1224cbi_b++;
            if (g567.queue_poisoned.load()) st499.capskip1224poison_a++;
            else st499.capskip1224poison_b++;
        } }
      { /*1225 Taint-skip composition diagnostic, logging only*/
        if (diag1203_taint) {
            if (ske534) st499.taintskip1225skip_a++;
            else st499.taintskip1225skip_b++;
            if (skho534) st499.taintskip1225hold_a++;
            else st499.taintskip1225hold_b++;
            if (sks534>0) st499.taintskip1225streak_a++;
            else st499.taintskip1225streak_b++;
            if (pci547.load()>0) st499.taintskip1225pci_a++;
            else st499.taintskip1225pci_b++;
            if (g567.cb_inflight.load()>0) st499.taintskip1225cbi_a++;
            else st499.taintskip1225cbi_b++;
            if (g567.queue_poisoned.load()) st499.taintskip1225poison_a++;
            else st499.taintskip1225poison_b++;
        } }
      { /*1226 Torn-skip composition diagnostic, logging only*/
        if (pres_outcome391[0] == 't') {
            if (ske534) st499.tornskip1226skip_a++;
            else st499.tornskip1226skip_b++;
            if (skho534) st499.tornskip1226hold_a++;
            else st499.tornskip1226hold_b++;
            if (sks534>0) st499.tornskip1226streak_a++;
            else st499.tornskip1226streak_b++;
            if (pci547.load()>0) st499.tornskip1226pci_a++;
            else st499.tornskip1226pci_b++;
            if (g567.cb_inflight.load()>0) st499.tornskip1226cbi_a++;
            else st499.tornskip1226cbi_b++;
            if (g567.queue_poisoned.load()) st499.tornskip1226poison_a++;
            else st499.tornskip1226poison_b++;
        } }
      { /*1227 Fault-hold-skip composition diagnostic, logging only*/
        if (pres_outcome391[0] == 'f') {
            if (ske534) st499.faultholdskip1227skip_a++;
            else st499.faultholdskip1227skip_b++;
            if (skho534) st499.faultholdskip1227hold_a++;
            else st499.faultholdskip1227hold_b++;
            if (sks534>0) st499.faultholdskip1227streak_a++;
            else st499.faultholdskip1227streak_b++;
            if (pci547.load()>0) st499.faultholdskip1227pci_a++;
            else st499.faultholdskip1227pci_b++;
            if (g567.cb_inflight.load()>0) st499.faultholdskip1227cbi_a++;
            else st499.faultholdskip1227cbi_b++;
            if (g567.queue_poisoned.load()) st499.faultholdskip1227poison_a++;
            else st499.faultholdskip1227poison_b++;
        } }
      { /*1229 Nowrite-hold-skip composition diagnostic, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'w') {
            if (ske534) st499.nwholdskip1229skip_a++;
            else st499.nwholdskip1229skip_b++;
            if (skho534) st499.nwholdskip1229hold_a++;
            else st499.nwholdskip1229hold_b++;
            if (sks534>0) st499.nwholdskip1229streak_a++;
            else st499.nwholdskip1229streak_b++;
            if (pci547.load()>0) st499.nwholdskip1229pci_a++;
            else st499.nwholdskip1229pci_b++;
            if (g567.cb_inflight.load()>0) st499.nwholdskip1229cbi_a++;
            else st499.nwholdskip1229cbi_b++;
            if (g567.queue_poisoned.load()) st499.nwholdskip1229poison_a++;
            else st499.nwholdskip1229poison_b++;
        } }
      { /*1230 Blit-skip composition diagnostic, logging only*/
        if (pres_outcome391[0] == 'b' && pres_outcome391[1] == 'l') {
            if (ske534) st499.blitskip1230skip_a++;
            else st499.blitskip1230skip_b++;
            if (skho534) st499.blitskip1230hold_a++;
            else st499.blitskip1230hold_b++;
            if (sks534>0) st499.blitskip1230streak_a++;
            else st499.blitskip1230streak_b++;
            if (pci547.load()>0) st499.blitskip1230pci_a++;
            else st499.blitskip1230pci_b++;
            if (g567.cb_inflight.load()>0) st499.blitskip1230cbi_a++;
            else st499.blitskip1230cbi_b++;
            if (g567.queue_poisoned.load()) st499.blitskip1230poison_a++;
            else st499.blitskip1230poison_b++;
        } }
      { /*1231 Retry-skip composition diagnostic, logging only*/
        if (pres_outcome391[0] == 'r') {
            if (ske534) st499.retryskip1231skip_a++;
            else st499.retryskip1231skip_b++;
            if (skho534) st499.retryskip1231hold_a++;
            else st499.retryskip1231hold_b++;
            if (sks534>0) st499.retryskip1231streak_a++;
            else st499.retryskip1231streak_b++;
            if (pci547.load()>0) st499.retryskip1231pci_a++;
            else st499.retryskip1231pci_b++;
            if (g567.cb_inflight.load()>0) st499.retryskip1231cbi_a++;
            else st499.retryskip1231cbi_b++;
            if (g567.queue_poisoned.load()) st499.retryskip1231poison_a++;
            else st499.retryskip1231poison_b++;
        } }
      { /*1233 Nodrawable-skip composition diagnostic, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'd') {
            if (ske534) st499.nodrawskip1233skip_a++;
            else st499.nodrawskip1233skip_b++;
            if (skho534) st499.nodrawskip1233hold_a++;
            else st499.nodrawskip1233hold_b++;
            if (sks534>0) st499.nodrawskip1233streak_a++;
            else st499.nodrawskip1233streak_b++;
            if (pci547.load()>0) st499.nodrawskip1233pci_a++;
            else st499.nodrawskip1233pci_b++;
            if (g567.cb_inflight.load()>0) st499.nodrawskip1233cbi_a++;
            else st499.nodrawskip1233cbi_b++;
            if (g567.queue_poisoned.load()) st499.nodrawskip1233poison_a++;
            else st499.nodrawskip1233poison_b++;
        } }
      { /*1234 Noenc-skip composition diagnostic, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'e') {
            if (ske534) st499.noencskip1234skip_a++;
            else st499.noencskip1234skip_b++;
            if (skho534) st499.noencskip1234hold_a++;
            else st499.noencskip1234hold_b++;
            if (sks534>0) st499.noencskip1234streak_a++;
            else st499.noencskip1234streak_b++;
            if (pci547.load()>0) st499.noencskip1234pci_a++;
            else st499.noencskip1234pci_b++;
            if (g567.cb_inflight.load()>0) st499.noencskip1234cbi_a++;
            else st499.noencskip1234cbi_b++;
            if (g567.queue_poisoned.load()) st499.noencskip1234poison_a++;
            else st499.noencskip1234poison_b++;
        } }
      { /*1235 Notex-skip composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 't') {
            if (ske534) st499.notexskip1235skip_a++;
            else st499.notexskip1235skip_b++;
            if (skho534) st499.notexskip1235hold_a++;
            else st499.notexskip1235hold_b++;
            if (sks534>0) st499.notexskip1235streak_a++;
            else st499.notexskip1235streak_b++;
            if (pci547.load()>0) st499.notexskip1235pci_a++;
            else st499.notexskip1235pci_b++;
            if (g567.cb_inflight.load()>0) st499.notexskip1235cbi_a++;
            else st499.notexskip1235cbi_b++;
            if (g567.queue_poisoned.load()) st499.notexskip1235poison_a++;
            else st499.notexskip1235poison_b++;
        } }
      { /*1237 Fmtmismatch-skip composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'f' && pres_outcome391[1] == 'm' && pres_outcome391[2] == 't') {
            if (ske534) st499.fmtmissskip1237skip_a++;
            else st499.fmtmissskip1237skip_b++;
            if (skho534) st499.fmtmissskip1237hold_a++;
            else st499.fmtmissskip1237hold_b++;
            if (sks534>0) st499.fmtmissskip1237streak_a++;
            else st499.fmtmissskip1237streak_b++;
            if (pci547.load()>0) st499.fmtmissskip1237pci_a++;
            else st499.fmtmissskip1237pci_b++;
            if (g567.cb_inflight.load()>0) st499.fmtmissskip1237cbi_a++;
            else st499.fmtmissskip1237cbi_b++;
            if (g567.queue_poisoned.load()) st499.fmtmissskip1237poison_a++;
            else st499.fmtmissskip1237poison_b++;
        } }
      { /*1238 Nonblit-skip composition diagnostic logging, logging only*/
        if (!(pres_outcome391[0] == 'b' && pres_outcome391[1] == 'l')) {
            if (ske534) st499.nonblitskip1238skip_a++;
            else st499.nonblitskip1238skip_b++;
            if (skho534) st499.nonblitskip1238hold_a++;
            else st499.nonblitskip1238hold_b++;
            if (sks534>0) st499.nonblitskip1238streak_a++;
            else st499.nonblitskip1238streak_b++;
            if (pci547.load()>0) st499.nonblitskip1238pci_a++;
            else st499.nonblitskip1238pci_b++;
            if (g567.cb_inflight.load()>0) st499.nonblitskip1238cbi_a++;
            else st499.nonblitskip1238cbi_b++;
            if (g567.queue_poisoned.load()) st499.nonblitskip1238poison_a++;
            else st499.nonblitskip1238poison_b++;
        } }
      { /*1239 Retry-frame composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'r') {
            if (diag1203_taint) st499.retryframe1239taint_a++;
            else st499.retryframe1239taint_b++;
            if (fcs534 == 1) st499.retryframe1239fcs_a++;
            else st499.retryframe1239fcs_b++;
            if (s415fp547 > 1) st499.retryframe1239pass_a++;
            else st499.retryframe1239pass_b++;
            if (g567.swap910_frame_clears > 0) st499.retryframe1239clear_a++;
            else st499.retryframe1239clear_b++;
            if (diag1203_holds > 0) st499.retryframe1239holds_a++;
            else st499.retryframe1239holds_b++;
            if (diag1203_pd) st499.retryframe1239pd_a++;
            else st499.retryframe1239pd_b++;
        } }
      { /*1240 Notex-frame composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 't') {
            if (diag1203_taint) st499.notexframe1240taint_a++;
            else st499.notexframe1240taint_b++;
            if (fcs534 == 1) st499.notexframe1240fcs_a++;
            else st499.notexframe1240fcs_b++;
            if (s415fp547 > 1) st499.notexframe1240pass_a++;
            else st499.notexframe1240pass_b++;
            if (g567.swap910_frame_clears > 0) st499.notexframe1240clear_a++;
            else st499.notexframe1240clear_b++;
            if (diag1203_holds > 0) st499.notexframe1240holds_a++;
            else st499.notexframe1240holds_b++;
            if (diag1203_pd) st499.notexframe1240pd_a++;
            else st499.notexframe1240pd_b++;
        } }
      { /*1242 Nodrawable-frame composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'd') {
            if (diag1203_taint) st499.nodrawframe1242taint_a++;
            else st499.nodrawframe1242taint_b++;
            if (fcs534 == 1) st499.nodrawframe1242fcs_a++;
            else st499.nodrawframe1242fcs_b++;
            if (s415fp547 > 1) st499.nodrawframe1242pass_a++;
            else st499.nodrawframe1242pass_b++;
            if (g567.swap910_frame_clears > 0) st499.nodrawframe1242clear_a++;
            else st499.nodrawframe1242clear_b++;
            if (diag1203_holds > 0) st499.nodrawframe1242holds_a++;
            else st499.nodrawframe1242holds_b++;
            if (diag1203_pd) st499.nodrawframe1242pd_a++;
            else st499.nodrawframe1242pd_b++;
        } }
      { /*1243 Blit-frame composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'b' && pres_outcome391[1] == 'l') {
            if (diag1203_taint) st499.blitframe1243taint_a++;
            else st499.blitframe1243taint_b++;
            if (fcs534 == 1) st499.blitframe1243fcs_a++;
            else st499.blitframe1243fcs_b++;
            if (s415fp547 > 1) st499.blitframe1243pass_a++;
            else st499.blitframe1243pass_b++;
            if (g567.swap910_frame_clears > 0) st499.blitframe1243clear_a++;
            else st499.blitframe1243clear_b++;
            if (diag1203_holds > 0) st499.blitframe1243holds_a++;
            else st499.blitframe1243holds_b++;
            if (diag1203_pd) st499.blitframe1243pd_a++;
            else st499.blitframe1243pd_b++;
        } }
      { /*1244 Faulthold-frame composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'f' && pres_outcome391[1] == 'a') {
            if (diag1203_taint) st499.faultholdframe1244taint_a++;
            else st499.faultholdframe1244taint_b++;
            if (fcs534 == 1) st499.faultholdframe1244fcs_a++;
            else st499.faultholdframe1244fcs_b++;
            if (s415fp547 > 1) st499.faultholdframe1244pass_a++;
            else st499.faultholdframe1244pass_b++;
            if (g567.swap910_frame_clears > 0) st499.faultholdframe1244clear_a++;
            else st499.faultholdframe1244clear_b++;
            if (diag1203_holds > 0) st499.faultholdframe1244holds_a++;
            else st499.faultholdframe1244holds_b++;
            if (diag1203_pd) st499.faultholdframe1244pd_a++;
            else st499.faultholdframe1244pd_b++;
        } }
      { /*1246 Fmtmismatch-frame composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'f' && pres_outcome391[1] == 'm' && pres_outcome391[2] == 't') {
            if (diag1203_taint) st499.fmtmissframe1246taint_a++;
            else st499.fmtmissframe1246taint_b++;
            if (fcs534 == 1) st499.fmtmissframe1246fcs_a++;
            else st499.fmtmissframe1246fcs_b++;
            if (s415fp547 > 1) st499.fmtmissframe1246pass_a++;
            else st499.fmtmissframe1246pass_b++;
            if (g567.swap910_frame_clears > 0) st499.fmtmissframe1246clear_a++;
            else st499.fmtmissframe1246clear_b++;
            if (diag1203_holds > 0) st499.fmtmissframe1246holds_a++;
            else st499.fmtmissframe1246holds_b++;
            if (diag1203_pd) st499.fmtmissframe1246pd_a++;
            else st499.fmtmissframe1246pd_b++;
        } }
      { /*1247 Tornskip-frame composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 't') {
            if (diag1203_taint) st499.tornframe1247taint_a++;
            else st499.tornframe1247taint_b++;
            if (fcs534 == 1) st499.tornframe1247fcs_a++;
            else st499.tornframe1247fcs_b++;
            if (s415fp547 > 1) st499.tornframe1247pass_a++;
            else st499.tornframe1247pass_b++;
            if (g567.swap910_frame_clears > 0) st499.tornframe1247clear_a++;
            else st499.tornframe1247clear_b++;
            if (diag1203_holds > 0) st499.tornframe1247holds_a++;
            else st499.tornframe1247holds_b++;
            if (diag1203_pd) st499.tornframe1247pd_a++;
            else st499.tornframe1247pd_b++;
        } }
      { /*1248 Nowritehold-frame composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'w') {
            if (diag1203_taint) st499.nwholdframe1248taint_a++;
            else st499.nwholdframe1248taint_b++;
            if (fcs534 == 1) st499.nwholdframe1248fcs_a++;
            else st499.nwholdframe1248fcs_b++;
            if (s415fp547 > 1) st499.nwholdframe1248pass_a++;
            else st499.nwholdframe1248pass_b++;
            if (g567.swap910_frame_clears > 0) st499.nwholdframe1248clear_a++;
            else st499.nwholdframe1248clear_b++;
            if (diag1203_holds > 0) st499.nwholdframe1248holds_a++;
            else st499.nwholdframe1248holds_b++;
            if (diag1203_pd) st499.nwholdframe1248pd_a++;
            else st499.nwholdframe1248pd_b++;
        } }
      { /*1250 Noenc-frame composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'e') {
            if (diag1203_taint) st499.noencframe1250taint_a++;
            else st499.noencframe1250taint_b++;
            if (fcs534 == 1) st499.noencframe1250fcs_a++;
            else st499.noencframe1250fcs_b++;
            if (s415fp547 > 1) st499.noencframe1250pass_a++;
            else st499.noencframe1250pass_b++;
            if (g567.swap910_frame_clears > 0) st499.noencframe1250clear_a++;
            else st499.noencframe1250clear_b++;
            if (diag1203_holds > 0) st499.noencframe1250holds_a++;
            else st499.noencframe1250holds_b++;
            if (diag1203_pd) st499.noencframe1250pd_a++;
            else st499.noencframe1250pd_b++;
        } }
      { /*1251 Blit-load composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'b' && pres_outcome391[1] == 'l') {
            if (g567.swap415_frame_loads > 0) st499.blitload1251load_a++;
            else st499.blitload1251load_b++;
            if (g567.swap415_frame_dcs > 0) st499.blitload1251dc_a++;
            else st499.blitload1251dc_b++;
            if (g567.swap415_frame_loads == s415fp547) st499.blitload1251eq_a++;
            else st499.blitload1251eq_b++;
            if (g567.swap910_frame_clears == s415fp547) st499.blitload1251cleareq_a++;
            else st499.blitload1251cleareq_b++;
            if (fault_near) st499.blitload1251fault_a++;
            else st499.blitload1251fault_b++;
            if (diag1204_cap) st499.blitload1251cap_a++;
            else st499.blitload1251cap_b++;
        } }
      { /*1252 Faulthold-load composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'f' && pres_outcome391[1] == 'a') {
            if (g567.swap415_frame_loads > 0) st499.faultholdload1252load_a++;
            else st499.faultholdload1252load_b++;
            if (g567.swap415_frame_dcs > 0) st499.faultholdload1252dc_a++;
            else st499.faultholdload1252dc_b++;
            if (g567.swap415_frame_loads == s415fp547) st499.faultholdload1252eq_a++;
            else st499.faultholdload1252eq_b++;
            if (g567.swap910_frame_clears == s415fp547) st499.faultholdload1252cleareq_a++;
            else st499.faultholdload1252cleareq_b++;
            if (fault_near) st499.faultholdload1252fault_a++;
            else st499.faultholdload1252fault_b++;
            if (diag1204_cap) st499.faultholdload1252cap_a++;
            else st499.faultholdload1252cap_b++;
        } }
      { /*1253 Tornskip-load composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 't') {
            if (g567.swap415_frame_loads > 0) st499.tornload1253load_a++;
            else st499.tornload1253load_b++;
            if (g567.swap415_frame_dcs > 0) st499.tornload1253dc_a++;
            else st499.tornload1253dc_b++;
            if (g567.swap415_frame_loads == s415fp547) st499.tornload1253eq_a++;
            else st499.tornload1253eq_b++;
            if (g567.swap910_frame_clears == s415fp547) st499.tornload1253cleareq_a++;
            else st499.tornload1253cleareq_b++;
            if (fault_near) st499.tornload1253fault_a++;
            else st499.tornload1253fault_b++;
            if (diag1204_cap) st499.tornload1253cap_a++;
            else st499.tornload1253cap_b++;
        } }
      { /*1255 Nowritehold-load composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'w') {
            if (g567.swap415_frame_loads > 0) st499.nwholdload1255load_a++;
            else st499.nwholdload1255load_b++;
            if (g567.swap415_frame_dcs > 0) st499.nwholdload1255dc_a++;
            else st499.nwholdload1255dc_b++;
            if (g567.swap415_frame_loads == s415fp547) st499.nwholdload1255eq_a++;
            else st499.nwholdload1255eq_b++;
            if (g567.swap910_frame_clears == s415fp547) st499.nwholdload1255cleareq_a++;
            else st499.nwholdload1255cleareq_b++;
            if (fault_near) st499.nwholdload1255fault_a++;
            else st499.nwholdload1255fault_b++;
            if (diag1204_cap) st499.nwholdload1255cap_a++;
            else st499.nwholdload1255cap_b++;
        } }
      { /*1256 Noenc-load composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'e') {
            if (g567.swap415_frame_loads > 0) st499.noencload1256load_a++;
            else st499.noencload1256load_b++;
            if (g567.swap415_frame_dcs > 0) st499.noencload1256dc_a++;
            else st499.noencload1256dc_b++;
            if (g567.swap415_frame_loads == s415fp547) st499.noencload1256eq_a++;
            else st499.noencload1256eq_b++;
            if (g567.swap910_frame_clears == s415fp547) st499.noencload1256cleareq_a++;
            else st499.noencload1256cleareq_b++;
            if (fault_near) st499.noencload1256fault_a++;
            else st499.noencload1256fault_b++;
            if (diag1204_cap) st499.noencload1256cap_a++;
            else st499.noencload1256cap_b++;
        } }
      { /*1257 Retry-load composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'r') {
            if (g567.swap415_frame_loads > 0) st499.retryload1257load_a++;
            else st499.retryload1257load_b++;
            if (g567.swap415_frame_dcs > 0) st499.retryload1257dc_a++;
            else st499.retryload1257dc_b++;
            if (g567.swap415_frame_loads == s415fp547) st499.retryload1257eq_a++;
            else st499.retryload1257eq_b++;
            if (g567.swap910_frame_clears == s415fp547) st499.retryload1257cleareq_a++;
            else st499.retryload1257cleareq_b++;
            if (fault_near) st499.retryload1257fault_a++;
            else st499.retryload1257fault_b++;
            if (diag1204_cap) st499.retryload1257cap_a++;
            else st499.retryload1257cap_b++;
        } }
      { /*1259 Nodrawable-load composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'd') {
            if (g567.swap415_frame_loads > 0) st499.nodrawload1259load_a++;
            else st499.nodrawload1259load_b++;
            if (g567.swap415_frame_dcs > 0) st499.nodrawload1259dc_a++;
            else st499.nodrawload1259dc_b++;
            if (g567.swap415_frame_loads == s415fp547) st499.nodrawload1259eq_a++;
            else st499.nodrawload1259eq_b++;
            if (g567.swap910_frame_clears == s415fp547) st499.nodrawload1259cleareq_a++;
            else st499.nodrawload1259cleareq_b++;
            if (fault_near) st499.nodrawload1259fault_a++;
            else st499.nodrawload1259fault_b++;
            if (diag1204_cap) st499.nodrawload1259cap_a++;
            else st499.nodrawload1259cap_b++;
        } }
      { /*1260 Fmtmismatch-load composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'f' && pres_outcome391[1] == 'm' && pres_outcome391[2] == 't') {
            if (g567.swap415_frame_loads > 0) st499.fmtload1260load_a++;
            else st499.fmtload1260load_b++;
            if (g567.swap415_frame_dcs > 0) st499.fmtload1260dc_a++;
            else st499.fmtload1260dc_b++;
            if (g567.swap415_frame_loads == s415fp547) st499.fmtload1260eq_a++;
            else st499.fmtload1260eq_b++;
            if (g567.swap910_frame_clears == s415fp547) st499.fmtload1260cleareq_a++;
            else st499.fmtload1260cleareq_b++;
            if (fault_near) st499.fmtload1260fault_a++;
            else st499.fmtload1260fault_b++;
            if (diag1204_cap) st499.fmtload1260cap_a++;
            else st499.fmtload1260cap_b++;
        } }
      { /*1261 Notex-load composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 't') {
            if (g567.swap415_frame_loads > 0) st499.notexload1261load_a++;
            else st499.notexload1261load_b++;
            if (g567.swap415_frame_dcs > 0) st499.notexload1261dc_a++;
            else st499.notexload1261dc_b++;
            if (g567.swap415_frame_loads == s415fp547) st499.notexload1261eq_a++;
            else st499.notexload1261eq_b++;
            if (g567.swap910_frame_clears == s415fp547) st499.notexload1261cleareq_a++;
            else st499.notexload1261cleareq_b++;
            if (fault_near) st499.notexload1261fault_a++;
            else st499.notexload1261fault_b++;
            if (diag1204_cap) st499.notexload1261cap_a++;
            else st499.notexload1261cap_b++;
        } }
      { /*1263 Blit-passbucket composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'b' && pres_outcome391[1] == 'l') {
            if (s415fp547 == 0) st499.blitpass1263p0_a++;
            else st499.blitpass1263p0_b++;
            if (s415fp547 == 1) st499.blitpass1263p1_a++;
            else st499.blitpass1263p1_b++;
            if (s415fp547 > 1) st499.blitpass1263pgt_a++;
            else st499.blitpass1263pgt_b++;
            if (g567.swap910_frame_clears == 0) st499.blitpass1263c0_a++;
            else st499.blitpass1263c0_b++;
            if (g567.swap910_frame_clears == 1) st499.blitpass1263c1_a++;
            else st499.blitpass1263c1_b++;
            if (g567.swap910_frame_clears > 1) st499.blitpass1263cgt_a++;
            else st499.blitpass1263cgt_b++;
        } }
      { /*1264 Faulthold-passbucket composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'f') {
            if (s415fp547 == 0) st499.faultholdpass1264p0_a++;
            else st499.faultholdpass1264p0_b++;
            if (s415fp547 == 1) st499.faultholdpass1264p1_a++;
            else st499.faultholdpass1264p1_b++;
            if (s415fp547 > 1) st499.faultholdpass1264pgt_a++;
            else st499.faultholdpass1264pgt_b++;
            if (g567.swap910_frame_clears == 0) st499.faultholdpass1264c0_a++;
            else st499.faultholdpass1264c0_b++;
            if (g567.swap910_frame_clears == 1) st499.faultholdpass1264c1_a++;
            else st499.faultholdpass1264c1_b++;
            if (g567.swap910_frame_clears > 1) st499.faultholdpass1264cgt_a++;
            else st499.faultholdpass1264cgt_b++;
        } }
      { /*1265 Tornskip-passbucket composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 't') {
            if (s415fp547 == 0) st499.tornpass1265p0_a++;
            else st499.tornpass1265p0_b++;
            if (s415fp547 == 1) st499.tornpass1265p1_a++;
            else st499.tornpass1265p1_b++;
            if (s415fp547 > 1) st499.tornpass1265pgt_a++;
            else st499.tornpass1265pgt_b++;
            if (g567.swap910_frame_clears == 0) st499.tornpass1265c0_a++;
            else st499.tornpass1265c0_b++;
            if (g567.swap910_frame_clears == 1) st499.tornpass1265c1_a++;
            else st499.tornpass1265c1_b++;
            if (g567.swap910_frame_clears > 1) st499.tornpass1265cgt_a++;
            else st499.tornpass1265cgt_b++;
        } }
      { /*1267 Nowritehold-passbucket composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'w') {
            if (s415fp547 == 0) st499.nwholdpass1267p0_a++;
            else st499.nwholdpass1267p0_b++;
            if (s415fp547 == 1) st499.nwholdpass1267p1_a++;
            else st499.nwholdpass1267p1_b++;
            if (s415fp547 > 1) st499.nwholdpass1267pgt_a++;
            else st499.nwholdpass1267pgt_b++;
            if (g567.swap910_frame_clears == 0) st499.nwholdpass1267c0_a++;
            else st499.nwholdpass1267c0_b++;
            if (g567.swap910_frame_clears == 1) st499.nwholdpass1267c1_a++;
            else st499.nwholdpass1267c1_b++;
            if (g567.swap910_frame_clears > 1) st499.nwholdpass1267cgt_a++;
            else st499.nwholdpass1267cgt_b++;
        } }
      { /*1268 Noenc-passbucket composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'e') {
            if (s415fp547 == 0) st499.noencpass1268p0_a++;
            else st499.noencpass1268p0_b++;
            if (s415fp547 == 1) st499.noencpass1268p1_a++;
            else st499.noencpass1268p1_b++;
            if (s415fp547 > 1) st499.noencpass1268pgt_a++;
            else st499.noencpass1268pgt_b++;
            if (g567.swap910_frame_clears == 0) st499.noencpass1268c0_a++;
            else st499.noencpass1268c0_b++;
            if (g567.swap910_frame_clears == 1) st499.noencpass1268c1_a++;
            else st499.noencpass1268c1_b++;
            if (g567.swap910_frame_clears > 1) st499.noencpass1268cgt_a++;
            else st499.noencpass1268cgt_b++;
        } }
      { /*1269 Retry-passbucket composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'r') {
            if (s415fp547 == 0) st499.retrypass1269p0_a++;
            else st499.retrypass1269p0_b++;
            if (s415fp547 == 1) st499.retrypass1269p1_a++;
            else st499.retrypass1269p1_b++;
            if (s415fp547 > 1) st499.retrypass1269pgt_a++;
            else st499.retrypass1269pgt_b++;
            if (g567.swap910_frame_clears == 0) st499.retrypass1269c0_a++;
            else st499.retrypass1269c0_b++;
            if (g567.swap910_frame_clears == 1) st499.retrypass1269c1_a++;
            else st499.retrypass1269c1_b++;
            if (g567.swap910_frame_clears > 1) st499.retrypass1269cgt_a++;
            else st499.retrypass1269cgt_b++;
        } }
      { /*1270 Nodrawable-passbucket composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'd') {
            if (s415fp547 == 0) st499.nodrawpass1270p0_a++;
            else st499.nodrawpass1270p0_b++;
            if (s415fp547 == 1) st499.nodrawpass1270p1_a++;
            else st499.nodrawpass1270p1_b++;
            if (s415fp547 > 1) st499.nodrawpass1270pgt_a++;
            else st499.nodrawpass1270pgt_b++;
            if (g567.swap910_frame_clears == 0) st499.nodrawpass1270c0_a++;
            else st499.nodrawpass1270c0_b++;
            if (g567.swap910_frame_clears == 1) st499.nodrawpass1270c1_a++;
            else st499.nodrawpass1270c1_b++;
            if (g567.swap910_frame_clears > 1) st499.nodrawpass1270cgt_a++;
            else st499.nodrawpass1270cgt_b++;
        } }
      { /*1272 Fmtmismatch-passbucket composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'f' && pres_outcome391[1] == 'm' && pres_outcome391[2] == 't') {
            if (s415fp547 == 0) st499.fmtmisspass1272p0_a++;
            else st499.fmtmisspass1272p0_b++;
            if (s415fp547 == 1) st499.fmtmisspass1272p1_a++;
            else st499.fmtmisspass1272p1_b++;
            if (s415fp547 > 1) st499.fmtmisspass1272pgt_a++;
            else st499.fmtmisspass1272pgt_b++;
            if (g567.swap910_frame_clears == 0) st499.fmtmisspass1272c0_a++;
            else st499.fmtmisspass1272c0_b++;
            if (g567.swap910_frame_clears == 1) st499.fmtmisspass1272c1_a++;
            else st499.fmtmisspass1272c1_b++;
            if (g567.swap910_frame_clears > 1) st499.fmtmisspass1272cgt_a++;
            else st499.fmtmisspass1272cgt_b++;
        } }
      { /*1273 Notex-passbucket composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 't') {
            if (s415fp547 == 0) st499.notexpass1273p0_a++;
            else st499.notexpass1273p0_b++;
            if (s415fp547 == 1) st499.notexpass1273p1_a++;
            else st499.notexpass1273p1_b++;
            if (s415fp547 > 1) st499.notexpass1273pgt_a++;
            else st499.notexpass1273pgt_b++;
            if (g567.swap910_frame_clears == 0) st499.notexpass1273c0_a++;
            else st499.notexpass1273c0_b++;
            if (g567.swap910_frame_clears == 1) st499.notexpass1273c1_a++;
            else st499.notexpass1273c1_b++;
            if (g567.swap910_frame_clears > 1) st499.notexpass1273cgt_a++;
            else st499.notexpass1273cgt_b++;
        } }
      { /*1274 Nonblit-passbucket composition diagnostic logging, logging only*/
        if (!(pres_outcome391[0] == 'b' && pres_outcome391[1] == 'l')) {
            if (s415fp547 == 0) st499.nonblitpass1274p0_a++;
            else st499.nonblitpass1274p0_b++;
            if (s415fp547 == 1) st499.nonblitpass1274p1_a++;
            else st499.nonblitpass1274p1_b++;
            if (s415fp547 > 1) st499.nonblitpass1274pgt_a++;
            else st499.nonblitpass1274pgt_b++;
            if (g567.swap910_frame_clears == 0) st499.nonblitpass1274c0_a++;
            else st499.nonblitpass1274c0_b++;
            if (g567.swap910_frame_clears == 1) st499.nonblitpass1274c1_a++;
            else st499.nonblitpass1274c1_b++;
            if (g567.swap910_frame_clears > 1) st499.nonblitpass1274cgt_a++;
            else st499.nonblitpass1274cgt_b++;
        } }
      { /*1276 Blit-prevoutcome composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'b' && pres_outcome391[1] == 'l') {
            if (g567.diag1209_prev_outcome == 'b') st499.blitprev1276pb_a++;
            else st499.blitprev1276pb_b++;
            if (g567.diag1209_prev_outcome == 't') st499.blitprev1276pt_a++;
            else st499.blitprev1276pt_b++;
            if (g567.diag1209_prev_outcome == 'f' || g567.diag1209_prev_outcome == 'n') st499.blitprev1276ph_a++;
            else st499.blitprev1276ph_b++;
            if (g567.diag1209_prev_outcome != 'b' && g567.diag1209_prev_outcome != 't' && g567.diag1209_prev_outcome != 'f' && g567.diag1209_prev_outcome != 'n') st499.blitprev1276po_a++;
            else st499.blitprev1276po_b++;
            if (g567.diag1209_prev_nw) st499.blitprev1276pnw_a++;
            else st499.blitprev1276pnw_b++;
            if (g567.diag1209_prev_cap) st499.blitprev1276pcap_a++;
            else st499.blitprev1276pcap_b++;
        } }
      { /*1277 Faulthold-prevoutcome composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'f' && pres_outcome391[1] == 'a') {
            if (g567.diag1209_prev_outcome == 'b') st499.fholdprev1277pb_a++;
            else st499.fholdprev1277pb_b++;
            if (g567.diag1209_prev_outcome == 't') st499.fholdprev1277pt_a++;
            else st499.fholdprev1277pt_b++;
            if (g567.diag1209_prev_outcome == 'f' || g567.diag1209_prev_outcome == 'n') st499.fholdprev1277ph_a++;
            else st499.fholdprev1277ph_b++;
            if (g567.diag1209_prev_outcome != 'b' && g567.diag1209_prev_outcome != 't' && g567.diag1209_prev_outcome != 'f' && g567.diag1209_prev_outcome != 'n') st499.fholdprev1277po_a++;
            else st499.fholdprev1277po_b++;
            if (g567.diag1209_prev_nw) st499.fholdprev1277pnw_a++;
            else st499.fholdprev1277pnw_b++;
            if (g567.diag1209_prev_cap) st499.fholdprev1277pcap_a++;
            else st499.fholdprev1277pcap_b++;
        } }
      { /*1278 Tornskip-prevoutcome composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 't') {
            if (g567.diag1209_prev_outcome == 'b') st499.tornprev1278pb_a++;
            else st499.tornprev1278pb_b++;
            if (g567.diag1209_prev_outcome == 't') st499.tornprev1278pt_a++;
            else st499.tornprev1278pt_b++;
            if (g567.diag1209_prev_outcome == 'f' || g567.diag1209_prev_outcome == 'n') st499.tornprev1278ph_a++;
            else st499.tornprev1278ph_b++;
            if (g567.diag1209_prev_outcome != 'b' && g567.diag1209_prev_outcome != 't' && g567.diag1209_prev_outcome != 'f' && g567.diag1209_prev_outcome != 'n') st499.tornprev1278po_a++;
            else st499.tornprev1278po_b++;
            if (g567.diag1209_prev_nw) st499.tornprev1278pnw_a++;
            else st499.tornprev1278pnw_b++;
            if (g567.diag1209_prev_cap) st499.tornprev1278pcap_a++;
            else st499.tornprev1278pcap_b++;
        } }
      { /*1279 Nowritehold-prevoutcome composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'w') {
            if (g567.diag1209_prev_outcome == 'b') st499.nwholdprev1279pb_a++;
            else st499.nwholdprev1279pb_b++;
            if (g567.diag1209_prev_outcome == 't') st499.nwholdprev1279pt_a++;
            else st499.nwholdprev1279pt_b++;
            if (g567.diag1209_prev_outcome == 'f' || g567.diag1209_prev_outcome == 'n') st499.nwholdprev1279ph_a++;
            else st499.nwholdprev1279ph_b++;
            if (g567.diag1209_prev_outcome != 'b' && g567.diag1209_prev_outcome != 't' && g567.diag1209_prev_outcome != 'f' && g567.diag1209_prev_outcome != 'n') st499.nwholdprev1279po_a++;
            else st499.nwholdprev1279po_b++;
            if (g567.diag1209_prev_nw) st499.nwholdprev1279pnw_a++;
            else st499.nwholdprev1279pnw_b++;
            if (g567.diag1209_prev_cap) st499.nwholdprev1279pcap_a++;
            else st499.nwholdprev1279pcap_b++;
        } }
      { /*1281 Noenc-prevoutcome composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'e') {
            if (g567.diag1209_prev_outcome == 'b') st499.noencprev1281pb_a++;
            else st499.noencprev1281pb_b++;
            if (g567.diag1209_prev_outcome == 't') st499.noencprev1281pt_a++;
            else st499.noencprev1281pt_b++;
            if (g567.diag1209_prev_outcome == 'f' || g567.diag1209_prev_outcome == 'n') st499.noencprev1281ph_a++;
            else st499.noencprev1281ph_b++;
            if (g567.diag1209_prev_outcome != 'b' && g567.diag1209_prev_outcome != 't' && g567.diag1209_prev_outcome != 'f' && g567.diag1209_prev_outcome != 'n') st499.noencprev1281po_a++;
            else st499.noencprev1281po_b++;
            if (g567.diag1209_prev_nw) st499.noencprev1281pnw_a++;
            else st499.noencprev1281pnw_b++;
            if (g567.diag1209_prev_cap) st499.noencprev1281pcap_a++;
            else st499.noencprev1281pcap_b++;
        } }
      { /*1282 Retry-prevoutcome composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'r') {
            if (g567.diag1209_prev_outcome == 'b') st499.retryprev1282pb_a++;
            else st499.retryprev1282pb_b++;
            if (g567.diag1209_prev_outcome == 't') st499.retryprev1282pt_a++;
            else st499.retryprev1282pt_b++;
            if (g567.diag1209_prev_outcome == 'f' || g567.diag1209_prev_outcome == 'n') st499.retryprev1282ph_a++;
            else st499.retryprev1282ph_b++;
            if (g567.diag1209_prev_outcome != 'b' && g567.diag1209_prev_outcome != 't' && g567.diag1209_prev_outcome != 'f' && g567.diag1209_prev_outcome != 'n') st499.retryprev1282po_a++;
            else st499.retryprev1282po_b++;
            if (g567.diag1209_prev_nw) st499.retryprev1282pnw_a++;
            else st499.retryprev1282pnw_b++;
            if (g567.diag1209_prev_cap) st499.retryprev1282pcap_a++;
            else st499.retryprev1282pcap_b++;
        } }
      { /*1283 Nodrawable-prevoutcome composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'd') {
            if (g567.diag1209_prev_outcome == 'b') st499.nodrawprev1283pb_a++;
            else st499.nodrawprev1283pb_b++;
            if (g567.diag1209_prev_outcome == 't') st499.nodrawprev1283pt_a++;
            else st499.nodrawprev1283pt_b++;
            if (g567.diag1209_prev_outcome == 'f' || g567.diag1209_prev_outcome == 'n') st499.nodrawprev1283ph_a++;
            else st499.nodrawprev1283ph_b++;
            if (g567.diag1209_prev_outcome != 'b' && g567.diag1209_prev_outcome != 't' && g567.diag1209_prev_outcome != 'f' && g567.diag1209_prev_outcome != 'n') st499.nodrawprev1283po_a++;
            else st499.nodrawprev1283po_b++;
            if (g567.diag1209_prev_nw) st499.nodrawprev1283pnw_a++;
            else st499.nodrawprev1283pnw_b++;
            if (g567.diag1209_prev_cap) st499.nodrawprev1283pcap_a++;
            else st499.nodrawprev1283pcap_b++;
        } }
      { /*1285 Fmtmismatch-prevoutcome composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'f' && pres_outcome391[1] == 'm' && pres_outcome391[2] == 't') {
            if (g567.diag1209_prev_outcome == 'b') st499.fmtprev1285pb_a++;
            else st499.fmtprev1285pb_b++;
            if (g567.diag1209_prev_outcome == 't') st499.fmtprev1285pt_a++;
            else st499.fmtprev1285pt_b++;
            if (g567.diag1209_prev_outcome == 'f' || g567.diag1209_prev_outcome == 'n') st499.fmtprev1285ph_a++;
            else st499.fmtprev1285ph_b++;
            if (g567.diag1209_prev_outcome != 'b' && g567.diag1209_prev_outcome != 't' && g567.diag1209_prev_outcome != 'f' && g567.diag1209_prev_outcome != 'n') st499.fmtprev1285po_a++;
            else st499.fmtprev1285po_b++;
            if (g567.diag1209_prev_nw) st499.fmtprev1285pnw_a++;
            else st499.fmtprev1285pnw_b++;
            if (g567.diag1209_prev_cap) st499.fmtprev1285pcap_a++;
            else st499.fmtprev1285pcap_b++;
        } }
      { /*1286 Notex-prevoutcome composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 't') {
            if (g567.diag1209_prev_outcome == 'b') st499.notexprev1286pb_a++;
            else st499.notexprev1286pb_b++;
            if (g567.diag1209_prev_outcome == 't') st499.notexprev1286pt_a++;
            else st499.notexprev1286pt_b++;
            if (g567.diag1209_prev_outcome == 'f' || g567.diag1209_prev_outcome == 'n') st499.notexprev1286ph_a++;
            else st499.notexprev1286ph_b++;
            if (g567.diag1209_prev_outcome != 'b' && g567.diag1209_prev_outcome != 't' && g567.diag1209_prev_outcome != 'f' && g567.diag1209_prev_outcome != 'n') st499.notexprev1286po_a++;
            else st499.notexprev1286po_b++;
            if (g567.diag1209_prev_nw) st499.notexprev1286pnw_a++;
            else st499.notexprev1286pnw_b++;
            if (g567.diag1209_prev_cap) st499.notexprev1286pcap_a++;
            else st499.notexprev1286pcap_b++;
        } }
      { /*1287 Nonblit-prevoutcome composition diagnostic logging, logging only*/
        if (!(pres_outcome391[0] == 'b' && pres_outcome391[1] == 'l')) {
            if (g567.diag1209_prev_outcome == 'b') st499.nonblitprev1287pb_a++;
            else st499.nonblitprev1287pb_b++;
            if (g567.diag1209_prev_outcome == 't') st499.nonblitprev1287pt_a++;
            else st499.nonblitprev1287pt_b++;
            if (g567.diag1209_prev_outcome == 'f' || g567.diag1209_prev_outcome == 'n') st499.nonblitprev1287ph_a++;
            else st499.nonblitprev1287ph_b++;
            if (g567.diag1209_prev_outcome != 'b' && g567.diag1209_prev_outcome != 't' && g567.diag1209_prev_outcome != 'f' && g567.diag1209_prev_outcome != 'n') st499.nonblitprev1287po_a++;
            else st499.nonblitprev1287po_b++;
            if (g567.diag1209_prev_nw) st499.nonblitprev1287pnw_a++;
            else st499.nonblitprev1287pnw_b++;
            if (g567.diag1209_prev_cap) st499.nonblitprev1287pcap_a++;
            else st499.nonblitprev1287pcap_b++;
        } }
      { /*1289 Blit-faultage composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'b' && pres_outcome391[1] == 'l') {
            if (!lf) st499.blitfault1289fn_a++;
            else st499.blitfault1289fn_b++;
            if (lf && presents499 >= lf && presents499 - lf <= 2) st499.blitfault1289fnear_a++;
            else st499.blitfault1289fnear_b++;
            if (lf && presents499 > lf + 2 && presents499 - lf <= 5) st499.blitfault1289fmid_a++;
            else st499.blitfault1289fmid_b++;
            if (lf && presents499 > lf + 5) st499.blitfault1289fold_a++;
            else st499.blitfault1289fold_b++;
            if (diag1203_taint) st499.blitfault1289taint_a++;
            else st499.blitfault1289taint_b++;
            if (diag1204_cap) st499.blitfault1289cap_a++;
            else st499.blitfault1289cap_b++;
        } }
      { /*1290 Faulthold-faultage composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'f') {
            if (!lf) st499.fholdfault1290fn_a++;
            else st499.fholdfault1290fn_b++;
            if (lf && presents499 >= lf && presents499 - lf <= 2) st499.fholdfault1290fnear_a++;
            else st499.fholdfault1290fnear_b++;
            if (lf && presents499 > lf + 2 && presents499 - lf <= 5) st499.fholdfault1290fmid_a++;
            else st499.fholdfault1290fmid_b++;
            if (lf && presents499 > lf + 5) st499.fholdfault1290fold_a++;
            else st499.fholdfault1290fold_b++;
            if (diag1203_taint) st499.fholdfault1290taint_a++;
            else st499.fholdfault1290taint_b++;
            if (diag1204_cap) st499.fholdfault1290cap_a++;
            else st499.fholdfault1290cap_b++;
        } }
      { /*1291 Tornskip-faultage composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 't') {
            if (!lf) st499.tornfault1291fn_a++;
            else st499.tornfault1291fn_b++;
            if (lf && presents499 >= lf && presents499 - lf <= 2) st499.tornfault1291fnear_a++;
            else st499.tornfault1291fnear_b++;
            if (lf && presents499 > lf + 2 && presents499 - lf <= 5) st499.tornfault1291fmid_a++;
            else st499.tornfault1291fmid_b++;
            if (lf && presents499 > lf + 5) st499.tornfault1291fold_a++;
            else st499.tornfault1291fold_b++;
            if (diag1203_taint) st499.tornfault1291taint_a++;
            else st499.tornfault1291taint_b++;
            if (diag1204_cap) st499.tornfault1291cap_a++;
            else st499.tornfault1291cap_b++;
        } }
      { /*1292 Nowritehold-faultage composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'w') {
            if (!lf) st499.nwholdfault1292fn_a++;
            else st499.nwholdfault1292fn_b++;
            if (lf && presents499 >= lf && presents499 - lf <= 2) st499.nwholdfault1292fnear_a++;
            else st499.nwholdfault1292fnear_b++;
            if (lf && presents499 > lf + 2 && presents499 - lf <= 5) st499.nwholdfault1292fmid_a++;
            else st499.nwholdfault1292fmid_b++;
            if (lf && presents499 > lf + 5) st499.nwholdfault1292fold_a++;
            else st499.nwholdfault1292fold_b++;
            if (diag1203_taint) st499.nwholdfault1292taint_a++;
            else st499.nwholdfault1292taint_b++;
            if (diag1204_cap) st499.nwholdfault1292cap_a++;
            else st499.nwholdfault1292cap_b++;
        } }
      { /*1294 Noenc-faultage composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'e') {
            if (!lf) st499.noencfault1294fn_a++;
            else st499.noencfault1294fn_b++;
            if (lf && presents499 >= lf && presents499 - lf <= 2) st499.noencfault1294fnear_a++;
            else st499.noencfault1294fnear_b++;
            if (lf && presents499 > lf + 2 && presents499 - lf <= 5) st499.noencfault1294fmid_a++;
            else st499.noencfault1294fmid_b++;
            if (lf && presents499 > lf + 5) st499.noencfault1294fold_a++;
            else st499.noencfault1294fold_b++;
            if (diag1203_taint) st499.noencfault1294taint_a++;
            else st499.noencfault1294taint_b++;
            if (diag1204_cap) st499.noencfault1294cap_a++;
            else st499.noencfault1294cap_b++;
        } }
      { /*1295 Retry-faultage composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'r') {
            if (!lf) st499.retryfault1295fn_a++;
            else st499.retryfault1295fn_b++;
            if (lf && presents499 >= lf && presents499 - lf <= 2) st499.retryfault1295fnear_a++;
            else st499.retryfault1295fnear_b++;
            if (lf && presents499 > lf + 2 && presents499 - lf <= 5) st499.retryfault1295fmid_a++;
            else st499.retryfault1295fmid_b++;
            if (lf && presents499 > lf + 5) st499.retryfault1295fold_a++;
            else st499.retryfault1295fold_b++;
            if (diag1203_taint) st499.retryfault1295taint_a++;
            else st499.retryfault1295taint_b++;
            if (diag1204_cap) st499.retryfault1295cap_a++;
            else st499.retryfault1295cap_b++;
        } }
      { /*1296 Nodrawable-faultage composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'd') {
            if (!lf) st499.nodrawfault1296fn_a++;
            else st499.nodrawfault1296fn_b++;
            if (lf && presents499 >= lf && presents499 - lf <= 2) st499.nodrawfault1296fnear_a++;
            else st499.nodrawfault1296fnear_b++;
            if (lf && presents499 > lf + 2 && presents499 - lf <= 5) st499.nodrawfault1296fmid_a++;
            else st499.nodrawfault1296fmid_b++;
            if (lf && presents499 > lf + 5) st499.nodrawfault1296fold_a++;
            else st499.nodrawfault1296fold_b++;
            if (diag1203_taint) st499.nodrawfault1296taint_a++;
            else st499.nodrawfault1296taint_b++;
            if (diag1204_cap) st499.nodrawfault1296cap_a++;
            else st499.nodrawfault1296cap_b++;
        } }
      { /*1298 Fmtmismatch-faultage composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'f' && pres_outcome391[1] == 'm' && pres_outcome391[2] == 't') {
            if (!lf) st499.fmtfault1298fn_a++;
            else st499.fmtfault1298fn_b++;
            if (lf && presents499 >= lf && presents499 - lf <= 2) st499.fmtfault1298fnear_a++;
            else st499.fmtfault1298fnear_b++;
            if (lf && presents499 > lf + 2 && presents499 - lf <= 5) st499.fmtfault1298fmid_a++;
            else st499.fmtfault1298fmid_b++;
            if (lf && presents499 > lf + 5) st499.fmtfault1298fold_a++;
            else st499.fmtfault1298fold_b++;
            if (diag1203_taint) st499.fmtfault1298taint_a++;
            else st499.fmtfault1298taint_b++;
            if (diag1204_cap) st499.fmtfault1298cap_a++;
            else st499.fmtfault1298cap_b++;
        } }
      { /*1299 Notex-faultage composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 't') {
            if (!lf) st499.notexfault1299fn_a++;
            else st499.notexfault1299fn_b++;
            if (lf && presents499 >= lf && presents499 - lf <= 2) st499.notexfault1299fnear_a++;
            else st499.notexfault1299fnear_b++;
            if (lf && presents499 > lf + 2 && presents499 - lf <= 5) st499.notexfault1299fmid_a++;
            else st499.notexfault1299fmid_b++;
            if (lf && presents499 > lf + 5) st499.notexfault1299fold_a++;
            else st499.notexfault1299fold_b++;
            if (diag1203_taint) st499.notexfault1299taint_a++;
            else st499.notexfault1299taint_b++;
            if (diag1204_cap) st499.notexfault1299cap_a++;
            else st499.notexfault1299cap_b++;
        } }
      { /*1300 Nonblit-faultage composition diagnostic logging, logging only*/
        if (!(pres_outcome391[0] == 'b' && pres_outcome391[1] == 'l')) {
            if (!lf) st499.nonblitfault1300fn_a++;
            else st499.nonblitfault1300fn_b++;
            if (lf && presents499 >= lf && presents499 - lf <= 2) st499.nonblitfault1300fnear_a++;
            else st499.nonblitfault1300fnear_b++;
            if (lf && presents499 > lf + 2 && presents499 - lf <= 5) st499.nonblitfault1300fmid_a++;
            else st499.nonblitfault1300fmid_b++;
            if (lf && presents499 > lf + 5) st499.nonblitfault1300fold_a++;
            else st499.nonblitfault1300fold_b++;
            if (diag1203_taint) st499.nonblitfault1300taint_a++;
            else st499.nonblitfault1300taint_b++;
            if (diag1204_cap) st499.nonblitfault1300cap_a++;
            else st499.nonblitfault1300cap_b++;
        } }
      { /*1302 Blit-holdsbucket composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'b' && pres_outcome391[1] == 'l') {
            if (diag1203_holds == 0) st499.blitholds1302h0_a++;
            else st499.blitholds1302h0_b++;
            if (diag1203_holds == 1) st499.blitholds1302h1_a++;
            else st499.blitholds1302h1_b++;
            if (diag1203_holds == 2) st499.blitholds1302h2_a++;
            else st499.blitholds1302h2_b++;
            if (diag1203_holds >= 3) st499.blitholds1302h3_a++;
            else st499.blitholds1302h3_b++;
            if (diag1203_taint) st499.blitholds1302taint_a++;
            else st499.blitholds1302taint_b++;
            if (diag1204_cap) st499.blitholds1302cap_a++;
            else st499.blitholds1302cap_b++;
        } }
      { /*1303 Faulthold-holdsbucket composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'f' && pres_outcome391[1] == 'a') {
            if (diag1203_holds == 0) st499.fholdholds1303h0_a++;
            else st499.fholdholds1303h0_b++;
            if (diag1203_holds == 1) st499.fholdholds1303h1_a++;
            else st499.fholdholds1303h1_b++;
            if (diag1203_holds == 2) st499.fholdholds1303h2_a++;
            else st499.fholdholds1303h2_b++;
            if (diag1203_holds >= 3) st499.fholdholds1303h3_a++;
            else st499.fholdholds1303h3_b++;
            if (diag1203_taint) st499.fholdholds1303taint_a++;
            else st499.fholdholds1303taint_b++;
            if (diag1204_cap) st499.fholdholds1303cap_a++;
            else st499.fholdholds1303cap_b++;
        } }
      { /*1304 Tornskip-holdsbucket composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 't') {
            if (diag1203_holds == 0) st499.tornholds1304h0_a++;
            else st499.tornholds1304h0_b++;
            if (diag1203_holds == 1) st499.tornholds1304h1_a++;
            else st499.tornholds1304h1_b++;
            if (diag1203_holds == 2) st499.tornholds1304h2_a++;
            else st499.tornholds1304h2_b++;
            if (diag1203_holds >= 3) st499.tornholds1304h3_a++;
            else st499.tornholds1304h3_b++;
            if (diag1203_taint) st499.tornholds1304taint_a++;
            else st499.tornholds1304taint_b++;
            if (diag1204_cap) st499.tornholds1304cap_a++;
            else st499.tornholds1304cap_b++;
        } }
      { /*1305 Nowritehold-holdsbucket composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'w') {
            if (diag1203_holds == 0) st499.nwholdholds1305h0_a++;
            else st499.nwholdholds1305h0_b++;
            if (diag1203_holds == 1) st499.nwholdholds1305h1_a++;
            else st499.nwholdholds1305h1_b++;
            if (diag1203_holds == 2) st499.nwholdholds1305h2_a++;
            else st499.nwholdholds1305h2_b++;
            if (diag1203_holds >= 3) st499.nwholdholds1305h3_a++;
            else st499.nwholdholds1305h3_b++;
            if (diag1203_taint) st499.nwholdholds1305taint_a++;
            else st499.nwholdholds1305taint_b++;
            if (diag1204_cap) st499.nwholdholds1305cap_a++;
            else st499.nwholdholds1305cap_b++;
        } }
      { /*1307 Noenc-holdsbucket composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'e') {
            if (diag1203_holds == 0) st499.noenholds1307h0_a++;
            else st499.noenholds1307h0_b++;
            if (diag1203_holds == 1) st499.noenholds1307h1_a++;
            else st499.noenholds1307h1_b++;
            if (diag1203_holds == 2) st499.noenholds1307h2_a++;
            else st499.noenholds1307h2_b++;
            if (diag1203_holds >= 3) st499.noenholds1307h3_a++;
            else st499.noenholds1307h3_b++;
            if (diag1203_taint) st499.noenholds1307taint_a++;
            else st499.noenholds1307taint_b++;
            if (diag1204_cap) st499.noenholds1307cap_a++;
            else st499.noenholds1307cap_b++;
        } }
      { /*1308 Retry-holdsbucket composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'r') {
            if (diag1203_holds == 0) st499.retryholds1308h0_a++;
            else st499.retryholds1308h0_b++;
            if (diag1203_holds == 1) st499.retryholds1308h1_a++;
            else st499.retryholds1308h1_b++;
            if (diag1203_holds == 2) st499.retryholds1308h2_a++;
            else st499.retryholds1308h2_b++;
            if (diag1203_holds >= 3) st499.retryholds1308h3_a++;
            else st499.retryholds1308h3_b++;
            if (diag1203_taint) st499.retryholds1308taint_a++;
            else st499.retryholds1308taint_b++;
            if (diag1204_cap) st499.retryholds1308cap_a++;
            else st499.retryholds1308cap_b++;
        } }
      { /*1309 Nodrawable-holdsbucket composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'd') {
            if (diag1203_holds == 0) st499.nodrawholds1309h0_a++;
            else st499.nodrawholds1309h0_b++;
            if (diag1203_holds == 1) st499.nodrawholds1309h1_a++;
            else st499.nodrawholds1309h1_b++;
            if (diag1203_holds == 2) st499.nodrawholds1309h2_a++;
            else st499.nodrawholds1309h2_b++;
            if (diag1203_holds >= 3) st499.nodrawholds1309h3_a++;
            else st499.nodrawholds1309h3_b++;
            if (diag1203_taint) st499.nodrawholds1309taint_a++;
            else st499.nodrawholds1309taint_b++;
            if (diag1204_cap) st499.nodrawholds1309cap_a++;
            else st499.nodrawholds1309cap_b++;
        } }
      { /*1311 Fmtmismatch-holdsbucket composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'f' && pres_outcome391[1] == 'm' && pres_outcome391[2] == 't') {
            if (diag1203_holds == 0) st499.fmtholds1311h0_a++;
            else st499.fmtholds1311h0_b++;
            if (diag1203_holds == 1) st499.fmtholds1311h1_a++;
            else st499.fmtholds1311h1_b++;
            if (diag1203_holds == 2) st499.fmtholds1311h2_a++;
            else st499.fmtholds1311h2_b++;
            if (diag1203_holds >= 3) st499.fmtholds1311h3_a++;
            else st499.fmtholds1311h3_b++;
            if (diag1203_taint) st499.fmtholds1311taint_a++;
            else st499.fmtholds1311taint_b++;
            if (diag1204_cap) st499.fmtholds1311cap_a++;
            else st499.fmtholds1311cap_b++;
        } }
      { /*1312 Notex-holdsbucket composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 't') {
            if (diag1203_holds == 0) st499.notexholds1312h0_a++;
            else st499.notexholds1312h0_b++;
            if (diag1203_holds == 1) st499.notexholds1312h1_a++;
            else st499.notexholds1312h1_b++;
            if (diag1203_holds == 2) st499.notexholds1312h2_a++;
            else st499.notexholds1312h2_b++;
            if (diag1203_holds >= 3) st499.notexholds1312h3_a++;
            else st499.notexholds1312h3_b++;
            if (diag1203_taint) st499.notexholds1312taint_a++;
            else st499.notexholds1312taint_b++;
            if (diag1204_cap) st499.notexholds1312cap_a++;
            else st499.notexholds1312cap_b++;
        } }
      { /*1313 Nonblit-holdsbucket composition diagnostic logging, logging only*/
        if (!(pres_outcome391[0] == 'b' && pres_outcome391[1] == 'l')) {
            if (diag1203_holds == 0) st499.nonblitholds1313h0_a++;
            else st499.nonblitholds1313h0_b++;
            if (diag1203_holds == 1) st499.nonblitholds1313h1_a++;
            else st499.nonblitholds1313h1_b++;
            if (diag1203_holds == 2) st499.nonblitholds1313h2_a++;
            else st499.nonblitholds1313h2_b++;
            if (diag1203_holds >= 3) st499.nonblitholds1313h3_a++;
            else st499.nonblitholds1313h3_b++;
            if (diag1203_taint) st499.nonblitholds1313taint_a++;
            else st499.nonblitholds1313taint_b++;
            if (diag1204_cap) st499.nonblitholds1313cap_a++;
            else st499.nonblitholds1313cap_b++;
        } }
      { /*1315 Blit-commitstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'b' && pres_outcome391[1] == 'l') {
            if (fcs534 == 0) st499.blitstate1315s0_a++;
            else st499.blitstate1315s0_b++;
            if (fcs534 == 1) st499.blitstate1315s1_a++;
            else st499.blitstate1315s1_b++;
            if (fcs534 == 2) st499.blitstate1315s2_a++;
            else st499.blitstate1315s2_b++;
            if (fcs534 > 2) st499.blitstate1315sx_a++;
            else st499.blitstate1315sx_b++;
            if (diag1203_taint) st499.blitstate1315taint_a++;
            else st499.blitstate1315taint_b++;
            if (diag1204_cap) st499.blitstate1315cap_a++;
            else st499.blitstate1315cap_b++;
        } }
      { /*1316 Faulthold-commitstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'f' && pres_outcome391[1] == 'a') {
            if (fcs534 == 0) st499.fholdstate1316s0_a++;
            else st499.fholdstate1316s0_b++;
            if (fcs534 == 1) st499.fholdstate1316s1_a++;
            else st499.fholdstate1316s1_b++;
            if (fcs534 == 2) st499.fholdstate1316s2_a++;
            else st499.fholdstate1316s2_b++;
            if (fcs534 > 2) st499.fholdstate1316sx_a++;
            else st499.fholdstate1316sx_b++;
            if (diag1203_taint) st499.fholdstate1316taint_a++;
            else st499.fholdstate1316taint_b++;
            if (diag1204_cap) st499.fholdstate1316cap_a++;
            else st499.fholdstate1316cap_b++;
        } }
      { /*1317 Tornskip-commitstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 't') {
            if (fcs534 == 0) st499.tornstate1317s0_a++;
            else st499.tornstate1317s0_b++;
            if (fcs534 == 1) st499.tornstate1317s1_a++;
            else st499.tornstate1317s1_b++;
            if (fcs534 == 2) st499.tornstate1317s2_a++;
            else st499.tornstate1317s2_b++;
            if (fcs534 > 2) st499.tornstate1317sx_a++;
            else st499.tornstate1317sx_b++;
            if (diag1203_taint) st499.tornstate1317taint_a++;
            else st499.tornstate1317taint_b++;
            if (diag1204_cap) st499.tornstate1317cap_a++;
            else st499.tornstate1317cap_b++;
        } }
      { /*1318 Nowritehold-commitstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'w') {
            if (fcs534 == 0) st499.nwholdstate1318s0_a++;
            else st499.nwholdstate1318s0_b++;
            if (fcs534 == 1) st499.nwholdstate1318s1_a++;
            else st499.nwholdstate1318s1_b++;
            if (fcs534 == 2) st499.nwholdstate1318s2_a++;
            else st499.nwholdstate1318s2_b++;
            if (fcs534 > 2) st499.nwholdstate1318sx_a++;
            else st499.nwholdstate1318sx_b++;
            if (diag1203_taint) st499.nwholdstate1318taint_a++;
            else st499.nwholdstate1318taint_b++;
            if (diag1204_cap) st499.nwholdstate1318cap_a++;
            else st499.nwholdstate1318cap_b++;
        } }
      { /*1320 Noenc-commitstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'e') {
            if (fcs534 == 0) st499.noencstate1320s0_a++;
            else st499.noencstate1320s0_b++;
            if (fcs534 == 1) st499.noencstate1320s1_a++;
            else st499.noencstate1320s1_b++;
            if (fcs534 == 2) st499.noencstate1320s2_a++;
            else st499.noencstate1320s2_b++;
            if (fcs534 > 2) st499.noencstate1320sx_a++;
            else st499.noencstate1320sx_b++;
            if (diag1203_taint) st499.noencstate1320taint_a++;
            else st499.noencstate1320taint_b++;
            if (diag1204_cap) st499.noencstate1320cap_a++;
            else st499.noencstate1320cap_b++;
        } }
      { /*1321 Retry-commitstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'r') {
            if (fcs534 == 0) st499.retrystate1321s0_a++;
            else st499.retrystate1321s0_b++;
            if (fcs534 == 1) st499.retrystate1321s1_a++;
            else st499.retrystate1321s1_b++;
            if (fcs534 == 2) st499.retrystate1321s2_a++;
            else st499.retrystate1321s2_b++;
            if (fcs534 > 2) st499.retrystate1321sx_a++;
            else st499.retrystate1321sx_b++;
            if (diag1203_taint) st499.retrystate1321taint_a++;
            else st499.retrystate1321taint_b++;
            if (diag1204_cap) st499.retrystate1321cap_a++;
            else st499.retrystate1321cap_b++;
        } }
      { /*1322 Nodrawable-commitstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'd') {
            if (fcs534 == 0) st499.nodrawstate1322s0_a++;
            else st499.nodrawstate1322s0_b++;
            if (fcs534 == 1) st499.nodrawstate1322s1_a++;
            else st499.nodrawstate1322s1_b++;
            if (fcs534 == 2) st499.nodrawstate1322s2_a++;
            else st499.nodrawstate1322s2_b++;
            if (fcs534 > 2) st499.nodrawstate1322sx_a++;
            else st499.nodrawstate1322sx_b++;
            if (diag1203_taint) st499.nodrawstate1322taint_a++;
            else st499.nodrawstate1322taint_b++;
            if (diag1204_cap) st499.nodrawstate1322cap_a++;
            else st499.nodrawstate1322cap_b++;
        } }
      { /*1324 Fmtmismatch-commitstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'f' && pres_outcome391[1] == 'm' && pres_outcome391[2] == 't') {
            if (fcs534 == 0) st499.fmtstate1324s0_a++;
            else st499.fmtstate1324s0_b++;
            if (fcs534 == 1) st499.fmtstate1324s1_a++;
            else st499.fmtstate1324s1_b++;
            if (fcs534 == 2) st499.fmtstate1324s2_a++;
            else st499.fmtstate1324s2_b++;
            if (fcs534 > 2) st499.fmtstate1324sx_a++;
            else st499.fmtstate1324sx_b++;
            if (diag1203_taint) st499.fmtstate1324taint_a++;
            else st499.fmtstate1324taint_b++;
            if (diag1204_cap) st499.fmtstate1324cap_a++;
            else st499.fmtstate1324cap_b++;
        } }
      { /*1325 Notex-commitstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 't') {
            if (fcs534 == 0) st499.notexstate1325s0_a++;
            else st499.notexstate1325s0_b++;
            if (fcs534 == 1) st499.notexstate1325s1_a++;
            else st499.notexstate1325s1_b++;
            if (fcs534 == 2) st499.notexstate1325s2_a++;
            else st499.notexstate1325s2_b++;
            if (fcs534 > 2) st499.notexstate1325sx_a++;
            else st499.notexstate1325sx_b++;
            if (diag1203_taint) st499.notexstate1325taint_a++;
            else st499.notexstate1325taint_b++;
            if (diag1204_cap) st499.notexstate1325cap_a++;
            else st499.notexstate1325cap_b++;
        } }
      { /*1326 Nonblit-commitstate composition diagnostic logging, logging only*/
        if (!(pres_outcome391[0] == 'b' && pres_outcome391[1] == 'l')) {
            if (fcs534 == 0) st499.nonblitstate1326s0_a++;
            else st499.nonblitstate1326s0_b++;
            if (fcs534 == 1) st499.nonblitstate1326s1_a++;
            else st499.nonblitstate1326s1_b++;
            if (fcs534 == 2) st499.nonblitstate1326s2_a++;
            else st499.nonblitstate1326s2_b++;
            if (fcs534 > 2) st499.nonblitstate1326sx_a++;
            else st499.nonblitstate1326sx_b++;
            if (diag1203_taint) st499.nonblitstate1326taint_a++;
            else st499.nonblitstate1326taint_b++;
            if (diag1204_cap) st499.nonblitstate1326cap_a++;
            else st499.nonblitstate1326cap_b++;
        } }
      { /*1328 Blit-pdclear composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'b' && pres_outcome391[1] == 'l') {
            if (diag1203_pd) st499.blitpd1328pd_a++;
            else st499.blitpd1328pd_b++;
            if (s415fp547 == 0) st499.blitpd1328pass0_a++;
            else st499.blitpd1328pass0_b++;
            if (g567.swap910_frame_clears == 0) st499.blitpd1328clear0_a++;
            else st499.blitpd1328clear0_b++;
            if (g567.swap415_frame_loads == 0) st499.blitpd1328load0_a++;
            else st499.blitpd1328load0_b++;
            if (g567.swap415_frame_dcs > 0) st499.blitpd1328dc_a++;
            else st499.blitpd1328dc_b++;
            if (s415ld547) st499.blitpd1328lastdc_a++;
            else st499.blitpd1328lastdc_b++;
        } }
      { /*1329 Faulthold-pdclear composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'f' && pres_outcome391[1] == 'a') {
            if (diag1203_pd) st499.fholdpd1329pd_a++;
            else st499.fholdpd1329pd_b++;
            if (s415fp547 == 0) st499.fholdpd1329pass0_a++;
            else st499.fholdpd1329pass0_b++;
            if (g567.swap910_frame_clears == 0) st499.fholdpd1329clear0_a++;
            else st499.fholdpd1329clear0_b++;
            if (g567.swap415_frame_loads == 0) st499.fholdpd1329load0_a++;
            else st499.fholdpd1329load0_b++;
            if (g567.swap415_frame_dcs > 0) st499.fholdpd1329dc_a++;
            else st499.fholdpd1329dc_b++;
            if (s415ld547) st499.fholdpd1329lastdc_a++;
            else st499.fholdpd1329lastdc_b++;
        } }
      { /*1330 Tornskip-pdclear composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 't') {
            if (diag1203_pd) st499.tornpd1330pd_a++;
            else st499.tornpd1330pd_b++;
            if (s415fp547 == 0) st499.tornpd1330pass0_a++;
            else st499.tornpd1330pass0_b++;
            if (g567.swap910_frame_clears == 0) st499.tornpd1330clear0_a++;
            else st499.tornpd1330clear0_b++;
            if (g567.swap415_frame_loads == 0) st499.tornpd1330load0_a++;
            else st499.tornpd1330load0_b++;
            if (g567.swap415_frame_dcs > 0) st499.tornpd1330dc_a++;
            else st499.tornpd1330dc_b++;
            if (s415ld547) st499.tornpd1330lastdc_a++;
            else st499.tornpd1330lastdc_b++;
        } }
      { /*1331 Nowritehold-pdclear composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'w') {
            if (diag1203_pd) st499.nwholdpd1331pd_a++;
            else st499.nwholdpd1331pd_b++;
            if (s415fp547 == 0) st499.nwholdpd1331pass0_a++;
            else st499.nwholdpd1331pass0_b++;
            if (g567.swap910_frame_clears == 0) st499.nwholdpd1331clear0_a++;
            else st499.nwholdpd1331clear0_b++;
            if (g567.swap415_frame_loads == 0) st499.nwholdpd1331load0_a++;
            else st499.nwholdpd1331load0_b++;
            if (g567.swap415_frame_dcs > 0) st499.nwholdpd1331dc_a++;
            else st499.nwholdpd1331dc_b++;
            if (s415ld547) st499.nwholdpd1331lastdc_a++;
            else st499.nwholdpd1331lastdc_b++;
        } }
      { /*1333 Noenc-pdclear composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'e') {
            if (diag1203_pd) st499.noencpd1333pd_a++;
            else st499.noencpd1333pd_b++;
            if (s415fp547 == 0) st499.noencpd1333pass0_a++;
            else st499.noencpd1333pass0_b++;
            if (g567.swap910_frame_clears == 0) st499.noencpd1333clear0_a++;
            else st499.noencpd1333clear0_b++;
            if (g567.swap415_frame_loads == 0) st499.noencpd1333load0_a++;
            else st499.noencpd1333load0_b++;
            if (g567.swap415_frame_dcs > 0) st499.noencpd1333dc_a++;
            else st499.noencpd1333dc_b++;
            if (s415ld547) st499.noencpd1333lastdc_a++;
            else st499.noencpd1333lastdc_b++;
        } }
      { /*1334 Retry-pdclear composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'r') {
            if (diag1203_pd) st499.retrypd1334pd_a++;
            else st499.retrypd1334pd_b++;
            if (s415fp547 == 0) st499.retrypd1334pass0_a++;
            else st499.retrypd1334pass0_b++;
            if (g567.swap910_frame_clears == 0) st499.retrypd1334clear0_a++;
            else st499.retrypd1334clear0_b++;
            if (g567.swap415_frame_loads == 0) st499.retrypd1334load0_a++;
            else st499.retrypd1334load0_b++;
            if (g567.swap415_frame_dcs > 0) st499.retrypd1334dc_a++;
            else st499.retrypd1334dc_b++;
            if (s415ld547) st499.retrypd1334lastdc_a++;
            else st499.retrypd1334lastdc_b++;
        } }
      { /*1335 Nodrawable-pdclear composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'd') {
            if (diag1203_pd) st499.nodrawpd1335pd_a++;
            else st499.nodrawpd1335pd_b++;
            if (s415fp547 == 0) st499.nodrawpd1335pass0_a++;
            else st499.nodrawpd1335pass0_b++;
            if (g567.swap910_frame_clears == 0) st499.nodrawpd1335clear0_a++;
            else st499.nodrawpd1335clear0_b++;
            if (g567.swap415_frame_loads == 0) st499.nodrawpd1335load0_a++;
            else st499.nodrawpd1335load0_b++;
            if (g567.swap415_frame_dcs > 0) st499.nodrawpd1335dc_a++;
            else st499.nodrawpd1335dc_b++;
            if (s415ld547) st499.nodrawpd1335lastdc_a++;
            else st499.nodrawpd1335lastdc_b++;
        } }
      { /*1337 Fmtmismatch-pdclear composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'f' && pres_outcome391[1] == 'm' && pres_outcome391[2] == 't') {
            if (diag1203_pd) st499.fmtpd1337pd_a++;
            else st499.fmtpd1337pd_b++;
            if (s415fp547 == 0) st499.fmtpd1337pass0_a++;
            else st499.fmtpd1337pass0_b++;
            if (g567.swap910_frame_clears == 0) st499.fmtpd1337clear0_a++;
            else st499.fmtpd1337clear0_b++;
            if (g567.swap415_frame_loads == 0) st499.fmtpd1337load0_a++;
            else st499.fmtpd1337load0_b++;
            if (g567.swap415_frame_dcs > 0) st499.fmtpd1337dc_a++;
            else st499.fmtpd1337dc_b++;
            if (s415ld547) st499.fmtpd1337lastdc_a++;
            else st499.fmtpd1337lastdc_b++;
        } }
      { /*1338 Notex-pdclear composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 't') {
            if (diag1203_pd) st499.notexpd1338pd_a++;
            else st499.notexpd1338pd_b++;
            if (s415fp547 == 0) st499.notexpd1338pass0_a++;
            else st499.notexpd1338pass0_b++;
            if (g567.swap910_frame_clears == 0) st499.notexpd1338clear0_a++;
            else st499.notexpd1338clear0_b++;
            if (g567.swap415_frame_loads == 0) st499.notexpd1338load0_a++;
            else st499.notexpd1338load0_b++;
            if (g567.swap415_frame_dcs > 0) st499.notexpd1338dc_a++;
            else st499.notexpd1338dc_b++;
            if (s415ld547) st499.notexpd1338lastdc_a++;
            else st499.notexpd1338lastdc_b++;
        } }
      { /*1339 Nonblit-pdclear composition diagnostic logging, logging only*/
        if (!(pres_outcome391[0] == 'b' && pres_outcome391[1] == 'l')) {
            if (diag1203_pd) st499.nonblitpd1339pd_a++;
            else st499.nonblitpd1339pd_b++;
            if (s415fp547 == 0) st499.nonblitpd1339pass0_a++;
            else st499.nonblitpd1339pass0_b++;
            if (g567.swap910_frame_clears == 0) st499.nonblitpd1339clear0_a++;
            else st499.nonblitpd1339clear0_b++;
            if (g567.swap415_frame_loads == 0) st499.nonblitpd1339load0_a++;
            else st499.nonblitpd1339load0_b++;
            if (g567.swap415_frame_dcs > 0) st499.nonblitpd1339dc_a++;
            else st499.nonblitpd1339dc_b++;
            if (s415ld547) st499.nonblitpd1339lastdc_a++;
            else st499.nonblitpd1339lastdc_b++;
        } }
      { /*1341 Blit-errstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'b' && pres_outcome391[1] == 'l') {
            if (st499.cb_errors > 0) st499.bliterr1341err_a++;
            else st499.bliterr1341err_b++;
            if (st499.seg_discards > 0) st499.bliterr1341disc_a++;
            else st499.bliterr1341disc_b++;
            if (st499.log113_torn_blit_skipped > 0) st499.bliterr1341torn_a++;
            else st499.bliterr1341torn_b++;
            if (diag1203_taint) st499.bliterr1341taint_a++;
            else st499.bliterr1341taint_b++;
            if (diag1204_cap) st499.bliterr1341cap_a++;
            else st499.bliterr1341cap_b++;
            if (fault_near) st499.bliterr1341fnear_a++;
            else st499.bliterr1341fnear_b++;
        } }
      { /*1342 Faulthold-errstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'f' && pres_outcome391[1] == 'a') {
            if (st499.cb_errors > 0) st499.fholderr1342err_a++;
            else st499.fholderr1342err_b++;
            if (st499.seg_discards > 0) st499.fholderr1342disc_a++;
            else st499.fholderr1342disc_b++;
            if (st499.log113_torn_blit_skipped > 0) st499.fholderr1342torn_a++;
            else st499.fholderr1342torn_b++;
            if (diag1203_taint) st499.fholderr1342taint_a++;
            else st499.fholderr1342taint_b++;
            if (diag1204_cap) st499.fholderr1342cap_a++;
            else st499.fholderr1342cap_b++;
            if (fault_near) st499.fholderr1342fnear_a++;
            else st499.fholderr1342fnear_b++;
        } }
      { /*1343 Tornskip-errstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 't') {
            if (st499.cb_errors > 0) st499.tornerr1343err_a++;
            else st499.tornerr1343err_b++;
            if (st499.seg_discards > 0) st499.tornerr1343disc_a++;
            else st499.tornerr1343disc_b++;
            if (st499.log113_torn_blit_skipped > 0) st499.tornerr1343torn_a++;
            else st499.tornerr1343torn_b++;
            if (diag1203_taint) st499.tornerr1343taint_a++;
            else st499.tornerr1343taint_b++;
            if (diag1204_cap) st499.tornerr1343cap_a++;
            else st499.tornerr1343cap_b++;
            if (fault_near) st499.tornerr1343fnear_a++;
            else st499.tornerr1343fnear_b++;
        } }
      { /*1344 Nowritehold-errstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'w') {
            if (st499.cb_errors > 0) st499.nwholderr1344err_a++;
            else st499.nwholderr1344err_b++;
            if (st499.seg_discards > 0) st499.nwholderr1344disc_a++;
            else st499.nwholderr1344disc_b++;
            if (st499.log113_torn_blit_skipped > 0) st499.nwholderr1344torn_a++;
            else st499.nwholderr1344torn_b++;
            if (diag1203_taint) st499.nwholderr1344taint_a++;
            else st499.nwholderr1344taint_b++;
            if (diag1204_cap) st499.nwholderr1344cap_a++;
            else st499.nwholderr1344cap_b++;
            if (fault_near) st499.nwholderr1344fnear_a++;
            else st499.nwholderr1344fnear_b++;
        } }
      { /*1346 Noenc-errstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'e') {
            if (st499.cb_errors > 0) st499.noencerr1346err_a++;
            else st499.noencerr1346err_b++;
            if (st499.seg_discards > 0) st499.noencerr1346disc_a++;
            else st499.noencerr1346disc_b++;
            if (st499.log113_torn_blit_skipped > 0) st499.noencerr1346torn_a++;
            else st499.noencerr1346torn_b++;
            if (diag1203_taint) st499.noencerr1346taint_a++;
            else st499.noencerr1346taint_b++;
            if (diag1204_cap) st499.noencerr1346cap_a++;
            else st499.noencerr1346cap_b++;
            if (fault_near) st499.noencerr1346fnear_a++;
            else st499.noencerr1346fnear_b++;
        } }
      { /*1347 Retry-errstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'r') {
            if (st499.cb_errors > 0) st499.retryerr1347err_a++;
            else st499.retryerr1347err_b++;
            if (st499.seg_discards > 0) st499.retryerr1347disc_a++;
            else st499.retryerr1347disc_b++;
            if (st499.log113_torn_blit_skipped > 0) st499.retryerr1347torn_a++;
            else st499.retryerr1347torn_b++;
            if (diag1203_taint) st499.retryerr1347taint_a++;
            else st499.retryerr1347taint_b++;
            if (diag1204_cap) st499.retryerr1347cap_a++;
            else st499.retryerr1347cap_b++;
            if (fault_near) st499.retryerr1347fnear_a++;
            else st499.retryerr1347fnear_b++;
        } }
      { /*1348 Nodrawable-errstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'd') {
            if (st499.cb_errors > 0) st499.nodrawerr1348err_a++;
            else st499.nodrawerr1348err_b++;
            if (st499.seg_discards > 0) st499.nodrawerr1348disc_a++;
            else st499.nodrawerr1348disc_b++;
            if (st499.log113_torn_blit_skipped > 0) st499.nodrawerr1348torn_a++;
            else st499.nodrawerr1348torn_b++;
            if (diag1203_taint) st499.nodrawerr1348taint_a++;
            else st499.nodrawerr1348taint_b++;
            if (diag1204_cap) st499.nodrawerr1348cap_a++;
            else st499.nodrawerr1348cap_b++;
            if (fault_near) st499.nodrawerr1348fnear_a++;
            else st499.nodrawerr1348fnear_b++;
        } }
      { /*1350 Fmtmismatch-errstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'f' && pres_outcome391[1] == 'm' && pres_outcome391[2] == 't') {
            if (st499.cb_errors > 0) st499.fmterr1350err_a++;
            else st499.fmterr1350err_b++;
            if (st499.seg_discards > 0) st499.fmterr1350disc_a++;
            else st499.fmterr1350disc_b++;
            if (st499.log113_torn_blit_skipped > 0) st499.fmterr1350torn_a++;
            else st499.fmterr1350torn_b++;
            if (diag1203_taint) st499.fmterr1350taint_a++;
            else st499.fmterr1350taint_b++;
            if (diag1204_cap) st499.fmterr1350cap_a++;
            else st499.fmterr1350cap_b++;
            if (fault_near) st499.fmterr1350fnear_a++;
            else st499.fmterr1350fnear_b++;
        } }
      { /*1351 Notex-errstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 't') {
            if (st499.cb_errors > 0) st499.notexerr1351err_a++;
            else st499.notexerr1351err_b++;
            if (st499.seg_discards > 0) st499.notexerr1351disc_a++;
            else st499.notexerr1351disc_b++;
            if (st499.log113_torn_blit_skipped > 0) st499.notexerr1351torn_a++;
            else st499.notexerr1351torn_b++;
            if (diag1203_taint) st499.notexerr1351taint_a++;
            else st499.notexerr1351taint_b++;
            if (diag1204_cap) st499.notexerr1351cap_a++;
            else st499.notexerr1351cap_b++;
            if (fault_near) st499.notexerr1351fnear_a++;
            else st499.notexerr1351fnear_b++;
        } }
      { /*1352 Nonblit-errstate composition diagnostic logging, logging only*/
        if (!(pres_outcome391[0] == 'b' && pres_outcome391[1] == 'l')) {
            if (st499.cb_errors > 0) st499.nonbliterr1352err_a++;
            else st499.nonbliterr1352err_b++;
            if (st499.seg_discards > 0) st499.nonbliterr1352disc_a++;
            else st499.nonbliterr1352disc_b++;
            if (st499.log113_torn_blit_skipped > 0) st499.nonbliterr1352torn_a++;
            else st499.nonbliterr1352torn_b++;
            if (diag1203_taint) st499.nonbliterr1352taint_a++;
            else st499.nonbliterr1352taint_b++;
            if (diag1204_cap) st499.nonbliterr1352cap_a++;
            else st499.nonbliterr1352cap_b++;
            if (fault_near) st499.nonbliterr1352fnear_a++;
            else st499.nonbliterr1352fnear_b++;
        } }
      { /*1354 Blit-qstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'b' && pres_outcome391[1] == 'l') {
            if (pci547.load() > 0) st499.blitq1354pci_a++;
            else st499.blitq1354pci_b++;
            if (pci547.load() >= 2) st499.blitq1354pcifull_a++;
            else st499.blitq1354pcifull_b++;
            if (g567.queue_poisoned.load()) st499.blitq1354poison_a++;
            else st499.blitq1354poison_b++;
            if (st499.present_cb_errors > 0) st499.blitq1354pcberr_a++;
            else st499.blitq1354pcberr_b++;
            if (st499.drawable_skips > 0) st499.blitq1354dskip_a++;
            else st499.blitq1354dskip_b++;
            if (st499.drawable_fmt_mismatch > 0) st499.blitq1354fmtmis_a++;
            else st499.blitq1354fmtmis_b++;
        } }
      { /*1355 Faulthold-qstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'f') {
            if (pci547.load() > 0) st499.fholdq1355pci_a++;
            else st499.fholdq1355pci_b++;
            if (pci547.load() >= 2) st499.fholdq1355pcifull_a++;
            else st499.fholdq1355pcifull_b++;
            if (g567.queue_poisoned.load()) st499.fholdq1355poison_a++;
            else st499.fholdq1355poison_b++;
            if (st499.present_cb_errors > 0) st499.fholdq1355pcberr_a++;
            else st499.fholdq1355pcberr_b++;
            if (st499.drawable_skips > 0) st499.fholdq1355dskip_a++;
            else st499.fholdq1355dskip_b++;
            if (st499.drawable_fmt_mismatch > 0) st499.fholdq1355fmtmis_a++;
            else st499.fholdq1355fmtmis_b++;
        } }
      { /*1356 Tornskip-qstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 't') {
            if (pci547.load() > 0) st499.tornq1356pci_a++;
            else st499.tornq1356pci_b++;
            if (pci547.load() >= 2) st499.tornq1356pcifull_a++;
            else st499.tornq1356pcifull_b++;
            if (g567.queue_poisoned.load()) st499.tornq1356poison_a++;
            else st499.tornq1356poison_b++;
            if (st499.present_cb_errors > 0) st499.tornq1356pcberr_a++;
            else st499.tornq1356pcberr_b++;
            if (st499.drawable_skips > 0) st499.tornq1356dskip_a++;
            else st499.tornq1356dskip_b++;
            if (st499.drawable_fmt_mismatch > 0) st499.tornq1356fmtmis_a++;
            else st499.tornq1356fmtmis_b++;
        } }
      { /*1357 Nowritehold-qstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'w') {
            if (pci547.load() > 0) st499.nwholdq1357pci_a++;
            else st499.nwholdq1357pci_b++;
            if (pci547.load() >= 2) st499.nwholdq1357pcifull_a++;
            else st499.nwholdq1357pcifull_b++;
            if (g567.queue_poisoned.load()) st499.nwholdq1357poison_a++;
            else st499.nwholdq1357poison_b++;
            if (st499.present_cb_errors > 0) st499.nwholdq1357pcberr_a++;
            else st499.nwholdq1357pcberr_b++;
            if (st499.drawable_skips > 0) st499.nwholdq1357dskip_a++;
            else st499.nwholdq1357dskip_b++;
            if (st499.drawable_fmt_mismatch > 0) st499.nwholdq1357fmtmis_a++;
            else st499.nwholdq1357fmtmis_b++;
        } }
      { /*1359 Noenc-qstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'e') {
            if (pci547.load() > 0) st499.noencq1359pci_a++;
            else st499.noencq1359pci_b++;
            if (pci547.load() >= 2) st499.noencq1359pcifull_a++;
            else st499.noencq1359pcifull_b++;
            if (g567.queue_poisoned.load()) st499.noencq1359poison_a++;
            else st499.noencq1359poison_b++;
            if (st499.present_cb_errors > 0) st499.noencq1359pcberr_a++;
            else st499.noencq1359pcberr_b++;
            if (st499.drawable_skips > 0) st499.noencq1359dskip_a++;
            else st499.noencq1359dskip_b++;
            if (st499.drawable_fmt_mismatch > 0) st499.noencq1359fmtmis_a++;
            else st499.noencq1359fmtmis_b++;
        } }
      { /*1360 Retry-qstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'r') {
            if (pci547.load() > 0) st499.retryq1360pci_a++;
            else st499.retryq1360pci_b++;
            if (pci547.load() >= 2) st499.retryq1360pcifull_a++;
            else st499.retryq1360pcifull_b++;
            if (g567.queue_poisoned.load()) st499.retryq1360poison_a++;
            else st499.retryq1360poison_b++;
            if (st499.present_cb_errors > 0) st499.retryq1360pcberr_a++;
            else st499.retryq1360pcberr_b++;
            if (st499.drawable_skips > 0) st499.retryq1360dskip_a++;
            else st499.retryq1360dskip_b++;
            if (st499.drawable_fmt_mismatch > 0) st499.retryq1360fmtmis_a++;
            else st499.retryq1360fmtmis_b++;
        } }
      { /*1361 Nodrawable-qstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'd') {
            if (pci547.load() > 0) st499.nodrawq1361pci_a++;
            else st499.nodrawq1361pci_b++;
            if (pci547.load() >= 2) st499.nodrawq1361pcifull_a++;
            else st499.nodrawq1361pcifull_b++;
            if (g567.queue_poisoned.load()) st499.nodrawq1361poison_a++;
            else st499.nodrawq1361poison_b++;
            if (st499.present_cb_errors > 0) st499.nodrawq1361pcberr_a++;
            else st499.nodrawq1361pcberr_b++;
            if (st499.drawable_skips > 0) st499.nodrawq1361dskip_a++;
            else st499.nodrawq1361dskip_b++;
            if (st499.drawable_fmt_mismatch > 0) st499.nodrawq1361fmtmis_a++;
            else st499.nodrawq1361fmtmis_b++;
        } }
      { /*1363 Fmtmismatch-qstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'f' && pres_outcome391[1] == 'm' && pres_outcome391[2] == 't') {
            if (pci547.load() > 0) st499.fmtq1363pci_a++;
            else st499.fmtq1363pci_b++;
            if (pci547.load() >= 2) st499.fmtq1363pcifull_a++;
            else st499.fmtq1363pcifull_b++;
            if (g567.queue_poisoned.load()) st499.fmtq1363poison_a++;
            else st499.fmtq1363poison_b++;
            if (st499.present_cb_errors > 0) st499.fmtq1363pcberr_a++;
            else st499.fmtq1363pcberr_b++;
            if (st499.drawable_skips > 0) st499.fmtq1363dskip_a++;
            else st499.fmtq1363dskip_b++;
            if (st499.drawable_fmt_mismatch > 0) st499.fmtq1363fmtmis_a++;
            else st499.fmtq1363fmtmis_b++;
        } }
      { /*1364 Notex-qstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 't') {
            if (pci547.load() > 0) st499.notexq1364pci_a++;
            else st499.notexq1364pci_b++;
            if (pci547.load() >= 2) st499.notexq1364pcifull_a++;
            else st499.notexq1364pcifull_b++;
            if (g567.queue_poisoned.load()) st499.notexq1364poison_a++;
            else st499.notexq1364poison_b++;
            if (st499.present_cb_errors > 0) st499.notexq1364pcberr_a++;
            else st499.notexq1364pcberr_b++;
            if (st499.drawable_skips > 0) st499.notexq1364dskip_a++;
            else st499.notexq1364dskip_b++;
            if (st499.drawable_fmt_mismatch > 0) st499.notexq1364fmtmis_a++;
            else st499.notexq1364fmtmis_b++;
        } }
      { /*1365 Nonblit-qstate composition diagnostic logging, logging only*/
        if (!(pres_outcome391[0] == 'b' && pres_outcome391[1] == 'l')) {
            if (pci547.load() > 0) st499.nonblitq1365pci_a++;
            else st499.nonblitq1365pci_b++;
            if (pci547.load() >= 2) st499.nonblitq1365pcifull_a++;
            else st499.nonblitq1365pcifull_b++;
            if (g567.queue_poisoned.load()) st499.nonblitq1365poison_a++;
            else st499.nonblitq1365poison_b++;
            if (st499.present_cb_errors > 0) st499.nonblitq1365pcberr_a++;
            else st499.nonblitq1365pcberr_b++;
            if (st499.drawable_skips > 0) st499.nonblitq1365dskip_a++;
            else st499.nonblitq1365dskip_b++;
            if (st499.drawable_fmt_mismatch > 0) st499.nonblitq1365fmtmis_a++;
            else st499.nonblitq1365fmtmis_b++;
        } }
      { /*1367 Blit-mixstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'b' && pres_outcome391[1] == 'l') {
            if (diag1203_taint) st499.blitmix1367taint_a++;
            else st499.blitmix1367taint_b++;
            if (diag1203_pd) st499.blitmix1367pd_a++;
            else st499.blitmix1367pd_b++;
            if (diag1203_holds > 0) st499.blitmix1367holds_a++;
            else st499.blitmix1367holds_b++;
            if (diag1204_cap) st499.blitmix1367cap_a++;
            else st499.blitmix1367cap_b++;
            if ((m & 2u)) st499.blitmix1367nw_a++;
            else st499.blitmix1367nw_b++;
            if ((m & 4u)) st499.blitmix1367fnear_a++;
            else st499.blitmix1367fnear_b++;
        } }
      { /*1368 Faulthold-mixstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'f' && pres_outcome391[1] == 'a') {
            if (diag1203_taint) st499.fholdmix1368taint_a++;
            else st499.fholdmix1368taint_b++;
            if (diag1203_pd) st499.fholdmix1368pd_a++;
            else st499.fholdmix1368pd_b++;
            if (diag1203_holds > 0) st499.fholdmix1368holds_a++;
            else st499.fholdmix1368holds_b++;
            if (diag1204_cap) st499.fholdmix1368cap_a++;
            else st499.fholdmix1368cap_b++;
            if ((m & 2u)) st499.fholdmix1368nw_a++;
            else st499.fholdmix1368nw_b++;
            if ((m & 4u)) st499.fholdmix1368fnear_a++;
            else st499.fholdmix1368fnear_b++;
        } }
      { /*1369 Tornskip-mixstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 't') {
            if (diag1203_taint) st499.tornmix1369taint_a++;
            else st499.tornmix1369taint_b++;
            if (diag1203_pd) st499.tornmix1369pd_a++;
            else st499.tornmix1369pd_b++;
            if (diag1203_holds > 0) st499.tornmix1369holds_a++;
            else st499.tornmix1369holds_b++;
            if (diag1204_cap) st499.tornmix1369cap_a++;
            else st499.tornmix1369cap_b++;
            if ((m & 2u)) st499.tornmix1369nw_a++;
            else st499.tornmix1369nw_b++;
            if ((m & 4u)) st499.tornmix1369fnear_a++;
            else st499.tornmix1369fnear_b++;
        } }
      { /*1370 Nowritehold-mixstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'w') {
            if (diag1203_taint) st499.nwholdmix1370taint_a++;
            else st499.nwholdmix1370taint_b++;
            if (diag1203_pd) st499.nwholdmix1370pd_a++;
            else st499.nwholdmix1370pd_b++;
            if (diag1203_holds > 0) st499.nwholdmix1370holds_a++;
            else st499.nwholdmix1370holds_b++;
            if (diag1204_cap) st499.nwholdmix1370cap_a++;
            else st499.nwholdmix1370cap_b++;
            if ((m & 2u)) st499.nwholdmix1370nw_a++;
            else st499.nwholdmix1370nw_b++;
            if ((m & 4u)) st499.nwholdmix1370fnear_a++;
            else st499.nwholdmix1370fnear_b++;
        } }
      { /*1372 Noenc-mixstate composition diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'e') {
            if (diag1203_taint) st499.noencmix1372taint_a++;
            else st499.noencmix1372taint_b++;
            if (diag1203_pd) st499.noencmix1372pd_a++;
            else st499.noencmix1372pd_b++;
            if (diag1203_holds > 0) st499.noencmix1372holds_a++;
            else st499.noencmix1372holds_b++;
            if (diag1204_cap) st499.noencmix1372cap_a++;
            else st499.noencmix1372cap_b++;
            if ((m & 2u)) st499.noencmix1372nw_a++;
            else st499.noencmix1372nw_b++;
            if ((m & 4u)) st499.noencmix1372fnear_a++;
            else st499.noencmix1372fnear_b++;
        } }
      { /*1373 Retry-mixstate diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'r') {
            if (diag1203_taint) st499.retrymix1373taint_a++;
            else st499.retrymix1373taint_b++;
            if (diag1203_pd) st499.retrymix1373pd_a++;
            else st499.retrymix1373pd_b++;
            if (diag1203_holds > 0) st499.retrymix1373holds_a++;
            else st499.retrymix1373holds_b++;
            if (diag1204_cap) st499.retrymix1373cap_a++;
            else st499.retrymix1373cap_b++;
            if ((m & 2u)) st499.retrymix1373nw_a++;
            else st499.retrymix1373nw_b++;
            if ((m & 4u)) st499.retrymix1373fnear_a++;
            else st499.retrymix1373fnear_b++;
        } }
      { /*1374 Nodrawable-mixstate diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'd') {
            if (diag1203_taint) st499.nodrawmix1374taint_a++;
            else st499.nodrawmix1374taint_b++;
            if (diag1203_pd) st499.nodrawmix1374pd_a++;
            else st499.nodrawmix1374pd_b++;
            if (diag1203_holds > 0) st499.nodrawmix1374holds_a++;
            else st499.nodrawmix1374holds_b++;
            if (diag1204_cap) st499.nodrawmix1374cap_a++;
            else st499.nodrawmix1374cap_b++;
            if ((m & 2u)) st499.nodrawmix1374nw_a++;
            else st499.nodrawmix1374nw_b++;
            if ((m & 4u)) st499.nodrawmix1374fnear_a++;
            else st499.nodrawmix1374fnear_b++;
        } }
      { /*1376 Fmtmismatch-mixstate diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'f' && pres_outcome391[1] == 'm' && pres_outcome391[2] == 't') {
            if (diag1203_taint) st499.fmtmix1376taint_a++;
            else st499.fmtmix1376taint_b++;
            if (diag1203_pd) st499.fmtmix1376pd_a++;
            else st499.fmtmix1376pd_b++;
            if (diag1203_holds > 0) st499.fmtmix1376holds_a++;
            else st499.fmtmix1376holds_b++;
            if (diag1204_cap) st499.fmtmix1376cap_a++;
            else st499.fmtmix1376cap_b++;
            if ((m & 2u)) st499.fmtmix1376nw_a++;
            else st499.fmtmix1376nw_b++;
            if ((m & 4u)) st499.fmtmix1376fnear_a++;
            else st499.fmtmix1376fnear_b++;
        } }
      { /*1377 Notex-mixstate diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 't') {
            if (diag1203_taint) st499.notexmix1377taint_a++;
            else st499.notexmix1377taint_b++;
            if (diag1203_pd) st499.notexmix1377pd_a++;
            else st499.notexmix1377pd_b++;
            if (diag1203_holds > 0) st499.notexmix1377holds_a++;
            else st499.notexmix1377holds_b++;
            if (diag1204_cap) st499.notexmix1377cap_a++;
            else st499.notexmix1377cap_b++;
            if ((m & 2u)) st499.notexmix1377nw_a++;
            else st499.notexmix1377nw_b++;
            if ((m & 4u)) st499.notexmix1377fnear_a++;
            else st499.notexmix1377fnear_b++;
        } }
      { /*1378 Nonblit-mixstate diagnostic logging, logging only*/
        if (!(pres_outcome391[0] == 'b' && pres_outcome391[1] == 'l')) {
            if (diag1203_taint) st499.nonblitmix1378taint_a++;
            else st499.nonblitmix1378taint_b++;
            if (diag1203_pd) st499.nonblitmix1378pd_a++;
            else st499.nonblitmix1378pd_b++;
            if (diag1203_holds > 0) st499.nonblitmix1378holds_a++;
            else st499.nonblitmix1378holds_b++;
            if (diag1204_cap) st499.nonblitmix1378cap_a++;
            else st499.nonblitmix1378cap_b++;
            if ((m & 2u)) st499.nonblitmix1378nw_a++;
            else st499.nonblitmix1378nw_b++;
            if ((m & 4u)) st499.nonblitmix1378fnear_a++;
            else st499.nonblitmix1378fnear_b++;
        } }
      { /*1380 Blit-prevframe diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'b' && pres_outcome391[1] == 'l') {
            if (g567.diag1207_prev_passes == 0) st499.blitprevf1380pp0_a++;
            else st499.blitprevf1380pp0_b++;
            if (g567.diag1207_prev_clears == 0) st499.blitprevf1380pc0_a++;
            else st499.blitprevf1380pc0_b++;
            if (g567.diag1207_prev_loads == 0) st499.blitprevf1380pl0_a++;
            else st499.blitprevf1380pl0_b++;
            if (g567.diag1207_prev_dcs > 0) st499.blitprevf1380pdc_a++;
            else st499.blitprevf1380pdc_b++;
            if (g567.diag1207_prev_fcs == 0) st499.blitprevf1380pfcs0_a++;
            else st499.blitprevf1380pfcs0_b++;
            if (g567.diag1207_prev_taint) st499.blitprevf1380ptaint_a++;
            else st499.blitprevf1380ptaint_b++;
        } }
      { /*1381 Faulthold-prevframe diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'f' && pres_outcome391[1] == 'a') {
            if (g567.diag1207_prev_passes == 0) st499.fholdprevf1381pp0_a++;
            else st499.fholdprevf1381pp0_b++;
            if (g567.diag1207_prev_clears == 0) st499.fholdprevf1381pc0_a++;
            else st499.fholdprevf1381pc0_b++;
            if (g567.diag1207_prev_loads == 0) st499.fholdprevf1381pl0_a++;
            else st499.fholdprevf1381pl0_b++;
            if (g567.diag1207_prev_dcs > 0) st499.fholdprevf1381pdc_a++;
            else st499.fholdprevf1381pdc_b++;
            if (g567.diag1207_prev_fcs == 0) st499.fholdprevf1381pfcs0_a++;
            else st499.fholdprevf1381pfcs0_b++;
            if (g567.diag1207_prev_taint) st499.fholdprevf1381ptaint_a++;
            else st499.fholdprevf1381ptaint_b++;
        } }
      { /*1382 Tornskip-prevframe diagnostic logging, logging only*/
        if (pres_outcome391[0] == 't') {
            if (g567.diag1207_prev_passes == 0) st499.tornprevf1382pp0_a++;
            else st499.tornprevf1382pp0_b++;
            if (g567.diag1207_prev_clears == 0) st499.tornprevf1382pc0_a++;
            else st499.tornprevf1382pc0_b++;
            if (g567.diag1207_prev_loads == 0) st499.tornprevf1382pl0_a++;
            else st499.tornprevf1382pl0_b++;
            if (g567.diag1207_prev_dcs > 0) st499.tornprevf1382pdc_a++;
            else st499.tornprevf1382pdc_b++;
            if (g567.diag1207_prev_fcs == 0) st499.tornprevf1382pfcs0_a++;
            else st499.tornprevf1382pfcs0_b++;
            if (g567.diag1207_prev_taint) st499.tornprevf1382ptaint_a++;
            else st499.tornprevf1382ptaint_b++;
        } }
      { /*1383 Nowritehold-prevframe diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'w') {
            if (g567.diag1207_prev_passes == 0) st499.nwholdprevf1383pp0_a++;
            else st499.nwholdprevf1383pp0_b++;
            if (g567.diag1207_prev_clears == 0) st499.nwholdprevf1383pc0_a++;
            else st499.nwholdprevf1383pc0_b++;
            if (g567.diag1207_prev_loads == 0) st499.nwholdprevf1383pl0_a++;
            else st499.nwholdprevf1383pl0_b++;
            if (g567.diag1207_prev_dcs > 0) st499.nwholdprevf1383pdc_a++;
            else st499.nwholdprevf1383pdc_b++;
            if (g567.diag1207_prev_fcs == 0) st499.nwholdprevf1383pfcs0_a++;
            else st499.nwholdprevf1383pfcs0_b++;
            if (g567.diag1207_prev_taint) st499.nwholdprevf1383ptaint_a++;
            else st499.nwholdprevf1383ptaint_b++;
        } }
      { /*1385 Noenc-prevframe diagnostic logging, logging only*/
        if (pres_outcome391[0] == 'n' && pres_outcome391[1] == 'o' && pres_outcome391[2] == 'e') {
            if (g567.diag1207_prev_passes == 0) st499.noencprevf1385pp0_a++;
            else st499.noencprevf1385pp0_b++;
            if (g567.diag1207_prev_clears == 0) st499.noencprevf1385pc0_a++;
            else st499.noencprevf1385pc0_b++;
            if (g567.diag1207_prev_loads == 0) st499.noencprevf1385pl0_a++;
            else st499.noencprevf1385pl0_b++;
            if (g567.diag1207_prev_dcs > 0) st499.noencprevf1385pdc_a++;
            else st499.noencprevf1385pdc_b++;
            if (g567.diag1207_prev_fcs == 0) st499.noencprevf1385pfcs0_a++;
            else st499.noencprevf1385pfcs0_b++;
            if (g567.diag1207_prev_taint) st499.noencprevf1385ptaint_a++;
            else st499.noencprevf1385ptaint_b++;
        } }
      { /*1209 outcome-sequence diagnostic, logging only*/
        if (m & 2u) {
            if (g567.diag1209_prev_outcome == 'b') st499.seq1209nwprevblit_a++;
            else st499.seq1209nwprevblit_b++;
            if (g567.diag1209_prev_outcome == 't') st499.seq1209nwprevtorn_a++;
            else st499.seq1209nwprevtorn_b++;
            if (g567.diag1209_prev_nw) st499.seq1209nwprevnw_a++;
            else st499.seq1209nwprevnw_b++; }
        if (diag1204_cap) {
            if (g567.diag1209_prev_outcome == 'b') st499.seq1209capprevblit_a++;
            else st499.seq1209capprevblit_b++;
            if (g567.diag1209_prev_outcome == 'f' ||
                g567.diag1209_prev_outcome == 'n') st499.seq1209capprevhold_a++;
            else st499.seq1209capprevhold_b++;
            if (g567.diag1209_prev_cap) st499.seq1209capprevcap_a++;
            else st499.seq1209capprevcap_b++; }
        g567.diag1209_prev_outcome = pres_outcome391[0];
        g567.diag1209_prev_nw = (m & 2u) ? 1 : 0;
        g567.diag1209_prev_cap = diag1204_cap ? 1 : 0; }
      { /*1208 taint-episode diagnostic, logging only: age
         * counts consecutive tainted presents ending here. */
        if (diag1203_taint) g567.diag1208_taint_age++;
        else g567.diag1208_taint_age = 0;
        if (diag1203_taint) {
            if (g567.diag1208_taint_age <= 1) st499.epi1208taintage_a++;
            else st499.epi1208taintage_b++; }
        if (diag1204_cap) {
            if (g567.diag1208_taint_age <= 2) st499.epi1208capage_a++;
            else st499.epi1208capage_b++;
            if (g567.diag1205_after_nw > 0) st499.epi1208capafternw_a++;
            else st499.epi1208capafternw_b++;
            if (s415fp547 == 2) st499.epi1208cappass_a++;
            else st499.epi1208cappass_b++;
            if (g567.swap910_frame_clears) st499.epi1208capclear_a++;
            else st499.epi1208capclear_b++; }
        if (m & 2u) {
            if (g567.diag1205_after_cap > 0) st499.epi1208nwaftercap_a++;
            else st499.epi1208nwaftercap_b++; } }
      { /*1207 preceding-frame diagnostic, logging only*/
        if (m & 2u) {
            if (!g567.diag1207_prev_passes) st499.pre1207pass_a++;
            else st499.pre1207pass_b++;
            if (g567.diag1207_prev_clears) st499.pre1207clear_a++;
            else if (g567.diag1207_prev_passes) st499.pre1207clear_b++;
            if (g567.diag1207_prev_loads) st499.pre1207load_a++;
            if (g567.diag1207_prev_dcs) st499.pre1207load_b++;
            if (g567.diag1207_prev_fcs == 0) st499.pre1207fcs_a++;
            else if (g567.diag1207_prev_fcs == 1) st499.pre1207fcs_b++;
            else if (g567.diag1207_prev_fcs == 2) st499.pre1207fcsx_a++;
            else st499.pre1207fcsx_b++;
            if (g567.diag1207_prev_taint) st499.pre1207taint_a++;
            else st499.pre1207taint_b++; }
        g567.diag1207_prev_passes = s415fp547;
        g567.diag1207_prev_clears = g567.swap910_frame_clears;
        g567.diag1207_prev_loads = g567.swap415_frame_loads;
        g567.diag1207_prev_dcs = g567.swap415_frame_dcs;
        g567.diag1207_prev_fcs = fcs534;
        g567.diag1207_prev_taint = diag1203_taint; }
      st499.swap415_last_passes =
          s415fp547;
      s415fp547 = 0;
      s415ld547 = 0;
      g567.swap910_frame_clears = 0; /*910*/
      g567.swap415_frame_loads = 0; /*1205*/
      g567.swap415_frame_dcs = 0;
    }
    st499.presents++;
    { /* 0.99 GPU-saturation frame skip: 0.98 scene CB
       * gpu 3.5-7.3s, sem2 full, 200ms commit wait then
       * whole frame discarded (disc322 tout230), ring
       * segments all inflight (ring_full526670, backing
       * maps227158), RAM1863. Encoding frames the GPU
       * cannot run only wastes CPU/ring/RAM and presents
       * torn RTs. When both CB slots are inflight and the
       * last completed CB took >200ms GPU, skip encoding
       * up to 3 frames (guest logic/sound/control run,
       * present blits the last completed swapchain), then
       * encode one. Menu gpu~20ms/inflight<2: never skips. */
      bool was_skip = ske534;
      if (was_skip) usleep(16000); /* pace, no spin */
      /* phase104: 1.02 err=0 (fault fixed) but scene CBs
       * still 2-9s GPU, disc409/tout251: most encoded scene
       * frames were discarded at the 200ms commit bound.
       * When GPU >500ms skip encoding until a slot frees
       * (no streak cap); 200-500ms keeps proven streak<3.
       * Menu gpu~15ms never skips. */
      /* Phase105: 1.03 gate fired 21 vs 295 discards
       * (cb_inflight>=2 rarely true at present check).
       * Trigger on discard evidence instead; skipped
       * frames make no new timeout so encode resumes and
       * re-skips only if discarded again. The 1.03
       * uncapped condition is undone, not stacked. */
      uint64_t tout_now = g567.cb_timeouts.load();
      uint64_t tout_delta = tout_now - sts547;
      sts547 = tout_now;
      /* phase108 1.07 UNDO phase107 proportional budget:
       * 1.06 pics grey staircase fps3 ram2004-2059 err12
       * disc516, budget did not fix FPS/blocks/RAM, undo
       * exactly to 1.04 one skip frame per discard. */
      if (ac4_metal_skip_hold_entry(tout_delta,
              g567.gpu_ms_frame_last.load())) { /* phase111 */
          ske534 = true; sks534++;
          if (skho534) { /* phase112: re-entry is a held
              * frame, never reset (1.10 holdin136 hold9) */
              skh534++; st499.skip_hold_reentry++;
              st499.skip_hold_frames++;
          } else skh534 = 0;
          skho534 = true;
          if (skh534 > st499.skip_hold_max)
              st499.skip_hold_max = skh534;
          st499.skip_hold_entries++;
          st499.skip_frames++;
          st499.skip_trig_disc++;
      } else if (ac4_metal_skip_hold(skho534,
              g567.cb_inflight.load(), skh534)) {
          ske534 = true; skh534++;
          if (skh534 > st499.skip_hold_max)
              st499.skip_hold_max = skh534;
          st499.skip_frames++;
          st499.skip_hold_frames++;
      } else {
          if (skho534) st499.skip_hold_release++;
          skho534 = false; skh534 = 0;
          /* 200-500ms keeps proven 1.04 one-skip shape. */
          if (ac4_metal_skip_on_discard(tout_delta,
                  g567.gpu_ms_last.load())) {
              ske534 = true; sks534++;
              st499.skip_frames++;
              st499.skip_trig_disc++;
          } else {
              ske534 = false; sks534 = 0;
          }
      }
    }
    /* Phase 74: runtime-created pipelines were added to the
     * binary archive in memory but never serialized (only bake
     * did), so every launch recompiled scene pipelines mid-load.
     * Serialize + dump recorded keys every 600 presents when
     * dirty; next launch building/bake hits the archive. */
    if (ad547.load() &&
        st499.presents - g567.last_archive_present >= 600) {
        g567.last_archive_present = st499.presents;
        bool ok = archive_serialize();
        /* Round7: dirty was cleared before serialize, so a
         * failed serialize (arch fail19) never retried until
         * a new pipeline happened to be added. */
        if (ok) ad547.store(0);
        if (!g567.archive_path.empty()) {
            if (ac4_metal_keyspathhot_local_nocopy(1)) st499.keyspathhot_local_nocopy++; else st499.keyspathhot_local_miss++; /*769*/
            std::string kp; kp.reserve(g567.archive_path.size() + 5);
            if (ac4_metal_keyspathhot_maybe(1)) { if (ac4_metal_keyspathappendhot_local_nocopy(1)) st499.keyspathappendhot_local_nocopy++; else st499.keyspathappendhot_local_miss++; if (ac4_metal_keyspathappendhot_maybe(1)) kp.append(g567.archive_path.data(), g567.archive_path.size()); else kp.append(g567.archive_path); kp.append(".keys", 5); } /*805*/
            /* Round26: tmp+rename; truncating in place left a
             * torn recorded-keys file if killed mid-dump. */
            std::string kt; kt.reserve(kp.size() + 4); if (ac4_metal_keystmpappendhot_local_nocopy(1)) st499.keystmpappendhot_local_nocopy++; else st499.keystmpappendhot_local_miss++; if (ac4_metal_keystmpappendhot_maybe(1)) kt.append(kp.data(), kp.size()); else kt.append(kp); kt.append(".tmp", 4); /*809*/
            FILE *kf = fopen(kt.c_str(), "wb");
            if (kf) { size_t wr = fwrite(rk547.data(),
                             sizeof(Ac4PipelineKey),
                             rk547.size(), kf);
                      bool okk = wr == rk547.size() &&
                                 fflush(kf) == 0 &&
                                 fsync(fileno(kf)) == 0;
                      fclose(kf);
                      if (okk) rename(kt.c_str(), kp.c_str());
                      else remove(kt.c_str()); }
        }
        fprintf(stderr, "[ac4-metal] archive serialize ok=%d "
                "keys=%zu presents=%llu\n", ok ? 1 : 0,
                rk547.size(),
                (unsigned long long)st499.presents);
    }
    rotate_ring(); /* round2 */
    /* Frame boundary: immediate logs are replay scratch, but a
     * deferred log is a command list still being recorded. */
    for (auto &kv : g567.ctxs)
        if (!kv.second->deferred && ac4_metal_ctxlog_clear_maybe(kv.second->log.empty() ? 1 : 0)) kv.second->log.clear(); /*721*/
    } /* autoreleasepool */
}
void ac4_metal_create_buffer(Ac4MetalHandle h, const Ac4BufferDesc *d,
                             const void *init, size_t init_bytes) {
    auto &g567 = G; /* phase567: refs once */
    if (ac4_metal_pres2hot_local_nocopy(h != 0)) g567.stats.pres2hot_local_nocopy++; else g567.stats.pres2hot_local_miss++;
    auto &st516 = g567.stats; /* phase516 */
    AC4_LOCK(); if (!g567.inited || !d) return;
    auto r = std::make_shared<Res>(); r->kind = RK_BUFFER; r->bdesc = *d;
    r->uid = ++g567.next_res_uid; /* phase105 */
    uint32_t bw465 = d->byte_width; /* phase465 */
    uint32_t bf465 = d->bind_flags;
    NSUInteger bytes = std::min<NSUInteger>(std::max(16u, bw465),
                                            256u<<20);
    if (bytes < bw465)
        logf_throttled("buffer size clamped 256MB", h, bw465);
    /* Phase 75 log-not-fault guard: SRV/UAV buffers under 64KB
     * (rain RandomIndex is 16B) get a zero pad to 64KB. Shader
     * indices a few elements past the guest end (structured
     * component windows, counter+count reads) then touch zeros,
     * not an unmapped page that poisons every later cb. Untouched
     * pad pages stay non-resident; guest size unchanged. */
    NSUInteger alloc = bytes;
    /* Phase81 pad, phase108 trimmed 64KB->4KB (see
     * ac4_metal_buf_pad): 1.06 pad475MB resident, ram
     * over cap; OOB guard skips far fetch now. */
    alloc = bytes + ac4_metal_buf_pad(bf465);
    if (bf465 & 0x8f) {
        st516.pad_trim_buffers++;
        st516.pad_trim_saved_kb += 60; }
    @try { r->buf = [g567.device newBufferWithLength:alloc options:MTLResourceStorageModeShared]; }
    @catch(NSException*e){ fprintf(stderr,"[metal] buffer exception %s\n",e.reason?e.reason.UTF8String:"?"); r->buf=nil; }
    /* phase465: buf/contents once, contents read
     * only on a branch that writes (exact prior). */
    id<MTLBuffer> buf465 = r->buf;
    if (ac4_metal_create_rest_local_nocopy(buf465 != nil))
        st516.create_rest_local_nocopy++;
    else st516.create_rest_local_miss++;
    void *bc465 = nullptr;
    if (buf465 && alloc > bytes) {
        bc465 = buf465.contents;
        memset((uint8_t *)bc465 + bytes, 0, alloc - bytes); }
    if (buf465 && init && init_bytes) {
        if (!bc465) bc465 = buf465.contents;
        memcpy(bc465, init, std::min<NSUInteger>(bytes, init_bytes)); }
    if (buf465 && init && init_bytes > (size_t)buf465.length)
        logf_throttled("buffer init truncated", h, bw465);
    r->alloc_bytes = alloc; /* round7 */
    note_res_replace(h, r); if (ac4_metal_resassignhot_local_nocopy(1)) g567.stats.resassignhot_local_nocopy++; else g567.stats.resassignhot_local_miss++; if (ac4_metal_resstoreassignhot_local_nocopy(1)) g567.stats.resstoreassignhot_local_nocopy++; else g567.stats.resstoreassignhot_local_miss++; if (ac4_metal_resstoreassignhot_maybe(1)) g567.res[h] = r; else g567.res.insert_or_assign(h, r); /*882 identical store*/ /*797*/ st516.buffers++;
}
/* Round18 BC/format/misc create census (2D/1D/3D shared). */
static void count_tex_format18(const Ac4Tex2DDesc *d,
                               uint32_t mtl_format) {
    auto &g587 = G; /* phase587: refs once */
    if (ac4_metal_lastghot_local_nocopy(1)) g587.stats.lastghot_local_nocopy++; else g587.stats.lastghot_local_miss++;
    auto &st510 = g587.stats; /* phase512 */
    if (ac4_metal_fmt18hot_local_nocopy(d != nullptr))
        st510.fmt18hot_local_nocopy++;
    else st510.fmt18hot_local_miss++;
    uint32_t fmt465 = d->format; /* phase465 */
    switch (ac4_metal_bc_family(fmt465)) {
    case 1: st510.bc1_creates++; break;
    case 2: st510.bc2_creates++; break;
    case 3: st510.bc3_creates++; break;
    case 4: st510.bc4_creates++; break;
    case 5: st510.bc5_creates++; break;
    case 6: st510.bc6_creates++; break;
    case 7: st510.bc7_creates++; break;
    default: break; }
    if (ac4_metal_dxgi_is_bc_typeless(fmt465))
        st510.bc_typeless_creates++;
    if (!mtl_format) st510.unknown_fmt_creates++;
    { uint32_t blk = 0;
      if (ac4_metal_astc_block_for_format(mtl_format, &blk, nullptr)) {
          if (blk == 4) st510.astc_block4_creates++;
          else if (blk == 6) st510.astc_block6_creates++; } }
    if (d->misc & 0x1) st510.tex_genmips_misc++;
    if (d->misc & 0x80) st510.tex_res_clamp_misc++;
}
void ac4_metal_create_texture2d_subs(Ac4MetalHandle h,
                                     const Ac4Tex2DDesc *d,
                                     const Ac4TexSubInit *subs,
                                     uint32_t nsubs) {
    auto &g558 = G; /* phase558: refs once */
    if (ac4_metal_texcreate2hot_local_nocopy(d != nullptr)) g558.stats.texcreate2hot_local_nocopy++; else g558.stats.texcreate2hot_local_miss++;
    auto &st516 = g558.stats; /* phase516 */
    if (ac4_metal_texcreatehot_local_nocopy(d != nullptr))
        st516.texcreatehot_local_nocopy++;
    else st516.texcreatehot_local_miss++;
    AC4_LOCK(); if (!g558.inited || !d) return;
    auto r = std::make_shared<Res>(); r->kind = RK_TEXTURE; r->tdesc = *d;
    int astc = 0;
    r->mtl_format = ac4_metal_format_map(d->format, &astc);
    /* Phase 69: R32/R16 typeless storage is depth only when the
     * guest binds DSV; otherwise it is a float/unorm resource. */
    if (!(d->bind_flags & 0x40)) {
        if (d->format == AC4_FMT_R32_TYPELESS)
            r->mtl_format = AC4_MTL_R32_FLOAT;
        else if (d->format == AC4_FMT_R16_TYPELESS)
            r->mtl_format = AC4_MTL_R16_UNORM;
    }
    bool astc_upload_valid = false;
    uint64_t astc_upload_bytes = 0;
    if (d->astc_mtl_format_override) {
        /* Phase 39 real ASTC: exact tight-sub validation first
         * (mips 0 in desc = 1 gathered level, matching the hook;
         * the MTL texture still gets the full mip chain below).
         * Invalid/unknown override: reject + placeholder format,
         * upload loop skipped, BC bytes never uploaded. */
        uint32_t vmips = d->mip_levels ? d->mip_levels : 1;
        uint32_t vslices = d->array_size ? d->array_size : 1;
        astc_upload_valid = ac4_metal_astc_validate_subs(
            d->astc_mtl_format_override, d->width, d->height,
            vmips, vslices, subs, nsubs, &astc_upload_bytes) != 0;
        if (astc_upload_valid) {
            r->mtl_format = d->astc_mtl_format_override;
            astc = 0;
        } else {
            st516.astc_upload_rejects++;
            astc = 1;
            logf_throttled("astc override reject, placeholder",
                           d->astc_mtl_format_override, h);
        }
    }
    r->astc_placeholder = astc != 0;
    if (r->astc_placeholder) st516.astc_placeholders++;
    if (d->format==72||d->format==75||d->format==78||d->format==99)
        st516.srgb_bc_creates++; /* round18: ASTC sRGB now */
    count_tex_format18(d, r->mtl_format);
    if ((d->misc & 0x4) && d->array_size >= 6)
        st516.tex_cube_creates++;
    if (!r->mtl_format) {
        logf_throttled("unknown DXGI format -> BGRA8", d->format, h);
        r->mtl_format = AC4_MTL_BGRA8_UNORM;
    }
    uint32_t w = std::min(16384u,std::max(1u, d->width)), ht = std::min(16384u,std::max(1u, d->height));
    /* Phase85 texture preset: tex1 drops mip0, tex0 drops 2
     * mips, sampled ASTC/placeholder only (static; files stay
     * full-res). Dynamic/RT/DS exact prior. */
    uint32_t mip_drop = 0;
    { uint32_t gm = d->mip_levels ? d->mip_levels : 1;
      uint32_t want = g558.cfg.texture_quality == 0 ? 2 :
                      g558.cfg.texture_quality == 1 ? 1 : 0;
      /* Round2 RAM: ASTC uploads bypassed the budget gate
       * (tex922MB vs budget640). Over budget, new sampled ASTC
       * drops one mip via this existing mechanism; textures
       * created under budget (menu) untouched. */
      /* Round7: was !want only (tex2); Low tex1 want=1 never
       * added the over-budget drop. Helper adds one drop cap2
       * when resident+new exceeds budget, any preset; under
       * budget (menu) exact prior. */
      if (astc_upload_valid && !(d->bind_flags & 0x60) &&
          g558.cfg.texture_budget_mb) {
          /* Phase118: wg cache bytes count in the budget gate
           * (were invisible, total residency streamed past).
           * An entry already resident in wg is not double
           * counted as add: adoption transfers wg->guest, net
           * residency unchanged, and double counting would
           * force an extra mip drop that breaks adoption
           * geometry. Miss case: wg entry stays counted in
           * resident, new texture is the add. */
          /* Phase119: add is kept bytes at the BASE drop,
           * not full-chain minus wg_have (phase118 math:
           * >512 tex1 wg_have~kept 1/4, add~3/4 chain, gate
           * crossed budget, extra drop broke adoption
           * geometry). Subtract wg_have only if the wg
           * entry matches the predicted base-drop guest
           * geometry/fmt/type and will really adopt. */
          uint32_t base_drop = (want && (w > 512 || ht > 512) &&
              gm > want && nsubs >= gm) ? want : 0;
          uint64_t kept_base = astc_upload_bytes;
          if (base_drop && subs) { kept_base = 0;
              for (uint32_t s2 = 0; s2 < nsubs; s2++)
                  if ((s2 % gm) >= base_drop)
                      kept_base += subs[s2].bytes; }
          uint64_t wg_have = 0; int will_adopt = 0;
          if (d->astc_fnv) {
              if (ac4_metal_wgfindhot_local_nocopy(1)) g558.stats.wgfindhot_local_nocopy++; else g558.stats.wgfindhot_local_miss++; auto wit = ac4_metal_wg_find_maybe(g558.wg_cache.empty() ? 1 : 0) ? g558.wg_cache.find(d->astc_fnv) : g558.wg_cache.end(); /*707*/
              if (wit != g558.wg_cache.end() && wit->second.tex) {
                  wg_have = wit->second.bytes;
                  uint32_t pw = w, ph = ht;
                  for (uint32_t i = 0; i < base_drop; i++) {
                      pw = std::max(1u, pw / 2);
                      ph = std::max(1u, ph / 2); }
                  uint32_t pmm = ac4_metal_maxmips(pw, ph);
                  uint32_t pmips = d->mip_levels
                      ? std::min(d->mip_levels, pmm) : pmm;
                  if (base_drop && pmips > base_drop)
                      pmips -= base_drop;
                  uint32_t slices = d->array_size
                      ? d->array_size : 1;
                  uint32_t gtype = ((d->misc & 0x4) && pw == ph &&
                      slices == 6) ? 2 : slices > 1 ? 1 : 0;
                  will_adopt = wit->second.fmt == r->mtl_format &&
                      wit->second.w == pw && wit->second.h == ph &&
                      wit->second.mips == pmips &&
                      wit->second.slices == slices &&
                      ac4_metal_wg_tex_type(wit->second.slices,
                          wit->second.w, wit->second.h) == gtype;
              }
          }
          uint64_t add118 = ac4_metal_wg_budget_add(
              kept_base, wg_have, will_adopt);
          uint32_t bw = ac4_metal_budget_mip_want(want,
              ac4_metal_budget_resident(g558.tex_resident_bytes,
                                        g558.wg_cache_bytes),
              add118,
              (uint64_t)g558.cfg.texture_budget_mb << 20);
          if (bw != want) { want = bw;
              st516.tex_budget_downgrades++; }
      }
      if (want && !(d->bind_flags & 0x60) && (w > 512 || ht > 512) &&
          (astc_upload_valid || astc) && gm > want && nsubs >= gm) {
          mip_drop = want;
          for (uint32_t i = 0; i < mip_drop; i++) {
              w = std::max(1u, w / 2); ht = std::max(1u, ht / 2); }
          st516.tex_mip_dropped++;
          if (astc_upload_valid) {
              uint64_t kept = 0;
              for (uint32_t s2 = 0; s2 < nsubs; s2++)
                  if (subs && (s2 % gm) >= mip_drop)
                      kept += subs[s2].bytes;
              astc_upload_bytes = kept; } } }
    /* Phase 58 crash guard: handle reuse must not double-count
     * resident bytes; and under real memory pressure (or >2x the
     * texture budget) a new large sampled texture downgrades to
     * 256px max instead of pushing the process into jetsam.
     * RT/DS textures are never downgraded (pass geometry). */
    { ResPtr old = find_res(h);
      if (old && old->kind == RK_TEXTURE)
          g558.tex_resident_bytes -= std::min(g558.tex_resident_bytes,
                                           old->tex_bytes); }
    bool budget_downgrade = false;
    if (!(d->bind_flags & 0x60) && !astc_upload_valid &&
        (w > 256 || ht > 256)) {
        uint64_t budget = g558.cfg.texture_budget_mb
            ? (uint64_t)g558.cfg.texture_budget_mb << 20 : 0;
        /* Round18: full mip-chain x array estimate (was
         * mip0 only: array/mip textures streamed past). */
        /* phase136: estimate with the geometry the MTL
         * texture will really get (mips clamped to
         * maxmips below, arrayLength capped 2048/cube-array
         * 2048x6 slices); raw guest counts here were shift
         * UB in the chain loop (mip_levels>32) and could
         * wrap the estimate (huge array_size). In-range
         * exact prior, incl. mip_levels=0 estimating 1. */
        uint64_t est = ac4_metal_tex_chain_bytes(w, ht,
            d->mip_levels ? std::min(d->mip_levels,
                                     ac4_metal_maxmips(w, ht)) : 1,
            d->array_size ? std::min(d->array_size, 12288u) : 1, 1,
            bpp_for_mtl(r->mtl_format));
        /* Phase83: 0.80 tex_mb=922 vs budget640, pressure did
         * nothing (pipelines 183->183) and this gate only fired
         * at pressure>=2 or resident>2x budget, so sampled
         * textures streamed past the cap into ram2322. Enforce
         * the budget at creation: over-budget sampled textures
         * halve to <=256px. RT/DS (pass geometry) and validated
         * ASTC uploads (subs sized to the original) untouched. */
        if (budget && ac4_metal_budget_resident(
                g558.tex_resident_bytes, g558.wg_cache_bytes) + est
                > budget) { /* phase118 wg counted */
            while (w > 256 || ht > 256) { w = std::max(1u, w/2);
                                          ht = std::max(1u, ht/2); }
            budget_downgrade = true;
            st516.tex_budget_downgrades++;
            logf_throttled("texture downgraded memory budget", h,
                           (uint32_t)(g558.tex_resident_bytes >> 20));
        }
    }
    (void)budget_downgrade;
    uint32_t maxmips = (uint32_t)floor(log2((double)std::max(w, ht))) + 1;
    uint32_t mips = d->mip_levels ? std::min(d->mip_levels,maxmips) : maxmips;
    if (mip_drop && mips > mip_drop) mips -= mip_drop;
    /* Phase 56 (Hamza device stderr): Metal aborts when sampleCount>1
     * is set on MTLTextureType2D ("sampleCount set but type does not
     * allow sampleCount", tex 16x16 fmt10 samples4 at guest entry).
     * MSAA requires MTLTextureType2DMultisample[/Array], 1 mip level.
     * Cube/ASTC cannot be MSAA: downgrade to 1 sample, logged. */
    uint32_t samples = (d->sample_count == 2 || d->sample_count == 4)
                     ? d->sample_count : 1;
    if (samples > 1 && g558.cfg.effects_quality == 0) {
        samples = 1; st516.msaa_downgraded_fx++;
    }
    /* Phase90: MSAA-off alone at fx0, one quality piece only.
     * Guest display stays proven 1152x648 scale60, tex1 stays;
     * phase86 crash combo (960+tex0+MSAA-off) not reintroduced.
     * Pipeline sample_count derives from the actual RT texture
     * (impl_draw), resolve/copy fall back to plain copy. */
    if (samples > 1 && g558.device && ![g558.device supportsTextureSampleCount:samples]) samples = 1;
    if (samples > 1 && ((d->misc & 0x4) || astc_upload_valid || astc)) {
        logf_throttled("msaa downgraded cube/astc", d->sample_count, h);
        samples = 1;
    }
    MTLTextureDescriptor *td = [[MTLTextureDescriptor alloc] init];
    /* Round8 cube-array (misc cube, array 12/24...) was created
     * 2DArray, so texturecube_array slots got class placeholder. */
    MTLTextureType td_ty462 = samples > 1 /* phase462 */
                   ? (d->array_size > 1 ? MTLTextureType2DMultisampleArray
                                        : MTLTextureType2DMultisample)
                   : ((d->misc & 0x4) && w==ht && d->array_size==6) ? MTLTextureTypeCube
                   : ((d->misc & 0x4) && w==ht && d->array_size>6 &&
                      d->array_size%6==0) ? MTLTextureTypeCubeArray
                   : d->array_size > 1 ? MTLTextureType2DArray
                                       : MTLTextureType2D;
    td.textureType = td_ty462;
    if (ac4_metal_tex_create_local_nocopy(td != nil))
        st516.tex_create_local_nocopy++;
    else st516.tex_create_local_miss++;
    bool depth462 = is_depth_fmt(r->mtl_format);
    td.pixelFormat = (MTLPixelFormat)normalize_ds_fmt(r->mtl_format);
    td.width = w; td.height = ht;
    uint32_t td_mips462 = samples > 1 ? 1 : mips;
    td.mipmapLevelCount = td_mips462;
    NSUInteger td_al462 = td_ty462 == MTLTextureTypeCubeArray
                   ? std::min(2048u,std::max(1u, d->array_size/6))
                   : (td_ty462 == MTLTextureType2DArray ||
                      td_ty462 == MTLTextureType2DMultisampleArray)
                   ? std::min(2048u,std::max(1u, d->array_size)) : 1;
    td.arrayLength = td_al462;
    td.sampleCount = samples;
    MTLTextureUsage usage = 0;
    if (d->bind_flags & 0x8) usage |= MTLTextureUsageShaderRead;    /* SRV */
    if (d->bind_flags & 0x80) usage |= MTLTextureUsageShaderWrite;  /* UAV */
    if (d->bind_flags & 0x60) usage |= MTLTextureUsageRenderTarget; /* RTV|DSV */
    if (samples > 1) usage |= MTLTextureUsageRenderTarget;
    if (astc || astc_upload_valid) usage &= ~(MTLTextureUsageShaderWrite|MTLTextureUsageRenderTarget);
    if (depth462 || samples>1) usage &= ~MTLTextureUsageShaderWrite;
    /* Round8: typeless-family views + copy reinterpret need
     * PixelFormatView usage or newTextureView fails and the
     * whole wrong-format texture binds. */
    if (!depth462 && samples==1)
        /* Round18: ASTC included -- an sRGB SRV view of a
         * linear ASTC texture needs PixelFormatView usage;
         * create-exception retry strips it (below). */
        usage |= MTLTextureUsagePixelFormatView;
    td.usage = usage ? usage : MTLTextureUsageShaderRead;
    /* Depth/stencil and MSAA must be private on iOS; everything else
     * shared so Map/UpdateSubresource are direct. */
    /* Phase85: RT/UAV textures private (GPU compression, no
     * shared writeback per pass; 0.82 ~40 pass restarts/present
     * Load+Store shared 1080p MRT). CPU-access/ASTC/sampled
     * keep shared exact prior (Map/Update/replaceRegion). */
    bool rt_private = (d->bind_flags & 0xa0) && !d->cpu_access &&
                      !astc && !astc_upload_valid;
    if (rt_private) st516.rt_private++;
    MTLStorageMode td_storage462 = (depth462 || samples > 1 ||
                      rt_private)
                   ? MTLStorageModePrivate : MTLStorageModeShared;
    td.storageMode = td_storage462;
    /* Phase116 adoption: whole-game build already created+
     * uploaded this exact texture (fnv+dims+mips+slices+fmt
     * all match, shared storage); take ownership from the
     * resident cache, no re-upload. Any mismatch = exact
     * prior create+upload path. */
    bool wg_adopted_tex = false;
    if (astc_upload_valid && d->astc_fnv && samples == 1 &&
        td_storage462 == MTLStorageModeShared &&
        td_ty462 != MTLTextureTypeCubeArray) {
        if (ac4_metal_wgfindhot_local_nocopy(1)) g558.stats.wgfindhot_local_nocopy++; else g558.stats.wgfindhot_local_miss++; auto it = ac4_metal_wg_find_maybe(g558.wg_cache.empty() ? 1 : 0) ? g558.wg_cache.find(d->astc_fnv) : g558.wg_cache.end(); /*707*/
        /* Phase118 miss-reason counters: one count per
         * adoptable create, first mismatch wins. */
        int miss = ac4_metal_wg_miss_reason(
            it != g558.wg_cache.end() && it->second.tex,
            it != g558.wg_cache.end() &&
                it->second.fmt == r->mtl_format,
            it != g558.wg_cache.end() && it->second.w == w &&
                it->second.h == ht &&
                it->second.slices ==
                    (d->array_size ? d->array_size : 1) &&
                /* phase119: wg Cube (slices6 square) must not
                 * adopt into a guest 2DArray, nor wg 2DArray
                 * into a guest Cube; type mismatch = dims. */
                ac4_metal_wg_tex_type(it->second.slices,
                    it->second.w, it->second.h) ==
                    (td_ty462 == MTLTextureTypeCube ? 2u
                     : td_ty462 == MTLTextureType2DArray
                         ? 1u : 0u),
            it != g558.wg_cache.end() && it->second.mips == mips);
        if (miss == 1) g558.wg_miss_mips++;
        else if (miss == 2) g558.wg_miss_fmt++;
        else if (miss == 3) g558.wg_miss_dims++;
        else if (miss == 4) g558.wg_miss_noentry++;
        if (!miss) {
            r->tex = it->second.tex;
            g558.wg_cache_bytes -= std::min(g558.wg_cache_bytes,
                                         it->second.bytes);
            g558.wg_adopt_bytes += it->second.bytes; /* phase118 */
            g558.wg_lru.erase(it->second.lru);
            g558.wg_cache.erase(it);
            g558.wg_adopted++;
            wg_adopted_tex = true;
        }
    }
    if (!wg_adopted_tex) @try {
        r->tex = [g558.device newTextureWithDescriptor:td];
    } @catch (NSException *e) {
        /* Validation guard: never abort guest entry on one texture;
         * retry single-sample 2D and log the exact reason. */
        fprintf(stderr, "[metal] tex create exception %ux%u fmt=%u "
                "samples=%u type=%lu: %s\n", w, ht, d->format, samples,
                (unsigned long)td_ty462,
                e.reason ? e.reason.UTF8String : "?");
        td_ty462 = d->array_size > 1 ? MTLTextureType2DArray
                                           : MTLTextureType2D;
        td.textureType = td_ty462;
        td.usage &= ~MTLTextureUsagePixelFormatView; /* round18 */
        td.sampleCount = 1; td_mips462 = mips;
        td.mipmapLevelCount = td_mips462;
        td_al462 = td_ty462 == MTLTextureType2DArray
                       ? std::min(2048u,std::max(1u, d->array_size)) : 1;
        td.arrayLength = td_al462;
        td_storage462 = depth462
                       ? MTLStorageModePrivate : MTLStorageModeShared;
        td.storageMode = td_storage462;
        @try { r->tex = [g558.device newTextureWithDescriptor:td]; }
        @catch (NSException *e2) {
            fprintf(stderr, "[metal] tex fallback failed: %s\n",
                    e2.reason ? e2.reason.UTF8String : "?");
            r->tex = nil;
        }
    }
    /* Round7 exact resident estimate (see header helper):
     * ASTC placeholder at block bytes, others mip-chain x
     * array x samples. Upload-valid keeps validated bytes. */
    /* Round18: cube arrayLength is 1 (cubearray = cubes);
     * resident bytes must count 6 faces per cube (was 6x
     * undercounted, budget gate fired late on sky/env). */
    { uint32_t slices18 = td_ty462 == MTLTextureTypeCube ? 6
          : td_ty462 == MTLTextureTypeCubeArray
          ? (uint32_t)td_al462 * 6
          : (uint32_t)td_al462;
      if (astc_upload_valid) r->tex_bytes = astc_upload_bytes;
      else if (is_astc_fmt(r->mtl_format)) {
          uint32_t blk = 0;
          ac4_metal_astc_block_for_format(r->mtl_format, &blk, nullptr);
          r->tex_bytes = ac4_metal_astc_tex_bytes(w, ht, mips,
              slices18, blk);
      } else r->tex_bytes = ac4_metal_tex_chain_bytes(w, ht,
              samples > 1 ? 1 : mips, slices18,
              samples, bpp_for_mtl(r->mtl_format)); }
    if (astc_upload_valid && !r->tex) {
        st516.astc_upload_rejects++;
        st516.astc_placeholders++;
        r->astc_placeholder = true;
        astc_upload_valid = false;
        logf_throttled("astc texture creation failed", h,
                       d->astc_mtl_format_override);
    }
    /* Phase 40 view-override gate: the MTL object really is ASTC.
     * (Incomplete replaceRegion below still leaves an ASTC-format
     * object, so views must match it; astc_upload_textures keeps
     * the stricter all-subs-replaced meaning from phase 39.) */
    r->astc_uploaded = astc_upload_valid && r->tex && !r->astc_placeholder;
    /* Phase78 blue tiles: a BC texture with no sidecar hit is an
     * ASTC placeholder whose zero blocks decode MAGENTA
     * (255,0,255; verified astcenc -dl on zero blocks), and with
     * red masked out (write-mask bug above) that showed as the
     * solid blue staircase tiles in Hamza's 0.76 photos
     * (astc_ph=12). Fill placeholders with a neutral-grey ASTC
     * void-extent block (128,128,128,255; astcenc-encoded,
     * decode-verified) so a missing texture is grey, never
     * magenta/blue. Real ASTC uploads untouched. */
    if (r->astc_placeholder && r->tex &&
        td_storage462 == MTLStorageModeShared &&
        is_astc_fmt(r->mtl_format)) {
        static const uint8_t grey[16] = {
            0xfc,0xfd,0xff,0xff,0xff,0xff,0xff,0xff,
            0x80,0x80,0x80,0x80,0x80,0x80,0xff,0xff};
        uint32_t blk = 0;
        ac4_metal_astc_block_for_format(r->mtl_format, &blk, nullptr);
        uint32_t slices = td_ty462 == MTLTextureTypeCube ? 6
                        : td_ty462 == MTLTextureTypeCubeArray
                        ? (uint32_t)td_al462 * 6
                        : (uint32_t)td_al462;
        bool filled = blk != 0;
        for (uint32_t mip = 0; filled && mip < mips; mip++) {
            uint32_t mw = std::max(1u, w >> mip);
            uint32_t mh = std::max(1u, ht >> mip);
            uint32_t pitch = ((mw + blk - 1) / blk) * 16;
            uint32_t rows = (mh + blk - 1) / blk;
            size_t bytes = (size_t)pitch * rows;
            if (!bytes) { filled = false; break; }
            /* Phase79: fill in row chunks. The old 16MB cap left
             * large placeholders (sky/water) zero = magenta
             * staircase tiles in 0.77 photos despite astc_filled
             * counting the small ones. */
            uint32_t chunk_rows = std::max(1u, (1u << 20) / pitch);
            std::unique_ptr<uint8_t[]> buf; size_t buf754sz = (size_t)pitch * chunk_rows; if (ac4_metal_greybufhot_local_nocopy(1)) st516.greybufhot_local_nocopy++; else st516.greybufhot_local_miss++; if (ac4_metal_greybufhot_maybe(1)) buf.reset(new uint8_t[buf754sz]); /*754 fill overwrites all bytes*/
            if (ac4_metal_greyfillhot_local_nocopy(1)) st516.greyfillhot_local_nocopy++; else st516.greyfillhot_local_miss++; /*672*/
            { size_t total672 = ac4_metal_grey_fill_total((uint32_t)buf754sz);
              size_t filled672 = total672 ? 16 : 0;
              if (filled672) memcpy(buf.get(), grey, 16);
              while (filled672 < total672) {
                  size_t chunk672 = filled672 < total672 - filled672
                      ? filled672 : total672 - filled672;
                  memcpy(buf.get() + filled672, buf.get(), chunk672);
                  filled672 += chunk672; } }
            for (uint32_t s = 0; filled && s < slices; s++) {
                for (uint32_t y0 = 0; y0 < mh; y0 += chunk_rows * blk) {
                    uint32_t hh = std::min(mh - y0, chunk_rows * blk);
                    @try {
                        [r->tex replaceRegion:
                            MTLRegionMake2D(0, y0, mw, hh)
                            mipmapLevel:mip slice:s withBytes:buf.get()
                            bytesPerRow:pitch
                            bytesPerImage:(size_t)pitch * chunk_rows];
                    } @catch (NSException *e) { filled = false; break; }
                }
            }
        }
        if (filled) st516.astc_ph_filled++;
        else logf_throttled("astc placeholder grey fill skipped",
                            h, r->mtl_format);
    }
    /* Round14 residency/streaming census: create class +
     * resident-estimate bytes + sampled mip-chain split.
     * Counted only when the MTL texture exists. */
    if (r->tex) {
        switch (ac4_metal_tex_create_class(d->bind_flags,
                d->usage, d->cpu_access)) {
        case 1: st516.tex_create_rt_ds++;
            st516.tex_create_rt_ds_bytes += r->tex_bytes; break;
        case 2: st516.tex_create_dynamic++; break;
        default: st516.tex_create_sampled++;
            st516.tex_create_sampled_bytes += r->tex_bytes;
            if (td_mips462 > 1)
                st516.tex_mipchain_sampled++;
            else st516.tex_single_mip_sampled++;
            break; }
    }
    if (r->tex) g558.tex_resident_bytes += r->tex_bytes; /* round18 */
    if (g558.cfg.texture_budget_mb &&
        ac4_metal_budget_resident(g558.tex_resident_bytes,
            g558.wg_cache_bytes) > (uint64_t)g558.cfg.texture_budget_mb << 20)
        logf_throttled("texture budget exceeded (MB)",
                       (uint32_t)(ac4_metal_budget_resident(
                           g558.tex_resident_bytes, g558.wg_cache_bytes) >> 20),
                       g558.cfg.texture_budget_mb); /* phase118 */
    note_res_replace(h, r); if (ac4_metal_resassignhot_local_nocopy(1)) g558.stats.resassignhot_local_nocopy++; else g558.stats.resassignhot_local_miss++; if (ac4_metal_resstoreassignhot_local_nocopy(1)) g558.stats.resstoreassignhot_local_nocopy++; else g558.stats.resstoreassignhot_local_miss++; if (ac4_metal_resstoreassignhot_maybe(1)) g558.res[h] = r; else g558.res.insert_or_assign(h, r); /*882 identical store*/ /*797*/ st516.textures++;
    /* Phase 30/39: upload every D3D11 subresource to its mip/slice.
     * BC placeholders counted + skipped; validated ASTC override
     * subs upload per mip/slice via replaceRegion below and are
     * counted as consumed only when actually replaced.
     * Depth/private textures cannot take replaceRegion here. */
    uint32_t astc_replaced = wg_adopted_tex
        ? nsubs - std::min(nsubs, (d->array_size ? d->array_size : 1) * mip_drop) : 0;
    uint64_t upload_t0 = mono_us_now();
    uint32_t max_slice = td_ty462 == MTLTextureTypeCube ? 6
                       : td_ty462 == MTLTextureTypeCubeArray
                       ? (uint32_t)td_al462 * 6
                       : (uint32_t)td_al462;
    for (uint32_t sub = 0; sub < nsubs && !wg_adopted_tex; sub++) {
        if (!subs || !subs[sub].data || !subs[sub].bytes) continue;
        st516.tex_init_subs++; st516.tex_init_bytes += subs[sub].bytes;
        if (!r->tex || r->astc_placeholder ||
            td_storage462 != MTLStorageModeShared) continue;
        /* Subresource order is slice-major/mip-minor over the
         * gathered levels (desc mips, or 1 when desc mips==0). */
        uint32_t gmips = d->mip_levels ? d->mip_levels : 1;
        uint32_t sub_mip668 = sub % gmips; /*668 one modulo*/
        if (ac4_metal_submipmodhot_local_nocopy(1)) st516.submipmodhot_local_nocopy++; else st516.submipmodhot_local_miss++;
        if (!ac4_metal_sub_mip_kept(sub_mip668, mip_drop)) continue; /* phase85 dropped mip */
        uint32_t mip = sub_mip668 - mip_drop;
        uint32_t slice = sub / gmips;
        if (mip >= mips || slice >= max_slice) continue;
        uint32_t mw = std::max(1u, w >> mip), mh = std::max(1u, ht >> mip);
        /* ASTC subs are block rows, not pixel rows:
         * tight row = ceil(mw/block)*16, rows = ceil(mh/block).
         * Only a validated override counts as ASTC here; a
         * placeholder texture was already skipped above. */
        uint32_t blk = 0;
        if (astc_upload_valid)
            ac4_metal_astc_block_for_format(r->mtl_format, &blk,
                                            nullptr);
        uint32_t pitch = subs[sub].row_pitch ? subs[sub].row_pitch
                         : blk ? ((mw + blk - 1) / blk) * 16
                               : mw * bpp_for_mtl(r->mtl_format);
        size_t need = blk ? (size_t)pitch * ((mh + blk - 1) / blk)
                          : (size_t)pitch * (mh - 1) +
                                (size_t)mw * bpp_for_mtl(r->mtl_format);
        if (subs[sub].bytes < need) {
            logf_throttled("texture sub init too small, skipped", h, sub);
            continue;
        }
        /* Round8 budget-downgrade upload: texture was halved to
         * <=256 but subs carry original rows, so replaceRegion
         * uploaded a top-left crop at original pitch (zoomed
         * wrong content). Nearest-downsample uncompressed subs
         * to the downgraded size instead. */
        std::unique_ptr<uint8_t[]> down; size_t down755sz = 0; if (ac4_metal_downsamplehot_local_nocopy(1)) st516.downsamplehot_local_nocopy++; else st516.downsamplehot_local_miss++; /*755*/
        const void *up_data = subs[sub].data;
        uint32_t up_pitch = pitch;
        if (budget_downgrade && !blk) {
            uint32_t bpp = bpp_for_mtl(r->mtl_format);
            uint32_t sw = std::max(1u, d->width >> mip);
            uint32_t sh = std::max(1u, d->height >> mip);
            if ((bpp==1||bpp==2||bpp==4||bpp==8||bpp==16) &&
                (sw > mw || sh > mh) &&
                subs[sub].bytes >= (size_t)pitch*(sh-1)+(size_t)sw*bpp) {
                down755sz = (size_t)mw*mh*bpp; if (ac4_metal_downsamplehot_maybe(1)) down.reset(new uint8_t[down755sz]); /*755 pixels overwrite all*/
                const uint8_t *srcp = (const uint8_t *)subs[sub].data;
                for (uint32_t y = 0; y < mh; y++) {
                    uint32_t sy = (uint32_t)(((uint64_t)y*2+1)*sh/(2*mh));
                    if (sy >= sh) sy = sh-1;
                    for (uint32_t x = 0; x < mw; x++) {
                        uint32_t sx = (uint32_t)(((uint64_t)x*2+1)*sw/(2*mw));
                        if (sx >= sw) sx = sw-1;
                        memcpy(down.get()+((size_t)y*mw+x)*bpp,
                               srcp+(size_t)sy*pitch+(size_t)sx*bpp, bpp);
                    }
                }
                up_data = down.get(); up_pitch = mw*bpp;
            }
        }
        /* phase133: declared image bytes bound by the
         * validated sub span / downsampled buffer size. */
        size_t init_image_bytes = (size_t)ac4_metal_init_image_bytes(
            down755sz == 0
                ? (uint64_t)(subs[sub].slice_pitch ? subs[sub].slice_pitch
                             : blk ? pitch * ((mh + blk - 1) / blk)
                                   : pitch * mh)
                : (uint64_t)up_pitch * mh,
            down755sz == 0 ? (uint64_t)subs[sub].bytes
                         : (uint64_t)down755sz);
        @try {
        [r->tex replaceRegion:MTLRegionMake2D(0, 0, mw, mh)
                  mipmapLevel:mip slice:slice withBytes:up_data
                  bytesPerRow:up_pitch
                bytesPerImage:init_image_bytes];
        } @catch (NSException *e) {
            AC4Marker("[ac4-metal] stage tex sub replaceRegion exception "
                      "h=%u sub=%u %ux%u fmt=%u pitch=%u presents=%llu: %s\n",
                      h, sub, mw, mh, d->format, pitch,
                      (unsigned long long)st516.presents,
                      e.reason ? e.reason.UTF8String : "?");
            continue;
        }
        if (astc_upload_valid) {
            astc_replaced++;
            st516.astc_upload_subs++;
            st516.astc_upload_bytes += subs[sub].bytes;
        }
    }
    stat_time_add(st516.tex_upload_us, st516.tex_upload_max_us,
                  mono_us_now() - upload_t0);
    if (astc_upload_valid) {
        if (astc_replaced + (d->array_size ? d->array_size : 1) * mip_drop == nsubs && nsubs)
            st516.astc_upload_textures++;
        else {
            st516.astc_upload_rejects++;
            logf_throttled("astc upload incomplete", h, astc_replaced);
        }
    }
}
void ac4_metal_create_texture2d(Ac4MetalHandle h, const Ac4Tex2DDesc *d,
                                const void *init, size_t init_bytes,
                                uint32_t init_row_pitch) {
    Ac4TexSubInit s0 = {init, init_bytes, init_row_pitch, 0};
    ac4_metal_create_texture2d_subs(h, d, init ? &s0 : nullptr,
                                    init ? 1 : 0);
}
void ac4_metal_create_view(Ac4MetalHandle h, Ac4MetalHandle resource,
                           const Ac4ViewDesc *d, int view_kind) {
    auto &g575 = G; /* phase575: refs once */
    if (ac4_metal_tex13dstatehot_local_nocopy(1)) g575.stats.tex13dstatehot_local_nocopy++; else g575.stats.tex13dstatehot_local_miss++;
    auto &st515 = g575.stats; /* phase515 */
    if (ac4_metal_viewcreatehot_local_nocopy(resource != 0))
        st515.viewcreatehot_local_nocopy++;
    else st515.viewcreatehot_local_miss++;
    AC4_LOCK();
    auto r = std::make_shared<Res>(); r->kind = RK_VIEW;
    r->resource = resource; r->view_kind = view_kind;
    if (d) r->vdesc = *d;
    /* Phase 40: same shared resolution as the portable backend.
     * Override only for a texture that really uploaded as ASTC
     * (phase 39 gate); reject/fallback keep the exact prior
     * BC-mapped/inherit format. Default/dry-run: no uploaded
     * textures and the caller never sets the override, so this
     * is the prior path with all new counters zero. */
    ResPtr o = find_res(resource);
    bool uploaded = o && o->kind == RK_TEXTURE && o->astc_uploaded;
    uint32_t resolved = 0;
    int outcome = ac4_metal_astc_resolve_view_format(
        d ? d->format : 0, d ? d->astc_mtl_format_override : 0,
        view_kind, uploaded ? 1 : 0, o ? o->mtl_format : 0,
        o ? o->tdesc.format : 0, &resolved);
    r->mtl_format = resolved;
    if (outcome == AC4_VIEW_FMT_OVERRIDE) {
        /* Real MTL texture view in the ASTC format (whole
         * texture: mip/slice subsetting is not parsed in this
         * ABI yet, same as the prior wrapper). If Metal refuses
         * the view, binding falls back to the resource texture
         * (itself ASTC) and the refusal is counted as a reject
         * in addition to the applied format override. */
        if (o && o->tex) @try { r->tex = [o->tex newTextureViewWithPixelFormat:(MTLPixelFormat)resolved]; }
            @catch(NSException*e){ fprintf(stderr,"[metal] tex view exception %s\n",e.reason?e.reason.UTF8String:"?"); r->tex=nil; }
        st515.astc_view_overrides++;
        if (view_kind == 0) st515.astc_view_override_srv++;
        else if (view_kind == 1) st515.astc_view_override_uav++;
        else if (view_kind == 2) st515.astc_view_override_rtv++;
        else if (view_kind == 3) st515.astc_view_override_dsv++;
        if (!r->tex) {
            st515.astc_view_override_rejects++;
            logf_throttled("astc texture view creation failed, "
                           "resource texture bound", h, resolved);
        }
    } else if (outcome == AC4_VIEW_FMT_REJECT) {
        st515.astc_view_override_rejects++;
        logf_throttled("astc view override reject, prior format",
                       h, d ? d->astc_mtl_format_override : 0);
    } else if (outcome == AC4_VIEW_FMT_FALLBACK) {
        st515.astc_view_fallback++;
    }
    /* Phase 69 mip/slice views + round8 generalization. Guest
     * creates SRV/RTV/UAV/DSV on individual mips/slices; ignoring
     * the subset drew mip passes into mip0 at wrong size. Round8
     * defects fixed here: SRV TEXTURE2DARRAY ArraySize (desc word
     * d) was never forwarded, so slices=1 forced a 2D view for
     * depth2d_array shadow slots (class placeholder / cascade0
     * only); cube/3D/MS/1D-array subsets were ignored whole;
     * typeless-family format views (RGBA8 storage, BGRA8 SRV)
     * bound the storage format (R/B swap); ASTC mip SRVs bound
     * whole texture. Failure falls back to whole resource. */
    /* phase463: owner tex + props once (pixelFormat
     * 6x, textureType 7x, mipmapLevelCount 2x per
     * view create incl A8 swizzle block below). */
    id<MTLTexture> ot463 = o ? o->tex : nil;
    if (ac4_metal_view_create_local_nocopy(ot463 != nil))
        st515.view_create_local_nocopy++;
    else st515.view_create_local_miss++;
    if (ot463 && d && !o->astc_placeholder &&
        (!r->tex || o->astc_uploaded)) {
        uint32_t mip0=0, levels=0, slice0=0, slices=1;
        bool parsed = ac4_metal_view_subset(view_kind, d->dimension,
            d->a, d->b, d->c, d->d, &mip0, &levels, &slice0, &slices);
        uint32_t total_mips = (uint32_t)ot463.mipmapLevelCount;
        uint32_t total_slices = (uint32_t)tex_slice_count(ot463);
        uint32_t ofmt463 = (uint32_t)ot463.pixelFormat;
        MTLTextureType otype463 = ot463.textureType;
        if (!levels) levels = total_mips > mip0 ? total_mips - mip0 : 1;
        if (!slices) slices = total_slices > slice0
                             ? total_slices - slice0 : 1;
        uint32_t vfmt = r->mtl_format ? r->mtl_format
                                      : ofmt463;
        vfmt = normalize_ds_fmt(vfmt);
        bool fmt_view = vfmt != ofmt463;
        bool subset = mip0 > 0 || slice0 > 0 ||
            levels < total_mips || slices < total_slices || fmt_view;
        MTLTextureType vtype = otype463;
        if (otype463 == MTLTextureType2DArray ||
            otype463 == MTLTextureType2D)
            vtype = (d->dimension == 5 &&
                     (view_kind == 0 || slices > 1))
                  ? MTLTextureType2DArray : MTLTextureType2D;
        else if (otype463 == MTLTextureType1DArray ||
                 otype463 == MTLTextureType1D)
            vtype = (d->dimension == 3 &&
                     (view_kind == 0 || slices > 1))
                  ? MTLTextureType1DArray : MTLTextureType1D;
        else if (otype463 == MTLTextureType2DMultisampleArray ||
                 otype463 == MTLTextureType2DMultisample)
            vtype = (d->dimension == 7 &&
                     (view_kind == 0 || slices > 1))
                  ? MTLTextureType2DMultisampleArray
                  : MTLTextureType2DMultisample;
        /* Cube/cube-array/3D keep resource type; SRV cube mip
         * subset slices = 6 faces. */
        if (otype463 == MTLTextureTypeCube) slices = 6;
        if (parsed && subset && mip0 < total_mips &&
            slice0 < total_slices &&
            (vfmt == ofmt463 ||
             bpp_for_mtl(vfmt) == bpp_for_mtl(ofmt463)) &&
            (!is_astc_fmt(vfmt) || vfmt == ofmt463 ||
             /* round18 sRGB<->linear ASTC counterpart view */
             ac4_metal_astc_linear_of(vfmt) ==
                 ac4_metal_astc_linear_of(ofmt463))) {
            levels = std::min(levels, total_mips - mip0);
            slices = std::min(slices, total_slices - slice0);
            id<MTLTexture> vt = nil;
            @try {
                if (view_kind == 0 &&
                    o->mtl_format == AC4_MTL_A8_UNORM &&
                    vfmt == AC4_MTL_A8_UNORM) {
                    MTLTextureSwizzleChannels sw =
                        MTLTextureSwizzleChannelsMake(
                            MTLTextureSwizzleAlpha, MTLTextureSwizzleAlpha,
                            MTLTextureSwizzleAlpha, MTLTextureSwizzleAlpha);
                    vt = [ot463 newTextureViewWithPixelFormat:(MTLPixelFormat)vfmt
                        textureType:vtype
                        levels:NSMakeRange(mip0, levels)
                        slices:NSMakeRange(slice0, slices)
                        swizzle:sw];
                } else {
                    vt = [ot463
                        newTextureViewWithPixelFormat:(MTLPixelFormat)vfmt
                        textureType:vtype
                        levels:NSMakeRange(mip0, levels)
                        slices:NSMakeRange(slice0, slices)];
                }
            } @catch (NSException *e) { vt = nil; }
            if (vt) {
                r->tex = vt;
                if (!r->mtl_format) r->mtl_format = vfmt;
            } else
                logf_throttled("subset view creation failed, whole tex",
                               h, mip0);
        }
    }
    /* Phase 66 green disclaimer, exact: Bink cR/cB planes are
     * DXGI A8_UNORM; Metal A8Unorm samples (0,0,0,value) but the
     * guest YUV PS (a2bbb1b2/e8ca4134) reads .x of every plane,
     * so chroma read 0 instead of ~0.5 -> green (Y plane is R8,
     * text stayed visible). Font-atlas A8 shaders read .w.
     * Swizzle view alpha->rgba satisfies both: .x=value for
     * chroma, .w=value for font. SRV only; RT/UAV unchanged. */
    if (!r->tex && view_kind == 0 && ot463 &&
        o->mtl_format == AC4_MTL_A8_UNORM) {
        @try {
            MTLTextureSwizzleChannels sw = MTLTextureSwizzleChannelsMake(
                MTLTextureSwizzleAlpha, MTLTextureSwizzleAlpha,
                MTLTextureSwizzleAlpha, MTLTextureSwizzleAlpha);
            r->tex = [ot463 newTextureViewWithPixelFormat:MTLPixelFormatA8Unorm
                textureType:ot463.textureType
                levels:NSMakeRange(0, ot463.mipmapLevelCount)
                slices:NSMakeRange(0, ot463.arrayLength)
                swizzle:sw];
            if (r->tex) {
                if (!r->mtl_format) r->mtl_format = AC4_MTL_A8_UNORM;
                static unsigned a8swz = 0;
                if (++a8swz <= 8)
                    fprintf(stderr, "[ac4-metal] A8 SRV swizzle alpha->rgba "
                            "%lux%lu x%u\n",
                            (unsigned long)ot463.width,
                            (unsigned long)ot463.height, a8swz);
            }
        } @catch(NSException*e){
            fprintf(stderr,"[metal] A8 swizzle view exception %s\n",
                    e.reason?e.reason.UTF8String:"?");
            r->tex=nil;
        }
    }
    if (r->tex && ac4_metal_astc_is_srgb((uint32_t)r->tex.pixelFormat))
        st515.astc_srgb_views++; /* round18 actually bound */
    /* Wrapper object holding texture/buffer + desc; resolution follows
     * the resource handle, so swapchain resize is picked up live.
     * (ASTC-override views hold their MTL view in r->tex instead.) */
    note_res_replace(h, r); if (ac4_metal_resassignhot_local_nocopy(1)) g575.stats.resassignhot_local_nocopy++; else g575.stats.resassignhot_local_miss++; if (ac4_metal_resstoreassignhot_local_nocopy(1)) g575.stats.resstoreassignhot_local_nocopy++; else g575.stats.resstoreassignhot_local_miss++; if (ac4_metal_resstoreassignhot_maybe(1)) g575.res[h] = r; else g575.res.insert_or_assign(h, r); /*882 identical store*/ /*797*/ st515.views++;
}
uint32_t ac4_metal_view_mtl_format(Ac4MetalHandle h) {
    auto &g575 = G; /* phase575: refs once */
    if (ac4_metal_tex13dstatehot_local_nocopy(1)) g575.stats.tex13dstatehot_local_nocopy++; else g575.stats.tex13dstatehot_local_miss++;
    AC4_LOCK();
    ResPtr r = find_res(h);
    return (r && r->kind == RK_VIEW) ? r->mtl_format : 0;
}
void ac4_metal_create_shader(Ac4MetalHandle h, int stage, uint32_t dxbc_fnv,
                             uint32_t dxbc_bytes) {
    auto &g575 = G; /* phase575: refs once */
    if (ac4_metal_tex13dstatehot_local_nocopy(1)) g575.stats.tex13dstatehot_local_nocopy++; else g575.stats.tex13dstatehot_local_miss++;
    auto &st527 = g575.stats; /* phase527 */
    AC4_LOCK(); (void)dxbc_bytes;
    auto r = std::make_shared<Res>(); r->kind = RK_SHADER;
    r->stage = stage; r->fnv = dxbc_fnv;
    /* Phase 58 lazy: record only. ensure_shader_fn compiles on
     * first bind-to-draw/dispatch (or bake). Eager compile of
     * hundreds of PS at Create blocked first Present ~80 s. */
    if (ac4_metal_fnbyfnvfindhot_local_nocopy(1)) st527.fnbyfnvfindhot_local_nocopy++; else st527.fnbyfnvfindhot_local_miss++; auto cached = ac4_metal_fn_by_fnv_find_maybe(g575.fn_by_fnv.empty() ? 1 : 0) ? g575.fn_by_fnv.find(dxbc_fnv) : g575.fn_by_fnv.end(); /*711*/
    /* phase472: cached->second read once. */
    auto fn472 = cached != g575.fn_by_fnv.end()
        ? cached->second : decltype(cached->second){};
    if (fn472) {
        r->fn = fn472;
        restore_shader_meta(r); /* phase78: was fn/tg only */
    }
    if (stage == AC4_STAGE_PS && ac4_metal_is_big_ps(dxbc_fnv))
        st527.shadow_ps_creates++; /* round5 */
    note_res_replace(h, r); if (ac4_metal_resassignhot_local_nocopy(1)) g575.stats.resassignhot_local_nocopy++; else g575.stats.resassignhot_local_miss++; if (ac4_metal_resstoreassignhot_local_nocopy(1)) g575.stats.resstoreassignhot_local_nocopy++; else g575.stats.resstoreassignhot_local_miss++; if (ac4_metal_resstoreassignhot_maybe(1)) g575.res[h] = r; else g575.res.insert_or_assign(h, r); /*882 identical store*/ /*797*/ st527.shaders++;
}
void ac4_metal_create_input_layout(Ac4MetalHandle h, uint32_t elem_count,
                                   uint32_t desc_fnv) {
    auto &g575 = G; /* phase575: refs once */
    if (ac4_metal_tex13dstatehot_local_nocopy(1)) g575.stats.tex13dstatehot_local_nocopy++; else g575.stats.tex13dstatehot_local_miss++;
    AC4_LOCK();
    auto r = std::make_shared<Res>(); r->kind = RK_LAYOUT;
    r->elem_count = elem_count; r->desc_fnv = desc_fnv;
    note_res_replace(h, r); if (ac4_metal_resassignhot_local_nocopy(1)) g575.stats.resassignhot_local_nocopy++; else g575.stats.resassignhot_local_miss++; if (ac4_metal_resstoreassignhot_local_nocopy(1)) g575.stats.resstoreassignhot_local_nocopy++; else g575.stats.resstoreassignhot_local_miss++; if (ac4_metal_resstoreassignhot_maybe(1)) g575.res[h] = r; else g575.res.insert_or_assign(h, r); /*882 identical store*/ /*797*/
}
void ac4_metal_create_input_layout_elems(Ac4MetalHandle h,
    const Ac4InputElem *elems, uint32_t elem_count, uint32_t desc_fnv) {
    auto &g575 = G; /* phase575: refs once */
    if (ac4_metal_tex13dstatehot_local_nocopy(1)) g575.stats.tex13dstatehot_local_nocopy++; else g575.stats.tex13dstatehot_local_miss++;
    auto &st517 = g575.stats; /* phase517 */
    if (ac4_metal_layouthot_local_nocopy(elems != nullptr))
        st517.layouthot_local_nocopy++;
    else st517.layouthot_local_miss++;
    AC4_LOCK();
    auto r = std::make_shared<Res>(); r->kind = RK_LAYOUT;
    r->elem_count = elem_count; r->desc_fnv = desc_fnv;
    if (elems && elem_count)
        { if (ac4_metal_elemshot_local_nocopy(1)) st517.elemshot_local_nocopy++; else st517.elemshot_local_miss++; if (ac4_metal_elemshot_maybe(1)) { uint32_t ne733 = std::min(elem_count, 31u); if (ac4_metal_layoutelemsresizehot_local_nocopy(1)) st517.layoutelemsresizehot_local_nocopy++; else st517.layoutelemsresizehot_local_miss++; if (ac4_metal_layoutelemsresizehot_maybe(r->elems.size() != ne733 ? 1 : 0)) r->elems.resize(ne733); /*886 same-size skip*/ memcpy(r->elems.data(), elems, (size_t)ne733 * sizeof(Ac4InputElem)); } } /*733*/
    /* Round19: resolve APPEND offsets once at create so
     * descriptor/need/recipes agree; census the layout. */
    st517.layout_creates++;
    st517.layout_elems += elem_count;
    if (elem_count > 31) st517.layout_elem_gt31++;
    /* phase472: elems data/size locals once. */
    auto *elems472 = r->elems.data();
    uint32_t nelems472 = (uint32_t)r->elems.size();
    st517.layout_append += ac4_metal_resolve_append(
        elems472, nelems472);
    { int slot_class_seen[16]; for (int i=0;i<16;i++)
          slot_class_seen[i] = -1;
      bool mixed = false;
      uint32_t step_max472 = r->layout_step_max; /*472*/
      for (auto &e : r->elems) {
        /* phase472: e.slot 4x, slot_class 3x,
         * step_rate 3x -> locals once per elem. */
        uint32_t slot472 = e.slot;
        uint32_t sclass472 = e.slot_class;
        uint32_t step472 = e.step_rate;
        int fc = ac4_metal_vertex_format_class(e.format);
        if (fc == 1) st517.layout_approx_fmt++;
        else if (fc == 2) st517.layout_unknown_fmt++;
        if (slot472 >= 16) st517.layout_slot_ge16++;
        if (sclass472 == 1) {
            st517.layout_inst_elems++;
            r->layout_has_inst = true;
            if (step472 > 1) st517.layout_step_gt1++;
            if (step472 > step_max472)
                step_max472 = step472; }
        if (slot472 < 16) {
            int cls = sclass472 == 1 ? 1 : 0;
            if (slot_class_seen[slot472] >= 0 &&
                slot_class_seen[slot472] != cls) mixed = true;
            slot_class_seen[slot472] = cls; }
      }
      r->layout_step_max = step_max472;
      if (mixed) st517.layout_mixed_class++; }
    note_res_replace(h, r); if (ac4_metal_resassignhot_local_nocopy(1)) g575.stats.resassignhot_local_nocopy++; else g575.stats.resassignhot_local_miss++; if (ac4_metal_resstoreassignhot_local_nocopy(1)) g575.stats.resstoreassignhot_local_nocopy++; else g575.stats.resstoreassignhot_local_miss++; if (ac4_metal_resstoreassignhot_maybe(1)) g575.res[h] = r; else g575.res.insert_or_assign(h, r); /*882 identical store*/ /*797*/
}
void ac4_metal_create_texture1d(Ac4MetalHandle h, const Ac4Tex2DDesc *d) {
    auto &g575 = G; /* phase575: refs once */
    if (ac4_metal_tex13dstatehot_local_nocopy(1)) g575.stats.tex13dstatehot_local_nocopy++; else g575.stats.tex13dstatehot_local_miss++;
    auto &st527 = g575.stats; /* phase527 */
    AC4_LOCK(); if (!g575.inited || !d) return;
    auto r = std::make_shared<Res>(); r->kind = RK_TEXTURE; r->tdesc = *d;
    int astc = 0;
    r->mtl_format = ac4_metal_format_map(d->format, &astc);
    r->astc_placeholder = astc != 0;
    count_tex_format18(d, r->mtl_format);
    st527.tex1d_creates++;
    if (!r->mtl_format) r->mtl_format = AC4_MTL_BGRA8_UNORM;
    MTLTextureDescriptor *td = [[MTLTextureDescriptor alloc] init];
    /* phase465: descriptor values in locals first,
     * no td.* readback for maxmips/array/chain. */
    MTLTextureType ty465 = d->array_size > 1
        ? MTLTextureType1DArray : MTLTextureType1D;
    uint32_t w465 = std::min(16384u, std::max(1u, d->width));
    uint32_t maxmips = (uint32_t)floor(log2((double)w465)) + 1;
    uint32_t mips465 = d->mip_levels
        ? std::min(d->mip_levels, maxmips) : maxmips;
    uint32_t al465 = ty465 == MTLTextureType1DArray
        ? std::min(2048u, std::max(1u, d->array_size)) : 1;
    td.textureType = ty465;
    td.pixelFormat = (MTLPixelFormat)normalize_ds_fmt(r->mtl_format);
    td.width = w465;
    td.height = 1;
    td.mipmapLevelCount = mips465;
    td.arrayLength = al465;
    td.sampleCount = 1;
    td.usage = MTLTextureUsageShaderRead;
    if (d->bind_flags & 0x80) td.usage |= MTLTextureUsageShaderWrite;
    td.storageMode = MTLStorageModeShared;
    @try { r->tex = [g575.device newTextureWithDescriptor:td]; }
    @catch (NSException *e) {
        fprintf(stderr, "[metal] tex1d exception %s\n",
                e.reason ? e.reason.UTF8String : "?");
        r->tex = nil;
    }
    /* Round18: 1D resident bytes were never counted. */
    r->tex_bytes = ac4_metal_tex_chain_bytes(w465, 1,
        mips465, al465, 1, bpp_for_mtl(r->mtl_format));
    { ResPtr old = find_res(h);
      if (old && old->kind == RK_TEXTURE)
          g575.tex_resident_bytes -= std::min(g575.tex_resident_bytes,
                                           old->tex_bytes); }
    if (r->tex) g575.tex_resident_bytes += r->tex_bytes;
    note_res_replace(h, r); if (ac4_metal_resassignhot_local_nocopy(1)) g575.stats.resassignhot_local_nocopy++; else g575.stats.resassignhot_local_miss++; if (ac4_metal_resstoreassignhot_local_nocopy(1)) g575.stats.resstoreassignhot_local_nocopy++; else g575.stats.resstoreassignhot_local_miss++; if (ac4_metal_resstoreassignhot_maybe(1)) g575.res[h] = r; else g575.res.insert_or_assign(h, r); /*882 identical store*/ /*797*/ st527.textures++;
}
void ac4_metal_create_texture3d(Ac4MetalHandle h, const Ac4Tex2DDesc *d) {
    auto &g575 = G; /* phase575: refs once */
    if (ac4_metal_tex13dstatehot_local_nocopy(1)) g575.stats.tex13dstatehot_local_nocopy++; else g575.stats.tex13dstatehot_local_miss++;
    auto &st527 = g575.stats; /* phase527 */
    AC4_LOCK(); if (!g575.inited || !d) return;
    auto r = std::make_shared<Res>(); r->kind = RK_TEXTURE; r->tdesc = *d;
    int astc = 0;
    r->mtl_format = ac4_metal_format_map(d->format, &astc);
    r->astc_placeholder = astc != 0;
    count_tex_format18(d, r->mtl_format);
    st527.tex3d_creates++;
    if (!r->mtl_format) r->mtl_format = AC4_MTL_BGRA8_UNORM;
    MTLTextureDescriptor *td = [[MTLTextureDescriptor alloc] init];
    /* phase465: locals first, no td.* readback. */
    uint32_t w465 = std::min(2048u, std::max(1u, d->width));
    uint32_t h465 = std::min(2048u, std::max(1u, d->height));
    uint32_t dep465 = std::min(2048u, std::max(1u, d->array_size));
    uint32_t mx = std::max(w465, std::max(h465, dep465));
    uint32_t maxmips = (uint32_t)floor(log2((double)mx)) + 1;
    uint32_t mips465 = d->mip_levels
        ? std::min(d->mip_levels, maxmips) : maxmips;
    td.textureType = MTLTextureType3D;
    td.pixelFormat = (MTLPixelFormat)normalize_ds_fmt(r->mtl_format);
    td.width = w465;
    td.height = h465;
    td.depth = dep465;
    td.mipmapLevelCount = mips465;
    td.arrayLength = 1; td.sampleCount = 1;
    td.usage = MTLTextureUsageShaderRead;
    if (d->bind_flags & 0x80) td.usage |= MTLTextureUsageShaderWrite;
    if (d->bind_flags & 0x20) td.usage |= MTLTextureUsageRenderTarget;
    td.storageMode = MTLStorageModeShared;
    @try { r->tex = [g575.device newTextureWithDescriptor:td]; }
    @catch (NSException *e) {
        fprintf(stderr, "[metal] tex3d exception %s\n",
                e.reason ? e.reason.UTF8String : "?");
        r->tex = nil;
    }
    /* Round18: full 3D mip chain (was mip0 only), handle
     * reuse subtract, failed create adds nothing. */
    r->tex_bytes = ac4_metal_tex3d_chain_bytes(
        w465, h465, dep465, mips465,
        bpp_for_mtl(r->mtl_format));
    { ResPtr old = find_res(h);
      if (old && old->kind == RK_TEXTURE)
          g575.tex_resident_bytes -= std::min(g575.tex_resident_bytes,
                                           old->tex_bytes); }
    if (r->tex) g575.tex_resident_bytes += r->tex_bytes;
    note_res_replace(h, r); if (ac4_metal_resassignhot_local_nocopy(1)) g575.stats.resassignhot_local_nocopy++; else g575.stats.resassignhot_local_miss++; if (ac4_metal_resstoreassignhot_local_nocopy(1)) g575.stats.resstoreassignhot_local_nocopy++; else g575.stats.resstoreassignhot_local_miss++; if (ac4_metal_resstoreassignhot_maybe(1)) g575.res[h] = r; else g575.res.insert_or_assign(h, r); /*882 identical store*/ /*797*/ st527.textures++;
}
void ac4_metal_create_state(Ac4MetalHandle h, int kind,
                            const uint32_t *desc_words, uint32_t nwords) {
    auto &g575 = G; /* phase575: refs once */
    if (ac4_metal_tex13dstatehot_local_nocopy(1)) g575.stats.tex13dstatehot_local_nocopy++; else g575.stats.tex13dstatehot_local_miss++;
    auto &st518 = g575.stats; /* phase518 */
    if (ac4_metal_statehot_local_nocopy(desc_words != nullptr))
        st518.statehot_local_nocopy++;
    else st518.statehot_local_miss++;
    AC4_LOCK();
    auto r = std::make_shared<Res>(); r->kind = RK_STATE; r->state_kind = kind;
    if (desc_words && nwords) { if (ac4_metal_statewordshot_local_nocopy(1)) st518.statewordshot_local_nocopy++; else st518.statewordshot_local_miss++; if (ac4_metal_statewordshot_maybe(1)) { if (ac4_metal_statewordsresizehot_local_nocopy(1)) st518.statewordsresizehot_local_nocopy++; else st518.statewordsresizehot_local_miss++; if (ac4_metal_statewordsresizehot_maybe(r->words.size() != nwords ? 1 : 0)) r->words.resize(nwords); /*887 same-size skip*/ memcpy(r->words.data(), desc_words, (size_t)nwords * 4); } } /*732*/
    /* phase472: words data/size locals once
     * (was data 2x, size 2x, blend re-read). */
    auto *words472 = r->words.data();
    uint32_t nwords472 = (uint32_t)r->words.size();
    if (ac4_metal_statecre_local_nocopy(nwords472 != 0))
        st518.statecre_local_nocopy++;
    else st518.statecre_local_miss++;
    if (g575.inited) {
        switch (kind) {
        case 0: { auto blend472 = parse_blend(r->words);
                r->blend = blend472;
                if (ac4_metal_blendinserthot_local_nocopy(ac4_metal_blend_state_kind_ok(kind))) st518.blendinserthot_local_nocopy++; else st518.blendinserthot_local_miss++; if (ac4_metal_blendassignhot_local_nocopy(1)) st518.blendassignhot_local_nocopy++; else st518.blendassignhot_local_miss++; if (ac4_metal_blendassignhot_maybe(1)) g575.blend_by_state_fnv[hash_words(words472, nwords472, 0xB1)] = blend472; else g575.blend_by_state_fnv.insert_or_assign(hash_words(words472, nwords472, 0xB1), blend472); /*880 identical store*/ } break; /*692*/
        case 1: r->depth_state = cached_depth_state(r->words); break;
        case 2: r->raster = parse_raster(r->words); break;
        case 3: note_sampler_create(r->words); /* round20 */
                r->sampler_state = cached_sampler_state(r->words);
                r->sampler_comparison = /* round14: MAXIMUM fix */
                    ac4_metal_sampler_is_comparison(
                        word_at(r->words, 0, 0x15)) != 0; break;
        }
    }
    { /* Round19 state-create census (shared mask). */
      uint32_t m19 = ac4_metal_state19_mask(kind,
          words472, nwords472);
      if (kind == 0) {
          if (m19 & 1) st518.blend_a2c++;
          if (m19 & 2) st518.blend_indep++;
          if (m19 & 4) st518.blend_dual_src++;
      } else if (kind == 1) {
          if (m19 & 1) st518.depth_stencil_on++;
      } else if (kind == 2) {
          if (m19 & 1) st518.raster_depthclip_off++;
          if (m19 & 2) st518.raster_wireframe++;
          if (m19 & 4) st518.raster_cull_none++;
          if (m19 & 8) st518.raster_scissor++;
          if (m19 & 16) st518.raster_msaa_line++;
      } }
    note_res_replace(h, r); if (ac4_metal_resassignhot_local_nocopy(1)) g575.stats.resassignhot_local_nocopy++; else g575.stats.resassignhot_local_miss++; if (ac4_metal_resstoreassignhot_local_nocopy(1)) g575.stats.resstoreassignhot_local_nocopy++; else g575.stats.resstoreassignhot_local_miss++; if (ac4_metal_resstoreassignhot_maybe(1)) g575.res[h] = r; else g575.res.insert_or_assign(h, r); /*882 identical store*/ /*797*/ st518.states++;
}
void ac4_metal_release(Ac4MetalHandle h) {
    auto &g565 = G; /* phase565: refs once */
    if (ac4_metal_relmaphot_local_nocopy(h != 0)) g565.stats.relmaphot_local_nocopy++; else g565.stats.relmaphot_local_miss++;
    auto &st527 = g565.stats; /* phase527 */
    AC4_LOCK();
    ResPtr r = find_res(h);
    /* phase473: r raw/kind/tex_bytes locals once;
     * per-ctx sweeps below compare raw pointers
     * (shared_ptr == is stored-pointer ==). */
    Res *rraw473 = r.get();
    if (ac4_metal_release_local_nocopy(rraw473 != nullptr))
        st527.release_local_nocopy++;
    else st527.release_local_miss++;
    if (rraw473) st527.destroys++; /* round7 rates */
    if (rraw473 && rraw473->kind == RK_TEXTURE) {
        uint64_t resident473 = g565.tex_resident_bytes;
        g565.tex_resident_bytes = resident473 -
            std::min(resident473, rraw473->tex_bytes); }
    /* Round12: clear keys are (res<<32|mip<<16|slice) since
     * round8, so round7's raw-handle erase never matched and
     * pended clears of a released resource survived forever
     * (leak + stale clear on handle reuse). Sweep both maps
     * by resource key, computed before g565.res.erase(h) drops
     * the view->resource mapping res_key needs. */
    const Ac4MetalHandle clear_res = res_key(h);
    if (ac4_metal_ib_cache_stale(g565.ib_cache_h, g565.ib_cache_res,
                                 h, clear_res)) {
        g565.ib_cache_h = 0; g565.ib_cache_res = 0;
        g565.ib_cache_buf = nil; g565.ib_cache_guest_len = 0; } /* round13 */
    id<MTLTexture> tex473 = rraw473 ? rraw473->tex : nil;
    if (tex473) { /* 1.00 pointer-reuse guard */
        g565.store_track_gen++; /* phase377 */
        uint64_t texkey473 = (uint64_t)(uintptr_t)tex473;
        if (ac4_metal_relerasehot_local_nocopy(1)) st527.relerasehot_local_nocopy++; else st527.relerasehot_local_miss++; /*715*/
        for (uint64_t kind = 0; kind < 2; kind++)
            if (ac4_metal_rel_erase_maybe(g565.store_track.empty() ? 1 : 0)) g565.store_track.erase(texkey473 ^
                (kind * 0x9e3779b97f4a7c15ull));
    }
    g565.res_gen++; /* 1.00 bind-plan handle-reuse guard */
    if (ac4_metal_rel_erase_maybe(g565.res.empty() ? 1 : 0)) g565.res.erase(h); if (ac4_metal_rel_erase_maybe(g565.pending_maps.empty() ? 1 : 0)) g565.pending_maps.erase(h); /*715*/
    for (auto it = g565.clear_rtv.begin(); it != g565.clear_rtv.end();)
        if (ac4_metal_clear_key_for_res(it->first, clear_res))
            { it = g565.clear_rtv.erase(it); g565.clear_gen++; }
        else ++it;
    for (auto it = g565.clear_dsv.begin(); it != g565.clear_dsv.end();)
        if (ac4_metal_clear_key_for_res(it->first, clear_res))
            { it = g565.clear_dsv.erase(it); g565.clear_gen++; }
        else ++it;
    if (ac4_metal_rel_erase_maybe(g565.lists.empty() ? 1 : 0)) g565.lists.erase(h); /*715*/
    /* Round14: clear per-ctx Res caches naming h (or its
     * resource) so handle reuse cannot serve the released
     * resource; bindings then fail lookup exactly as prior. */
    for (auto &kv : g565.ctxs) {
        Ctx &c = *kv.second;
        auto clear_slot = [&](ResPtr &slot, Ac4MetalHandle &slot_h) {
            if (slot_h == h || slot_h == clear_res ||
                (rraw473 && slot.get() == rraw473)) {
                slot.reset(); slot_h = 0; } };
        for (int i = 0; i < 6; i++)
            clear_slot(c.shader_res[i], c.shader_res_h[i]);
        clear_slot(c.layout_res, c.layout_res_h);
        clear_slot(c.blend_res, c.blend_res_h);
        clear_slot(c.depth_res, c.depth_res_h);
        clear_slot(c.raster_res, c.raster_res_h);
        clear_slot(c.ib_res, c.ib_res_h);
        for (int s = 0; s < 6; s++)
            for (int i = 0; i < 14; i++) {
                auto &cb473 = c.cb[s][i]; /* phase473 */
                if (cb473.h == h || cb473.h == clear_res ||
                    (rraw473 && cb473.res.get() == rraw473))
                    cb473.res.reset(); }
        for (int i = 0; i < 16; i++) {
            auto &vb473 = c.vb[i]; /* phase473 */
            if (vb473.h == h || vb473.h == clear_res ||
                (rraw473 && vb473.res.get() == rraw473))
                vb473.res.reset(); }
        for (int st = 0; st < 6; st++) /* phase365 */
            for (int i = 0; i < 16; i++)
                if (c.sampler_res_h[st][i] == h ||
                    c.sampler_res_h[st][i] == clear_res ||
                    (rraw473 &&
                     c.sampler_res[st][i].get() == rraw473)) {
                    c.sampler_res[st][i].reset();
                    c.sampler_res_h[st][i] = 0; }
        for (int st = 0; st < 6; st++) /* phase366 */
            for (int i = 0; i < 64; i++)
                if (c.srv_res_h[st][i] == h ||
                    c.srv_res_h[st][i] == clear_res ||
                    (rraw473 &&
                     (c.srv_res[st][i].get() == rraw473 ||
                      c.srv_owner[st][i].get() == rraw473))) {
                    c.srv_res[st][i].reset();
                    c.srv_owner[st][i].reset();
                    c.srv_res_h[st][i] = 0; }
        for (int i = 0; i < 64; i++) /* phase368 */
            if (c.cs_uav_res_h[i] == h ||
                c.cs_uav_res_h[i] == clear_res ||
                (rraw473 &&
                 (c.cs_uav_res[i].get() == rraw473 ||
                  c.cs_uav_owner[i].get() == rraw473))) {
                c.cs_uav_res[i].reset();
                c.cs_uav_owner[i].reset();
                c.cs_uav_res_h[i] = 0; }
        for (int i = 0; i < 9; i++) /* phase370 */
            if (c.rt_res_h[i] == h ||
                c.rt_res_h[i] == clear_res ||
                (rraw473 &&
                 (c.rt_res[i].get() == rraw473 ||
                  c.rt_owner[i].get() == rraw473))) {
                c.rt_res[i].reset();
                c.rt_owner[i].reset();
                c.rt_res_h[i] = 0; }
    }
    /* Encoders/pipelines retain what they use; ctx bindings to h simply
     * fail lookup and are skipped. */
}

void ac4_metal_ctx_set_shader(Ac4MetalHandle ctx, int stage, Ac4MetalHandle sh) {
    auto &g589 = G; /* phase589: refs once */
    if (ac4_metal_ctxsethot_local_nocopy(1)) g589.stats.ctxsethot_local_nocopy++; else g589.stats.ctxsethot_local_miss++;
    AC4_LOCK(); apply_and_record(ctx, make_cmd(CT_SHADER, stage, 0, &sh, 1));
}
void ac4_metal_ctx_set_cbuffers(Ac4MetalHandle ctx, int stage, uint32_t slot,
                                const Ac4MetalHandle *bufs, uint32_t n) {
    auto &g589 = G; /* phase589: refs once */
    if (ac4_metal_ctxsethot_local_nocopy(1)) g589.stats.ctxsethot_local_nocopy++; else g589.stats.ctxsethot_local_miss++;
    AC4_LOCK(); apply_and_record(ctx, make_cmd(CT_CB, stage, slot, bufs,
        ac4_metal_bind_count(slot, n, 14))); /* phase138 */
}
void ac4_metal_ctx_set_srvs(Ac4MetalHandle ctx, int stage, uint32_t slot,
                            const Ac4MetalHandle *views, uint32_t n) {
    auto &g589 = G; /* phase589: refs once */
    if (ac4_metal_ctxsethot_local_nocopy(1)) g589.stats.ctxsethot_local_nocopy++; else g589.stats.ctxsethot_local_miss++;
    AC4_LOCK(); apply_and_record(ctx, make_cmd(CT_SRV, stage, slot, views,
        ac4_metal_bind_count(slot, n, 64))); /* phase138 */
}
void ac4_metal_ctx_set_samplers(Ac4MetalHandle ctx, int stage, uint32_t slot,
                                const Ac4MetalHandle *states, uint32_t n) {
    auto &g589 = G; /* phase589: refs once */
    if (ac4_metal_ctxsethot_local_nocopy(1)) g589.stats.ctxsethot_local_nocopy++; else g589.stats.ctxsethot_local_miss++;
    AC4_LOCK(); apply_and_record(ctx, make_cmd(CT_SAMPLER, stage, slot, states,
        ac4_metal_bind_count(slot, n, 16))); /* phase138 */
}
void ac4_metal_ctx_set_uavs(Ac4MetalHandle ctx, uint32_t slot,
                            const Ac4MetalHandle *views, uint32_t n) {
    auto &g589 = G; /* phase589: refs once */
    if (ac4_metal_ctxsethot_local_nocopy(1)) g589.stats.ctxsethot_local_nocopy++; else g589.stats.ctxsethot_local_miss++;
    AC4_LOCK(); apply_and_record(ctx, make_cmd(CT_UAV, AC4_STAGE_CS, slot, views,
        ac4_metal_bind_count(slot, n, 64))); /* phase138 */
}
void ac4_metal_ctx_note_uav_init_counts(Ac4MetalHandle ctx,
                                        uint32_t nonneg) {
    auto &g587 = G; /* phase587: refs once */
    if (ac4_metal_lastghot_local_nocopy(1)) g587.stats.lastghot_local_nocopy++; else g587.stats.lastghot_local_miss++;
    auto &st527 = g587.stats; /* phase527 */
    (void)ctx; AC4_LOCK(); st527.cs_uav_init_counts += nonneg;
}
void ac4_metal_note20(uint32_t kind, uint32_t n) {
    auto &g582 = G; /* phase582: refs once */
    if (ac4_metal_ctxwraphot_local_nocopy(1)) g582.stats.ctxwraphot_local_nocopy++; else g582.stats.ctxwraphot_local_miss++;
    AC4_LOCK(); auto &st475 = g582.stats; /*475*/
    switch (kind) {
    case AC4_NOTE20_COM_DEV: st475.com_dev_addref++; break;
    case AC4_NOTE20_COM_CTX: st475.com_ctx_addref++; break;
    case AC4_NOTE20_Q_CREATE:
        switch (ac4_metal_query_bucket(n)) {
        case 0: st475.q_create_event++; break;
        case 1: st475.q_create_occ++; break;
        case 2: st475.q_create_ts++; break;
        case 3: st475.q_create_disjoint++; break;
        case 4: st475.q_create_pipe++; break;
        case 5: st475.q_create_pred++; break;
        default: st475.q_create_other++; break; } break;
    case AC4_NOTE20_Q_BEGIN: st475.q_begin++; break;
    case AC4_NOTE20_Q_END: st475.q_end++; break;
    case AC4_NOTE20_Q_GETDATA: st475.q_getdata++; break;
    case AC4_NOTE20_Q_NOTREADY: st475.q_getdata_notready++; break;
    case AC4_NOTE20_Q_NOFLUSH: st475.q_getdata_noflush++; break;
    case AC4_NOTE20_Q_DATASIZE: st475.q_datasize++; break;
    case AC4_NOTE20_FENCE_ENQ: st475.fence_enqueue++; break;
    case AC4_NOTE20_FENCE_SIG: st475.fence_signaled++; break;
    case AC4_NOTE20_FENCE_INV: st475.fence_invalid++; break;
    case AC4_NOTE20_WAIT_VBLANK: st475.wait_vblank++; break;
    default: break; }
}
void ac4_metal_note21(uint32_t kind, uint32_t n) {
    auto &g582 = G; /* phase582: refs once */
    if (ac4_metal_ctxwraphot_local_nocopy(1)) g582.stats.ctxwraphot_local_nocopy++; else g582.stats.ctxwraphot_local_miss++;
    AC4_LOCK(); auto &st475 = g582.stats; /*475*/
    switch (kind) {
    case AC4_NOTE21_SWAP_CREATE: st475.swap_create++; break;
    case AC4_NOTE21_SWAP_ZERO: st475.swap_create_zero++; break;
    case AC4_NOTE21_SWAP_MSAA: st475.swap_create_msaa++; break;
    case AC4_NOTE21_SWAP_FLIP: st475.swap_create_flip++; break;
    case AC4_NOTE21_SWAP_TEARING: st475.swap_create_tearing++; break;
    case AC4_NOTE21_SWAP_MODESWITCH: st475.swap_create_modeswitch++; break;
    case AC4_NOTE21_FMT_RGBA: st475.swap_fmt_rgba++; break;
    case AC4_NOTE21_FMT_BGRA: st475.swap_fmt_bgra++; break;
    case AC4_NOTE21_FMT_SRGB: st475.swap_fmt_srgb++; break;
    case AC4_NOTE21_FMT_OTHER: st475.swap_fmt_other++; break;
    case AC4_NOTE21_SYNC0: st475.pres_sync0++; break;
    case AC4_NOTE21_SYNC1: st475.pres_sync1++; break;
    case AC4_NOTE21_SYNC_GT1: st475.pres_sync_gt1++; break;
    case AC4_NOTE21_SYNC_INVALID: st475.pres_sync_invalid++; break;
    case AC4_NOTE21_FLAG_TEST: st475.pres_flag_test++; break;
    case AC4_NOTE21_FLAG_DONOTWAIT: st475.pres_flag_donotwait++; break;
    case AC4_NOTE21_FLAG_TEARING: st475.pres_flag_tearing++; break;
    case AC4_NOTE21_FLAG_UNKNOWN: st475.pres_flag_unknown++; break;
    case AC4_NOTE21_TEST_OCCLUDED: st475.pres_test_occluded++; break;
    case AC4_NOTE21_TEARING_INVALID: st475.pres_tearing_invalid++; break;
    case AC4_NOTE21_RESIZE: st475.swap_resize++; break;
    case AC4_NOTE21_RESIZE_ZERO: st475.swap_resize_zero++; break;
    case AC4_NOTE21_RESIZE_FMT: st475.swap_resize_fmt++; break;
    case AC4_NOTE21_RESIZE_BUFCOUNT: st475.swap_resize_bufcount++; break;
    case AC4_NOTE21_RESIZE_FLAGS: st475.swap_resize_flags++; break;
    case AC4_NOTE21_RESIZE_TARGET: st475.swap_resize_target++; break;
    case AC4_NOTE21_FS_SET: st475.swap_fullscreen_set++; break;
    case AC4_NOTE21_FS_GET: st475.swap_fullscreen_get++; break;
    case AC4_NOTE21_GETBUFFER: st475.swap_getbuffer++; break;
    case AC4_NOTE21_GETBUFFER_BAD: st475.swap_getbuffer_bad++; break;
    case AC4_NOTE21_FRAMESTATS: st475.swap_framestats++; break;
    case AC4_NOTE21_CONTAINING: st475.swap_containing++; break;
    case AC4_NOTE21_MODE_LIST: st475.output_mode_list++; break;
    case AC4_NOTE21_MODE_CAP: st475.output_mode_cap++; break;
    case AC4_NOTE21_CLOSEST: st475.output_closest++; break;
    case AC4_NOTE21_ASSOC_SET: st475.factory_assoc_set++; break;
    case AC4_NOTE21_ASSOC_GET: st475.factory_assoc_get++; break;
    case AC4_NOTE21_ISCURRENT: st475.factory_iscurrent++; break;
    case AC4_NOTE21_LATENCY_SET: st475.latency_set++; break;
    case AC4_NOTE21_LATENCY_GET: st475.latency_get++; break;
    case AC4_NOTE21_OFFER: st475.offer_calls++; break;
    case AC4_NOTE21_RECLAIM: st475.reclaim_calls++; break;
    case AC4_NOTE21_SINGLETON: st475.dxgi_singleton_reuse++; break;
    case AC4_NOTE21_DXGI_OTHER: st475.dxgi_other++; break;
    case AC4_NOTE21_LATENCY_VALUE: st475.latency_value=n; break;
    default: break; }
}
void ac4_metal_ctx_set_input_layout(Ac4MetalHandle ctx, Ac4MetalHandle layout) {
    auto &g589 = G; /* phase589: refs once */
    if (ac4_metal_ctxsethot_local_nocopy(1)) g589.stats.ctxsethot_local_nocopy++; else g589.stats.ctxsethot_local_miss++;
    AC4_LOCK(); apply_and_record(ctx, make_cmd(CT_LAYOUT, 0, 0, &layout, 1));
}
void ac4_metal_ctx_set_vertex_buffers(Ac4MetalHandle ctx, uint32_t slot,
    const Ac4MetalHandle *bufs, const uint32_t *strides,
    const uint32_t *offsets, uint32_t n) {
    AC4_LOCK();
    n = ac4_metal_bind_count(slot, n, 16); /* phase138 */
    auto &g588 = G; /* phase588: refs once */
    if (ac4_metal_cmdreservehot_local_nocopy(1)) g588.stats.cmdreservehot_local_nocopy++; else g588.stats.cmdreservehot_local_miss++;
    Cmd cmd = make_cmd(CT_VB, 0, slot, bufs, n);
    cmd.words.reserve(2u * n); /* phase588: strides+offsets, no realloc */
    /* phase474: strides/offsets null check per slot
     * -> branch once, identical words/order. */
    if (ac4_metal_vbwordsbulkhot_local_nocopy(1)) g588.stats.vbwordsbulkhot_local_nocopy++; else g588.stats.vbwordsbulkhot_local_miss++; /*662*/
    if (ac4_metal_vbwordshot_local_nocopy(1)) g588.stats.vbwordshot_local_nocopy++; else g588.stats.vbwordshot_local_miss++; if (ac4_metal_vbwordshot_maybe(1)) { if (ac4_metal_vbwordsresizehot_local_nocopy(1)) g588.stats.vbwordsresizehot_local_nocopy++; else g588.stats.vbwordsresizehot_local_miss++; if (ac4_metal_vbwordsresizehot_maybe(cmd.words.size() != 2u * n ? 1 : 0)) cmd.words.resize(2u * n); /*889 same-size skip*/ if (strides && n) memcpy(cmd.words.data(), strides, (size_t)n * 4); if (offsets && n) memcpy(cmd.words.data() + n, offsets, (size_t)n * 4); } /*737 identical words*/
    apply_and_record(ctx, std::move(cmd));
}
void ac4_metal_ctx_set_index_buffer(Ac4MetalHandle ctx, Ac4MetalHandle buf,
                                    uint32_t format, uint32_t offset) {
    auto &g589 = G; /* phase589: refs once */
    if (ac4_metal_ctxsethot_local_nocopy(1)) g589.stats.ctxsethot_local_nocopy++; else g589.stats.ctxsethot_local_miss++;
    AC4_LOCK();
    Cmd cmd = make_cmd(CT_IB, 0, 0, &buf, 1); cmd.a = {format, offset, 0, 0};
    apply_and_record(ctx, std::move(cmd));
}
void ac4_metal_ctx_set_topology(Ac4MetalHandle ctx, uint32_t topology) {
    auto &g589 = G; /* phase589: refs once */
    if (ac4_metal_ctxsethot_local_nocopy(1)) g589.stats.ctxsethot_local_nocopy++; else g589.stats.ctxsethot_local_miss++;
    AC4_LOCK();
    Cmd cmd = make_cmd(CT_TOPO, 0, 0, nullptr, 0); cmd.a[0] = topology;
    apply_and_record(ctx, std::move(cmd));
}
void ac4_metal_ctx_set_render_targets(Ac4MetalHandle ctx,
    const Ac4MetalHandle *rtvs, uint32_t n, Ac4MetalHandle dsv) {
    AC4_LOCK();
    auto &g588 = G; /* phase588: refs once */
    if (ac4_metal_cmdreservehot_local_nocopy(1)) g588.stats.cmdreservehot_local_nocopy++; else g588.stats.cmdreservehot_local_miss++;
    Cmd cmd = make_cmd(CT_RT, 0, 0, rtvs, std::min(n, 8u));
    cmd.hs.reserve(9); /* phase588: 8 RTV pad + DSV, no realloc */
    if (ac4_metal_rtpadresizehot_local_nocopy(1)) g588.stats.rtpadresizehot_local_nocopy++; else g588.stats.rtpadresizehot_local_miss++; /*663*/
    if (ac4_metal_hsresizehot_local_nocopy(1)) g588.stats.hsresizehot_local_nocopy++; else g588.stats.hsresizehot_local_miss++; if (!ac4_metal_hsresizehot_maybe(cmd.hs.size() == 8 ? 1 : 0)) cmd.hs.resize(8); /*829 same-size resize no-op, identical hs*/
    if (ac4_metal_rtdsvemplacehot_local_nocopy(1)) g588.stats.rtdsvemplacehot_local_nocopy++; else g588.stats.rtdsvemplacehot_local_miss++; if (ac4_metal_rtdsvemplacehot_maybe(1)) cmd.hs.emplace_back(dsv); else cmd.hs.push_back(dsv); cmd.a[0] = n; /*779*/
    apply_and_record(ctx, std::move(cmd));
}
void ac4_metal_ctx_set_blend(Ac4MetalHandle ctx, Ac4MetalHandle st,
                             const float factor[4], uint32_t mask) {
    auto &g589 = G; /* phase589: refs once */
    if (ac4_metal_ctxsethot_local_nocopy(1)) g589.stats.ctxsethot_local_nocopy++; else g589.stats.ctxsethot_local_miss++;
    AC4_LOCK();
    Cmd cmd = make_cmd(CT_BLEND, 0, 0, &st, 1); cmd.a[0] = mask;
    if (factor) { if (ac4_metal_blendfactorassignhot_local_nocopy(1)) g589.stats.blendfactorassignhot_local_nocopy++; else g589.stats.blendfactorassignhot_local_miss++; if (ac4_metal_blendfactorassignhot_maybe(1)) { cmd.f[0] = factor[0]; cmd.f[1] = factor[1]; cmd.f[2] = factor[2]; cmd.f[3] = factor[3]; } else memcpy(cmd.f.data(), factor, 16); } /*475*/ /*906 identical factor*/
    apply_and_record(ctx, std::move(cmd));
}
void ac4_metal_ctx_set_depth_state(Ac4MetalHandle ctx, Ac4MetalHandle st,
                                   uint32_t stencil_ref) {
    auto &g589 = G; /* phase589: refs once */
    if (ac4_metal_ctxsethot_local_nocopy(1)) g589.stats.ctxsethot_local_nocopy++; else g589.stats.ctxsethot_local_miss++;
    AC4_LOCK();
    Cmd cmd = make_cmd(CT_DEPTH, 0, 0, &st, 1); cmd.a[0] = stencil_ref;
    apply_and_record(ctx, std::move(cmd));
}
void ac4_metal_ctx_set_rasterizer(Ac4MetalHandle ctx, Ac4MetalHandle st) {
    auto &g589 = G; /* phase589: refs once */
    if (ac4_metal_ctxsethot_local_nocopy(1)) g589.stats.ctxsethot_local_nocopy++; else g589.stats.ctxsethot_local_miss++;
    AC4_LOCK(); apply_and_record(ctx, make_cmd(CT_RASTER, 0, 0, &st, 1));
}
void ac4_metal_ctx_set_viewports(Ac4MetalHandle ctx, const float *vp6, uint32_t n) {
    auto &g589 = G; /* phase589: refs once */
    if (ac4_metal_ctxsethot_local_nocopy(1)) g589.stats.ctxsethot_local_nocopy++; else g589.stats.ctxsethot_local_miss++;
    AC4_LOCK();
    Cmd cmd = make_cmd(CT_VP, 0, 0, nullptr, 0); cmd.a[0] = n;
    if (vp6) { /* bit-cast all viewports into words for exact replay */
        size_t nwords474 = std::min(n, 16u) * 6; /*474*/
        if (ac4_metal_vpwordshot_local_nocopy(1)) g589.stats.vpwordshot_local_nocopy++; else g589.stats.vpwordshot_local_miss++; if (ac4_metal_vpwordshot_maybe(1)) { if (ac4_metal_vpwordsassignhot_local_nocopy(1)) g589.stats.vpwordsassignhot_local_nocopy++; else g589.stats.vpwordsassignhot_local_miss++; if (ac4_metal_vpwordsassignhot_maybe(cmd.words.size() != nwords474 ? 1 : 0)) cmd.words.resize(nwords474); /*900 same-size skip*/ if (nwords474) memcpy(cmd.words.data(), vp6, nwords474 * 4); } /*752 identical bits*/
    }
    apply_and_record(ctx, std::move(cmd));
}
void ac4_metal_ctx_set_scissors(Ac4MetalHandle ctx, const int32_t *rects4, uint32_t n) {
    auto &g587 = G; /* phase587: refs once */
    if (ac4_metal_lastghot_local_nocopy(1)) g587.stats.lastghot_local_nocopy++; else g587.stats.lastghot_local_miss++;
    auto &st527 = g587.stats; /* phase527 */
    AC4_LOCK();
    Cmd cmd = make_cmd(CT_SC, 0, 0, nullptr, 0); cmd.a[0] = n;
    if (ac4_metal_ctxnote_local_nocopy(rects4 != nullptr))
        st527.ctxnote_local_nocopy++;
    else st527.ctxnote_local_miss++;
    if (rects4) { size_t nw475 = std::min(n, 16u) * 4; /*475*/ if (ac4_metal_scwordshot_local_nocopy(1)) st527.scwordshot_local_nocopy++; else st527.scwordshot_local_miss++; if (ac4_metal_scwordshot_maybe(1)) { if (ac4_metal_scwordsassignhot_local_nocopy(1)) st527.scwordsassignhot_local_nocopy++; else st527.scwordsassignhot_local_miss++; if (ac4_metal_scwordsassignhot_maybe(cmd.words.size() != nw475 ? 1 : 0)) cmd.words.resize(nw475); /*901 same-size skip*/ if (nw475) memcpy(cmd.words.data(), rects4, nw475 * 4); } } /*742 identical words*/
    apply_and_record(ctx, std::move(cmd));
}
void ac4_metal_ctx_clear_rtv(Ac4MetalHandle ctx, Ac4MetalHandle rtv, const float rgba[4]) {
    auto &g589 = G; /* phase589: refs once */
    if (ac4_metal_ctxsethot_local_nocopy(1)) g589.stats.ctxsethot_local_nocopy++; else g589.stats.ctxsethot_local_miss++;
    AC4_LOCK();
    Cmd cmd = make_cmd(CT_CLEAR_RTV, 0, 0, &rtv, 1);
    if (rgba) { if (ac4_metal_clrrtvrgbaassignhot_local_nocopy(1)) g589.stats.clrrtvrgbaassignhot_local_nocopy++; else g589.stats.clrrtvrgbaassignhot_local_miss++; if (ac4_metal_clrrtvrgbaassignhot_maybe(1)) { cmd.f[0] = rgba[0]; cmd.f[1] = rgba[1]; cmd.f[2] = rgba[2]; cmd.f[3] = rgba[3]; } else memcpy(cmd.f.data(), rgba, 16); } /*475*/ /*907 identical rgba*/
    apply_and_record(ctx, std::move(cmd));
}
void ac4_metal_ctx_clear_dsv(Ac4MetalHandle ctx, Ac4MetalHandle dsv,
                             uint32_t flags, float depth, uint32_t stencil) {
    auto &g589 = G; /* phase589: refs once */
    if (ac4_metal_ctxsethot_local_nocopy(1)) g589.stats.ctxsethot_local_nocopy++; else g589.stats.ctxsethot_local_miss++;
    AC4_LOCK();
    Cmd cmd = make_cmd(CT_CLEAR_DSV, 0, 0, &dsv, 1);
    cmd.a = {flags, stencil, 0, 0}; cmd.f[0] = depth;
    apply_and_record(ctx, std::move(cmd));
}
void ac4_metal_ctx_draw(Ac4MetalHandle ctx, uint32_t verts, uint32_t start) {
    auto &g582 = G; /* phase582: refs once */
    if (ac4_metal_ctxwraphot_local_nocopy(1)) g582.stats.ctxwraphot_local_nocopy++; else g582.stats.ctxwraphot_local_miss++;
    auto &st527 = g582.stats; /* phase527 */
    if (ac4_metal_ctxhot_local_nocopy(ctx != 0))
        st527.ctxhot_local_nocopy++;
    else st527.ctxhot_local_miss++;
    AC4_LOCK(); st527.draw_attempts++;
    Cmd cmd = make_cmd(CT_DRAW, 0, 0, nullptr, 0); cmd.a = {verts, start, 0, 0};
    apply_and_record(ctx, std::move(cmd));
}
void ac4_metal_ctx_draw_indexed(Ac4MetalHandle ctx, uint32_t indices,
                                uint32_t start_index, int32_t base_vertex) {
    auto &g582 = G; /* phase582: refs once */
    if (ac4_metal_ctxwraphot_local_nocopy(1)) g582.stats.ctxwraphot_local_nocopy++; else g582.stats.ctxwraphot_local_miss++;
    auto &st527 = g582.stats; /* phase527 */
    AC4_LOCK(); st527.indexed_attempts++;
    Cmd cmd = make_cmd(CT_DRAW_IDX, 0, 0, nullptr, 0);
    cmd.a = {indices, start_index, 0, 0}; cmd.i0 = base_vertex;
    apply_and_record(ctx, std::move(cmd));
}
void ac4_metal_ctx_draw_instanced(Ac4MetalHandle ctx, uint32_t verts,
    uint32_t instances, uint32_t start, uint32_t start_instance) {
    auto &g587 = G; /* phase587: refs once */
    if (ac4_metal_lastghot_local_nocopy(1)) g587.stats.lastghot_local_nocopy++; else g587.stats.lastghot_local_miss++;
    auto &st527 = g587.stats; /* phase527 */
    AC4_LOCK(); st527.draw_attempts++;
    Cmd cmd = make_cmd(CT_DRAW_INST, 0, 0, nullptr, 0);
    cmd.a = {verts, instances, start, start_instance};
    apply_and_record(ctx, std::move(cmd));
}
void ac4_metal_ctx_draw_indexed_instanced(Ac4MetalHandle ctx, uint32_t indices,
    uint32_t instances, uint32_t start_index, int32_t base_vertex,
    uint32_t start_instance) {
    auto &g587 = G; /* phase587: refs once */
    if (ac4_metal_lastghot_local_nocopy(1)) g587.stats.lastghot_local_nocopy++; else g587.stats.lastghot_local_miss++;
    auto &st527 = g587.stats; /* phase527 */
    AC4_LOCK(); st527.indexed_attempts++;
    Cmd cmd = make_cmd(CT_DRAW_IDX_INST, 0, 0, nullptr, 0);
    cmd.a = {indices, instances, start_index, start_instance}; cmd.i0 = base_vertex;
    apply_and_record(ctx, std::move(cmd));
}
void ac4_metal_ctx_dispatch(Ac4MetalHandle ctx, uint32_t x, uint32_t y, uint32_t z) {
    auto &g582 = G; /* phase582: refs once */
    if (ac4_metal_ctxwraphot_local_nocopy(1)) g582.stats.ctxwraphot_local_nocopy++; else g582.stats.ctxwraphot_local_miss++;
    auto &st527 = g582.stats; /* phase527 */
    AC4_LOCK(); st527.dispatch_attempts++;
    Cmd cmd = make_cmd(CT_DISPATCH, 0, 0, nullptr, 0); cmd.a = {x, y, z, 0};
    apply_and_record(ctx, std::move(cmd));
}
void ac4_metal_ctx_copy_resource(Ac4MetalHandle ctx, Ac4MetalHandle dst,
                                 Ac4MetalHandle src) {
    auto &g582 = G; /* phase582: refs once */
    if (ac4_metal_ctxwraphot_local_nocopy(1)) g582.stats.ctxwraphot_local_nocopy++; else g582.stats.ctxwraphot_local_miss++;
    AC4_LOCK();
    Ac4MetalHandle hs[2] = {dst, src};
    apply_and_record(ctx, make_cmd(CT_COPY, 0, 0, hs, 2));
}
void ac4_metal_ctx_update_subresource(Ac4MetalHandle ctx, Ac4MetalHandle dst,
    uint32_t sub, const void *data, size_t bytes, uint32_t row_pitch) {
    auto &g589 = G; /* phase589: refs once */
    if (ac4_metal_ctxsethot_local_nocopy(1)) g589.stats.ctxsethot_local_nocopy++; else g589.stats.ctxsethot_local_miss++;
    AC4_LOCK();
    Cmd cmd = make_cmd(CT_UPDATE, 0, 0, &dst, 1);
    cmd.a = {sub, row_pitch, 0, 0};
    if (data && bytes) {
        const uint8_t *p = (const uint8_t *)data; if (ac4_metal_updbyteshot_local_nocopy(1)) g589.stats.updbyteshot_local_nocopy++; else g589.stats.updbyteshot_local_miss++; if (ac4_metal_updbyteshot_maybe(1)) { if (ac4_metal_updbytesassignhot_local_nocopy(1)) g589.stats.updbytesassignhot_local_nocopy++; else g589.stats.updbytesassignhot_local_miss++; if (ac4_metal_updbytesassignhot_maybe(cmd.bytes.size() != bytes ? 1 : 0)) cmd.bytes.resize(bytes); /*902 same-size skip*/ memcpy(cmd.bytes.data(), p, bytes); } /*743 identical bytes*/
    }
    apply_and_record(ctx, std::move(cmd));
}
void ac4_metal_ctx_copy_subresource_region(Ac4MetalHandle ctx,
    Ac4MetalHandle dst, uint32_t dst_sub, uint32_t dx, uint32_t dy,
    uint32_t dz, Ac4MetalHandle src, uint32_t src_sub,
    const uint32_t box6[6]) {
    auto &g589 = G; /* phase589: refs once */
    if (ac4_metal_ctxsethot_local_nocopy(1)) g589.stats.ctxsethot_local_nocopy++; else g589.stats.ctxsethot_local_miss++;
    AC4_LOCK();
    Ac4MetalHandle hs[2] = {dst, src};
    Cmd cmd = make_cmd(CT_COPY_REGION, 0, 0, hs, 2);
    /* phase474: box6 null check 7x -> branch once. */
    if (ac4_metal_cpyregwordshot_local_nocopy(1)) g589.stats.cpyregwordshot_local_nocopy++; else g589.stats.cpyregwordshot_local_miss++; { uint32_t w745[12] = {dst_sub, dx, dy, dz, src_sub, box6 ? 1u : 0u, box6 ? box6[0] : 0u, box6 ? box6[1] : 0u, box6 ? box6[2] : 0u, box6 ? box6[3] : 0u, box6 ? box6[4] : 0u, box6 ? box6[5] : 0u}; if (ac4_metal_cpyregwordshot_maybe(1)) { if (ac4_metal_cpyregwordsresizehot_local_nocopy(1)) g589.stats.cpyregwordsresizehot_local_nocopy++; else g589.stats.cpyregwordsresizehot_local_miss++; if (ac4_metal_cpyregwordsresizehot_maybe(cmd.words.size() != 12 ? 1 : 0)) cmd.words.resize(12); /*890 same-size skip*/ memcpy(cmd.words.data(), w745, sizeof w745); } } /*745 identical words*/
    apply_and_record(ctx, std::move(cmd));
}
void ac4_metal_ctx_resolve_subresource(Ac4MetalHandle ctx,
    Ac4MetalHandle dst, uint32_t dst_sub, Ac4MetalHandle src,
    uint32_t src_sub, uint32_t format) {
    auto &g589 = G; /* phase589: refs once */
    if (ac4_metal_ctxsethot_local_nocopy(1)) g589.stats.ctxsethot_local_nocopy++; else g589.stats.ctxsethot_local_miss++;
    AC4_LOCK(); (void)format;
    Ac4MetalHandle hs[2] = {dst, src};
    Cmd cmd = make_cmd(CT_RESOLVE, 0, 0, hs, 2);
    if (ac4_metal_resolvewordshot_local_nocopy(1)) g589.stats.resolvewordshot_local_nocopy++; else g589.stats.resolvewordshot_local_miss++; { uint32_t w746[2] = {dst_sub, src_sub}; if (ac4_metal_resolvewordshot_maybe(1)) { if (ac4_metal_resolvewordsresizehot_local_nocopy(1)) g589.stats.resolvewordsresizehot_local_nocopy++; else g589.stats.resolvewordsresizehot_local_miss++; if (ac4_metal_resolvewordsresizehot_maybe(cmd.words.size() != 2 ? 1 : 0)) cmd.words.resize(2); /*891 same-size skip*/ memcpy(cmd.words.data(), w746, sizeof w746); } } /*746 identical words*/
    apply_and_record(ctx, std::move(cmd));
}
void ac4_metal_ctx_generate_mips(Ac4MetalHandle ctx, Ac4MetalHandle srv) {
    auto &g582 = G; /* phase582: refs once */
    if (ac4_metal_ctxwraphot_local_nocopy(1)) g582.stats.ctxwraphot_local_nocopy++; else g582.stats.ctxwraphot_local_miss++;
    AC4_LOCK();
    apply_and_record(ctx, make_cmd(CT_GEN_MIPS, 0, 0, &srv, 1));
}
/* Round16: MinLOD truthful store (sampling counted, not
 * approximated); unforwarded classes exposure counters. */
void ac4_metal_ctx_set_resource_min_lod(Ac4MetalHandle ctx,
        Ac4MetalHandle res, float min_lod) {
    auto &g587 = G; /* phase587: refs once */
    if (ac4_metal_lastghot_local_nocopy(1)) g587.stats.lastghot_local_nocopy++; else g587.stats.lastghot_local_miss++;
    auto &st527 = g587.stats; /* phase527 */
    (void)ctx; AC4_LOCK();
    Res *r = find_res_raw(res); /*475 no ResPtr copy*/
    if (r) r->min_lod = min_lod;
    st527.minlod_set++;
    if (ac4_metal_minlod_nonzero(min_lod))
        st527.minlod_nonzero++;
}
float ac4_metal_ctx_get_resource_min_lod(Ac4MetalHandle ctx,
        Ac4MetalHandle res) {
    auto &g587 = G; /* phase587: refs once */
    if (ac4_metal_lastghot_local_nocopy(1)) g587.stats.lastghot_local_nocopy++; else g587.stats.lastghot_local_miss++;
    auto &st527 = g587.stats; /* phase527 */
    (void)ctx; AC4_LOCK();
    Res *r = find_res_raw(res); /*475*/
    st527.minlod_get++;
    return r ? r->min_lod : 0.0f;
}
void ac4_metal_ctx_note_unforwarded(Ac4MetalHandle ctx,
        uint32_t kind) {
    auto &g582 = G; /* phase582: refs once */
    if (ac4_metal_ctxwraphot_local_nocopy(1)) g582.stats.ctxwraphot_local_nocopy++; else g582.stats.ctxwraphot_local_miss++;
    (void)ctx; AC4_LOCK(); auto &st475 = g582.stats; /*475*/
    switch (kind) {
    case AC4_UNFWD_DRAW_AUTO: st475.unfwd_draw_auto++; break;
    case AC4_UNFWD_DRAW_INDIRECT:
        st475.unfwd_draw_indirect++; break;
    case AC4_UNFWD_DISPATCH_INDIRECT:
        st475.unfwd_dispatch_indirect++; break;
    case AC4_UNFWD_SO_TARGETS: st475.unfwd_so_targets++; break;
    case AC4_UNFWD_COPY_STRUCTURE_COUNT:
        st475.unfwd_copy_structure++; break;
    case AC4_UNFWD_SET_PREDICATION:
        st475.unfwd_predication++; break;
    default: break;
    }
}
void ac4_metal_ctx_clear_uav(Ac4MetalHandle ctx, Ac4MetalHandle uav,
                             const uint32_t values4[4], int is_float) {
    auto &g589 = G; /* phase589: refs once */
    if (ac4_metal_ctxsethot_local_nocopy(1)) g589.stats.ctxsethot_local_nocopy++; else g589.stats.ctxsethot_local_miss++;
    AC4_LOCK();
    Cmd cmd = make_cmd(CT_CLEAR_UAV, 0, 0, &uav, 1);
    cmd.a = {(uint32_t)(is_float ? 1 : 0), 0, 0, 0};
    if (values4) { if (ac4_metal_clruavvalhot_local_nocopy(1)) g589.stats.clruavvalhot_local_nocopy++; else g589.stats.clruavvalhot_local_miss++; if (ac4_metal_clruavvalhot_maybe(1)) { if (ac4_metal_clruavvalassignhot_local_nocopy(1)) g589.stats.clruavvalassignhot_local_nocopy++; else g589.stats.clruavvalassignhot_local_miss++; if (ac4_metal_clruavvalassignhot_maybe(cmd.words.size() != 4 ? 1 : 0)) cmd.words.resize(4); /*903 same-size skip*/ memcpy(cmd.words.data(), values4, 16); } } /*744 identical words*/
    else { if (ac4_metal_clruavwordshot_local_nocopy(1)) g589.stats.clruavwordshot_local_nocopy++; else g589.stats.clruavwordshot_local_miss++; if (ac4_metal_clruavwordshot_maybe(1)) { if (ac4_metal_clruavwordsresizehot_local_nocopy(1)) g589.stats.clruavwordsresizehot_local_nocopy++; else g589.stats.clruavwordsresizehot_local_miss++; if (ac4_metal_clruavwordsresizehot_maybe(cmd.words.size() != 4 ? 1 : 0)) cmd.words.resize(4); /*895 same-size skip*/ } } /*730 fresh words empty, resize zeroes*/
    apply_and_record(ctx, std::move(cmd));
}
void ac4_metal_ctx_set_render_targets_uavs(Ac4MetalHandle ctx,
    const Ac4MetalHandle *rtvs, uint32_t nrtv, Ac4MetalHandle dsv,
    uint32_t uav_start, const Ac4MetalHandle *uavs, uint32_t nuav) {
    auto &g588 = G; /* phase588: refs once */
    if (ac4_metal_cmdreservehot_local_nocopy(1)) g588.stats.cmdreservehot_local_nocopy++; else g588.stats.cmdreservehot_local_miss++;
    auto &g587 = G; /* phase587: refs once */
    if (ac4_metal_lastghot_local_nocopy(1)) g587.stats.lastghot_local_nocopy++; else g587.stats.lastghot_local_miss++;
    auto &st527 = g587.stats; /* phase527 */
    AC4_LOCK();
    Cmd cmd = make_cmd(CT_RT_UAV, 0, 0, nullptr, 0);
    bool keep = (nrtv == 0xffffffffu);
    cmd.a = {keep ? 0 : std::min(nrtv, 8u), uav_start,
             std::min(nuav, 64u), keep ? 1u : 0u};
    /* phase474: keep/rtvs checks + cmd.a[2] re-read
     * per slot -> locals/branch once. */
    uint32_t nuav474 = cmd.a[2];
    cmd.hs.reserve(9u + nuav474); /* phase588: 8 RTV + DSV + UAVs */
    if (ac4_metal_cmdrec_local_nocopy(rtvs != nullptr))
        st527.cmdrec_local_nocopy++;
    else st527.cmdrec_local_miss++;
    if (ac4_metal_rtuavbulkhot_local_nocopy(1)) g588.stats.rtuavbulkhot_local_nocopy++; else g588.stats.rtuavbulkhot_local_miss++; /*664*/
    if (ac4_metal_rtuavhshot_local_nocopy(1)) g588.stats.rtuavhshot_local_nocopy++; else g588.stats.rtuavhshot_local_miss++; if (ac4_metal_rtuavhshot_maybe(1)) { { if (ac4_metal_rtuavhsresizehot_local_nocopy(1)) g588.stats.rtuavhsresizehot_local_nocopy++; else g588.stats.rtuavhsresizehot_local_miss++; if (ac4_metal_rtuavhsresizehot_maybe(cmd.hs.size() != 9u + nuav474 ? 1 : 0)) cmd.hs.resize(9u + nuav474); /*896 same-size skip*/ } if (!keep && rtvs) { uint32_t nrtv474 = std::min(nrtv, 8u); if (nrtv474) memcpy(cmd.hs.data(), rtvs, (size_t)nrtv474 * 4); } cmd.hs[8] = dsv; if (uavs && nuav474) memcpy(cmd.hs.data() + 9, uavs, (size_t)nuav474 * 4); } /*738 identical handles*/
    apply_and_record(ctx, std::move(cmd));
}
void ac4_metal_ctx_clear_state(Ac4MetalHandle ctx) {
    auto &g589 = G; /* phase589: refs once */
    if (ac4_metal_ctxsethot_local_nocopy(1)) g589.stats.ctxsethot_local_nocopy++; else g589.stats.ctxsethot_local_miss++;
    AC4_LOCK();
    apply_and_record(ctx, make_cmd(CT_CLEAR_STATE, 0, 0, nullptr, 0));
}
void ac4_metal_ctx_flush(Ac4MetalHandle ctx) {
    auto &g587 = G; /* phase587: refs once */
    if (ac4_metal_lastghot_local_nocopy(1)) g587.stats.lastghot_local_nocopy++; else g587.stats.lastghot_local_miss++;
    auto &st527 = g587.stats; /* phase527 */
    AC4_LOCK(); (void)ctx;
    st527.flush_calls++; /* round20 */
    commit_cb();
    Ctx *c = find_ctx_raw(ctx); /* phase433 */
    if (ac4_metal_ctxlogclearhot_local_nocopy(1)) st527.ctxlogclearhot_local_nocopy++; else st527.ctxlogclearhot_local_miss++; /*721*/
    if (!c->deferred && ac4_metal_ctxlog_clear_maybe(c->log.empty() ? 1 : 0)) c->log.clear(); /*721*/
}
void ac4_metal_ctx_finish_command_list(Ac4MetalHandle ctx, Ac4MetalHandle list) {
    auto &g579 = G; /* phase579: refs once */
    AC4_LOCK();
    if (ac4_metal_tailbindhot_local_nocopy(1)) g579.stats.tailbindhot_local_nocopy++; else g579.stats.tailbindhot_local_miss++;
    Ctx *c = find_ctx_raw(ctx); /* phase433 */
    auto &st480 = g579.stats; /*480*/
    st480.def_finish++;
    bool def480 = c->deferred;
    if (ac4_metal_def_finish_immediate(def480 ? 1 : 0)) {
        /* Round20: Finish on the immediate context is invalid
         * in D3D11; was: stored the (empty) log and RESET the
         * immediate context state, losing every binding.
         * Count it, store an empty list, keep state. */
        st480.def_finish_immediate++;
        st480.def_finish_empty++;
        if (ac4_metal_listinserthot_local_nocopy(1)) st480.listinserthot_local_nocopy++; else st480.listinserthot_local_miss++; /*683*/
        if (ac4_metal_listassignhot_local_nocopy(1)) st480.listassignhot_local_nocopy++; else st480.listassignhot_local_miss++; if (ac4_metal_listassignhot_maybe(1)) g579.lists[list] = std::make_shared<std::vector<Cmd>>(); else g579.lists.insert_or_assign(list, std::make_shared<std::vector<Cmd>>()); /*683*/ /*881 identical store*/
        return;
    }
    size_t logn474 = c->log.size(); /* phase474 */
    if (!logn474) st480.def_finish_empty++;
    if (logn474 > st480.def_list_max_cmds)
        st480.def_list_max_cmds = logn474;
    if (ac4_metal_listinserthot_local_nocopy(1)) st480.listinserthot_local_nocopy++; else st480.listinserthot_local_miss++; /*683*/
    if (ac4_metal_listassignhot_local_nocopy(1)) st480.listassignhot_local_nocopy++; else st480.listassignhot_local_miss++; if (ac4_metal_listassignhot_maybe(1)) g579.lists[list] = std::make_shared<std::vector<Cmd>>(std::move(c->log)); else g579.lists.insert_or_assign(list, std::make_shared<std::vector<Cmd>>(std::move(c->log))); /*683*/ /*881 identical move store*/
    *c = Ctx{}; /* D3D11: deferred context resets after Finish */
    c->deferred = def480; /*480*/
}
void ac4_metal_ctx_execute_command_list_restore(Ac4MetalHandle ctx,
    Ac4MetalHandle list, int restore_state) {
    auto &g579 = G; /* phase579: refs once */
    AC4_LOCK();
    if (ac4_metal_tailbindhot_local_nocopy(1)) g579.stats.tailbindhot_local_nocopy++; else g579.stats.tailbindhot_local_miss++;
    auto &st480 = g579.stats; /*480*/
    if (restore_state) st480.def_restore++;
    Ctx *c = find_ctx_raw(ctx); /* phase433 */
    if (c->deferred) {
        /* Round20: ExecuteCommandList is immediate-only in
         * D3D11; was: replayed with encode=true on the
         * deferred context, encoding at record time. */
        st480.def_execute_on_deferred++;
        return;
    }
    if (ac4_metal_listfindhot_local_nocopy(1)) st480.listfindhot_local_nocopy++; else st480.listfindhot_local_miss++; auto it = ac4_metal_list_find_maybe(g579.lists.empty() ? 1 : 0) ? g579.lists.find(list) : g579.lists.end(); /*710*/
    /* phase474: it->second read once. */
    auto cmds474 = it != g579.lists.end() ? it->second
        : decltype(it->second){};
    if (!cmds474) {
        if (ac4_metal_initcmd_local_nocopy(0))
            st480.initcmd_local_nocopy++;
        else st480.initcmd_local_miss++;
        st480.def_execute_unknown++;
        logf_throttled("execute unknown command list", list);
        return;
    }
    if (ac4_metal_initcmd_local_nocopy(1))
        st480.initcmd_local_nocopy++;
    else st480.initcmd_local_miss++;
    /* Round20: shared list, no deep copy. Replay never
     * re-enters guest code, and the shared_ptr keeps the
     * list alive if replay releases its handle. */
    Ctx saved; /*480: cmds474 used directly, no copy*/
    std::vector<Cmd> saved_log;
    if (restore_state) {
        saved_log = std::move(c->log); /* avoid log deep copy */
        saved = *c;
    }
    for (const Cmd &cmd : *cmds474) {
        replay(*c, cmd, true); st480.commands++;
        st480.def_replay_cmds++;
    }
    st480.deferred_executed++;
    if (restore_state) {
        *c = saved; c->log = std::move(saved_log);
    }
}
void ac4_metal_ctx_execute_command_list(Ac4MetalHandle ctx, Ac4MetalHandle list) {
    ac4_metal_ctx_execute_command_list_restore(ctx, list, 0);
}

/* Map/Unmap. Constant buffers (bind_flags & 0x4) go through the
 * triple-buffered ring: Map bump-allocates a 256B-aligned slice of the
 * current segment and returns its host pointer; Unmap records the
 * ring buffer+offset on the resource; bind_cb resolves the latest
 * slice at draw encode time (phase71), so repeated Map/Unmap of one
 * CB in a frame binds each draw to its own slice even when the guest
 * does not re-set the binding after updating contents. Segment rotates at Present; a segment still in flight on the
 * GPU is never reused — Map falls back to the buffer's own shared
 * backing store instead of blocking the guest. Other buffers map their
 * shared contents; textures map a staging copy uploaded at Unmap. */
void *ac4_metal_map(Ac4MetalHandle ctx, Ac4MetalHandle res, uint32_t sub,
                    uint32_t map_type, uint32_t flags, uint32_t *row_pitch) {
    auto &g565 = G; /* phase565: refs once */
    if (ac4_metal_relmaphot_local_nocopy(res != 0)) g565.stats.relmaphot_local_nocopy++; else g565.stats.relmaphot_local_miss++;
    AC4_LOCK();
    auto &st495 = g565.stats; /* phase495 */
    if (row_pitch) *row_pitch = 0;
    Res *owner; id<MTLBuffer> b = map_buf_raw(res, &owner); /*451*/
    if (ac4_metal_maphot_local_nocopy(b != nil))
        st495.maphot_local_nocopy++;
    else st495.maphot_local_miss++;
    st495.maps++;
    { /* Round20 Map flags/type/context census (flags were
       * dropped): DO_NOT_WAIT never blocks here, invalid
       * type and deferred bad-type are exposure. */
      uint32_t fm = ac4_metal_map_flag_mask(flags);
      if (fm & 1) st495.map_do_not_wait++;
      if (fm & 2) st495.map_unknown_flags++;
      if (!ac4_metal_map_type_valid(map_type))
          st495.map_invalid_type++;
      Ctx *mctx = find_ctx_raw(ctx); /* phase433 */
      if (mctx->deferred) { st495.map_deferred++;
          if (!ac4_metal_map_deferred_ok(map_type))
              st495.map_deferred_badtype++; }
      if (b && sub) st495.map_buf_sub++; }
    if (b && owner) {
        uint32_t bind = owner->bdesc.bind_flags;
        /* Phase126: cap at allocation (256MB clamp at create);
         * raw byte_width let guest Map-write past backing.
         * Normal exact prior: alloc = byte_width + pad. */
        uint32_t bytes = (uint32_t)ac4_metal_guest_len(
            owner->bdesc.byte_width, b.length);
        /* Round14 map-type census + semantics (was ignored):
         * READ preserves the latest slice (allocating a fresh
         * uninitialized ring slice and clearing ring_valid at
         * Unmap lost the CB contents); WRITE_NO_OVERWRITE /
         * WRITE keep backing (partial update); CB and dynamic
         * VB/IB WRITE_DISCARD rename into the ring. */
        if (ac4_metal_map_read_only(map_type)) {
            st495.map_read++;
            Global::PendingMap pm; pm.h = res; pm.bytes = bytes;
            pm.preserve = true;
            if (ac4_metal_pendmapinserthot_local_nocopy(1)) st495.pendmapinserthot_local_nocopy++; else st495.pendmapinserthot_local_miss++; /*687*/
            if (ac4_metal_pendmapassignhot_local_nocopy(1)) st495.pendmapassignhot_local_nocopy++; else st495.pendmapassignhot_local_miss++; if (ac4_metal_pendmapassignhot_maybe(1)) g565.pending_maps[res] = pm; else g565.pending_maps.insert_or_assign(res, pm); /*687*/ /*879 identical store*/
            void *ring_c461 = (owner->ring_valid &&
                owner->ring_buf) ? owner->ring_buf.contents
                                 : nullptr;
            if (ring_c461)
                return (uint8_t *)ring_c461 +
                       owner->ring_offset;
            return b.contents;
        }
        if (map_type == 5) st495.map_nooverwrite++;
        else if (map_type == 2 || map_type == 3) st495.map_write++;
        if (map_type == 4 && (bind & 0x3u) && !(bind & 0x4u) &&
            bytes > (2u << 20))
            st495.dyn_discard_big++;
        /* Phase105 skip-frame Map bypass: 1.03 maps_pf
         * stayed 1978 even when passes_pf fell to 8, guest
         * Map/ring churn continued through skipped frames.
         * While encoding is skipped, do not allocate ring
         * slices; fall through to the backing path below,
         * which first composes latest slice contents into
         * backing (phase102) so partial updates stay exact
         * and the next encoded frame binds latest bytes. */
        /* Phase118 map-coalesce opportunity, counters only:
         * rename Map whose previous slice was unmapped in
         * this encode epoch with no CB commit since could
         * reuse the slice. Reuse NOT implemented: reader set
         * (copy/clear/UAV/deferred replay/committed CB) not
         * provably closed host-side; count proves size. */
        /* phase495: pure rename verdict + skip flag once
         * (was rename x3, skip_encode x3 per buffer Map;
         * atomic lag loads kept per-branch exact). */
        bool rename495 = ac4_metal_map_rename(bind, map_type, bytes);
        bool skip495 = g565.skip_encode;
        if (!skip495 &&
            rename495 &&
            ac4_metal_map_coalesce_opp(owner->ring_valid,
                owner->last_map_epoch, g565.encode_epoch,
                owner->last_map_commit, g565.commit_seq_next)) {
            g565.map_coalesce_opp++;
            g565.map_coalesce_bytes += bytes;
        }
        bool skip_bypass = skip495 &&
            (rename495 ||
             ac4_metal_noov_rename_lag(bind, map_type, bytes,
                 (uint64_t)g565.cb_inflight.load(),
                 g565.gpu_ms_last.load()));
        if (skip_bypass) st495.skip_map_bypass++;
        if (!skip495 && rename495) {
            id<MTLBuffer> sb = nil; uint32_t soff = 0, sseg = 0;
            bool is_seg = false;
            bool sb_ok461 = alloc_ring_slice(bytes, &sb, &soff,
                                             &sseg, &is_seg);
            void *sb_c461 = (sb_ok461 && sb) ? sb.contents
                                             : nullptr;
            if (sb_c461) {
                Global::PendingMap pm; pm.h = res; pm.offset = soff;
                pm.bytes = bytes; pm.ring = is_seg; pm.seg = sseg;
                if (!is_seg) pm.ovf = sb;
                if (ac4_metal_pendmapinserthot_local_nocopy(1)) st495.pendmapinserthot_local_nocopy++; else st495.pendmapinserthot_local_miss++; /*687*/
                if (ac4_metal_pendmapassignhot_local_nocopy(1)) st495.pendmapassignhot_local_nocopy++; else st495.pendmapassignhot_local_miss++; if (ac4_metal_pendmapassignhot_maybe(1)) g565.pending_maps[res] = pm; else g565.pending_maps.insert_or_assign(res, pm); /*687*/ /*879 identical store*/
                st495.map_rename_bytes += bytes; /* phase231 */
                if (map_type == 4 && !(bind & 0x4u)) {
                    if (bind & 0x1u) st495.dyn_discard_vb++;
                    else st495.dyn_discard_ib++;
                }
                return (uint8_t *)sb_c461 + soff;
            }
            st495.ring_backing_maps++;
            logf_throttled("CB ring full; mapping backing store", res, bytes);
        }
        /* Phase102: lagging VB/IB partial Map renames with a
         * latest-contents copy (see ac4_metal_noov_rename_lag);
         * caught-up GPU keeps the exact prior backing path.
         * Copy source is the latest slice when renamed before,
         * else backing, so repeated partial updates compose. */
        if (!skip495 &&
            ac4_metal_noov_rename_lag(bind, map_type, bytes,
                (uint64_t)g565.cb_inflight.load(),
                g565.gpu_ms_last.load())) {
            id<MTLBuffer> sb = nil; uint32_t soff = 0, sseg = 0;
            bool is_seg = false;
            bool sb_ok461 = alloc_ring_slice(bytes, &sb, &soff,
                                             &sseg, &is_seg);
            void *sb_c461 = (sb_ok461 && sb) ? sb.contents
                                             : nullptr;
            if (sb_c461) {
                const uint8_t *src = (const uint8_t *)b.contents;
                NSUInteger src_len = b.length;
                void *ring_c461 = (owner->ring_valid &&
                    owner->ring_buf) ? owner->ring_buf.contents
                                     : nullptr;
                if (ring_c461) {
                    NSUInteger ring_len461 =
                        owner->ring_buf.length;
                    src = (const uint8_t *)ring_c461 +
                          owner->ring_offset;
                    src_len = ring_len461 >
                              owner->ring_offset
                        ? ring_len461 - owner->ring_offset
                        : 0;
                }
                if (src && src_len)
                    memcpy((uint8_t *)sb_c461 + soff, src,
                           std::min<NSUInteger>(bytes, src_len));
                Global::PendingMap pm; pm.h = res; pm.offset = soff;
                pm.bytes = bytes; pm.ring = is_seg; pm.seg = sseg;
                if (!is_seg) pm.ovf = sb;
                if (ac4_metal_pendmapinserthot_local_nocopy(1)) st495.pendmapinserthot_local_nocopy++; else st495.pendmapinserthot_local_miss++; /*687*/
                if (ac4_metal_pendmapassignhot_local_nocopy(1)) st495.pendmapassignhot_local_nocopy++; else st495.pendmapassignhot_local_miss++; if (ac4_metal_pendmapassignhot_maybe(1)) g565.pending_maps[res] = pm; else g565.pending_maps.insert_or_assign(res, pm); /*687*/ /*879 identical store*/
                st495.map_rename_bytes += bytes; /* phase231 */
                st495.noov_rename_lag++;
                st495.noov_rename_bytes += bytes;
                return (uint8_t *)sb_c461 + soff;
            }
            st495.noov_backing_lag++;
        } else if ((bind & 0x3u) && !(bind & 0x8cu) &&
                   (map_type == 2 || map_type == 3 ||
                    map_type == 5) &&
                   (g565.cb_inflight.load() >= 2 ||
                    g565.gpu_ms_last.load() > 200)) {
            /* Lagging but ineligible (over 2MB cap): census
             * only, exact prior backing path below. */
            st495.noov_backing_lag++;
        }
        /* Phase102: latest contents may live in a renamed
         * slice; a partial backing Map must start from them,
         * not the stale backing store. */
        void *ring_c461 = (owner->ring_valid &&
            owner->ring_buf) ? owner->ring_buf.contents
                             : nullptr;
        void *b_c461 = ring_c461 ? b.contents : nullptr;
        if (ring_c461 && b_c461 &&
            owner->ring_buf != b) {
            NSUInteger ring_len461 = owner->ring_buf.length;
            NSUInteger avail = ring_len461 >
                               owner->ring_offset
                ? ring_len461 - owner->ring_offset : 0;
            memcpy(b_c461,
                   (const uint8_t *)ring_c461 +
                       owner->ring_offset,
                   std::min<NSUInteger>(
                       std::min<NSUInteger>(bytes, avail),
                       b.length));
        }
        Global::PendingMap pm; pm.h = res; pm.bytes = bytes; pm.ring = false;
        st495.map_backing_bytes += bytes; /* phase231 */
        if (ac4_metal_pendmapinserthot_local_nocopy(1)) st495.pendmapinserthot_local_nocopy++; else st495.pendmapinserthot_local_miss++; /*687*/
        if (ac4_metal_pendmapassignhot_local_nocopy(1)) st495.pendmapassignhot_local_nocopy++; else st495.pendmapassignhot_local_miss++; if (ac4_metal_pendmapassignhot_maybe(1)) g565.pending_maps[res] = pm; else g565.pending_maps.insert_or_assign(res, pm); /*687*/ /*879 identical store*/
        owner->ring_valid = false; g565.ring_gen++; /*410*/
        /* phase466: b.contents already read above
         * when a ring slice existed. */
        if (ac4_metal_map_rest_local_nocopy(b_c461 != nullptr))
            st495.map_rest_local_nocopy++;
        else st495.map_rest_local_miss++;
        return b_c461 ? b_c461 : b.contents;
    }
    id<MTLTexture> t = map_tex_raw(res, &owner); /*451*/
    if (t && owner && owner->kind == RK_TEXTURE) {
        /* Round20: decode slice too (was sub%levels only,
         * array/cube slice maps staged slice 0 geometry;
         * Unmap already uploaded to the real sub). */
        uint32_t mip = 0, slice = 0;
        ac4_metal_sub_decode(sub,
            owner->tdesc.mip_levels ? owner->tdesc.mip_levels : 1,
            &mip, &slice);
        if (slice) st495.map_tex_slice++;
        /* phase135: mip_dim, guest mip_levels raw (shift UB) */
        uint32_t w = ac4_metal_mip_dim(owner->tdesc.width, mip);
        uint32_t hgt = ac4_metal_mip_dim(owner->tdesc.height, mip);
        /* phase466: pitch/staging size locals once
         * (was map_row_pitch 3x, staging.size 3x). */
        uint32_t pitch466 = w * bpp_for_mtl(owner->mtl_format);
        owner->map_row_pitch = pitch466;
        size_t stage466 = (size_t)pitch466 * hgt;
        if (ac4_metal_map_stage_too_large((uint64_t)stage466)) /*687*/ { logf_throttled("map texture too large",res); return nullptr; }
        if (ac4_metal_mapstagehot_local_nocopy(1)) st495.mapstagehot_local_nocopy++; else st495.mapstagehot_local_miss++; if (ac4_metal_mapstagehot_maybe(1)) { if (ac4_metal_mapstageresizehot_local_nocopy(1)) st495.mapstageresizehot_local_nocopy++; else st495.mapstageresizehot_local_miss++; if (ac4_metal_mapstageresizehot_maybe(owner->map_staging.size() != stage466 ? 1 : 0)) owner->map_staging.resize(stage466); /*885 same-size skip*/ if (stage466) memset(owner->map_staging.data(), 0, stage466); } /*731*/
        st495.tex_map++;
        st495.tex_map_bytes += stage466;
        if (row_pitch) *row_pitch = pitch466;
        Global::PendingMap pm; pm.h = res; pm.bytes = (uint32_t)stage466;
        if (ac4_metal_pendmapinserthot_local_nocopy(1)) st495.pendmapinserthot_local_nocopy++; else st495.pendmapinserthot_local_miss++; /*687*/
        if (ac4_metal_pendmapassignhot_local_nocopy(1)) st495.pendmapassignhot_local_nocopy++; else st495.pendmapassignhot_local_miss++; if (ac4_metal_pendmapassignhot_maybe(1)) g565.pending_maps[res] = pm; else g565.pending_maps.insert_or_assign(res, pm); /*687*/ /*879 identical store*/
        return owner->map_staging.data();
    }
    logf_throttled("map unknown resource", res, sub);
    return nullptr;
}
void ac4_metal_unmap(Ac4MetalHandle ctx, Ac4MetalHandle res, uint32_t sub) {
    auto &g576 = G; /* phase576: refs once */
    if (ac4_metal_unmaphot_local_nocopy(1)) g576.stats.unmaphot_local_nocopy++; else g576.stats.unmaphot_local_miss++;
    AC4_LOCK(); (void)ctx;
    auto &st495 = g576.stats; /* phase495 */
    st495.unmaps++;
    if (ac4_metal_pendfindhot_local_nocopy(1)) st495.pendfindhot_local_nocopy++; else st495.pendfindhot_local_miss++; auto it = ac4_metal_pend_find_maybe(g576.pending_maps.empty() ? 1 : 0) ? g576.pending_maps.find(res) : g576.pending_maps.end(); /*708*/
    if (it == g576.pending_maps.end()) return;
    Global::PendingMap pm = it->second;
    g576.pending_maps.erase(it);
    Res *owner; id<MTLBuffer> b = map_buf_raw(res, &owner); /*451*/
    if (b && owner) {
        if (pm.preserve) return; /* round14 READ map */
        owner->content_gen++; /* phase105 write map */
        if (pm.ring) {
            owner->ring_buf = g576.ring[pm.seg];
            owner->ring_offset = pm.offset;
            owner->ring_valid = true;
        } else if (pm.ovf) { /* round2 overflow slice */
            owner->ring_buf = pm.ovf;
            owner->ring_offset = pm.offset;
            owner->ring_valid = true;
        } else owner->ring_valid = false;
        g576.ring_gen++; /* phase410: unmap ring state set */
        if (owner->ring_valid) { /* phase118 coalesce epoch */
            owner->last_map_epoch = g576.encode_epoch;
            owner->last_map_commit = g576.commit_seq_next;
        }
        return;
    }
    Res *tex_owner; id<MTLTexture> t = map_tex_raw(res, &tex_owner); /*451*/
    size_t stage466 = tex_owner
        ? tex_owner->map_staging.size() : 0; /* phase466 */
    if (t && tex_owner && !pm.uploaded && stage466)
        impl_update(res, sub, tex_owner->map_staging.data(),
                    stage466, tex_owner->map_row_pitch);
}

void ac4_metal_unmap_data(Ac4MetalHandle ctx, Ac4MetalHandle res,
                          uint32_t sub, const void *data, size_t bytes,
                          uint32_t row_pitch) {
    auto &g576 = G; /* phase576: refs once */
    if (ac4_metal_unmaphot_local_nocopy(1)) g576.stats.unmaphot_local_nocopy++; else g576.stats.unmaphot_local_miss++;
    AC4_LOCK(); (void)ctx;
    auto &st495 = g576.stats; /* phase495 */
    /* Phase 58: guest wrote through its own VA; copy the bytes into
     * the Metal destination the pending map reserved. */
    if (ac4_metal_pendfindhot_local_nocopy(1)) st495.pendfindhot_local_nocopy++; else st495.pendfindhot_local_miss++; auto it = ac4_metal_pend_find_maybe(g576.pending_maps.empty() ? 1 : 0) ? g576.pending_maps.find(res) : g576.pending_maps.end(); /*708*/
    if (data && bytes && it != g576.pending_maps.end()) {
        Global::PendingMap pm = it->second;
        Res *owner; id<MTLBuffer> b = map_buf_raw(res, &owner); /*451*/
        if (b && owner && !pm.preserve) {
            owner->content_gen++; /* phase105 */
            size_t n = std::min(bytes, (size_t)pm.bytes);
            if (pm.ovf)
                memcpy((uint8_t *)pm.ovf.contents + pm.offset, data, n);
            else if (pm.ring && g576.ring[pm.seg])
                memcpy((uint8_t *)g576.ring[pm.seg].contents + pm.offset,
                       data, n);
            else
                memcpy(b.contents, data, std::min(n, (size_t)b.length));
        } else {
            Res *tex_owner;
            id<MTLTexture> t = map_tex_raw(res, &tex_owner); /*451*/
            /* phase466: staging size/pitch once
             * (was size 4x, pitch 3x, data 2x). */
            size_t stage466 = tex_owner
                ? tex_owner->map_staging.size() : 0;
            uint32_t pitch466 = tex_owner
                ? tex_owner->map_row_pitch : 0;
            if (t && tex_owner &&
                (!row_pitch || row_pitch == pitch466) &&
                bytes >= stage466 && stage466) {
                /* Round14 direct upload: pitch matches and the
                 * guest span covers the whole staging image,
                 * so staging copy + replaceRegion double-copy
                 * becomes one replaceRegion of identical bytes/
                 * pitch. Partial/strided maps keep staging. */
                impl_update(res, sub, data, bytes,
                            row_pitch ? row_pitch : pitch466);
                it->second.uploaded = true;
                st495.tex_map_direct++;
            } else if (t && tex_owner) {
                /* Phase 60: repack rows when the guest pitch
                 * differs from the staging pitch instead of
                 * memcpy + overwriting map_row_pitch (which
                 * reinterpreted strided rows as tight). */
                uint32_t dst_pitch = pitch466;
                uint8_t *dst466 = tex_owner->map_staging.data();
                if (row_pitch && dst_pitch && row_pitch != dst_pitch &&
                    stage466) {
                    size_t rows = stage466 / dst_pitch;
                    size_t row_bytes = std::min<size_t>(row_pitch, dst_pitch);
                    for (size_t r = 0; r < rows; r++) {
                        size_t src_off = r * (size_t)row_pitch;
                        if (src_off + row_bytes > bytes) break;
                        memcpy(dst466 + r * dst_pitch,
                               (const uint8_t *)data + src_off, row_bytes);
                    }
                } else {
                    size_t n = std::min(bytes, stage466);
                    if (n) memcpy(dst466, data, n);
                }
            }
        }
    }
    /* Phase 69 green verdict: first plane-sized unmaps log the
     * staging mean (640x360 chroma ~128 vs 0, 1280x720 Y). */
    if (data && bytes) {
        Res *o2; id<MTLTexture> t2 = map_tex_raw(res, &o2); /*451*/
        static unsigned plane_unmaps = 0;
        if (t2 && ((t2.width == 640 && t2.height == 360) ||
                   (t2.width == 1280 && t2.height == 720)) &&
            ++plane_unmaps <= 12) {
            const uint8_t *b = (const uint8_t *)data;
            size_t step = bytes / 4096 ? bytes / 4096 : 1;
            unsigned sum = 0, n = 0;
            for (size_t i = 0; i < bytes; i += step) { sum += b[i]; n++; }
            fprintf(stderr, "[ac4-metal] plane unmap %lux%lu fmt=%u "
                    "bytes=%zu pitch=%u mean=%u x%u\n",
                    (unsigned long)t2.width, (unsigned long)t2.height,
                    (uint32_t)t2.pixelFormat, bytes, row_pitch,
                    n ? sum / n : 0, plane_unmaps);
        }
    }
    /* unmap body inlined (mutex is recursive, plain call is safe) */
    ac4_metal_unmap(ctx, res, sub);
}
size_t ac4_metal_readback_data(Ac4MetalHandle res, uint32_t sub,
                               void *dst, size_t bytes,
                               uint32_t *row_pitch) {
    AC4_LOCK(); (void)sub;
    if (!dst || !bytes) return 0;
    Res *owner; id<MTLBuffer> b = map_buf_raw(res, &owner); /*451*/
    if (b) {
        NSUInteger b_len461 = b.length; /* phase461 */
        size_t n = std::min(bytes, (size_t)((owner &&
            owner->bdesc.byte_width) /*451 leaf guest*/
            ? std::min<NSUInteger>(
                  owner->bdesc.byte_width, b_len461)
            : b_len461));
        /* Round14: latest contents may live in a ring slice;
         * backing readback returned stale zeros for CBs. */
        void *ring_c461 = (owner && owner->ring_valid &&
            owner->ring_buf) ? owner->ring_buf.contents
                             : nullptr;
        if (ring_c461)
            memcpy(dst, (const uint8_t *)ring_c461 +
                   owner->ring_offset, n);
        else memcpy(dst, b.contents, n);
        if (row_pitch) *row_pitch = (uint32_t)n;
        return n;
    }
    id<MTLTexture> t = map_tex_raw(res, &owner); /*451*/
    uint32_t t_fmt461 = t ? (uint32_t)t.pixelFormat : 0;
    if (t && owner && owner->kind == RK_TEXTURE &&
        t.storageMode == MTLStorageModeShared && t.sampleCount == 1 &&
        !is_depth_fmt(t_fmt461) &&
        !is_astc_fmt(t_fmt461)) {
        uint32_t mip, slice; sub_mip_slice(owner, t, sub, &mip, &slice); /*451*/
        /* Phase134: readback was the last subresource path
         * without a range check (update/copyRegion/resolve
         * all guard): sub_mip_slice decodes against the
         * guest desc mip count, but the MTL texture may
         * hold fewer mips (mip-drop/maxmips/MSAA clamp)
         * and slice is unbounded, so getBytes encoded an
         * out-of-range mip/slice and threw. In-range exact
         * prior; out-of-range returns 0 like the caught
         * exception did, without the throw. */
        if (!ac4_metal_resolve_range_ok(mip,
                (uint32_t)t.mipmapLevelCount, slice,
                (uint32_t)tex_slice_count(t))) {
            logf_throttled("readback mip/slice oob skipped",
                           mip, slice);
            return 0; }
        NSUInteger w = std::max<NSUInteger>(1, t.width >> mip);
        NSUInteger h = std::max<NSUInteger>(1, t.height >> mip);
        NSUInteger pitch = w * bpp_for_mtl(t_fmt461);
        NSUInteger pitch_h466 = pitch * h; /* phase466 */
        if (pitch_h466 > bytes) return 0;
        @try {
            [t getBytes:dst bytesPerRow:pitch
             bytesPerImage:pitch_h466
                fromRegion:MTLRegionMake2D(0, 0, w, h)
               mipmapLevel:mip slice:slice];
        } @catch (NSException *e) {
            logf_throttled("readback texture exception", res);
            return 0;
        }
        if (row_pitch) *row_pitch = (uint32_t)pitch;
        return pitch_h466;
    }
    return 0;
}

/* First-launch bake: compile every known pipeline key into the binary
 * archive in batches of 32, progress after each batch, resumable via a
 * "<archive>.count" sidecar (keys assumed in stable order; count is
 * reset when it covers the whole list). rt_formats/ds_format in keys
 * are MTL pixel-format ids, matching the runtime key construction.
 * Blend is recovered when state_fnv matches a created blend state;
 * otherwise the default (no-blend) attachment is baked and runtime
 * creation simply misses the archive and compiles. */

int ac4_metal_prebuild_recipes(void) {
    auto &g570 = G; /* phase570: refs once */
    if (ac4_metal_prebuild2hot_local_nocopy(1)) g570.stats.prebuild2hot_local_nocopy++; else g570.stats.prebuild2hot_local_miss++;
    auto &st514 = g570.stats; /* phase514 */
    if (ac4_metal_prebuildhot_local_nocopy(g570.inited))
        st514.prebuildhot_local_nocopy++;
    else st514.prebuildhot_local_miss++;
    if (ac4_metal_recipebulkhot_local_nocopy(g570.inited)) st514.recipebulkhot_local_nocopy++; else st514.recipebulkhot_local_miss++; /*605*/
    if (ac4_metal_dedupehashhot_local_nocopy(g570.inited)) st514.dedupehashhot_local_nocopy++; else st514.dedupehashhot_local_miss++; /*608*/
    if (ac4_metal_recipeemplacehot_local_nocopy(g570.inited)) st514.recipeemplacehot_local_nocopy++; else st514.recipeemplacehot_local_miss++; /*612*/
    if (!g570.inited) return 0;
    uint64_t pre_t0 = mono_us_now(); /* round10 */
    std::string p;
    { std::lock_guard<std::recursive_mutex> _l(g_mu);
      recipes_load_hashes(); p = recipes_path(); }
    if (p.empty()) return 0;
    /* Phase88 (0.85 exact=1/1 seeded=0/0 seed_file=0): phase87
     * seeded only when NO exact recipe existed, so the first
     * recorded exact recipe blocked seeding forever. Now merge
     * seeded v2 entries from BOTH the bundled seed file
     * (cfg.recipes_seed_path, derived from host 108 + device
     * recorded 674 keys) and <archive>.keys (first 1024 =
     * earliest touched menu/intro/scene pipelines) into the
     * recipes file regardless of exact count, deduped by key
     * hash against existing seeded entries. Seeded entries are
     * archive-warmed ONLY (from_bake): recorded keys carry no
     * layout/blend, and a generic descriptor live-cached under
     * an exact key would serve wrong vertex layout/blend
     * (phase74). Exact v1 recording still appends beside them. */
    { std::lock_guard<std::recursive_mutex> _l(g_mu);
      std::vector<PipeRecipe> seed; seed.reserve(4096); /*476*/
      auto add_seed_key = [&](const Ac4PipelineKey &k) {
          if (!k.vs_fnv && !k.cs_fnv) return;
          uint64_t h = ac4_metal_pipeline_key_hash(&k);
          /* phase608: one hash (was count+insert); insert
           * under the same g_mu, set contents identical. */
          if (ac4_metal_seedhashemplacehot_local_nocopy(1)) st514.seedhashemplacehot_local_nocopy++; else st514.seedhashemplacehot_local_miss++; if (!(ac4_metal_seedhashemplacehot_maybe(1) ? g570.recipe_seed_hashes.emplace(h) : g570.recipe_seed_hashes.insert(h)).second) return; /*790*/
          if (ac4_metal_recipemvhot_local_nocopy(1)) st514.recipemvhot_local_nocopy++; else st514.recipemvhot_local_miss++;
          if (ac4_metal_seedrecipehot_local_nocopy(1)) st514.seedrecipehot_local_nocopy++; else st514.seedrecipehot_local_miss++; /*765*/
          if (ac4_metal_seedrecipehot_maybe(1)) { auto &r765 = seed.emplace_back(); r765.magic = 0xAC4E8601u; r765.version = 2; r765.key = k; r765.sample_count = 1; r765.mode = 1; }
          else { PipeRecipe r{}; r.magic = 0xAC4E8601u; r.version = 2; r.key = k; r.sample_count = 1; r.mode = 1; seed.push_back(std::move(r)); } /*765 in-place ~1KB record, was local+move*/
      };
      /* phase605: bulk-read seed/keys once (was per-record
       * fread); missing/empty/unreadable = no seed, exactly
       * as fopen failure gave. Record order/caps/filter
       * identical, partial tail record ignored as before. */
      if (!g570.recipes_seed_path.empty()) {
          std::string raw605 = read_file(g570.recipes_seed_path);
          size_t nrec605 = ac4_metal_record_count(
              raw605.size(), sizeof(PipeRecipe));
          for (size_t ri605 = 0; ri605 < nrec605 &&
               seed.size() < 4096; ri605++) {
              /* phase612: magic+key only (was full-record
               * memcpy); same fields, same verdict. */
              const char *rec612 = raw605.data() +
                  ri605 * sizeof(PipeRecipe);
              uint32_t magic612; Ac4PipelineKey key612;
              memcpy(&magic612, rec612, sizeof magic612);
              if (magic612 != 0xAC4E8601u) continue;
              memcpy(&key612, rec612 + offsetof(PipeRecipe, key),
                     sizeof key612);
              add_seed_key(key612);
          }
      }
      if (!g570.archive_path.empty()) {
          if (ac4_metal_seedkeyspathhot_local_nocopy(1)) st514.seedkeyspathhot_local_nocopy++; else st514.seedkeyspathhot_local_miss++; std::string kp773; kp773.reserve(g570.archive_path.size() + 5); if (ac4_metal_seedkeyspathhot_maybe(1)) { if (ac4_metal_seedkeysappendhot_local_nocopy(1)) st514.seedkeysappendhot_local_nocopy++; else st514.seedkeysappendhot_local_miss++; if (ac4_metal_seedkeysappendhot_maybe(1)) kp773.append(g570.archive_path.data(), g570.archive_path.size()); else kp773.append(g570.archive_path); kp773.append(".keys", 5); } std::string raw605 = read_file(kp773); /*810*/
          size_t nrec605 = ac4_metal_record_count(
              raw605.size(), sizeof(Ac4PipelineKey));
          size_t read_n = 0;
          for (size_t ri605 = 0; ri605 < nrec605 &&
               read_n < 4096; ri605++) {
              Ac4PipelineKey k;
              memcpy(&k, raw605.data() + ri605 * sizeof k,
                     sizeof k);
              read_n++; add_seed_key(k);
          }
      }
      if (!seed.empty()) {
          FILE *fp = fopen(p.c_str(), "ab");
          if (fp) {
              fwrite(seed.data(), sizeof(PipeRecipe),
                     seed.size(), fp);
              fclose(fp);
          }
      }
      ac4_bake_log("pipeline recipes seed merge added=%zu "
                   "seed_file_total=%zu exact_known=%zu",
                   seed.size(), g570.recipe_seed_hashes.size(),
                   g570.recipe_hashes.size());
    }
    FILE *fp = fopen(p.c_str(), "rb"); if (!fp) return 0;
    std::vector<PipeRecipe> exact, seeded;
    exact.reserve(4096); seeded.reserve(4096); /*476*/
    /* phase605: one bulk fread of the whole recipes file
     * (was per-record fread, ~1000B/record); same record
     * order/magic/version split, partial tail ignored. */
    std::unique_ptr<char[]> raw605; size_t raw605_n = 0;
    if (ac4_metal_rawrecipehot_local_nocopy(1)) st514.rawrecipehot_local_nocopy++; else st514.rawrecipehot_local_miss++; /*757*/
    if (fseek(fp, 0, SEEK_END) == 0) {
        long sz605 = ftell(fp);
        if (sz605 > 0 && fseek(fp, 0, SEEK_SET) == 0 &&
            ac4_metal_rawrecipehot_maybe(1)) {
            raw605.reset(new char[(size_t)sz605]);
            size_t got736 = fread(raw605.get(), 1, (size_t)sz605, fp);
            if (ac4_metal_recipereadhot_local_nocopy(1)) st514.recipereadhot_local_nocopy++; else st514.recipereadhot_local_miss++;
            raw605_n = got736; /*757 got-size, was resize trim*/
        }
    }
    fclose(fp);
    { size_t nrec605 = ac4_metal_record_count(raw605_n,
                                              sizeof(PipeRecipe));
      for (size_t ri605 = 0; ri605 < nrec605; ri605++) {
          /* phase612: emplace destination, memcpy straight
           * into it (was local memcpy + vector copy of the
           * 1000B record); magic/version read first so bad
           * records never enter either vector. */
          const char *rec612 = raw605.get() +
              ri605 * sizeof(PipeRecipe); /*757*/
          uint32_t magic612, version612;
          memcpy(&magic612, rec612, sizeof magic612);
          if (magic612 != 0xAC4E8601u) continue;
          memcpy(&version612, rec612 + sizeof magic612,
                 sizeof version612);
          if (ac4_metal_recipedstemplacehot_local_nocopy(1)) st514.recipedstemplacehot_local_nocopy++; else st514.recipedstemplacehot_local_miss++; PipeRecipe &dst612 = ac4_metal_recipedstemplacehot_maybe(1) ? (version612 == 2 ? seeded : exact).emplace_back() : ((version612 == 2 ? seeded : exact).push_back(PipeRecipe{}), (version612 == 2 ? seeded : exact).back()); /*838*/
          memcpy(&dst612, rec612, sizeof dst612);
      } }
    /* Round10 recipe compaction (safe form): dedupe by
     * (version,key-hash) keeping first occurrence -- walk order
     * per class is preserved exactly, so prebuild behaviour is
     * unchanged; only duplicate/invalid records (append-only
     * file, 1000B/record: seed1022+exact1266 ~= 2.3MB) are
     * dropped via tmp+rename. Tail exact recipes past the
     * walk cap1024 are KEPT (archive-warm candidates if the
     * cap is ever raised; dropping them would lose recorded
     * scene pipelines). Variable-length compaction (elems[31]
     * mostly empty) needs a v3 format: design only, open. */
    {
        std::unordered_set<uint64_t> seen;
        seen.reserve(exact.size() + seeded.size()); /*593*/
        if (ac4_metal_recipemvhot_local_nocopy(1)) st514.recipemvhot_local_nocopy++; else st514.recipemvhot_local_miss++;
        if (ac4_metal_recipededuphot_local_nocopy(1)) st514.recipededuphot_local_nocopy++; else st514.recipededuphot_local_miss++; /*763*/
        auto dedupe = [&](std::vector<PipeRecipe> &v, uint64_t tag) {
            size_t w763 = 0; /*760 in-place, was keep vector*/
            for (size_t i763 = 0; i763 < v.size(); i763++) {
                uint64_t h = ac4_metal_pipeline_key_hash(&v[i763].key) ^ tag;
                /* phase608: one hash (was count+insert). */
                if (ac4_metal_seenemplacehot_local_nocopy(1)) st514.seenemplacehot_local_nocopy++; else st514.seenemplacehot_local_miss++; if (!(ac4_metal_seenemplacehot_maybe(1) ? seen.emplace(h) : seen.insert(h)).second) { st514.recipes_dupes++; continue; } /*791*/
                if (ac4_metal_recipededuphot_maybe(w763 != i763 ? 1 : 0))
                    v[w763] = std::move(v[i763]);
                w763++;
            }
            if (w763 != v.size()) v.resize(w763);
        };
        size_t before = exact.size() + seeded.size();
        dedupe(exact, 0x1111111111111111ull);
        dedupe(seeded, 0x2222222222222222ull);
        size_t after476 = exact.size() + seeded.size(); /*476*/
        if (after476 < before) {
            if (ac4_metal_rectmppathhot_local_nocopy(1)) st514.rectmppathhot_local_nocopy++; else st514.rectmppathhot_local_miss++; /*770*/
            std::string tmp; tmp.reserve(p.size() + 4);
            if (ac4_metal_rectmppathhot_maybe(1)) { if (ac4_metal_rectmpappendhot_local_nocopy(1)) st514.rectmpappendhot_local_nocopy++; else st514.rectmpappendhot_local_miss++; if (ac4_metal_rectmpappendhot_maybe(1)) tmp.append(p.data(), p.size()); else tmp.append(p); tmp.append(".tmp", 4); } /*806*/
            FILE *out = fopen(tmp.c_str(), "wb");
            if (out) {
                if (!exact.empty()) fwrite(exact.data(), /*476*/
                    sizeof(PipeRecipe), exact.size(), out);
                if (!seeded.empty()) fwrite(seeded.data(),
                    sizeof(PipeRecipe), seeded.size(), out);
                if (fclose(out) == 0) rename(tmp.c_str(), p.c_str());
                else remove(tmp.c_str());
            }
            ac4_bake_log("pipeline recipes compacted %zu -> %zu "
                         "dupes=%llu", before, after476,
                         (unsigned long long)st514.recipes_dupes);
        }
        std::lock_guard<std::recursive_mutex> _l(g_mu);
        st514.recipes_exact_total = exact.size();
    }
    int built = 0, total = 0;
    for (auto &e : exact) {
        uint32_t vs476 = e.key.vs_fnv, ps476 = e.key.ps_fnv; /*476*/
        if (ac4_metal_prebuild_local_nocopy(vs476 != 0))
            st514.prebuild_local_nocopy++;
        else st514.prebuild_local_miss++;
        if (!vs476) continue;
        if (++total > 4096) break; /* 0.93 all exact */
        id<MTLFunction> vs = function_for_fnv(vs476, AC4_STAGE_VS);
        id<MTLFunction> ps = ps476
            ? function_for_fnv(ps476, AC4_STAGE_PS) : nil;
        if (!vs) continue;
        BlendParsed blend = blend_decode(e.blend_words);
        std::vector<Ac4InputElem> elems; if (ac4_metal_recipeelemshot_local_nocopy(1)) st514.recipeelemshot_local_nocopy++; else st514.recipeelemshot_local_miss++; if (ac4_metal_recipeelemshot_maybe(1)) { uint32_t ne751 = std::min(e.elem_count, 31u); { if (ac4_metal_recipeelemsresizehot_local_nocopy(1)) st514.recipeelemsresizehot_local_nocopy++; else st514.recipeelemsresizehot_local_miss++; if (ac4_metal_recipeelemsresizehot_maybe(elems.size() != ne751 ? 1 : 0)) elems.resize(ne751); /*897 same-size skip*/ } if (ne751) memcpy(elems.data(), e.elems, (size_t)ne751 * sizeof(Ac4InputElem)); } /*751 identical elems*/
        VtxLayout vl; vl.elems = elems.empty() ? nullptr : &elems;
        vl.elem_count = (uint32_t)elems.size();
        memcpy(vl.strides, e.strides, sizeof vl.strides);
        std::lock_guard<std::recursive_mutex> _l(g_mu);
        uint32_t sc476 = e.sample_count; /*476*/
        if (render_pipeline(e.key, vs, ps,
                            e.has_blend ? &blend : nullptr,
                            sc476 ? sc476 : 1,
                            vl.elems ? &vl : nullptr) != nil)
            built++;
    }
    /* Phase88: seeded warm runs even when exact recipes built
     * (0.85 exact=1 stopped it, seeded stayed 0). Bounded 1024,
     * archive-only for render (generic descriptor), CS exact by
     * fnv alone so a seeded CS pipeline is safe live-cached. */
    int seed_built = 0, seed_total = 0;
    {
        for (auto &e : seeded) {
            if (seed_total >= 4096) break; /* 0.93 all seeded */
            { std::lock_guard<std::recursive_mutex> _l(g_mu);
              if (ac4_metal_seedrecfindhot_local_nocopy(1)) st514.seedrecfindhot_local_nocopy++; else st514.seedrecfindhot_local_miss++; if (ac4_metal_recipe_hash_maybe(g570.recipe_hashes.empty() ? 1 : 0) && (ac4_metal_seedrecfindhot_maybe(1) ? g570.recipe_hashes.find(ac4_metal_pipeline_key_hash(&e.key)) != g570.recipe_hashes.end() : g570.recipe_hashes.count(ac4_metal_pipeline_key_hash(&e.key)) != 0)) /*828*/
                  continue; }
            seed_total++;
            uint32_t cs476 = e.key.cs_fnv, vs476 = e.key.vs_fnv,
                     ps476 = e.key.ps_fnv; /*476*/
            if (cs476 && !vs476) {
                id<MTLFunction> fn =
                    function_for_fnv(cs476, AC4_STAGE_CS);
                std::lock_guard<std::recursive_mutex> _l(g_mu);
                if (fn && compute_pipeline(cs476, fn, true))
                    seed_built++;
                continue;
            }
            if (!vs476) continue;
            id<MTLFunction> vs =
                function_for_fnv(vs476, AC4_STAGE_VS);
            id<MTLFunction> ps = ps476
                ? function_for_fnv(ps476, AC4_STAGE_PS) : nil;
            if (!vs) continue;
            std::lock_guard<std::recursive_mutex> _l(g_mu);
            if (render_pipeline(e.key, vs, ps, nullptr, 1, nullptr,
                                true, true) != nil) /* archive-only */
                seed_built++;
        }
    }
    { std::lock_guard<std::recursive_mutex> _l(g_mu);
      st514.prebuild_recipes_us = mono_us_now() - pre_t0;
      st514.recipes_prebuilt = (uint64_t)built;
      st514.recipes_seeded = (uint64_t)seed_built;
      st514.recipes_seed_total = (uint64_t)seeded.size();
      /* launch prebuild is not gameplay compile: sync_pipe in
       * the verdict must stay a cutscene-compile counter. */
      st514.sync_pipe_compiles = 0;
      archive_serialize(); }
    fprintf(stderr, "[ac4-metal] pipeline recipes prebuilt %d/%d "
            "seeded %d/%d\n", built, total, seed_built, seed_total);
    ac4_bake_log("pipeline recipes exact=%d/%d seeded=%d/%d "
                 "seed_file=%zu exact_total=%llu archive_bytes=%llu "
                 "prebuild_ms=%llu", built, total, seed_built,
                 seed_total, seeded.size(),
                 (unsigned long long)st514.recipes_exact_total,
                 (unsigned long long)st514.archive_bytes,
                 (unsigned long long)(st514.prebuild_recipes_us / 1000));
    return built + seed_built;
}
int ac4_metal_bake_pipelines(const Ac4PipelineKey *keys, uint32_t n,
                             void (*progress)(float, void *), void *ctx) {
    auto &g570 = G; /* phase570: refs once */
    if (ac4_metal_prebuild2hot_local_nocopy(keys != nullptr)) g570.stats.prebuild2hot_local_nocopy++; else g570.stats.prebuild2hot_local_miss++;
    auto &st524 = g570.stats; /* phase524 */
    /* Phase82: no outer AC4_LOCK (see function_for_fnv); shader
     * compile runs unlocked, pipeline/archive work locks briefly,
     * progress + perfTick stay live. */
    if (!g570.inited || !keys) return -1;
    if (ac4_metal_sidecarpathhot_local_nocopy(1)) st524.sidecarpathhot_local_nocopy++; else st524.sidecarpathhot_local_miss++; /*771*/
    std::string sidecar; sidecar.reserve(g570.archive_path.size() + 6);
    if (ac4_metal_sidecarpathhot_maybe(1)) { if (ac4_metal_sidecarappendhot_local_nocopy(1)) st524.sidecarappendhot_local_nocopy++; else st524.sidecarappendhot_local_miss++; if (ac4_metal_sidecarappendhot_maybe(1)) sidecar.append(g570.archive_path.data(), g570.archive_path.size()); else sidecar.append(g570.archive_path); sidecar.append(".count", 6); } /*807*/
    /* Phase79: always walk ALL keys from 0 (archive hits are
     * cheap); resume-from-count hid skipped pipelines behind a
     * done marker. */
    uint32_t start = 0; (void)sidecar;
    uint32_t done = start;
    ac4_bake_log("bake begin ALL n=%u start=%u msl_dir=%s archive=%s",n,start,g570.msl_dir.c_str(),g570.archive_path.c_str());
    uint32_t skipped = 0;
    bool arch477 = !g570.archive_path.empty(); /*477*/
    for (uint32_t i = start; i < n; i++) {
        const Ac4PipelineKey &k = keys[i];
        uint32_t vs477=k.vs_fnv, ps477=k.ps_fnv, cs477=k.cs_fnv,
                 state477=k.state_fnv; /*477*/
        if (ac4_metal_bakeall_local_nocopy((vs477||cs477)!=0))
            st524.bakeall_local_nocopy++;
        else st524.bakeall_local_miss++;
        ac4_bake_log("bake pipeline %u/%u vs=%08x ps=%08x cs=%08x state=%08x rt=%u,%u,%u,%u ds=%u ds_norm=%u",
            i+1,n,vs477,ps477,cs477,state477,
            k.rt_formats[0],k.rt_formats[1],k.rt_formats[2],k.rt_formats[3],
            k.ds_format,normalize_ds_fmt(k.ds_format));
        bool ok = false;
        @try {
            if (cs477 && !vs477) {
                ac4_bake_log("bake %u step=cs-load",i+1);
                id<MTLFunction> fn = function_for_fnv(cs477, AC4_STAGE_CS);
                ac4_bake_log("bake %u step=cs-create fn=%p",i+1,(__bridge void*)fn);
                std::lock_guard<std::recursive_mutex> _l(g_mu);
                ok = fn && compute_pipeline(cs477, fn, true) != nil;
            } else if (vs477) {
                ac4_bake_log("bake %u step=vs-load",i+1);
                id<MTLFunction> vs = function_for_fnv(vs477, AC4_STAGE_VS);
                ac4_bake_log("bake %u step=ps-load vs=%p",i+1,(__bridge void*)vs);
                id<MTLFunction> ps = ps477 ? function_for_fnv(ps477, AC4_STAGE_PS) : nil;
                ac4_bake_log("bake %u step=render-create vs=%p ps=%p",i+1,(__bridge void*)vs,(__bridge void*)ps);
                std::lock_guard<std::recursive_mutex> _l(g_mu);
                if (ac4_metal_blendfindhot_local_nocopy(1)) g570.stats.blendfindhot_local_nocopy++; else g570.stats.blendfindhot_local_miss++; auto bit = ac4_metal_blend_find_maybe(g570.blend_by_state_fnv.empty() ? 1 : 0) ? g570.blend_by_state_fnv.find(state477) : g570.blend_by_state_fnv.end(); /*712*/
                ok = vs && render_pipeline(k, vs, ps,
                                bit == g570.blend_by_state_fnv.end() ? nullptr : &bit->second,
                                1, nullptr, true, true) != nil; /* phase83 bake: archive-only */
            }
        } @catch (NSException *e) {
            ac4_bake_log("bake pipeline %u/%u EXCEPTION skipped %s %s",i+1,n,
                e.name.UTF8String,e.reason.UTF8String);
            ok = false;
        }
        if (!ok) { skipped++; ac4_bake_log("bake pipeline %u/%u SKIPPED (bake continues)",i+1,n); }
        done = i + 1;
        ac4_bake_log("bake pipeline %u/%u done ok=%d skipped_total=%u",done,n,ok?1:0,skipped);
        if (ac4_metal_progmodhot_local_nocopy(1)) st524.progmodhot_local_nocopy++; else st524.progmodhot_local_miss++; /*684*/
        if (ac4_metal_counter_due_pow2(done, 31u) || done == n) { /*684 was done%32*/
            ac4_bake_log("bake archive serialize at %u",done);
            @try { std::lock_guard<std::recursive_mutex> _l(g_mu);
                   archive_serialize(); }
            @catch (NSException *e) { ac4_bake_log("bake archive serialize EXCEPTION %s %s",e.name.UTF8String,e.reason.UTF8String); }
            ac4_bake_log("bake archive serialized at %u",done);
            if (arch477) { /*477*/
                char b600[32]; /*634 manual %u\n, same bytes*/
                ac4_metal_format_u32_nl(b600, done);
                if (ac4_metal_sidecarhot_local_nocopy(1)) st524.sidecarhot_local_nocopy++; else st524.sidecarhot_local_miss++;
                ac4_metal_write_small_file(sidecar.c_str(), b600);
            }
            if (progress) progress(n ? (float)done / (float)n : 1.0f, ctx);
        }
    }
    if (progress && n == 0) progress(1.0f, ctx);
    ac4_bake_log("bake ALL done ok=%u skipped=%u/%u", n - skipped,
                 skipped, n);
    /* Return ok count: caller writes bake-done marker only when
     * every pipeline really built; any skip re-bakes next launch
     * instead of claiming building done (Hamza 0.77). */
    return (int)(n - skipped);
}
void ac4_metal_note_shaders_built(uint32_t n) { /* phase114 */
    auto &g570 = G; /* 1.23 CI fix */
    auto &st524 = g570.stats; /* phase524 */
    std::lock_guard<std::recursive_mutex> _l(g_mu);
    if (n > st524.shaders_built) st524.shaders_built = n;
}
int ac4_metal_build_all_shaders(void (*progress)(float, void *), void *ctx) {
    auto &g570 = G; /* phase570: refs once */
    if (ac4_metal_prebuild2hot_local_nocopy(progress != nullptr)) g570.stats.prebuild2hot_local_nocopy++; else g570.stats.prebuild2hot_local_miss++;
    auto &st524 = g570.stats; /* phase524 */
    if (ac4_metal_buildallhot_local_nocopy(progress != nullptr))
        st524.buildallhot_local_nocopy++;
    else st524.buildallhot_local_miss++;
    /* Phase82 (Hamza 0.79 stuck 0%, pipelines=13, ram=40MB,
     * presents=0): parallel batches + resumable progress, no
     * outer AC4_LOCK. Batches of 512 compile on 4 workers
     * (dispatch_apply chunks); after each batch the archive is
     * serialized and <archive>.shader-build-progress is persisted
     * (identity = FNV of sorted names+sizes), so a kill/relaunch
     * resumes at the next batch instead of restarting 14194.
     * Progress fires every 16 completions from workers; the UI
     * block dispatch_asyncs to main, which is no longer blocked
     * in perfTick on g_mu. */
    if (!g570.inited || g570.msl_dir.empty()) return -1;
    uint64_t build_t0 = mono_us_now(); /* round10 */
    if (ac4_metal_dirpathstrhot_local_nocopy(1)) st524.dirpathstrhot_local_nocopy++; else st524.dirpathstrhot_local_miss++; NSString *dir = ac4_metal_dirpathstrhot_maybe(1) ? [[NSString alloc] initWithBytes:g570.msl_dir.data() length:g570.msl_dir.size() encoding:NSUTF8StringEncoding] : [NSString stringWithUTF8String:g570.msl_dir.c_str()]; /*831 known length, identical dir*/
    NSArray<NSString *> *files = [[NSFileManager defaultManager]
        contentsOfDirectoryAtPath:dir error:nil];
    NSMutableArray<NSString *> *msl =
        [NSMutableArray arrayWithCapacity:files.count]; /*597*/
    for (NSString *f in files) { /*619 suffix via cstr, same .msl verdict*/
        const char *fb619 = f.UTF8String;
        if (ac4_metal_msllenhot_local_nocopy(1)) st524.msllenhot_local_nocopy++; else st524.msllenhot_local_miss++; size_t fl619 = fb619 ? (ac4_metal_msllenhot_maybe(1) ? [f lengthOfBytesUsingEncoding:NSUTF8StringEncoding] : strlen(fb619)) : 0; /*834 identical byte length*/
        if (fl619 >= 4 && !memcmp(fb619 + fl619 - 4, ".msl", 4))
            [msl addObject:f]; }
    if (ac4_metal_mslsorthot_local_nocopy(1)) st524.mslsorthot_local_nocopy++; else st524.mslsorthot_local_miss++; if (ac4_metal_mslsorthot_maybe(msl.count > 1 ? 1 : 0)) [msl sortUsingSelector:@selector(compare:)]; /*833 trivial sort identity*/
    uint32_t n = (uint32_t)msl.count;
    uint32_t nvs = 0, nps = 0, ncs = 0;
    uint64_t ident = 1469598103934665603ull;
    if (ac4_metal_buildidenthot_local_nocopy(n > 0)) st524.buildidenthot_local_nocopy++; else st524.buildidenthot_local_miss++;
    if (ac4_metal_progwritehot_local_nocopy(n > 0)) st524.progwritehot_local_nocopy++; else st524.progwritehot_local_miss++; /*600*/
    if (ac4_metal_buildpathhot_local_nocopy(n > 0)) st524.buildpathhot_local_nocopy++; else st524.buildpathhot_local_miss++; /*601*/
    if (ac4_metal_shnamehot_local_nocopy(n > 0)) st524.shnamehot_local_nocopy++; else st524.shnamehot_local_miss++; /*602*/
    if (ac4_metal_buildnamehot_local_nocopy(n > 0)) st524.buildnamehot_local_nocopy++; else st524.buildnamehot_local_miss++; /*610*/
    if (ac4_metal_buildsuffixhot_local_nocopy(n > 0)) st524.buildsuffixhot_local_nocopy++; else st524.buildsuffixhot_local_miss++; /*619*/
    if (ac4_metal_identstagehot_local_nocopy(n > 0)) st524.identstagehot_local_nocopy++; else st524.identstagehot_local_miss++; /*625*/
    if (ac4_metal_progreadhot_local_nocopy(n > 0)) st524.progreadhot_local_nocopy++; else st524.progreadhot_local_miss++; /*621*/
    if (ac4_metal_identfnvhot_local_nocopy(n > 0)) st524.identfnvhot_local_nocopy++; else st524.identfnvhot_local_miss++; /*622*/
    if (ac4_metal_manpathhot_local_nocopy(n > 0)) st524.manpathhot_local_nocopy++; else st524.manpathhot_local_miss++; /*633*/
    if (ac4_metal_identlenhot_local_nocopy(n > 0)) st524.identlenhot_local_nocopy++; else st524.identlenhot_local_miss++; /*647*/
    std::string p601; p601.reserve(g570.msl_dir.size() + 32); /*601 reused ident path*/
    for (NSString *f in msl) {
        const char *b = f.UTF8String; /*477 suffix via cstr*/
        size_t bl477 = 0; /*647 one pass: fold+length*/
        ident = ac4_metal_ident_fold_name(ident, b, &bl477);
        /* phase610: direct suffix chars (was up to 3 strcmp
         * per name); same bl>=7 guard, identical counts. */
        if (bl477 >= 7 && b[bl477-7]=='_' && b[bl477-5]=='s') {
            /*625 one guard, was 3x rechecked per name (14194);
             * same vs/ps/cs verdicts, .msl guaranteed by 619*/
            char sc625 = b[bl477-6];
            if (sc625=='v') nvs++;
            else if (sc625=='p') nps++;
            else if (sc625=='c') ncs++; }
        /* phase597: stat() for size only; attributesOfItemAtPath
         * built an NSDictionary + path NSString per file
         * (14194) just to read fileSize. Same sz for the
         * regular MSL files in the bundle (0 on failure, as
         * nil attributes gave); ident is resume identity, so
         * any exotic mismatch only forces a rebuild. */
        unsigned long long sz = 0;
        { if (ac4_metal_identpathappendhot_local_nocopy(1)) st524.identpathappendhot_local_nocopy++; else st524.identpathappendhot_local_miss++; if (ac4_metal_identpclearhot_maybe(p601.empty() ? 1 : 0)) p601.clear(); if (ac4_metal_identpathappendhot_maybe(1)) { p601.append(g570.msl_dir.data(), g570.msl_dir.size()); p601.append("/", 1); } else { p601 += g570.msl_dir; p601.push_back('/'); } /*782 723 685*/
          p601.append(b, bl477); /*601 same path bytes, no per-file alloc*/
          struct stat sb597;
          if (::stat(p601.c_str(), &sb597) == 0)
              sz = (unsigned long long)sb597.st_size; }
        ident ^= sz + 0x9e3779b97f4a7c15ull; ident *= 1099511628211ull;
    }
    /* Round10: names+sizes identity misses same-size MSL content
     * changes (resume would skip rebuilt shaders). Fold the
     * bundled content manifest (shader_manifest.txt, sha256 of
     * the set, written by translate_all_msl.py) into ident when
     * present; absent = exact prior identity. */
    { if (ac4_metal_identpclearhot_local_nocopy(1)) st524.identpclearhot_local_nocopy++; else st524.identpclearhot_local_miss++; if (ac4_metal_identpclearhot_maybe(p601.empty() ? 1 : 0)) p601.clear(); if (ac4_metal_manpathappendhot_local_nocopy(1)) st524.manpathappendhot_local_nocopy++; else st524.manpathappendhot_local_miss++; if (ac4_metal_manpathappendhot_maybe(1)) p601.append(g570.msl_dir.data(), g570.msl_dir.size()); else p601 += g570.msl_dir; /*799 723*/
        if (ac4_metal_identpathhot_local_nocopy(1)) st524.identpathhot_local_nocopy++; else st524.identpathhot_local_miss++; /*685*/
        p601.append("/shader_manifest.txt",
            ac4_metal_manifest_suffix_len()); /*685 known length, was strlen append*/
        std::string man = read_file(p601);
      { const uint8_t *mp622 = (const uint8_t *)man.data(),
            *me622 = mp622 + man.size(); /*622*/
        while (mp622 < me622) { ident ^= *mp622++;
            ident *= 1099511628211ull; } }
      if (!man.empty())
          ac4_bake_log("shader build manifest %s", man.c_str()); }
    std::string prog_path, prog_tmp611; if (ac4_metal_progpathhot_local_nocopy(1)) st524.progpathhot_local_nocopy++; else st524.progpathhot_local_miss++; if (ac4_metal_progpathhot_maybe(1)) { prog_path.reserve(g570.archive_path.size() + 22); if (ac4_metal_progappendhot_local_nocopy(1)) st524.progappendhot_local_nocopy++; else st524.progappendhot_local_miss++; if (ac4_metal_progappendhot_maybe(1)) { prog_path.append(g570.archive_path.data(), g570.archive_path.size()); } else prog_path.append(g570.archive_path); prog_path.append(".shader-build-progress", 22); prog_tmp611.reserve(prog_path.size() + 4); if (ac4_metal_progappendhot_maybe(1)) prog_tmp611.append(prog_path.data(), prog_path.size()); else prog_tmp611.append(prog_path); prog_tmp611.append(".tmp", 4); } /*811 760 reserve+explicit-len append, identical bytes; 611 once*/
    uint32_t start = 0, ok0 = 0, fail0 = 0, cs_ok0 = 0, cs_fail0 = 0;
    if (!g570.archive_path.empty()) {
        std::string line = read_file(prog_path); /*621 was ifstream+getline*/
        { if (ac4_metal_proglinehot_local_nocopy(1)) st524.proglinehot_local_nocopy++; else st524.proglinehot_local_miss++; const char *nlp803 = ac4_metal_proglinehot_maybe(1) ? (const char *)memchr(line.data(), '\n', line.size()) : nullptr; size_t nl621 = nlp803 ? (size_t)(nlp803 - line.data()) : line.find('\n'); /*803*/
          if (nl621 != std::string::npos) line.resize(nl621); }
        unsigned long long idr = 0; uint32_t nr = 0;
        /* Round26: resume proof is the archive, not the
         * progress file alone. A deleted/corrupt-removed
         * archive with done=n progress (fail>0 keeps it)
         * returned ok instantly and never rebuilt the CS
         * pipelines into the fresh archive. */
        unsigned long long arch_sz = 0; /*598 stat, was attrs*/
        { struct stat sb598; if (::stat(g570.archive_path.c_str(),
              &sb598) == 0) arch_sz =
              (unsigned long long)sb598.st_size; }
        int n642 = arch_sz > 0 ?
            ac4_metal_parse_shader_progress(line.c_str(),
                &idr, &nr, &start, &ok0, &fail0, &cs_ok0,
                &cs_fail0) : 0; /*642 was sscanf*/
        if (ac4_metal_shprogparsehot_local_nocopy(arch_sz > 0)) g570.stats.shprogparsehot_local_nocopy++; else g570.stats.shprogparsehot_local_miss++;
        if (arch_sz > 0 && n642 == 7 &&
            idr == ident && nr == n && start <= n) {
            ac4_bake_log("shader build resume done=%u/%u ok=%u fail=%u",
                         start, n, ok0, fail0);
        } else { start = ok0 = fail0 = cs_ok0 = cs_fail0 = 0; }
    }
    std::atomic<uint32_t> ok{ok0}, fail{fail0}, cs_ok{cs_ok0},
        cs_fail{cs_fail0}, completed{start};
    ac4_bake_log("shader build begin ALL n=%u start=%u workers=4 batch=512 dir=%s",
                 n, start, g570.msl_dir.c_str());
    if (progress) progress(n ? (float)start / (float)n : 1.0f, ctx);
    const uint32_t BATCH = 512, WORKERS = 4;
    for (uint32_t base = start; base < n; base += BATCH) {
        uint32_t end = std::min(n, base + BATCH);
        /* Blocks capture locals by const copy; atomics go by ptr. */
        std::atomic<uint32_t> *okp=&ok,*failp=&fail,*cs_okp=&cs_ok,
            *cs_failp=&cs_fail,*completedp=&completed;
        dispatch_apply(WORKERS,
            dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0),
            ^(size_t w) {
            for (uint32_t i = base + (uint32_t)w; i < end; i += WORKERS) {
                @autoreleasepool {
                    NSString *f = msl[i]; /* <fnv8>_<stage>.msl */
                    const char *f610 = f.UTF8String; /*610 cached*/
                    unsigned fnv = 0; int st = -1;
                    bool real = false;
                    /* phase602: canonical-name fast parse; any
                     * non-canonical name falls back to the exact
                     * prior sscanf+strcmp verdict. */
                    if (ac4_metal_stagenamehot_local_nocopy(1)) g570.stats.stagenamehot_local_nocopy++; else g570.stats.stagenamehot_local_miss++; /*646*/
                    bool parsed602 = ac4_metal_parse_msl_name_fast(
                        f610, &fnv, &st) != 0;
                    if (!parsed602) { char stage[8] = {0};
                        if (sscanf(f610, "%8x_%7[^.]",
                                   &fnv, stage) == 2) {
                            st = ac4_metal_stage_from_2name(stage); /*646 was 3 strcmp*/
                            parsed602 = true; } }
                    if (parsed602) {
                        /* Phase 63: placeholder fallback = FAILED. */
                        id<MTLFunction> fn = st >= 0 ?
                            function_for_fnv(fnv, st) : nil;
                        bool ph = true;
                        { std::lock_guard<std::recursive_mutex> _l(g_mu);
                          if (ac4_metal_placefindhot_local_nocopy(1)) g570.stats.placefindhot_local_nocopy++; else g570.stats.placefindhot_local_miss++; auto pit = ac4_metal_place_find_maybe(g570.fn_is_placeholder.empty() ? 1 : 0) ? g570.fn_is_placeholder.find(fnv) : g570.fn_is_placeholder.end(); /*713*/
                          ph = pit == g570.fn_is_placeholder.end() ||
                               pit->second; }
                        real = fn && !ph;
                        /* Phase81: every CS pipeline into archive. */
                        if (real && st == AC4_STAGE_CS) {
                            std::lock_guard<std::recursive_mutex> _l(g_mu);
                            if (compute_pipeline(fnv, fn, true)) (*cs_okp)++;
                            else { (*cs_failp)++; real = false; }
                        }
                    }
                    if (real) (*okp)++;
                    else {
                        uint32_t fc = ++(*failp);
                        if (fc <= 40)
                            ac4_bake_log("shader build FAIL %s",
                                         f610);
                    }
                }
                uint32_t c = ++(*completedp);
                if (progress && (ac4_metal_counter_due_pow2(c, 15u) || c == n)) /*684 was c%16*/
                    progress((float)c / (float)n, ctx);
            }
        });
        { std::lock_guard<std::recursive_mutex> _l(g_mu);
          archive_serialize(); }
        uint32_t ok477=ok.load(), fail477=fail.load(),
                 csok477=cs_ok.load(), csfail477=cs_fail.load(); /*477*/
        ac4_bake_log("shader build batch done=%u/%u ok=%u fail=%u cs_ok=%u cs_fail=%u",
                     end, n, ok477, fail477, csok477, csfail477);
        if (!g570.archive_path.empty() && end < n) {
            const std::string &tmp = prog_tmp611; /*611*/
            { char b600[192]; /*635 manual v82 line, same bytes*/
              ac4_metal_format_shader_progress(b600, ident, n,
                  end, ok477, fail477, csok477, csfail477);
              if (ac4_metal_shprogfmthot_local_nocopy(1)) st524.shprogfmthot_local_nocopy++; else st524.shprogfmthot_local_miss++;
              ac4_metal_write_small_file(tmp.c_str(), b600); }
            rename(tmp.c_str(), prog_path.c_str());
        }
        if (progress) progress((float)end / (float)n, ctx);
    }
    /* Round7: progress was deleted even when fail>0, and the
     * shaders-done marker is only written on ok==n, so fail19
     * meant a full 14194 recompile every launch. Keep the
     * completed progress (done=n, ok/fail recorded): resume
     * returns the same ok/fail instantly, marker still not
     * written, failed shaders compile on demand at create.
     * Identity (names+sizes) change resets it as before. */
    uint32_t okf477=ok.load(), failf477=fail.load(),
             csokf477=cs_ok.load(), csfailf477=cs_fail.load(); /*477*/
    if (!g570.archive_path.empty() && failf477 == 0)
        remove(prog_path.c_str());
    else if (!g570.archive_path.empty()) {
        const std::string &tmp = prog_tmp611; /*611*/
        { char b600[192]; /*635 manual v82 line, same bytes*/
          ac4_metal_format_shader_progress(b600, ident, n, n,
              okf477, failf477, csokf477, csfailf477);
          if (ac4_metal_shprogfmthot_local_nocopy(1)) st524.shprogfmthot_local_nocopy++; else st524.shprogfmthot_local_miss++;
          ac4_metal_write_small_file(tmp.c_str(), b600); }
        rename(tmp.c_str(), prog_path.c_str());
    }
    { std::lock_guard<std::recursive_mutex> _l(g_mu);
      archive_serialize();
      st524.shaders_built = okf477;
      st524.cs_pipelines_built = csokf477; }
    { std::lock_guard<std::recursive_mutex> _l(g_mu);
      st524.build_shaders_us = mono_us_now() - build_t0; }
    ac4_bake_log("shader build done ALL ok=%u fail=%u/%u vs=%u ps=%u cs=%u cs_pipe_ok=%u cs_pipe_fail=%u resumed_from=%u build_ms=%llu archive_bytes=%llu serialize_skipped=%llu",
                 okf477, failf477, n, nvs, nps, ncs,
                 csokf477, csfailf477, start,
                 (unsigned long long)(st524.build_shaders_us / 1000),
                 (unsigned long long)st524.archive_bytes,
                 (unsigned long long)st524.archive_serialize_skipped);
    if (progress) progress(1.0f, ctx);
    return (int)okf477; /*477*/
}
void ac4_metal_trim_after_bake(void) {
    auto &g579 = G; /* phase579: refs once */
    auto &st524 = g579.stats; /* phase524 */
    AC4_LOCK();
    if (ac4_metal_tailbindhot_local_nocopy(1)) g579.stats.tailbindhot_local_nocopy++; else g579.stats.tailbindhot_local_miss++;
    size_t fn_before = g579.fn_by_fnv.size(), pipe_before = g579.pipelines.size();
    evict_pipelines();
    /* 0.93 prebuild: keep compiled functions resident (was
     * cleared, so the first unseen pipeline re-parsed MSL).
     * Memory-pressure handler still clears under pressure. */
    size_t fn478 = g579.fn_by_fnv.size(), pipe478 = g579.pipelines.size(); /*478*/
    uint32_t cap478 = g579.cfg.max_live_pipelines;
    st524.fn_kept_after_bake = fn478;
    st524.pipe_cap = cap478;
    ac4_bake_log("trim after bake fn %zu->%zu kept pipelines %zu->%zu cap=%u",
                 fn_before, fn478, pipe_before, pipe478, cap478);
}

/* Phase116 REAL whole-game first-launch build (Hamza
 * 2026-12-26: "That is not the whole game" — phase115 only
 * paged/validated bytes in 4.3s at ram57MB, fake-fast).
 * Now every one of the 10279 ASTC textures (whole story +
 * side missions census) is really built before guest/menu:
 * MTLTexture created, every mip/slice uploaded via
 * replaceRegion from the sidecar blob, full-byte checksum,
 * index line written (fnv/dims/fmt/bytes/checksum), and the
 * texture kept in the resident LRU cache (texture-budget
 * cap) for adoption by guest creates; evicted tail entries
 * were still really created+uploaded. Shaders (14194) and
 * pipelines (recorded+seeded recipes) are built by the
 * stages before this; state grid + pass template after.
 * Progress is honest per-item count, resumable index beside
 * the archive, marker written by shell only on return 1
 * (every texture built, bad=0). Mip-drop mirrors the
 * runtime Low rule so adopted geometry matches guest
 * creates exactly. */
/* Phase118: resident_only=1 is the per-launch resident
 * reload (separate from validation marker): first sidecar
 * entries until the texture-budget cap, no index/progress
 * rewrite, no state grid. resident_only=0 is the exact
 * phase116/117 validation build. */
int ac4_metal_build_whole_game_impl(void (*progress)(float, void *),
                               void *ctx, int resident_only) {
    auto &g564 = G; /* phase564: refs once */
    if (ac4_metal_wholegamehot_local_nocopy(progress != nullptr)) g564.stats.wholegamehot_local_nocopy++; else g564.stats.wholegamehot_local_miss++;
    if (ac4_metal_wgindexhot_local_nocopy(progress != nullptr)) g564.stats.wgindexhot_local_nocopy++; else g564.stats.wgindexhot_local_miss++; /*603*/
    if (ac4_metal_wgfilehot_local_nocopy(progress != nullptr)) g564.stats.wgfilehot_local_nocopy++; else g564.stats.wgfilehot_local_miss++; /*620*/
    if (ac4_metal_progreadhot_local_nocopy(progress != nullptr)) g564.stats.progreadhot_local_nocopy++; else g564.stats.progreadhot_local_miss++; /*621*/
    if (ac4_metal_wgstatehot_local_nocopy(progress != nullptr)) g564.stats.wgstatehot_local_nocopy++; else g564.stats.wgstatehot_local_miss++; /*623*/
    if (ac4_metal_progtmphot_local_nocopy(progress != nullptr)) g564.stats.progtmphot_local_nocopy++; else g564.stats.progtmphot_local_miss++; /*611*/
    auto &st524 = g564.stats; /* phase524 */
    if (!g564.inited || !g564.device) return 0;
    uint64_t t0 = mono_us_now();
    std::string prog_path, index_path;
    uint32_t start = 0, total = 0;
    if (!resident_only && !g564.archive_path.empty()) {
        if (ac4_metal_wgpathshot_local_nocopy(1)) st524.wgpathshot_local_nocopy++; else st524.wgpathshot_local_miss++; if (ac4_metal_wgpathshot_maybe(1)) { if (ac4_metal_wgpathsappendhot_local_nocopy(1)) st524.wgpathsappendhot_local_nocopy++; else st524.wgpathsappendhot_local_miss++; prog_path.reserve(g564.archive_path.size() + 22); if (ac4_metal_wgpathsappendhot_maybe(1)) prog_path.append(g564.archive_path.data(), g564.archive_path.size()); else prog_path.append(g564.archive_path); prog_path.append(".wholegame116-progress", 22); index_path.reserve(g564.archive_path.size() + 19); if (ac4_metal_wgpathsappendhot_maybe(1)) index_path.append(g564.archive_path.data(), g564.archive_path.size()); else index_path.append(g564.archive_path); index_path.append(".wholegame116-index", 19); } /*812*/
        std::string line = read_file(prog_path); /*621*/
        { if (ac4_metal_proglinehot_local_nocopy(1)) st524.proglinehot_local_nocopy++; else st524.proglinehot_local_miss++; const char *nlp803 = ac4_metal_proglinehot_maybe(1) ? (const char *)memchr(line.data(), '\n', line.size()) : nullptr; size_t nl621 = nlp803 ? (size_t)(nlp803 - line.data()) : line.find('\n'); /*803*/
          if (nl621 != std::string::npos) line.resize(nl621); }
        unsigned d = 0, t = 0;
        int n641 = ac4_metal_parse_wg_progress(
            line.c_str(), &d, &t); /*641 was sscanf*/
        if (ac4_metal_wgprogparsehot_local_nocopy(1)) st524.wgprogparsehot_local_nocopy++; else st524.wgprogparsehot_local_miss++;
        if (n641 == 2 && t && d <= t) {
            start = d; total = t;
            ac4_bake_log("wholegame116 resume tex %u/%u", d, t);
        }
    }
    /* Phase117 fix: stats() only copies g_stats, it does NOT
     * init. Phase116 read stats before any sidecar init, so
     * entries=0 and the real build returned UNAVAILABLE on
     * device 1.15 (bake log exact) despite the 3GB sidecar
     * being present. Init first (phase115 prewarm did). */
    ac4_astc_sidecar_init_from_env();
    { Ac4AstcSidecarStats st{}; ac4_astc_sidecar_stats(&st);
      if (st.entries) total = st.entries; }
    if (!total) {
        ac4_bake_log("wholegame116 textures UNAVAILABLE (no sidecar manifest)");
        return 0;
    }
    if (ac4_metal_wgtmppathhot_local_nocopy(1)) st524.wgtmppathhot_local_nocopy++; else st524.wgtmppathhot_local_miss++; std::string prog_tmp611wg; prog_tmp611wg.reserve(prog_path.size() + 4); if (ac4_metal_wgtmppathhot_maybe(1)) { if (ac4_metal_wgtmpappendhot_local_nocopy(1)) st524.wgtmpappendhot_local_nocopy++; else st524.wgtmpappendhot_local_miss++; if (ac4_metal_wgtmpappendhot_maybe(1)) prog_tmp611wg.append(prog_path.data(), prog_path.size()); else prog_tmp611wg.append(prog_path); prog_tmp611wg.append(".tmp", 4); } /*813 611 once*/
    uint64_t cap = g564.cfg.texture_budget_mb
        ? (uint64_t)g564.cfg.texture_budget_mb << 20 : (640ull << 20);
    uint32_t built = 0, bad = 0, evicted0 = (uint32_t)g564.wg_evicted;
    uint64_t up_bytes = 0;
    FILE *index620 = nullptr; /*620 was std::ofstream*/
    if (!resident_only && !index_path.empty())
        index620 = fopen(index_path.c_str(), start ? "a" : "w");
    /* Phase118 resident reload is budget-capped: stop adding
     * first entries once resident bytes reach the cap. */
    for (uint32_t i = start; i < total &&
         !(resident_only && g564.wg_cache_bytes >= cap); i++) {
        @autoreleasepool {
        Ac4AstcEntry e{}; void *blob = nullptr; uint32_t tot2 = 0;
        int rc = ac4_astc_sidecar_entry(i, &e, &blob, &tot2);
        if (ac4_metal_wgstats_local_nocopy(blob != nullptr))
            st524.wgstats_local_nocopy++;
        else st524.wgstats_local_miss++;
        if (rc != 1 || !blob) { bad++; free(blob); continue; }
        uint64_t fnv478 = e.fnv; uint32_t blob478 = e.blob_bytes,
            ew478 = e.w, eh478 = e.h, bw478 = e.block_w,
            bh478 = e.block_h; /*478 entry locals*/
        if (resident_only) { /* already resident: skip reload */
            std::lock_guard<std::recursive_mutex> _l(g_mu);
            if (ac4_metal_wgfind2hot_local_nocopy(1)) st524.wgfind2hot_local_nocopy++; else st524.wgfind2hot_local_miss++; if ((ac4_metal_wg2_find_maybe(g564.wg_cache.empty() ? 1 : 0) ? g564.wg_cache.find(fnv478) : g564.wg_cache.end()) != g564.wg_cache.end()) { /*714*/
                free(blob); continue; } }
        /* Full-byte checksum of the real payload. */
        uint64_t h = 1469598103934665603ull;
        const uint8_t *bp = (const uint8_t *)blob;
        for (uint32_t j = 0; j < blob478; j++) {
            h ^= bp[j]; h *= 1099511628211ull; }
        uint32_t fmt = ac4_metal_astc_format_for_block(bw478, bh478);
        /* Phase118 cache-side geometry mirrors guest exactly
         * (phase85 guest geometry guarded): wg_mips =
         * min(e.mips, maxmips(halved)) - drop. Was e.mips-drop
         * unclamped, so chains longer than the halved maxmips
         * never adopted. Upload only wg_mips levels below. */
        uint32_t gmips = e.mips ? e.mips : 1;
        uint32_t w = 0, ht = 0, mips = 0, drop = 0;
        ac4_metal_wg_geometry(ew478, eh478, e.mips,
                              g564.cfg.texture_quality,
                              &w, &ht, &mips, &drop);
        uint32_t slices = e.slices ? e.slices : 1;
        id<MTLTexture> tex = nil;
        if (fmt) {
            MTLTextureDescriptor *td =
                [[MTLTextureDescriptor alloc] init];
            MTLTextureType tt478 = (slices == 6 && w == ht) /*478*/
                ? MTLTextureTypeCube
                : slices > 1 ? MTLTextureType2DArray
                             : MTLTextureType2D;
            td.textureType = tt478;
            td.pixelFormat = (MTLPixelFormat)fmt;
            td.width = w; td.height = ht;
            td.mipmapLevelCount = mips;
            td.arrayLength = tt478 == MTLTextureType2DArray
                ? slices : 1;
            td.usage = MTLTextureUsageShaderRead |
                       MTLTextureUsagePixelFormatView;
            td.storageMode = MTLStorageModeShared;
            @try { tex = [g564.device newTextureWithDescriptor:td]; }
            @catch (NSException *ex) { tex = nil; }
        }
        uint64_t kept = 0; bool ok = tex != nil;
        size_t off = 0;
        for (uint32_t s2 = 0; ok && s2 < slices; s2++)
            for (uint32_t m = 0; m < gmips; m++) {
                uint32_t mw = std::max(1u, ew478 >> m);
                uint32_t mh = std::max(1u, eh478 >> m);
                uint32_t pitch = ((mw + bw478 - 1) / bw478) * 16;
                uint32_t rows = (mh + bh478 - 1) / bh478;
                size_t bytes = (size_t)pitch * rows;
                if (off + bytes > blob478) { ok = false; break; }
                /* Phase118 upload only wg_mips levels; tail
                 * levels still walked for blob validation. */
                if (m >= drop && m < drop + mips) {
                    @try {
                        [tex replaceRegion:MTLRegionMake2D(0, 0, mw, mh)
                              mipmapLevel:m - drop slice:s2
                                withBytes:bp + off
                              bytesPerRow:pitch
                            bytesPerImage:bytes];
                    } @catch (NSException *ex) { ok = false; break; }
                    kept += bytes;
                }
                off += bytes;
            }
        free(blob);
        if (!ok || off != blob478) { bad++; continue; }
        built++; up_bytes += kept;
        if (index620) { /*603 index line; 620 fwrite; 637 manual*/
            if (ac4_metal_wgidxfmthot_local_nocopy(1)) st524.wgidxfmthot_local_nocopy++; else st524.wgidxfmthot_local_miss++;
            char line603[192];
            int len603 = ac4_metal_wg_index_line(line603,
                (int)sizeof line603, i, fnv478, h, ew478, eh478,
                (uint32_t)e.mips, slices, fmt, kept);
            if (len603 > 0 && len603 < (int)sizeof line603)
                fwrite(line603, 1, (size_t)len603, index620);
            else
                fprintf(index620,
                    "%u %llx %llx %ux%u mips=%u slices=%u "
                    "fmt=%u bytes=%llu\n", i,
                    (unsigned long long)fnv478,
                    (unsigned long long)h, ew478, eh478,
                    (uint32_t)e.mips, slices, fmt,
                    (unsigned long long)kept); }
        { std::lock_guard<std::recursive_mutex> _l(g_mu);
          /* phase496: cache/lru/bytes locals per texture,
           * bytes written back once at block end. */
          auto &wg_cache496 = g564.wg_cache;
          auto &wg_lru496 = g564.wg_lru;
          uint64_t wg_bytes496 = g564.wg_cache_bytes;
          if (ac4_metal_wgcache_local_nocopy(tex != nil))
              st524.wgcache_local_nocopy++;
          else st524.wgcache_local_miss++;
          if (ac4_metal_wgfind2hot_local_nocopy(1)) st524.wgfind2hot_local_nocopy++; else st524.wgfind2hot_local_miss++; auto old = ac4_metal_wg2_find_maybe(wg_cache496.empty() ? 1 : 0) ? wg_cache496.find(fnv478) : wg_cache496.end(); /*714*/
          if (old != wg_cache496.end()) {
              wg_bytes496 -= std::min(wg_bytes496,
                                           old->second.bytes);
              wg_lru496.erase(old->second.lru);
              wg_cache496.erase(old);
          }
          if (ac4_metal_wglruemplacehot_local_nocopy(1)) st524.wglruemplacehot_local_nocopy++; else st524.wglruemplacehot_local_miss++; if (ac4_metal_wglruemplacehot_maybe(1)) wg_lru496.emplace_back(fnv478); else wg_lru496.push_back(fnv478); /*778*/
          Global::WgTex wt; wt.tex = tex; wt.w = w; wt.h = ht;
          wt.mips = mips; wt.slices = slices; wt.fmt = fmt;
          wt.bytes = kept; wt.lru = std::prev(wg_lru496.end());
          if (ac4_metal_statemvhot_local_nocopy(1)) st524.statemvhot_local_nocopy++; else st524.statemvhot_local_miss++;
          if (ac4_metal_wgcacheassignhot_local_nocopy(1)) st524.wgcacheassignhot_local_nocopy++; else st524.wgcacheassignhot_local_miss++; if (ac4_metal_wgcacheassignhot_maybe(1)) wg_cache496[fnv478] = std::move(wt); else wg_cache496.insert_or_assign(fnv478, std::move(wt)); /*592*/ /*867 identical move store*/
          wg_bytes496 += kept;
          size_t wg_lru_n496 = wg_lru496.size();
          while (wg_bytes496 > cap && wg_lru_n496 > 1) {
              uint64_t victim = wg_lru496.front();
              if (ac4_metal_wgfind2hot_local_nocopy(1)) st524.wgfind2hot_local_nocopy++; else st524.wgfind2hot_local_miss++; auto vit = ac4_metal_wg2_find_maybe(wg_cache496.empty() ? 1 : 0) ? wg_cache496.find(victim) : wg_cache496.end(); /*714*/
              if (vit != wg_cache496.end()) {
                  wg_bytes496 -= std::min(wg_bytes496,
                                               vit->second.bytes);
                  wg_cache496.erase(vit);
                  g564.wg_evicted++;
              }
              wg_lru496.pop_front(); wg_lru_n496--;
          }
          g564.wg_cache_bytes = wg_bytes496;
        }
        }
        if ((i & 63) == 0 || i + 1 == total) {
            if (progress)
                progress(resident_only
                    ? std::min(0.95f, cap ? (float)g564.wg_cache_bytes /
                                            (float)cap * 0.95f : 0.95f)
                    : (float)(i + 1) / (float)total * 0.95f, ctx);
            if (!resident_only && !prog_path.empty()) {
                const std::string &tmp = prog_tmp611wg; /*611*/
                char b600[96]; /*636 manual v116 line, same bytes*/
                ac4_metal_format_wg_progress(b600,
                    (unsigned)(i + 1), total);
                if (ac4_metal_wgprogfmthot_local_nocopy(1)) st524.wgprogfmthot_local_nocopy++; else st524.wgprogfmthot_local_miss++;
                ac4_metal_write_small_file(tmp.c_str(), b600);
                rename(tmp.c_str(), prog_path.c_str());
            }
            if (index620) fflush(index620); /*620*/
        }
        if ((i & 511) == 0 || i + 1 == total)
            ac4_bake_log("wholegame116 tex %u/%u built=%u bad=%u "
                         "up_mb=%llu resident_mb=%llu cache=%zu "
                         "evicted=%llu elapsed_s=%llu",
                         i + 1, total, built, bad,
                         (unsigned long long)(up_bytes >> 20),
                         (unsigned long long)(g564.wg_cache_bytes >> 20),
                         g564.wg_cache.size(),
                         (unsigned long long)g564.wg_evicted,
                         (unsigned long long)((mono_us_now() - t0)
                                              / 1000000));
    }
    if (index620) fclose(index620); /*620*/
    ac4_bake_log("wholegame116 textures built=%u+%u/%u bad=%u "
                 "up_bytes=%llu resident_mb=%llu cache=%zu "
                 "evicted=%u",
                 built, start, total, bad,
                 (unsigned long long)up_bytes,
                 (unsigned long long)(g564.wg_cache_bytes >> 20),
                 g564.wg_cache.size(),
                 (uint32_t)g564.wg_evicted - evicted0);
    if (resident_only) {
        /* Phase118 resident reload done: validation marker and
         * index untouched; subset is budget-capped first
         * entries. Bad entries are counted, not fatal here:
         * validation already proved the full set. */
        { std::lock_guard<std::recursive_mutex> _l(g_mu);
          g564.wg_resident_reloaded += built; }
        if (progress) progress(1.0f, ctx);
        ac4_bake_log("wholegame118 resident reload built=%u bad=%u "
                     "resident_mb=%llu cache=%zu cap_mb=%llu "
                     "build_ms=%llu",
                     built, bad,
                     (unsigned long long)(g564.wg_cache_bytes >> 20),
                     g564.wg_cache.size(),
                     (unsigned long long)(cap >> 20),
                     (unsigned long long)((mono_us_now() - t0) / 1000));
        return (built || !g564.wg_cache.empty()) ? 1 : 0;
    }
    if (bad || built + start < total) return 0;
    /* State grid: depth compare x write x stencil, sampler
     * filter x address — objects every pass binds, built now
     * into the state cache, plus pass template. */
    uint32_t states = 0;
    { std::lock_guard<std::recursive_mutex> _l(g_mu);
      (void)pass_desc_template();
      std::vector<uint32_t> dw623; if (ac4_metal_wgdepthwordshot_local_nocopy(1)) st524.wgdepthwordshot_local_nocopy++; else st524.wgdepthwordshot_local_miss++; if (ac4_metal_wgdepthwordshot_maybe(1)) { static const uint32_t dw747t[14] = {1, 0, 1, 0, 0xff, 0xff, 1, 1, 1, 8, 1, 1, 1, 8}; { if (ac4_metal_wgdepthwordsresizehot_local_nocopy(1)) st524.wgdepthwordsresizehot_local_nocopy++; else st524.wgdepthwordsresizehot_local_miss++; if (ac4_metal_wgdepthwordsresizehot_maybe(dw623.size() != 14 ? 1 : 0)) dw623.resize(14); /*898 same-size skip*/ } memcpy(dw623.data(), dw747t, sizeof dw747t); } /*747 623 reused, identical words*/
      for (uint32_t func = 1; func <= 8; func++)
        for (uint32_t write = 0; write <= 1; write++)
          for (uint32_t sten = 0; sten <= 1; sten++) {
              dw623[1] = write; dw623[2] = func; dw623[3] = sten;
              if (cached_depth_state(dw623)) states++;
          }
      const uint32_t filters[] = {0x00, 0x01, 0x04, 0x05, 0x10,
                                  0x11, 0x14, 0x15, 0x55, 0x95};
      std::vector<uint32_t> sw623; if (ac4_metal_wgsamplerwordshot_local_nocopy(1)) st524.wgsamplerwordshot_local_nocopy++; else st524.wgsamplerwordshot_local_miss++; if (ac4_metal_wgsamplerwordshot_maybe(1)) { static const uint32_t sw748t[13] = {0, 0, 0, 0, 0, 1, 2, 0, 0, 0, 0, 0, 0x447a0000u}; { if (ac4_metal_wgsamplerwordsresizehot_local_nocopy(1)) st524.wgsamplerwordsresizehot_local_nocopy++; else st524.wgsamplerwordsresizehot_local_miss++; if (ac4_metal_wgsamplerwordsresizehot_maybe(sw623.size() != 13 ? 1 : 0)) sw623.resize(13); /*899 same-size skip*/ } memcpy(sw623.data(), sw748t, sizeof sw748t); } /*748 623 reused, identical words*/
      for (uint32_t f : filters)
        for (uint32_t addr = 1; addr <= 5; addr++) {
            sw623[0] = f; sw623[1] = sw623[2] = sw623[3] = addr;
            if (cached_sampler_state(sw623)) states++;
        }
    }
    if (progress) progress(1.0f, ctx);
    ac4_bake_log("wholegame116 done textures=%u built=%u states=%u "
                 "resident_mb=%llu cache=%zu build_ms=%llu",
                 total, built + start, states,
                 (unsigned long long)(g564.wg_cache_bytes >> 20),
                 g564.wg_cache.size(),
                 (unsigned long long)((mono_us_now() - t0) / 1000));
    return 1;
}
int ac4_metal_build_whole_game(void (*progress)(float, void *),
                               void *ctx) {
    return ac4_metal_build_whole_game_impl(progress, ctx, 0); }
int ac4_metal_reload_whole_game_resident(
        void (*progress)(float, void *), void *ctx) {
    return ac4_metal_build_whole_game_impl(progress, ctx, 1); }
uint32_t ac4_metal_recorded_pipeline_keys(Ac4PipelineKey *out, uint32_t max) {
    auto &g579 = G; /* phase579: refs once */
    AC4_LOCK();
    if (ac4_metal_tailbindhot_local_nocopy(1)) g579.stats.tailbindhot_local_nocopy++; else g579.stats.tailbindhot_local_miss++;
    size_t tot478 = g579.rec_keys.size(); /*478*/
    uint32_t n = (uint32_t)std::min<size_t>(tot478, max);
    if (out && n) memcpy(out, g579.rec_keys.data(), n * sizeof(Ac4PipelineKey));
    return (uint32_t)tot478;
}
int ac4_metal_dump_pipeline_keys(const char *path) {
    auto &g579 = G; /* phase579: refs once */
    AC4_LOCK();
    if (ac4_metal_tailbindhot_local_nocopy(1)) g579.stats.tailbindhot_local_nocopy++; else g579.stats.tailbindhot_local_miss++;
    if (!path || !path[0]) return -1;
    FILE *f = fopen(path, "wb"); if (!f) return -1;
    size_t tot478 = g579.rec_keys.size(); /*478*/
    size_t wr = fwrite(g579.rec_keys.data(), sizeof(Ac4PipelineKey),
                       tot478, f);
    bool ok = wr == tot478 && fclose(f) == 0;
    fprintf(stderr, "[ac4-metal] pipeline_keys dump %s keys=%u ok=%d\n",
            path, (uint32_t)tot478, ok ? 1 : 0);
    return ok ? (int)tot478 : -1;
}
uint32_t ac4_metal_live_pipelines(void) {
    /* Phase82: perfTick (main) must never block on g_mu. */
    static std::atomic<uint32_t> last{0};
    std::unique_lock<std::recursive_mutex> _l(g_mu, std::try_to_lock);
    auto &g587 = G; /* phase587: refs once, no counter (try-lock/main) */
    if (_l.owns_lock()) last = (uint32_t)g587.pipelines.size();
    return last.load();
}
uint32_t ac4_metal_pipeline_evictions(void) {
    auto &g587 = G; /* phase587: refs once */
    AC4_LOCK();
    if (ac4_metal_lastghot_local_nocopy(1)) g587.stats.lastghot_local_nocopy++; else g587.stats.lastghot_local_miss++;
    return (uint32_t)g587.evictions;
}
void ac4_metal_memory_pressure(int level) {
    auto &g564 = G; /* phase564: refs once */
    if (ac4_metal_wholegamehot_local_nocopy(1)) g564.stats.wholegamehot_local_nocopy++; else g564.stats.wholegamehot_local_miss++;
    auto &st524 = g564.stats; /* phase524 */
    @autoreleasepool {
    AC4_LOCK();
    st524.pressure_events++;
    g564.pressure_level = std::max(g564.pressure_level, level);
    size_t before = g564.pipelines.size();
    /* Phase78: phase77 halving still stormed (0.76 pressure=12,
     * evictions 56->454, pipes 245->124 in 10s, skip_pipe
     * 648->1103, fps4-9). Live set was under the cap, so
     * pressure eviction bought nothing: pipelines are small vs
     * gpu1112MB textures and recompiling them is the stall.
     * Evict only down to the configured live cap (LRU insert
     * path already enforces it). Blend/pending-clear caches
     * are tiny and dropping clears leaves stale RT contents,
     * so they are kept too. */
    uint32_t cap478 = g564.cfg.max_live_pipelines; /*478*/
    evict_pipelines_to(ac4_metal_pipe_live_cap(cap478)); /*686*/
    for (auto &kv : g564.ctxs)
        if (!kv.second->deferred && ac4_metal_ctxlog_clear_maybe(kv.second->log.empty() ? 1 : 0)) kv.second->log.clear(); /*721*/
    /* Round7: pressure did ~nothing (evict-to-cap no-op under
     * cap, immediate logs already empty since round1) while
     * proven-dead retention sat resident: overflow chunks
     * whose commit gen completed (cap 32MB, never freed),
     * texture map staging capacities (kept after Unmap),
     * fn_by_fnv (trim_after_bake precedent; guest shader Res
     * objects hold their own fn, metadata maps kept).
     * Guest resources/pipelines/clears untouched. */
    uint64_t freed = 0;
    { uint64_t done = g564.cb_done_upto.load();
      auto &ovf496 = g564.ovf_chunks; /* phase496 */
      uint64_t csn496 = g564.commit_seq_next;
      /* phase655: single-pass compaction, was erase(begin+i)
       * shifting the tail per freed chunk (O(n^2)); survivors
       * keep exact order, freed/membership counts identical. */
      if (ac4_metal_ovfcompacthot_local_nocopy(1)) st524.ovfcompacthot_local_nocopy++; else st524.ovfcompacthot_local_miss++;
      size_t w655 = 0, n655 = ovf496.size();
      for (size_t i = 0; i < n655; i++) {
          uint64_t ch_gen496 = ovf496[i].gen;
          if (!ac4_metal_ovf_chunk_keep(ch_gen496, csn496, done)) {
              freed += ovf496[i].cap; g564.ovf_live_bytes -=
                  std::min(g564.ovf_live_bytes,
                           (uint64_t)ovf496[i].cap);
              g564.ovf_membership_gen++; /* phase377 */
          } else {
              if (w655 != i) ovf496[w655] = ovf496[i];
              w655++; }
      }
      if (ac4_metal_ovfresizehot_local_nocopy(1)) st524.ovfresizehot_local_nocopy++; else st524.ovfresizehot_local_miss++; if (ac4_metal_ovfresizehot_maybe(w655 != ovf496.size() ? 1 : 0)) ovf496.resize(w655); } /*739*/
    /* phase661: pending_maps.count hash per large-staging res
     * even when no map is pending -> emptiness hoisted once,
     * count only when pending maps exist; identical frees. */
    bool pend_empty661 = g564.pending_maps.empty();
    if (ac4_metal_presspendhot_local_nocopy(1)) st524.presspendhot_local_nocopy++; else st524.presspendhot_local_miss++;
    if (ac4_metal_pendcounthot_local_nocopy(1)) st524.pendcounthot_local_nocopy++; else st524.pendcounthot_local_miss++; /*795*/
    for (auto &kv : g564.res) {
        ResPtr &r = kv.second;
        size_t stag478 = r ? r->map_staging.capacity() : 0; /*478*/
        if (r && stag478 > (256u << 10) &&
            (pend_empty661 || (ac4_metal_pendcounthot_maybe(1) ? g564.pending_maps.find(kv.first) == g564.pending_maps.end() : !g564.pending_maps.count(kv.first)))) {
            freed += stag478;
            std::vector<uint8_t>().swap(r->map_staging);
        }
    }
    if (ac4_metal_pressfnclearhot_local_nocopy(1)) st524.pressfnclearhot_local_nocopy++; else st524.pressfnclearhot_local_miss++; if (ac4_metal_pressfnclearhot_maybe(g564.fn_by_fnv.empty() ? 1 : 0)) g564.fn_by_fnv.clear(); /*727*/
    /* Phase118 graded wg eviction (was phase116 whole clear
     * on any pressure): warn evicts oldest 50% of bytes,
     * critical evicts down to a 128MB floor, never whole
     * clear unless still over the floor (single huge entry).
     * Guest textures already adopted are separate Res
     * objects, untouched; pipeline policy above unchanged. */
    { auto &wg_cache496 = g564.wg_cache; /* phase496 */
      auto &wg_lru496 = g564.wg_lru;
      uint64_t wg_bytes496 = g564.wg_cache_bytes;
      uint64_t target = ac4_metal_wg_pressure_target(
          level, wg_bytes496);
      uint64_t wg_before = wg_bytes496;
      size_t wg_lru_n496 = wg_lru496.size();
      while (wg_bytes496 > target && wg_lru_n496 &&
             (level >= 2 || wg_lru_n496 > 1)) {
          uint64_t victim = wg_lru496.front();
          if (ac4_metal_wgfind2hot_local_nocopy(1)) st524.wgfind2hot_local_nocopy++; else st524.wgfind2hot_local_miss++; auto vit = ac4_metal_wg2_find_maybe(wg_cache496.empty() ? 1 : 0) ? wg_cache496.find(victim) : wg_cache496.end(); /*714*/
          if (vit != wg_cache496.end()) {
              wg_bytes496 -= std::min(wg_bytes496,
                                           vit->second.bytes);
              wg_cache496.erase(vit);
              g564.wg_evicted++; g564.wg_pressure_evicted++;
          }
          wg_lru496.pop_front(); wg_lru_n496--;
      }
      g564.wg_cache_bytes = wg_bytes496;
      freed += wg_before - wg_bytes496; }
    st524.pressure_freed_mb += freed >> 20;
    fprintf(stderr,
        "[ac4-metal] memory pressure level=%d pipelines %zu->%zu "
        "tex_mb=%llu pressure_events=%llu freed_mb=%llu\n", level, before,
        g564.pipelines.size(),
        (unsigned long long)(g564.tex_resident_bytes >> 20),
        (unsigned long long)st524.pressure_events,
        (unsigned long long)(freed >> 20));
    }
}
void ac4_metal_stats(Ac4MetalStats *out) {
    auto &g555 = G; /* phase555: snapshot refs once */
    if (!out) return;
    /* Phase82: try-lock + last snapshot; main-thread perfTick
     * blocking here froze Building shaders at 0% in 0.79. */
    static Ac4MetalStats last{};
    std::unique_lock<std::recursive_mutex> _l(g_mu, std::try_to_lock);
    if (_l.owns_lock()) {
        if (ac4_metal_statshot_local_nocopy(1)) /* phase555 */
            g555.stats.statshot_local_nocopy++;
        else g555.stats.statshot_local_miss++;
        if (ac4_metal_census2gsplit_local_nocopy(1)) /* phase580 */
            g555.stats.census2gsplit_local_nocopy++;
        else g555.stats.census2gsplit_local_miss++;
        if (ac4_metal_census2hsplit_local_nocopy(1)) /* phase617 */
            g555.stats.census2hsplit_local_nocopy++;
        else g555.stats.census2hsplit_local_miss++;
        if (ac4_metal_census2isplit_local_nocopy(1)) /* phase653 */
            g555.stats.census2isplit_local_nocopy++;
        else g555.stats.census2isplit_local_miss++;
        if (ac4_metal_census2jarghot_local_nocopy(1)) /* phase654 */
            g555.stats.census2jarghot_local_nocopy++;
        else g555.stats.census2jarghot_local_miss++;
        if (ac4_metal_census2jsplit_local_nocopy(1)) /* phase694 */
            g555.stats.census2jsplit_local_nocopy++;
        else g555.stats.census2jsplit_local_miss++;
        if (ac4_metal_census2ksplit_local_nocopy(1)) /* phase718 */
            g555.stats.census2ksplit_local_nocopy++;
        else g555.stats.census2ksplit_local_miss++;
        if (ac4_metal_census2lsplit_local_nocopy(1)) /* phase757 */
            g555.stats.census2lsplit_local_nocopy++;
        else g555.stats.census2lsplit_local_miss++;
        if (ac4_metal_census2msplit_local_nocopy(1)) /* phase796 */
            g555.stats.census2msplit_local_nocopy++;
        else g555.stats.census2msplit_local_miss++;
        if (ac4_metal_census2nsplit_local_nocopy(1)) /* phase844 */
            g555.stats.census2nsplit_local_nocopy++;
        else g555.stats.census2nsplit_local_miss++;
        if (ac4_metal_census2osplit_local_nocopy(1)) /* phase876 */
            g555.stats.census2osplit_local_nocopy++;
        else g555.stats.census2osplit_local_miss++;
        last = g555.stats;
        last.wg_cache_count = g555.wg_cache.size(); /* phase116 */
        last.wg_cache_mb = g555.wg_cache_bytes >> 20;
        last.wg_adopted = g555.wg_adopted;
        last.wg_evicted = g555.wg_evicted;
        last.wg_miss_mips = g555.wg_miss_mips; /* phase118 */
        last.wg_miss_fmt = g555.wg_miss_fmt;
        last.wg_miss_dims = g555.wg_miss_dims;
        last.wg_miss_noentry = g555.wg_miss_noentry;
        last.wg_adopt_bytes = g555.wg_adopt_bytes;
        last.wg_resident_reloaded = g555.wg_resident_reloaded;
        last.wg_pressure_evicted = g555.wg_pressure_evicted;
        last.map_coalesce_opp = g555.map_coalesce_opp;
        last.map_coalesce_bytes = g555.map_coalesce_bytes;
        /* bind_plan_cb_binds lives in g555.stats, copied above */
        last.gpu_ms_sum = g555.gpu_ms_sum.load(); /* phase86 */
        last.gpu_cb_n = g555.gpu_cb_n.load();
        last.gpu_ms_max = g555.gpu_ms_max.load();
        last.lock_wait_us = g_lock_wait_us.load(); /* round6 */
        last.lock_wait_max_us = g_lock_wait_max_us.load();
        /* Phase83: split gpu total by class (0.80 gpu1828 with
         * tex_mb922 unexplained remainder). */
        uint64_t rt = 0, samp = 0, buf = 0, pad = 0;
        uint64_t lb=0,lt=0,lv=0,ls=0,lsh=0,ph_live=0; /* round7 */
        for (auto &kv : g555.res) {
            const ResPtr &r = kv.second; if (!r) continue;
            int kind478 = r->kind; /*478*/
            if (kind478 == RK_TEXTURE) { lt++;
                if (r->astc_placeholder) ph_live++;
                uint64_t tb478 = r->tex_bytes;
                if (r->tdesc.bind_flags & 0x60) rt += tb478;
                else samp += tb478;
            } else if (kind478 == RK_BUFFER) { lb++;
                if (r->buf) { buf += r->buf.length;
                    uint64_t ab478 = r->alloc_bytes,
                             bw478 = r->bdesc.byte_width;
                    if (ab478 > bw478) pad += ab478 - bw478; }
            } else if (kind478 == RK_VIEW) lv++;
            else if (kind478 == RK_STATE) ls++;
            else if (kind478 == RK_SHADER) lsh++;
        }
        last.live_buf=lb; last.live_tex=lt; last.live_view=lv;
        last.live_state=ls; last.live_shader=lsh;
        last.astc_ph_live=ph_live; last.buf_pad_mb=pad>>20;
        last.pipe_fail_distinct=g555.pipe_failed.size();
        last.fn_compile_n=g555.fn_compile_n.load(); /* round10 */
        last.fn_compile_us=g555.fn_compile_us.load();
        last.ovf_mb=g555.ovf_live_bytes>>20;
        { uint64_t fixed=(uint64_t)g555.ring_seg_bytes*3
              + (16ull<<20) /* placeholder_buf */
              + (512ull*512*4) + (160ull*96*128*4) /* ph tex+3d */
              + g555.ovf_live_bytes;
          Res *sw=find_res_raw(g555.swapchain_h); /*478 no copy*/
          if (sw && sw->tex) { id<MTLTexture> st478 = sw->tex;
              fixed += (uint64_t)st478.width * st478.height * 4; }
          last.fixed_mb=fixed>>20; }
        last.tex_resident_mb = g555.tex_resident_bytes >> 20;
        last.tex_rt_mb = rt >> 20;
        last.tex_sampled_mb = samp >> 20;
        last.buf_resident_mb = buf >> 20;
        last.fn_cache = g555.fn_by_fnv.size();
    }
    { uint32_t n = g555.frame_n; last.frame_samples = n;
      if (n) { uint32_t v[120]; memcpy(v, g555.frame_ms, n * 4);
          if (ac4_metal_frametrivhot_local_nocopy(1)) g555.stats.frametrivhot_local_nocopy++; else g555.stats.frametrivhot_local_miss++; /*762*/
          if (!ac4_metal_frametrivhot_maybe(n <= 1 ? 1 : 0)) {
              last.frame_p50_ms = last.frame_p95_ms =
                  last.frame_max_ms = v[0]; /*759 single sample*/
          } else {
          /* phase656: nth_element order stats, was full
           * insertion sort per stats snapshot; p50/p95/max
           * are the identical sorted-order values. */
          if (ac4_metal_framepcthot_local_nocopy(1)) g555.stats.framepcthot_local_nocopy++; else g555.stats.framepcthot_local_miss++;
          uint32_t i50 = 0, i95 = 0;
          ac4_metal_frame_order_idx(n, &i50, &i95);
          std::nth_element(v, v + i95, v + n);
          last.frame_p95_ms = v[i95];
          if (ac4_metal_framep95maxhot_local_nocopy(1)) g555.stats.framep95maxhot_local_nocopy++; else g555.stats.framep95maxhot_local_miss++; /*669*/
          last.frame_max_ms = ac4_metal_frame_p95_is_max(i95, n)
              ? v[i95] : *std::max_element(v, v + n);
          if (ac4_metal_framepctskiphot_local_nocopy(1)) g555.stats.framepctskiphot_local_nocopy++; else g555.stats.framepctskiphot_local_miss++; /*665*/
          if (ac4_metal_frame_p50_nth_needed(i50, i95))
              std::nth_element(v, v + i50, v + i95 + 1);
          last.frame_p50_ms = v[i50]; } } /*762*/
      last.discarded_frames = g555.cb_timeouts.load() +
          last.background_discards +
          last.present_drawable_skipped_inflight; }
    { /* 0.99 top quad PS by RT pixels */
      uint64_t bf[4] = {}, bp[4] = {};
      if (ac4_metal_statstop4hot_local_nocopy(1)) g555.stats.statstop4hot_local_nocopy++; else g555.stats.statstop4hot_local_miss++; /*652*/
      for (auto &kv : g555.ps_pixels) {
          uint64_t p = kv.second;
          if (p <= bp[3]) continue; /*652 cannot enter top4*/
          for (int i = 0; i < 4; i++) if (p > bp[i]) {
              for (int j = 3; j > i; j--) { bp[j]=bp[j-1]; bf[j]=bf[j-1]; }
              bp[i] = p; bf[i] = kv.first; break; }
      }
      for (int i = 0; i < 4; i++) {
          last.ps_top_fnv[i] = bf[i];
          last.ps_top_mpix[i] = bp[i] >> 20;
      }
    }
    { /* phase104 top PS by drawn indices */
      uint64_t bf[4] = {}, bp[4] = {};
      for (auto &kv : g555.ps_indices) {
          uint64_t p = kv.second;
          if (p <= bp[3]) continue; /*652 cannot enter top4*/
          for (int i = 0; i < 4; i++) if (p > bp[i]) {
              for (int j = 3; j > i; j--) { bp[j]=bp[j-1]; bf[j]=bf[j-1]; }
              bp[i] = p; bf[i] = kv.first; break; }
      }
      for (int i = 0; i < 4; i++) {
          last.ps_idx_top_fnv[i] = bf[i];
          last.ps_idx_top_k[i] = bp[i] / 1000;
      }
    }
    *out = last;
    out->cb_inflight = g555.cb_inflight.load();
    out->cb_completed = g555.cb_completed.load();
    out->cb_errors = g555.cb_errors.load();
    out->cb_timeouts = g555.cb_timeouts.load();
    out->gpu_alloc_mb = g555.device ?
        (uint64_t)(g555.device.currentAllocatedSize >> 20) : 0;
}
void ac4_metal_stats_dump(void) {
    auto &g579 = G; /* phase579: refs once */
    AC4_LOCK();
    if (ac4_metal_tailbindhot_local_nocopy(1)) g579.stats.tailbindhot_local_nocopy++; else g579.stats.tailbindhot_local_miss++;
    const Ac4MetalStats &s = g579.stats;
    fprintf(stderr,
        "[ac4-metal] draws=%llu indexed=%llu dispatch=%llu present=%llu "
        "map=%llu unmap=%llu buffers=%llu textures=%llu views=%llu "
        "shaders=%llu states=%llu skipped_gs_hs_ds=%llu astc_ph=%llu "
        "commands=%llu live_pipelines=%u evictions=%llu tex_mb=%llu "
        "tex_init_subs=%llu tex_init_bytes=%llu astc_up_tex=%llu "
        "astc_up_subs=%llu astc_up_bytes=%llu astc_up_reject=%llu "
        "astc_view_ovr=%llu srv=%llu uav=%llu rtv=%llu dsv=%llu "
        "astc_view_reject=%llu astc_view_fallback=%llu "
        "att=%llu/%llu/%llu skip_rt=%llu skip_pipe=%llu skip_ib=%llu "
        "copy_region=%llu resolves=%llu blits=%llu def_rec=%llu "
        "def_exec=%llu pressure=%llu drawable_skip=%llu "
        "tex_downgrade=%llu fb_rt=%llu/%llu\n",
        (unsigned long long)s.draws, (unsigned long long)s.draw_indexed,
        (unsigned long long)s.dispatches, (unsigned long long)s.presents,
        (unsigned long long)s.maps, (unsigned long long)s.unmaps,
        (unsigned long long)s.buffers, (unsigned long long)s.textures,
        (unsigned long long)s.views, (unsigned long long)s.shaders,
        (unsigned long long)s.states, (unsigned long long)s.skipped_gs_hs_ds,
        (unsigned long long)s.astc_placeholders, (unsigned long long)s.commands,
        (uint32_t)g579.pipelines.size(), (unsigned long long)g579.evictions,
        (unsigned long long)(g579.tex_resident_bytes >> 20),
        (unsigned long long)s.tex_init_subs,
        (unsigned long long)s.tex_init_bytes,
        (unsigned long long)s.astc_upload_textures,
        (unsigned long long)s.astc_upload_subs,
        (unsigned long long)s.astc_upload_bytes,
        (unsigned long long)s.astc_upload_rejects,
        (unsigned long long)s.astc_view_overrides,
        (unsigned long long)s.astc_view_override_srv,
        (unsigned long long)s.astc_view_override_uav,
        (unsigned long long)s.astc_view_override_rtv,
        (unsigned long long)s.astc_view_override_dsv,
        (unsigned long long)s.astc_view_override_rejects,
        (unsigned long long)s.astc_view_fallback,
        (unsigned long long)s.draw_attempts,
        (unsigned long long)s.indexed_attempts,
        (unsigned long long)s.dispatch_attempts,
        (unsigned long long)s.skipped_no_rt,
        (unsigned long long)s.skipped_no_pipeline,
        (unsigned long long)s.skipped_no_ib,
        (unsigned long long)s.copy_regions,
        (unsigned long long)s.resolves,
        (unsigned long long)s.present_blits,
        (unsigned long long)s.deferred_recorded,
        (unsigned long long)s.deferred_executed,
        (unsigned long long)s.pressure_events,
        (unsigned long long)s.drawable_skips,
        (unsigned long long)s.tex_budget_downgrades,
        (unsigned long long)s.fallback_rt_draws,
        (unsigned long long)s.fallback_rt_clears);
}
} /* extern "C" */
#endif /* __APPLE__ */
