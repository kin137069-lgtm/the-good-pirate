/* AC4 native Metal backend (phase 27).
 * D3D11 -> native Metal ONLY. No Vulkan/DXVK/MoltenVK.
 * Guest COM objects are keyed by their guest VA (uint32 handle).
 * Two implementations of this exact C ABI:
 *   metal_backend.c        portable recording backend (Linux host harness,
 *                          A/B guard; validates + counts, no pixels)
 *   metal_backend_apple.mm real Metal (Apple platforms only, Mac/CI build)
 * Traced-stub path in d3d11trace.c stays default; AC4_METAL_BACKEND=1
 * forwards to this backend while keeping census + guest semantics. */
#ifndef AC4_METAL_BACKEND_H
#define AC4_METAL_BACKEND_H
#include <stdint.h>
#include <stddef.h>
#include <string.h> /* phase93 slot-mask parser */
#include <stdio.h> /* phase603 index-line snprintf helper */
#include <stdio.h> /* phase600 small-file write */
#ifdef __cplusplus
extern "C" {
#endif

typedef uint32_t Ac4MetalHandle; /* guest VA of COM object, 0 = null */

/* DXGI_FORMAT subset seen in census + common neighbours. */
enum {
    AC4_FMT_UNKNOWN=0, AC4_FMT_RGBA32_FLOAT=2, AC4_FMT_RGBA16_FLOAT=10,
    AC4_FMT_RGBA16_UNORM=11, AC4_FMT_R32_FLOAT=41, AC4_FMT_D24_UNORM_S8=45,
    AC4_FMT_R24_UNORM_X8=46, AC4_FMT_R8_UNORM=61, AC4_FMT_RGBA8_UNORM=28,
    AC4_FMT_RGBA8_UNORM_SRGB=29, AC4_FMT_BGRA8_UNORM=87,
    AC4_FMT_BGRA8_UNORM_SRGB=91, /* round8: 88 is BGRX8, was wrong */
    AC4_FMT_BGRX8_UNORM=88, AC4_FMT_BGRA8_TYPELESS=90,
    AC4_FMT_BGRX8_TYPELESS=92, AC4_FMT_BGRX8_UNORM_SRGB=93, AC4_FMT_R16_FLOAT=54, AC4_FMT_R16_UNORM=56,
    AC4_FMT_RG16_FLOAT=34, AC4_FMT_RG8_UNORM=49, AC4_FMT_BC1_UNORM=71,
    AC4_FMT_BC1_UNORM_SRGB=72, AC4_FMT_BC2_UNORM=74, AC4_FMT_BC3_UNORM=77,
    AC4_FMT_BC3_UNORM_SRGB=78, AC4_FMT_BC4_UNORM=80, AC4_FMT_BC5_UNORM=83,
    AC4_FMT_BC6H_UF16=95, AC4_FMT_BC7_UNORM=98, AC4_FMT_BC7_UNORM_SRGB=99,
    AC4_FMT_R32_UINT=42, AC4_FMT_R32_SINT=43, AC4_FMT_D32_FLOAT=40,
    AC4_FMT_A8_UNORM=65,
    /* Phase 69 format sweep: host cap3000 census + device 0.67 logs
     * proved guest creates 31/35/44/62/63, all unmapped -> BGRA8
     * placeholder. 44 R24G8_TYPELESS bind SRV|DSV is the menu depth
     * texture (SRV fmt46, DSV fmt45): as BGRA it was skipped as a
     * non-depth DSV x13000 and its depth SRV slot got the 1x1
     * placeholder. Typeless neighbours mapped with their family. */
    AC4_FMT_RGBA32_TYPELESS=1, AC4_FMT_RGBA32_UINT=3, AC4_FMT_RGBA32_SINT=4,
    AC4_FMT_RGBA16_TYPELESS=9, AC4_FMT_RGBA16_UINT=12,
    AC4_FMT_RGBA16_SNORM=13, AC4_FMT_RGBA16_SINT=14,
    AC4_FMT_RG32_TYPELESS=15, AC4_FMT_RG32_FLOAT=16,
    AC4_FMT_RG32_UINT=17, AC4_FMT_RG32_SINT=18,
    AC4_FMT_R32G8X24_TYPELESS=19, AC4_FMT_D32_FLOAT_S8X24=20,
    AC4_FMT_R32_FLOAT_X8X24=21, AC4_FMT_X32_G8X24=22,
    AC4_FMT_RGB10A2_TYPELESS=23, AC4_FMT_RGB10A2_UNORM=24,
    AC4_FMT_RGB10A2_UINT=25, AC4_FMT_RG11B10_FLOAT=26,
    AC4_FMT_RGBA8_TYPELESS=27, AC4_FMT_RGBA8_UINT=30,
    AC4_FMT_RGBA8_SNORM=31, AC4_FMT_RGBA8_SINT=32,
    AC4_FMT_RG16_TYPELESS=33, AC4_FMT_RG16_UNORM=35,
    AC4_FMT_RG16_UINT=36, AC4_FMT_RG16_SNORM=37, AC4_FMT_RG16_SINT=38,
    AC4_FMT_R32_TYPELESS=39, AC4_FMT_R24G8_TYPELESS=44,
    AC4_FMT_X24_G8=47, AC4_FMT_RG8_TYPELESS=48, AC4_FMT_RG8_UINT=50,
    AC4_FMT_RG8_SNORM=51, AC4_FMT_RG8_SINT=52,
    AC4_FMT_R16_TYPELESS=53, AC4_FMT_D16_UNORM=55,
    AC4_FMT_R16_UINT=57, AC4_FMT_R16_SNORM=58, AC4_FMT_R16_SINT=59,
    AC4_FMT_R8_TYPELESS=60, AC4_FMT_R8_UINT=62,
    AC4_FMT_R8_SNORM=63, AC4_FMT_R8_SINT=64,
    AC4_FMT_RGB9E5=67, AC4_FMT_BC1_TYPELESS=70, AC4_FMT_BC2_TYPELESS=73,
    AC4_FMT_BC3_TYPELESS=76, AC4_FMT_BC4_TYPELESS=79,
    AC4_FMT_BC4_SNORM=81, AC4_FMT_BC5_TYPELESS=82,
    AC4_FMT_BC5_SNORM=84, AC4_FMT_BC6H_TYPELESS=94,
    AC4_FMT_BC6H_SF16=96, AC4_FMT_BC7_TYPELESS=97,
    /* Round18: BC2 sRGB was unmapped (BGRA placeholder);
     * B5G6R5/B5G5R5A1 have exact Metal formats. */
    AC4_FMT_BC2_UNORM_SRGB=75, AC4_FMT_B5G6R5_UNORM=85,
    AC4_FMT_B5G5R5A1_UNORM=86, AC4_FMT_B4G4R4A4_UNORM=115 /* round19: was 100=AYUV */
};
/* Metal pixel-format ids (mirror MTLPixelFormat values used by .mm;
 * kept numeric so portable code/tests need no Apple headers). */
enum {
    AC4_MTL_INVALID=0, AC4_MTL_A8_UNORM=1, AC4_MTL_BGRA8_UNORM=80, AC4_MTL_BGRA8_UNORM_SRGB=81,
    AC4_MTL_RGBA8_UNORM=70, AC4_MTL_RGBA8_UNORM_SRGB=71,
    AC4_MTL_RGBA16_FLOAT=115, AC4_MTL_RGBA32_FLOAT=125,
    AC4_MTL_R8_UNORM=10, AC4_MTL_R16_FLOAT=25, AC4_MTL_R16_UNORM=20,
    AC4_MTL_RG8_UNORM=30, AC4_MTL_RG16_FLOAT=65, AC4_MTL_R32_FLOAT=55,
    AC4_MTL_R32_UINT=53, AC4_MTL_R32_SINT=54,
    /* Phase 69 ids; Apple TU static_asserts each vs the SDK enum. */
    AC4_MTL_R8_SNORM=12, AC4_MTL_R8_UINT=13, AC4_MTL_R8_SINT=14,
    AC4_MTL_R16_SNORM=22, AC4_MTL_R16_UINT=23, AC4_MTL_R16_SINT=24,
    AC4_MTL_RG8_SNORM=32, AC4_MTL_RG8_UINT=33, AC4_MTL_RG8_SINT=34,
    AC4_MTL_RG16_UNORM=60, AC4_MTL_RG16_SNORM=62,
    AC4_MTL_RG16_UINT=63, AC4_MTL_RG16_SINT=64,
    AC4_MTL_RGBA8_SNORM=72, AC4_MTL_RGBA8_UINT=73, AC4_MTL_RGBA8_SINT=74,
    AC4_MTL_RGB10A2_UNORM=90, AC4_MTL_RGB10A2_UINT=91,
    AC4_MTL_RG11B10_FLOAT=92, AC4_MTL_RGB9E5_FLOAT=93,
    AC4_MTL_RG32_UINT=103, AC4_MTL_RG32_SINT=104, AC4_MTL_RG32_FLOAT=105,
    AC4_MTL_RGBA16_UNORM=110, AC4_MTL_RGBA16_SNORM=112,
    AC4_MTL_RGBA16_UINT=113, AC4_MTL_RGBA16_SINT=114,
    AC4_MTL_RGBA32_UINT=123, AC4_MTL_RGBA32_SINT=124,
    AC4_MTL_DEPTH16_UNORM=250,
    AC4_MTL_DEPTH32_FLOAT=252, /* D24S8 unsupported on iOS: use D32F_S8 */
    AC4_MTL_DEPTH24_STENCIL8=260, AC4_MTL_DEPTH32_FLOAT_STENCIL8=260,
    /* ASTC LDR (linear): sidecar payloads are astcenc -cl for UNORM
     * DXGI 71/74/77, so the LDR ids are the correct ones, NOT the
     * sRGB ids (186/188/190/194...). Phase 39 verification against
     * the MTLPixelFormat enum table (Microsoft .NET iOS binding of
     * the native Metal header, cross-checked cidre docs):
     * ASTC_4x4_LDR=204, ASTC_5x5_LDR=206, ASTC_6x6_LDR=208,
     * ASTC_8x8_LDR=212. The pre-39 constants 186/198/204 were
     * ASTC_4x4_sRGB / ASTC_10x10_sRGB / ASTC_4x4_LDR -- wrong for
     * every wired block; they were only ever placeholder/dry-run
     * labels, never uploaded. Apple TU static_asserts these
     * against the real MTLPixelFormatASTC_*_LDR enum names, so an
     * SDK build fails loudly if they ever drift. Runtime BC
     * creates without a sidecar hit map to the ASTC 6x6 LDR
     * placeholder and are counted, never sampled as BC (A13 has
     * no BC). */
    AC4_MTL_ASTC_4x4=204, AC4_MTL_ASTC_5x5=206,
    AC4_MTL_ASTC_6x6=208, AC4_MTL_ASTC_8x8=212,
    /* Round18 ASTC sRGB ids (phase39 verified table:
     * 186/188/190/194); Apple TU static_asserts vs SDK. */
    AC4_MTL_ASTC_4x4_SRGB=186, AC4_MTL_ASTC_5x5_SRGB=188,
    AC4_MTL_ASTC_6x6_SRGB=190, AC4_MTL_ASTC_8x8_SRGB=194,
    AC4_MTL_B5G6R5_UNORM=40, AC4_MTL_B5G5R5A1_UNORM=43 /* BGR5A1; 41=A1BGR5 */
};
uint32_t ac4_metal_format_map(uint32_t dxgi_format, int *is_astc_placeholder);
/* MTL ASTC LDR format id for a block size (4x4/5x5/6x6/8x8 wired,
 * ids verified phase 39; other blocks return 0). */
uint32_t ac4_metal_astc_format_for_block(uint32_t block_w, uint32_t block_h);
/* Inverse: block size for a wired ASTC LDR id. 1 ok, 0 unknown id. */
int ac4_metal_astc_block_for_format(uint32_t mtl_format,
                                    uint32_t *block_w, uint32_t *block_h);

typedef struct {
    uint32_t max_live_pipelines; /* hard cap, LRU evict (default 512) */
    uint32_t texture_budget_mb;  /* resident ceiling (default preset) */
    uint32_t cb_ring_mb;         /* constant-buffer Map ring (default 32) */
    const char *archive_path;    /* first-launch pipeline binary archive */
    const char *msl_dir;         /* pre-translated MSL by shader fnv name */
    /* Phase85 (0.83, appended): preset values actually consumed.
     * 0 = unset/full. render_scale_pct lowers reported display
     * size guest-side; texture_quality 0/1 drop 2/1 mips on
     * sampled textures; effects_quality 0 skips volumetric fog. */
    uint32_t render_scale_pct, texture_quality, effects_quality;
    /* Phase88 (0.86, appended): bundled pipeline-recipe seed file
     * (PipeRecipe v2 records derived from host/device recorded
     * keys); merged into <archive>.recipes before guest entry. */
    const char *recipes_seed_path;
} Ac4MetalConfig;

typedef struct { uint32_t byte_width, usage, bind_flags, cpu_access, misc, stride; } Ac4BufferDesc;
typedef struct { uint32_t width, height, mip_levels, array_size, format,
                 sample_count, sample_quality, usage, bind_flags,
                 cpu_access, misc;
                 /* Phase 35: ASTC sidecar format override. 0 = none
                  * (DXGI format mapped as before, BC = placeholder).
                  * Nonzero = AC4_MTL_ASTC_* id; subs then carry real
                  * ASTC data (tight ASTC row pitches) and are
                  * uploaded, not placeholder-skipped. Appended last
                  * so existing positional initializers zero-fill it. */
                 uint32_t astc_mtl_format_override;
                 /* Phase116 appended: sidecar fnv of the ASTC
                  * payload, 0 = none; whole-game resident cache
                  * adoption key. Positional inits zero-fill. */
                 uint64_t astc_fnv; } Ac4Tex2DDesc;
typedef struct { uint32_t width, height, format, refresh_num, refresh_den,
                 sample_count, buffer_count, windowed;
                 /* Round21 appended (positional initializers
                  * zero-fill): DXGI_SWAP_EFFECT + swapchain
                  * flags (ALLOW_MODE_SWITCH=2, ALLOW_TEARING=
                  * 0x800) were dropped at CreateSwapChain, so
                  * ResizeBuffers/fullscreen/tearing checks had
                  * no truthful desc to judge against. */
                 uint32_t swap_effect, flags; } Ac4SwapDesc;
typedef struct { uint32_t format, dimension, a, b, c;
                 /* Phase 40: ASTC view-format override, mirroring
                  * Ac4Tex2DDesc.astc_mtl_format_override. 0 = none
                  * (guest DXGI view format BC-mapped exactly as
                  * before, incl. the ASTC 6x6 placeholder label).
                  * Nonzero = AC4_MTL_ASTC_* LDR id of the ASTC
                  * texture the resource was actually uploaded as
                  * (phase 39, sidecar path + AC4_ASTC_UPLOAD=1
                  * only; the caller sets this solely for handles
                  * it recorded as HIT_UPLOAD, so default/dry-run
                  * never sets it). Backends re-validate against
                  * the resource (uploaded flag, not placeholder;
                  * format + DXGI family must match) and reject
                  * to the exact prior format on any mismatch.
                  * Appended last so existing positional
                  * initializers zero-fill it. Applies to every
                  * view kind on this path (0 SRV 1 UAV 2 RTV
                  * 3 DSV); in D3D11 only SRVs of BC textures are
                  * legal, the rest are counted if they occur. */
                 uint32_t astc_mtl_format_override;
                 /* Round8 appended: 4th desc word. SRV TEXTURE2DARRAY
                  * ArraySize / TEXTURECUBEARRAY NumCubes lived here
                  * and were never forwarded, so array SRVs subset to
                  * a single 2D slice (shadow cascade class). */
                 uint32_t d; } Ac4ViewDesc;
/* Phase 40 shared view-format resolution (metal_format.c, used
 * identically by portable + Apple create_view). Prior format =
 * format_map(view_dxgi) (0 when view_dxgi==0, i.e. inherit).
 * Returns outcome, *resolved_out (if non-NULL) = MTL format the
 * view carries:
 *   0 prior:    no override, resource not ASTC-uploaded.
 *   1 override: override validated (wired ASTC LDR id, resource
 *               ASTC-uploaded, override == resource MTL format,
 *               view_dxgi 0 or == resource DXGI 71/74/77,
 *               view_kind 0..3); resolved = override.
 *   2 reject:   override supplied but invalid; resolved = prior.
 *   3 fallback: resource ASTC-uploaded but no override supplied;
 *               resolved = prior (BC-mapped/inherit). */
enum { AC4_VIEW_FMT_PRIOR=0, AC4_VIEW_FMT_OVERRIDE=1,
       AC4_VIEW_FMT_REJECT=2, AC4_VIEW_FMT_FALLBACK=3 };
int ac4_metal_astc_resolve_view_format(uint32_t view_dxgi,
    uint32_t override_mtl, int view_kind,
    int resource_astc_uploaded, uint32_t resource_mtl,
    uint32_t resource_dxgi, uint32_t *resolved_out);

enum { AC4_STAGE_VS=0, AC4_STAGE_GS, AC4_STAGE_PS, AC4_STAGE_HS,
       AC4_STAGE_DS, AC4_STAGE_CS };
/* GS/HS/DS: 12 of 1105 shaders, no Metal equivalent. Strategy (phase 27):
 * GS -> mesh/object shader or vertex amplification where stream-output is
 * unused; HS/DS tessellation -> Metal tessellation pipeline (post-MTL
 * function + tessellator) is a separate work item. Until then creation is
 * recorded, draws binding them are counted + skipped with log, never
 * silently rendered wrong. VS/PS/CS are 100% of remaining census. */

int  ac4_metal_init(const Ac4MetalConfig *cfg); /* 0 ok; idempotent */
void ac4_metal_shutdown(void);
int  ac4_metal_is_apple(void); /* 1 real Metal, 0 recording backend */

/* Device / swapchain */
void ac4_metal_create_swapchain(Ac4MetalHandle h, const Ac4SwapDesc *d);
void ac4_metal_swapchain_resize(Ac4MetalHandle h, uint32_t w, uint32_t ht);
/* Round21: ResizeBuffers carries BufferCount/NewFormat/Flags
 * too (0 count/format = keep existing); the old resize dropped
 * all three, so a format-changing resize kept blitting the old
 * format. flags is stored verbatim. */
void ac4_metal_swapchain_resize2(Ac4MetalHandle h, uint32_t w,
    uint32_t ht, uint32_t format, uint32_t buffer_count,
    uint32_t flags);
/* Phase 58: IDXGISwapChain::GetBuffer returns a NEW guest handle for
 * the swapchain texture. It was never registered with the backend, so
 * an RTV created on the backbuffer resolved to no Metal texture and
 * every draw to it was dropped (device 0.56: presents 488, draws 1,
 * indexed 0, pipelines 5). Register bb as an alias view of swap so
 * tex_of(bb) follows resize live. Same for QueryInterface aliases. */
void ac4_metal_alias_resource(Ac4MetalHandle alias, Ac4MetalHandle target);
void ac4_metal_alias_context(Ac4MetalHandle alias, Ac4MetalHandle target);
void ac4_metal_ctx_set_deferred(Ac4MetalHandle ctx, int deferred);
void ac4_metal_present(Ac4MetalHandle h, uint32_t sync_interval);
/* Round21: Present flags (DXGI_PRESENT_*) were dropped at the
 * dispatcher. TEST is handled there (no present at all);
 * DO_NOT_WAIT exposure (would-be WAS_STILL_DRAWING at the
 * guarded present bound 2) is counted here, bound unchanged. */
void ac4_metal_present_ex(Ac4MetalHandle h, uint32_t sync_interval,
                          uint32_t flags);
int ac4_metal_is_background(void); /* round21 Present TEST */
void ac4_metal_set_drawable_source(void *cametal_layer); /* app shell, Apple */
/* Phase 60: app lifecycle. While backgrounded, iOS forbids GPU
 * submission (device 0.58: ~20x "Insufficient Permission to
 * submit GPU work from background" before the Present #329
 * stop). Backend discards encoded command buffers and skips
 * drawable/present instead of committing; CPU uploads
 * (replaceRegion on shared textures) still apply. */
void ac4_metal_set_background(int background);

/* Resources. init_data may be NULL; guest VA + size for initial upload. */
void ac4_metal_create_buffer(Ac4MetalHandle h, const Ac4BufferDesc *d,
                             const void *init, size_t init_bytes);
void ac4_metal_create_texture2d(Ac4MetalHandle h, const Ac4Tex2DDesc *d,
                                const void *init, size_t init_bytes,
                                uint32_t init_row_pitch);
/* Phase 30: mip-chain capable texture init. One entry per D3D11
 * subresource in D3D order (array slice major, mip minor:
 * sub = slice*mip_levels + mip). data points into guest memory (valid
 * only for the call); bytes = tight payload size the caller validated;
 * row_pitch/slice_pitch are the guest SysMem pitches (may exceed tight).
 * Backends upload each subresource to its mip/slice; BC->ASTC placeholder
 * textures are counted and skipped (pre-transcoded data path), never
 * uploaded as BC on A13. nsubs may be 0 (no initial data). */
typedef struct { const void *data; size_t bytes;
                 uint32_t row_pitch, slice_pitch; } Ac4TexSubInit;
/* Phase 39: exact ASTC subresource validation shared by the sidecar
 * prepare path and both backends. Valid iff mtl_format is a wired
 * ASTC LDR id, nsubs == mips*slices, and every sub is tight:
 * bytes == ceil(mw/bw)*16 * ceil(mh/bh), row_pitch == ceil(mw/bw)*16,
 * slice_pitch == bytes (0 slice_pitch also accepted as tight),
 * data non-NULL. On success *bytes_out (if non-NULL) is the total
 * chain bytes the backend will consume. Anything else is a reject:
 * caller falls back to the placeholder path, never uploads. */
int ac4_metal_astc_validate_subs(uint32_t mtl_format, uint32_t w,
                                 uint32_t h, uint32_t mips,
                                 uint32_t slices,
                                 const Ac4TexSubInit *subs,
                                 uint32_t nsubs, uint64_t *bytes_out);
void ac4_metal_create_texture2d_subs(Ac4MetalHandle h,
                                     const Ac4Tex2DDesc *d,
                                     const Ac4TexSubInit *subs,
                                     uint32_t nsubs);
void ac4_metal_create_view(Ac4MetalHandle h, Ac4MetalHandle resource,
                           const Ac4ViewDesc *d, int view_kind); /*0 SRV 1 UAV 2 RTV 3 DSV*/
/* Phase 40 diagnostic: MTL format a view resolved to at creation
 * (override ASTC id, BC-mapped prior, or 0 = inherit resource).
 * 0 also for unknown/non-view handles. */
uint32_t ac4_metal_view_mtl_format(Ac4MetalHandle h);
void ac4_metal_create_shader(Ac4MetalHandle h, int stage, uint32_t dxbc_fnv,
                             uint32_t dxbc_bytes);
void ac4_metal_create_input_layout(Ac4MetalHandle h, uint32_t elem_count,
                                   uint32_t desc_fnv);
/* Phase 58: real input-layout elements (D3D11_INPUT_ELEMENT_DESC is
 * 28 bytes: SemanticName*, SemanticIndex, Format, InputSlot,
 * AlignedByteOffset, InputSlotClass, InstanceDataStepRate). Only the
 * count+fnv were forwarded, so the Apple backend guessed float4
 * attributes at stride elem_count*16 on stream 0 -- wrong vertices
 * for every real layout. Elements + bound VB strides now build the
 * MTLVertexDescriptor. */
typedef struct { uint32_t format, slot, offset, slot_class, step_rate; }
    Ac4InputElem;
void ac4_metal_create_input_layout_elems(Ac4MetalHandle h,
    const Ac4InputElem *elems, uint32_t elem_count, uint32_t desc_fnv);
/* Phase 58: Texture1D/3D creates were not forwarded at all (census
 * Texture3D x2); SRVs of them resolved to nothing. desc reuses
 * Ac4Tex2DDesc with height=1 (1D) or array_size=depth (3D). */
void ac4_metal_create_texture1d(Ac4MetalHandle h, const Ac4Tex2DDesc *d);
void ac4_metal_create_texture3d(Ac4MetalHandle h, const Ac4Tex2DDesc *d);
void ac4_metal_create_state(Ac4MetalHandle h, int kind, /*0 blend 1 depth 2 raster 3 sampler*/
                            const uint32_t *desc_words, uint32_t nwords);
void ac4_metal_release(Ac4MetalHandle h);

/* Context state + recording. Deferred contexts record into own list;
 * ExecuteCommandList replays into immediate encoder (Apple) / counts. */
void ac4_metal_ctx_set_shader(Ac4MetalHandle ctx, int stage, Ac4MetalHandle sh);
void ac4_metal_ctx_set_cbuffers(Ac4MetalHandle ctx, int stage, uint32_t slot,
                                const Ac4MetalHandle *bufs, uint32_t n);
void ac4_metal_ctx_set_srvs(Ac4MetalHandle ctx, int stage, uint32_t slot,
                            const Ac4MetalHandle *views, uint32_t n);
void ac4_metal_ctx_set_samplers(Ac4MetalHandle ctx, int stage, uint32_t slot,
                                const Ac4MetalHandle *states, uint32_t n);
void ac4_metal_ctx_set_uavs(Ac4MetalHandle ctx, uint32_t slot,
                            const Ac4MetalHandle *views, uint32_t n);
/* Round17: CSSetUnorderedAccessViews initial counts were
 * dropped at the trace layer. Append/consume census is 0
 * (no imm_atomic_alloc/consume in 66 CS), so counts are
 * exposure-counted (non -1), never guessed into a counter
 * buffer whose location D3D11 keeps hidden. */
void ac4_metal_ctx_note_uav_init_counts(Ac4MetalHandle ctx,
                                        uint32_t nonneg);
void ac4_metal_ctx_set_input_layout(Ac4MetalHandle ctx, Ac4MetalHandle layout);
void ac4_metal_ctx_set_vertex_buffers(Ac4MetalHandle ctx, uint32_t slot,
    const Ac4MetalHandle *bufs, const uint32_t *strides,
    const uint32_t *offsets, uint32_t n);
void ac4_metal_ctx_set_index_buffer(Ac4MetalHandle ctx, Ac4MetalHandle buf,
                                    uint32_t format, uint32_t offset);
void ac4_metal_ctx_set_topology(Ac4MetalHandle ctx, uint32_t topology);
void ac4_metal_ctx_set_render_targets(Ac4MetalHandle ctx,
    const Ac4MetalHandle *rtvs, uint32_t n, Ac4MetalHandle dsv);
void ac4_metal_ctx_set_blend(Ac4MetalHandle ctx, Ac4MetalHandle st,
                             const float factor[4], uint32_t mask);
void ac4_metal_ctx_set_depth_state(Ac4MetalHandle ctx, Ac4MetalHandle st,
                                   uint32_t stencil_ref);
void ac4_metal_ctx_set_rasterizer(Ac4MetalHandle ctx, Ac4MetalHandle st);
void ac4_metal_ctx_set_viewports(Ac4MetalHandle ctx, const float *vp6, uint32_t n);
void ac4_metal_ctx_set_scissors(Ac4MetalHandle ctx, const int32_t *rects4, uint32_t n);
void ac4_metal_ctx_clear_rtv(Ac4MetalHandle ctx, Ac4MetalHandle rtv, const float rgba[4]);
void ac4_metal_ctx_clear_dsv(Ac4MetalHandle ctx, Ac4MetalHandle dsv,
                             uint32_t flags, float depth, uint32_t stencil);
void ac4_metal_ctx_draw(Ac4MetalHandle ctx, uint32_t verts, uint32_t start);
void ac4_metal_ctx_draw_indexed(Ac4MetalHandle ctx, uint32_t indices,
                                uint32_t start_index, int32_t base_vertex);
void ac4_metal_ctx_draw_instanced(Ac4MetalHandle ctx, uint32_t verts,
    uint32_t instances, uint32_t start, uint32_t start_instance);
void ac4_metal_ctx_draw_indexed_instanced(Ac4MetalHandle ctx, uint32_t indices,
    uint32_t instances, uint32_t start_index, int32_t base_vertex,
    uint32_t start_instance);
void ac4_metal_ctx_dispatch(Ac4MetalHandle ctx, uint32_t x, uint32_t y, uint32_t z);
void ac4_metal_ctx_copy_resource(Ac4MetalHandle ctx, Ac4MetalHandle dst,
                                 Ac4MetalHandle src);
/* Phase 58: CopySubresourceRegion (host census x26,458) and
 * ResolveSubresource were never forwarded -- the final copy/resolve
 * into the backbuffer simply did not happen on device. box is
 * D3D11_BOX {left,top,front,right,bottom,back} or NULL = whole src. */
void ac4_metal_ctx_copy_subresource_region(Ac4MetalHandle ctx,
    Ac4MetalHandle dst, uint32_t dst_sub, uint32_t dst_x, uint32_t dst_y,
    uint32_t dst_z, Ac4MetalHandle src, uint32_t src_sub,
    const uint32_t box6[6]);
void ac4_metal_ctx_resolve_subresource(Ac4MetalHandle ctx,
    Ac4MetalHandle dst, uint32_t dst_sub, Ac4MetalHandle src,
    uint32_t src_sub, uint32_t format);
void ac4_metal_ctx_generate_mips(Ac4MetalHandle ctx, Ac4MetalHandle srv);
/* Round16 scene/LOD surface that was never forwarded at all:
 * Set/GetResourceMinLOD (guest texture-streaming LOD floor),
 * DrawAuto/SOSetTargets (stream-output particles),
 * Draw/DispatchIndirect (GPU-driven vegetation/particles),
 * CopyStructureCount (particle counts), SetPredication
 * (occlusion culling). MinLOD is stored truthfully and read
 * back; sampling application is counted, not approximated
 * (Metal has no per-resource min-LOD sampler state; a view
 * base-level rewrite would split SRV identity). Indirect/SO/
 * predication are exposure counters: no census yet proves
 * the guest calls them, and encoding them guessed would
 * break guarded draws. */
void ac4_metal_ctx_set_resource_min_lod(Ac4MetalHandle ctx,
    Ac4MetalHandle res, float min_lod);
float ac4_metal_ctx_get_resource_min_lod(Ac4MetalHandle ctx,
    Ac4MetalHandle res);
void ac4_metal_ctx_note_unforwarded(Ac4MetalHandle ctx, uint32_t kind);
enum { AC4_UNFWD_DRAW_AUTO=0, AC4_UNFWD_DRAW_INDIRECT=1,
       AC4_UNFWD_DISPATCH_INDIRECT=2, AC4_UNFWD_SO_TARGETS=3,
       AC4_UNFWD_COPY_STRUCTURE_COUNT=4, AC4_UNFWD_SET_PREDICATION=5 };
void ac4_metal_ctx_clear_uav(Ac4MetalHandle ctx, Ac4MetalHandle uav,
                             const uint32_t values4[4], int is_float);
void ac4_metal_ctx_set_render_targets_uavs(Ac4MetalHandle ctx,
    const Ac4MetalHandle *rtvs, uint32_t nrtv, Ac4MetalHandle dsv,
    uint32_t uav_start, const Ac4MetalHandle *uavs, uint32_t nuav);
void ac4_metal_ctx_clear_state(Ac4MetalHandle ctx);
void ac4_metal_ctx_update_subresource(Ac4MetalHandle ctx, Ac4MetalHandle dst,
    uint32_t sub, const void *data, size_t bytes, uint32_t row_pitch);
void ac4_metal_ctx_flush(Ac4MetalHandle ctx);
void ac4_metal_ctx_finish_command_list(Ac4MetalHandle ctx, Ac4MetalHandle list);
void ac4_metal_ctx_execute_command_list(Ac4MetalHandle ctx, Ac4MetalHandle list);
void ac4_metal_ctx_execute_command_list_restore(Ac4MetalHandle ctx,
    Ac4MetalHandle list, int restore_state);
/* Round20 census notes from the COM dispatcher (query/COM/
 * fence surface lives there, counters in stats above). */
enum { AC4_NOTE20_COM_DEV=0, AC4_NOTE20_COM_CTX,
       AC4_NOTE20_Q_CREATE, /* n = D3D11_QUERY enum */
       AC4_NOTE20_Q_BEGIN, AC4_NOTE20_Q_END,
       AC4_NOTE20_Q_GETDATA, AC4_NOTE20_Q_NOTREADY,
       AC4_NOTE20_Q_NOFLUSH, AC4_NOTE20_Q_DATASIZE,
       AC4_NOTE20_FENCE_ENQ, AC4_NOTE20_FENCE_SIG,
       AC4_NOTE20_FENCE_INV, AC4_NOTE20_WAIT_VBLANK };
void ac4_metal_note20(uint32_t kind, uint32_t n);
/* Round21 census notes from the DXGI dispatcher (swapchain/
 * present/output surface lives there, counters in stats).
 * LATENCY_VALUE sets the gauge to n; the rest increment. */
enum { AC4_NOTE21_SWAP_CREATE=0, AC4_NOTE21_SWAP_ZERO,
       AC4_NOTE21_SWAP_MSAA, AC4_NOTE21_SWAP_FLIP,
       AC4_NOTE21_SWAP_TEARING, AC4_NOTE21_SWAP_MODESWITCH,
       AC4_NOTE21_FMT_RGBA, AC4_NOTE21_FMT_BGRA,
       AC4_NOTE21_FMT_SRGB, AC4_NOTE21_FMT_OTHER,
       AC4_NOTE21_SYNC0, AC4_NOTE21_SYNC1, AC4_NOTE21_SYNC_GT1,
       AC4_NOTE21_SYNC_INVALID, AC4_NOTE21_FLAG_TEST,
       AC4_NOTE21_FLAG_DONOTWAIT, AC4_NOTE21_FLAG_TEARING,
       AC4_NOTE21_FLAG_UNKNOWN, AC4_NOTE21_TEST_OCCLUDED,
       AC4_NOTE21_TEARING_INVALID,
       AC4_NOTE21_RESIZE, AC4_NOTE21_RESIZE_ZERO,
       AC4_NOTE21_RESIZE_FMT, AC4_NOTE21_RESIZE_BUFCOUNT,
       AC4_NOTE21_RESIZE_FLAGS, AC4_NOTE21_RESIZE_TARGET,
       AC4_NOTE21_FS_SET, AC4_NOTE21_FS_GET,
       AC4_NOTE21_GETBUFFER, AC4_NOTE21_GETBUFFER_BAD,
       AC4_NOTE21_FRAMESTATS, AC4_NOTE21_CONTAINING,
       AC4_NOTE21_MODE_LIST, AC4_NOTE21_MODE_CAP,
       AC4_NOTE21_CLOSEST, AC4_NOTE21_ASSOC_SET,
       AC4_NOTE21_ASSOC_GET, AC4_NOTE21_ISCURRENT,
       AC4_NOTE21_LATENCY_SET, AC4_NOTE21_LATENCY_GET,
       AC4_NOTE21_LATENCY_VALUE, AC4_NOTE21_OFFER,
       AC4_NOTE21_RECLAIM, AC4_NOTE21_SINGLETON,
       AC4_NOTE21_DXGI_OTHER };
void ac4_metal_note21(uint32_t kind, uint32_t n);
/* Round21 pure DXGI helpers (host-tested). Present flags:
 * TEST=1 DO_NOT_SEQUENCE=2 RESTART=4 DO_NOT_WAIT=8
 * RESTRICT_TO_OUTPUT=0x10 STEREO_PREFER_RIGHT=0x20
 * STEREO_TEMPORARY_MONO=0x40 USE_DURATION=0x100
 * ALLOW_TEARING=0x200. Sync bucket 0/1/2(=2..4)/3(>4).
 * Swap format bucket 0 RGBA8 1 BGRA8/BGRX8 2 sRGB 3 other.
 * Frame latency: 0 resets to default 3, range 1..16.
 * Resize/create dimension 0 = output-window size. */
static inline uint32_t ac4_metal_present_unknown_flags(uint32_t f){
    return f & ~0x37fu; }
/* retryframe1239_class: Retry-frame composition diagnostic logging class, logging only */
/* notexframe1240_class: Notex-frame composition diagnostic logging class, logging only */
/* census2p24split1241_known: census2p24split1241 */
/* nodrawframe1242_class: Nodrawable-frame composition diagnostic logging class, logging only */
static inline int ac4_metal_nodrawframe1242_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
static inline int ac4_metal_census2p24split1241_known(int v){ return v==0||v==1; }
static inline int ac4_metal_notexframe1240_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
static inline int ac4_metal_retryframe1239_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
static inline int ac4_metal_present_sync_bucket(uint32_t sync){
    return sync==0?0:sync==1?1:sync<=4?2:3; }
static inline int ac4_metal_swap_fmt_bucket(uint32_t fmt){
    if(fmt==27||fmt==28) return 0;
    if(fmt==87||fmt==88||fmt==90||fmt==92) return 1;
    if(fmt==29||fmt==91||fmt==93) return 2;
    return 3; }
static inline uint32_t ac4_metal_latency_clamp(uint32_t v){
    return v==0?3u:v>16?16u:v; }
static inline uint32_t ac4_metal_swap_dim(uint32_t v, uint32_t fallback){
    return v?v:fallback; }
static inline uint32_t ac4_metal_backbuffer_bind(uint32_t usage){
    /* DXGI_USAGE -> D3D11_BIND: SHADER_INPUT 0x10->0x8,
     * RENDER_TARGET_OUTPUT 0x20->0x20, UNORDERED_ACCESS
     * 0x400->0x80. Was: 0x20 written into Usage, Bind=0. */
    return ((usage&0x10u)?0x8u:0u)|((usage&0x20u)?0x20u:0u)|
           ((usage&0x400u)?0x80u:0u); }

/* Map/Unmap: constant buffers (Map x1,066,772 census) go through a
 * triple-buffered ring: Map returns host pointer into ring segment,
 * Unmap records offset binding; no per-Map allocation, no guest heap.
 * Other resources map their backing store. Returns NULL on failure. */
void *ac4_metal_map(Ac4MetalHandle ctx, Ac4MetalHandle res, uint32_t sub,
                    uint32_t map_type, uint32_t flags, uint32_t *row_pitch);
void ac4_metal_unmap(Ac4MetalHandle ctx, Ac4MetalHandle res, uint32_t sub);
/* Phase 58: the guest writes Map data through its own guest VA, not
 * the host pointer ac4_metal_map returns, so dynamic CB/VB/IB bytes
 * never reached Metal (zero matrices/indices). The dispatcher now
 * hands the guest bytes to unmap_data (copied into ring/backing/
 * texture) and pulls readback_data into guest memory at Map. */
void ac4_metal_unmap_data(Ac4MetalHandle ctx, Ac4MetalHandle res,
    uint32_t sub, const void *data, size_t bytes, uint32_t row_pitch);
size_t ac4_metal_readback_data(Ac4MetalHandle res, uint32_t sub,
    void *dst, size_t cap, uint32_t *row_pitch);

/* Pipeline cache: key = VS/PS(or CS) fnv + layout fnv + RT/DS formats +
 * blend/depth/raster state fnv. First launch bakes all known keys into
 * MTLBinaryArchive in batches (progress, resumable via sidecar count);
 * runtime loads on demand, live set capped, LRU eviction. */
typedef struct { uint32_t vs_fnv, ps_fnv, cs_fnv, layout_fnv;
                 uint32_t rt_formats[8], ds_format, state_fnv; } Ac4PipelineKey;
uint64_t ac4_metal_pipeline_key_hash(const Ac4PipelineKey *k);
int ac4_metal_bake_pipelines(const Ac4PipelineKey *keys, uint32_t n,
                             void (*progress)(float, void *), void *ctx);
/* Phase 62: compile every MSL shader in cfg.msl_dir before guest
 * entry (Hamza: wait till building is done). Returns ok count. */
int ac4_metal_build_all_shaders(void (*progress)(float, void *), void *ctx);
/* phase114: marker-skip launch never ran build_all, so
 * shaders_built stayed 0 in AC4LOG113/verdict (1.12 logs
 * built0 despite 14194 built). Shell notes the count. */
void ac4_metal_note_shaders_built(uint32_t n);
/* Phase86: prebuild exact runtime pipeline recipes recorded by
 * prior sessions (<archive>.recipes) into the live cache before
 * guest entry, so scene pipelines are not compiled mid-cutscene.
 * Phase87: with no exact recipes yet, seed bounded generic
 * entries from the recorded keys (<archive>.keys) into the same
 * file and archive-warm them (never live-cached: a generic
 * descriptor under an exact key would serve wrong layout/blend).
 * Returns exact prebuilt + seeded warmed. */
int ac4_metal_prebuild_recipes(void); /* phase88: bundled seed + recorded keys merged/warmed even when exact recipes exist (0.85 exact=1 blocked seeding, seed_file=0) */
/* Phase81: after building/bake, drop live functions/pipelines to
 * the configured cap (binary archive keeps them warm) so building
 * ALL shaders does not hold every library resident in gameplay. */
void ac4_metal_trim_after_bake(void);
/* Phase115 whole-game first-launch build (after all shaders +
 * recipes, before guest): every ASTC texture entry validated/
 * paged, depth+sampler state grid, pass-descriptor template.
 * Progress 0..1, resumable texture index persisted beside
 * archive. Returns 1 only when textures all validated
 * (bad=0) and states built; 0 otherwise (marker not written,
 * next launch resumes). */
int ac4_metal_build_whole_game(void (*progress)(float, void *), void *ctx);
/* Phase118: per-launch resident reload, separate from the
 * whole-game validation marker. Marker-skip launches used to
 * leave the wg cache empty, so adoption could never happen
 * after the first launch. Reloads first sidecar entries
 * until the texture budget cap; never rewrites the index or
 * validation progress. Returns 1 when resident cache loaded
 * (or already resident), 0 when unavailable. */
int ac4_metal_reload_whole_game_resident(
    void (*progress)(float, void *), void *ctx);
uint32_t ac4_metal_live_pipelines(void);
/* Phase 58 crash guard: iOS memory warning / dispatch-source pressure.
 * level 1 = warning, 2 = critical. Evicts pipeline/function caches and
 * scratch state; never drops guest resources (that would break draws).
 * Log-not-abort: safe before init and from any thread. */
void ac4_metal_memory_pressure(int level);
uint32_t ac4_metal_pipeline_evictions(void);
/* Phase 29: distinct pipeline keys actually touched by draws/dispatch
 * (full key: shaders+layout+RT/DS MTL formats+state hash, constructed
 * identically in portable and Apple backends). Recorded during census
 * runs and dumped as raw Ac4PipelineKey array = pipeline_keys.bin for
 * first-launch bake. Returns total distinct count; copies up to max. */
uint32_t ac4_metal_recorded_pipeline_keys(Ac4PipelineKey *out, uint32_t max);
int ac4_metal_dump_pipeline_keys(const char *path); /* keys written, -1 err */

typedef struct { uint64_t draws, draw_indexed, dispatches, presents, maps,
                 unmaps, buffers, textures, views, shaders, states,
                 skipped_gs_hs_ds, astc_placeholders, commands,
                 tex_init_subs, tex_init_bytes;
                 /* Phase 39 real ASTC upload consumption (appended):
                  * textures whose override subs validated and were
                  * consumed (portable: counted; Apple: replaceRegion
                  * per mip/slice), subs/bytes actually consumed, and
                  * override creates rejected by validation (counted
                  * as placeholders instead, never uploaded). */
                 uint64_t astc_upload_textures, astc_upload_subs,
                          astc_upload_bytes, astc_upload_rejects;
                 /* Phase 40 ASTC view-format override (appended):
                  * overrides applied (total + per kind), supplied
                  * overrides rejected to the prior format, and
                  * views of ASTC-uploaded textures created with
                  * no override (fallback to BC-mapped/inherit).
                  * All zero in default/dry-run: no texture is
                  * uploaded there, so no view can trigger them. */
                 uint64_t astc_view_overrides, astc_view_override_srv,
                          astc_view_override_uav, astc_view_override_rtv,
                          astc_view_override_dsv, astc_view_override_rejects,
                          astc_view_fallback;
                 /* Phase 58 (appended): guest-issued attempts vs
                  * encoded, and why draws were dropped. Device
                  * 0.56 perf could not tell guest-stall from
                  * backend-drop; these counters can. */
                 uint64_t draw_attempts, indexed_attempts,
                          dispatch_attempts, skipped_no_rt,
                          skipped_no_pipeline, skipped_no_ib,
                          copy_regions, resolves, present_blits,
                          deferred_recorded, deferred_executed,
                          pressure_events, drawable_skips,
                          tex_budget_downgrades;
                 /* Phase 59 (appended): draws encoded to the
                  * swapchain fallback attachment because the guest
                  * OM state had no valid RT/DS (device 0.57:
                  * OMSet(7, array, 0) with no valid RTV in the
                  * array, ClearRTV(NULL); every video draw
                  * skipped no-RT). */
                 uint64_t fallback_rt_draws, fallback_rt_clears;
                 /* Phase 60 (appended): presents/command buffers
                  * discarded while backgrounded instead of
                  * submitted to the GPU. */
                 uint64_t background_presents, background_discards;
                 /* Phase 61: bounded GPU submission + alloc. */
                 uint64_t cb_inflight, cb_completed, cb_errors,
                          cb_timeouts, gpu_alloc_mb;
                 /* Phase 77 verdict counters (appended): class-
                  * correct placeholder binds by texture class,
                  * wrong-class guest binds replaced, structured
                  * lens binds, dispatch with a declared UAV slot
                  * left unbound by the guest (fog u0 in 0.75). */
                 uint64_t ph_depth, ph_cmp, ph_tex3d, ph_ms,
                          ph_cube, ph_array, wrong_class_binds,
                          lens_binds, uav_missing_dispatch;
                 /* Phase 78 (0.77 blue/teal): D3D write-mask
                  * remaps applied, ASTC placeholders filled
                  * neutral grey (zero ASTC = magenta), shader
                  * class/lens metadata restored from the
                  * building cache at CreateShader. */
                 uint64_t write_mask_remaps, astc_ph_filled,
                          meta_restored;
                 /* Phase81 (0.79): no async gameplay compile, no
                  * magenta placeholder pipeline. sync compiles are
                  * unseen keys built on the guest thread; failures
                  * skip the draw/dispatch and are counted here. */
                 uint64_t sync_pipe_compiles, pipe_failures,
                          placeholder_shaders, placeholder_pipelines,
                          shaders_built, cs_pipelines_built;
                 /* Phase83 (0.81, appended): 0.80 gameplay red/
                  * fps1/ram2322. pipe_cache_hits vs sync_pipe
                  * proves no-layout pipelines now cache (0.80:
                  * 982 creations/45 presents, pipes189 evict0).
                  * tex class MB + buf MB + fn_cache split the
                  * gpu total; clear_red/mask_red_only test the
                  * red-screen source (guest red clear or red-only
                  * write mask vs discarded frames tout/err);
                  * archive ok/fail proves serialize persistence. */
                 uint64_t pipe_cache_hits, tex_resident_mb,
                          tex_rt_mb, tex_sampled_mb, buf_resident_mb,
                          fn_cache, clear_red, mask_red_only,
                          archive_ok, archive_fail;
                 /* Phase84 (0.82, appended): OM/CS UAV split
                  * proof (would-clobber count), fog u0 real vs
                  * missing, cb2 loop count, drawable skipped
                  * while cb bound full (timeout leak guard). */
                 uint64_t om_uav_would_clobber_cs,
                          fog_dispatch_uav_ok,
                          fog_dispatch_uav_missing,
                          present_drawable_skipped_inflight;
                 int64_t last_fog_cb2_loop;
                 /* Phase85 (0.83, appended): cutscene pacing +
                  * preset proof. frame_*_ms over last <=120
                  * present intervals; discarded = timeout +
                  * background + drawable-skip presents. */
                 uint64_t frame_p50_ms, frame_p95_ms, frame_max_ms,
                          frame_samples, discarded_frames,
                          fog_skipped_fx, tex_mip_dropped,
                          rt_private, swap_w, swap_h;
                 /* Phase86 (0.84, appended): discriminators for
                  * the 0.83 5fps/discarded-frame collapse.
                  * bind_api = encoder bind calls actually
                  * encoded (cache hits excluded); passes =
                  * render encoders started; indices = indexed
                  * indices submitted; gpu_ms_sum/gpu_cb_n =
                  * completed CB GPU time; recipes_* = exact
                  * runtime pipeline recipes recorded/prebuilt
                  * at launch; msaa_fx = MSAA textures forced
                  * single-sample at fx0; pace_* = present
                  * backpressure waits (no discard). */
                 uint64_t bind_api_calls, render_passes,
                          indices_total, gpu_ms_sum, gpu_cb_n,
                          gpu_ms_max, recipes_recorded,
                          recipes_prebuilt, msaa_downgraded_fx,
                          pace_waits, pace_wait_ms;
                 /* Phase87 (0.85, appended): seeded generic
                  * recipe entries (from recorded keys, archive-
                  * warmed only, never live-cached under an exact
                  * key) built at launch / present in the recipes
                  * file, kept apart from exact recipes_* so the
                  * verdict never claims exact prebuild it did
                  * not do. 0.84 first session: recipes 0/0. */
                 uint64_t recipes_seeded, recipes_seed_total;
                 /* Phase92 (0.89, appended): rain CS class
                  * skipped at fx0 + sampled cb2.v[27].x loop
                  * count (16d7116c), the GPU-hang discriminator. */
                 uint64_t rain_skipped_fx;
                 int64_t last_rain_cb2_loop;
                 /* Phase93 (0.90 proof): passes 116/frame,
                  * binds 24640/frame, disc_new>presents,
                  * blits_new~0, gpu_ms_avg~5.4s, ring full
                  * x73000. attach/copy bytes = encoded
                  * Load+Store / blit volume; clear_* split
                  * restart vs coalesced clears; maps/ring
                  * judge CB update pressure. */
                 uint64_t attach_bytes, copy_bytes,
                          clear_passes, clear_coalesced,
                          ring_full_maps, present_blit_retries;
                 /* Phase93 round2: pended (not-in-pass) clears,
                  * dropped invalid clears, pass-break causes,
                  * ring overflow/backing split, placeholder SRV
                  * binds, last failed pipeline pair. */
                 uint64_t clear_pended, clear_dropped,
                          pass_break_copy, pass_break_dispatch,
                          pass_break_rt, ring_overflow_maps,
                          ring_backing_maps, placeholder_srv_binds;
                 uint32_t last_pipe_fail_vs, last_pipe_fail_ps;
                 /* Phase93 round3: CPU census counters.
                  * om_dedup = OMSet with unchanged targets;
                  * cb_stale = cb_latest resolves past the
                  * set-time snapshot (0.90 stderr x2.57M);
                  * big_ps_* = draws/indices using the 16
                  * largest deferred-lighting PS (108KB-1.1MB
                  * MSL, 425-1193 samples, census round3) --
                  * GPU-hog discriminator, counter only;
                  * lens_skip = setBytes(15) encoder-cache hits. */
                 uint64_t om_dedup, cb_stale_resolves,
                          big_ps_draws, big_ps_indices,
                          lens_setbytes_skipped;
                 /* Phase93 round4: big_ps quad (<=6 verts/idx,
                  * fullscreen shadow-resolve shape) vs geo;
                  * attach load/store split + Load-action pass
                  * count (DontCare candidate upper bound,
                  * semantics unproven) + MRT/DS-only passes. */
                 uint64_t big_ps_quad_draws, big_ps_geo_draws,
                          attach_load_bytes, attach_store_bytes,
                          load_action_passes, mrt_passes,
                          ds_only_passes;
                 /* Round5: giant CSM shadow-resolve PS creates
                  * (same top16 list as big_ps draws). Menu
                  * harness: 0 created at any ShadowQuality;
                  * scene creation/draw split judges whether
                  * ShadowQuality=0 removes the class. */
                 uint64_t shadow_ps_creates;
                 /* Phase93 round6 load_ms split (appended):
                  * sync pipeline compile time, texture
                  * replaceRegion upload time, commit semaphore
                  * wait, and backend-mutex wait (every public
                  * entry serializes on one recursive mutex, so
                  * streaming creates block draw encode). */
                 uint64_t sync_pipe_us, sync_pipe_max_us;
                 uint64_t tex_upload_us, tex_upload_max_us;
                 uint64_t commit_wait_us, commit_wait_max_us;
                 uint64_t lock_wait_us, lock_wait_max_us;
                 /* Round7 RAM split (appended): live resource
                  * counts vs cumulative creates, destroys,
                  * live ASTC placeholders (astc_ph cumulative
                  * creates cannot judge resident grey), fixed
                  * backend MB (ring+placeholders+swap+ovf),
                  * buffer 64KB-pad MB inside buf, archive add
                  * failures (err was ignored), distinct failed
                  * pipeline keys + first failed pair (last pair
                  * alone cannot identify pipe_fail=2), pressure
                  * MB actually freed, nextDrawable wait. */
                 uint64_t live_buf, live_tex, live_view,
                          live_state, live_shader, destroys,
                          astc_ph_live, fixed_mb, ovf_mb,
                          buf_pad_mb, arch_add_fail,
                          pipe_fail_distinct, pressure_freed_mb,
                          drawable_wait_us, drawable_wait_max_us;
                 uint32_t first_pipe_fail_vs, first_pipe_fail_ps;
                 /* Round8 content correctness (appended): guest
                  * clear colour census (white/blue/black fullscreen
                  * vs grey placeholder geometry), nonzero depth-bias
                  * draws, strip-cut splits, adjacency/patch draws
                  * skipped instead of garbage fallback, depth
                  * copies/resolves encoded (were skipped), BC sRGB
                  * creates sampled via linear ASTC placeholder. */
                 uint64_t clear_white, clear_blue, clear_black,
                          depth_bias_draws, strip_cut_draws,
                          strip_cut_splits, adj_patch_skipped,
                          depth_copies, srgb_bc_creates;
                 /* Round10 building/archive/recipes (appended):
                  * archive_bytes = serialized archive size (was
                  * unknown; 28 whole-archive writes per build),
                  * arch_add_ok/serialize_us/skipped judge the
                  * dirty-gated serialize, fn_compile_* = MSL
                  * library compiles (archive does NOT cache
                  * these; prebuild re-parses source), build_us/
                  * prebuild_us = launch building cost split,
                  * recipes_exact_total vs walked cap1024 +
                  * dupes compacted, cmp_sampler_lod = comparison
                  * samplers created with lodMaxClamp>0 (sample_c_lz
                  * LOD0 proof: shadow atlas mips1 + clamp0 = moot),
                  * gs/hs_ds fallback draws split (old
                  * skipped_gs_hs_ds counted draws that DREW). */
                 uint64_t archive_bytes, arch_add_ok,
                          archive_serialize_us,
                          archive_serialize_skipped,
                          fn_compile_n, fn_compile_us,
                          build_shaders_us, prebuild_recipes_us,
                          recipes_exact_total, recipes_dupes,
                          cmp_sampler_lodmax_gt0,
                          gs_fallback_draws, hs_ds_fallback_draws;
                 uint32_t first_gs_fnv, first_hs_ds_fnv;
                 /* Round13 pass census (appended, counters
                  * only): draws-per-pass histogram at encoder
                  * end, pass kind split, DS-only atlas split
                  * (>=4Mpix shadow-atlas shape vs small),
                  * post-quad passes (1 color RT, exactly one
                  * <=6-vert draw: post/composite shape), RT
                  * size buckets by pixels, DontCare candidate
                  * upper bound (Load pass whose first draw is
                  * a full-viewport unscissored quad; blend/
                  * discard/depth may still read, so candidate
                  * only, load/store actions unchanged),
                  * redundant encoder-state re-applies the bc
                  * cache already absorbs, sample-mask census
                  * (guest mask stored but Metal has no dynamic
                  * sample-mask encoder state, so non-full
                  * draws are the ignored-mask exposure), and
                  * index-buffer resolution cache hits. */
                 uint64_t pass_empty, pass_1draw, pass_2_8,
                          pass_9_64, pass_65p, pass_clear_only,
                          pass_color_ds, pass_color_nods,
                          pass_fallback, pass_msaa,
                          ds_only_atlas, ds_only_small,
                          ds_only_atlas_draws,
                          ds_only_atlas_indices,
                          quad_draws, post_quad_passes,
                          rt_le256, rt_le512, rt_le1024,
                          rt_le2048, rt_gt2048,
                          dontcare_cand_passes,
                          dontcare_cand_bytes,
                          red_pso, red_depth, red_raster,
                          red_blend_vp_sc, red_bind_buf,
                          red_bind_tex, red_bind_samp,
                          sample_mask_changes,
                          sample_mask_redundant,
                          sample_mask_nonfull,
                          sample_mask_zero,
                          ib_cache_hits, ib_cache_misses;
                 /* Round14 geometry/streaming (appended):
                  * vertex/instance census + topology split,
                  * strip-cut scan outcome (clean = no alloc/
                  * copy, exact prior single draw), dynamic
                  * VB/IB WRITE_DISCARD ring renaming (was
                  * backing overwrite under in-flight draws),
                  * map-type census, ring allocation volume,
                  * UpdateSubresource rename vs backing (CB
                  * update after Map was lost: draw bound the
                  * stale ring slice, update wrote backing),
                  * texture Map direct upload (was staging
                  * double-copy), texture create class/bytes
                  * + mip-chain split (residency/streaming),
                  * sampler LOD-bias/aniso/comparison creates
                  * (bias has no Metal equivalent: counted),
                  * per-draw Res cache hits (hash lookups
                  * avoided for CB/VB/state/shader). */
                 uint64_t geo_verts, geo_instances,
                          geo_instanced, geo_zero,
                          topo_point, topo_line, topo_strip,
                          topo_tri, topo_other,
                          strip_scan_clean, strip_scan_indices,
                          strip_huge,
                          dyn_discard_vb, dyn_discard_ib,
                          dyn_discard_big, map_read,
                          map_nooverwrite, map_write,
                          ring_alloc_bytes, ring_seg_switches,
                          upd_buf, upd_buf_bytes, upd_rename,
                          upd_backing, upd_tex, upd_tex_bytes,
                          tex_map, tex_map_bytes, tex_map_direct,
                          tex_create_sampled, tex_create_rt_ds,
                          tex_create_dynamic,
                          tex_create_sampled_bytes,
                          tex_create_rt_ds_bytes,
                          tex_mipchain_sampled,
                          tex_single_mip_sampled,
                          sampler_lod_bias, sampler_aniso,
                          sampler_cmp_create,
                          res_cache_hits;
                 /* Round16 scene census (appended, counters
                  * only): encoded draws/indices by shader
                  * class parsed from the MSL RDEF header
                  * (water/ocean, clutter=vegetation,
                  * particle/sprite, reflection/SSR,
                  * G-buffer inputs, terrain), PS color-
                  * output count vs bound RTs (MRT mismatch
                  * = PS writes color(n) with no attachment
                  * n: D3D11 discards, Metal pipeline/pass
                  * may reject -- exposure first), draw-size
                  * and instance buckets (LOD/culling shape),
                  * cull/depth/blend state census
                  * (double-sided vegetation, transparent
                  * water/particles), and the never-
                  * forwarded MinLOD/indirect/SO/predication
                  * surface. Window deltas judge per frame. */
                 uint64_t cls_water_draws, cls_water_indices,
                          cls_clutter_draws, cls_clutter_indices,
                          cls_particle_draws, cls_particle_indices,
                          cls_reflect_draws, cls_reflect_indices,
                          cls_gbuffer_draws, cls_gbuffer_indices,
                          cls_terrain_draws, cls_terrain_indices,
                          ps_out1_draws, ps_out2_draws,
                          ps_out34_draws, mrt_mismatch_draws,
                          mrt_mismatch_fallback,
                          draw_sz_le100, draw_sz_le1k,
                          draw_sz_le10k, draw_sz_big,
                          inst_2_16, inst_17_256, inst_big,
                          cull_none_draws, cull_front_draws,
                          cull_back_draws, depth_off_draws,
                          depth_nowrite_draws, blend_on_draws,
                          minlod_set, minlod_nonzero, minlod_get,
                          unfwd_draw_auto, unfwd_draw_indirect,
                          unfwd_dispatch_indirect, unfwd_so_targets,
                          unfwd_copy_structure, unfwd_predication;
                 /* Round17 compute census (appended): encoded
                  * dispatches/threads by CS class (66 census:
                  * fog8 rain19 ssr5 blur4 depthdown3
                  * shadowmap6 other21; SSAO is PS231, no CS),
                  * group/thread totals, tg buckets, zero-group
                  * no-ops, clamp/shrink exposure, same-encoder
                  * UAV hazard barriers (D3D11 Dispatch is
                  * sequential; Metal compute encoder needs an
                  * explicit memory barrier between dependent
                  * dispatches), UAV tex/buf + SRV buf binds,
                  * view-subrange lens clamps, real bufinfo
                  * counts, CSSetUAV initial-count exposure
                  * (append/consume census 0). */
                 uint64_t cs_fog_disp, cs_fog_threads,
                          cs_rain_disp, cs_rain_threads,
                          cs_ssr_disp, cs_blur_disp,
                          cs_depthdown_disp, cs_shadow_disp,
                          cs_other_disp, cs_other_threads,
                          cs_groups_total, cs_threads_total,
                          cs_tg_le64, cs_tg_le256, cs_tg_le512,
                          cs_tg_big, cs_zero_groups,
                          cs_groups_clamped, cs_tg_shrunk,
                          cs_hazard_barriers, cs_hazard_none,
                          cs_uav_tex_binds, cs_uav_buf_binds,
                          cs_srv_buf_binds, cs_lens_view_clamp,
                          cs_bufinfo_real, cs_uav_init_counts;
                 /* Round18 texture formats/ASTC/sampler/mips/
                  * residency: BC family create census (BC5 =
                  * normal-map class; enumeration proved game
                  * normals are BC1, so BC5>0 is new data),
                  * typeless BC, ASTC sRGB views actually
                  * bound, ASTC block census, unknown DXGI
                  * creates (BGRA placeholder), GenerateMips
                  * outcome split, sampler aniso truth
                  * (filter-aniso vs MaxAnisotropy field on a
                  * non-aniso filter, which D3D ignores and
                  * Metal was honouring at up to 16x),
                  * min/max reduction filters + LOD-bias sign
                  * (no Metal equivalent: exposure), cube/
                  * 1D/3D creates, GENERATE_MIPS and
                  * RESOURCE_CLAMP misc census. */
                 uint64_t bc1_creates, bc2_creates, bc3_creates,
                          bc4_creates, bc5_creates, bc6_creates,
                          bc7_creates, bc_typeless_creates,
                          astc_srgb_views, astc_block4_creates,
                          astc_block6_creates, unknown_fmt_creates,
                          genmips_calls, genmips_encoded,
                          genmips_skip, genmips_srgb,
                          genmips_view_subset,
                          sampler_aniso_true,
                          sampler_aniso_suppressed,
                          sampler_minmax, sampler_bias_neg,
                          sampler_bias_pos, tex_cube_creates,
                          tex1d_creates, tex3d_creates,
                          tex_genmips_misc, tex_res_clamp_misc;
                 /* Round19 vertex/layout/index/instancing/
                  * tess-GS/topology/viewport/scissor/raster/
                  * blend/depth census (appended). Layout
                  * creates: APPEND_ALIGNED_ELEMENT elems
                  * (were clamped to offset 2047), per-
                  * instance elems/step>1, approx (size-
                  * correct packed/typeless/sRGB) vs unknown
                  * vertex formats (were Float4 16B reads),
                  * slot>=16 (merged onto 15), >31 elems
                  * (truncated), mixed per-vertex/per-
                  * instance class on one slot. State
                  * creates: DepthClipEnable off (parsed,
                  * never applied/counted; Metal iOS has
                  * no depth-clamp encoder state), wire-
                  * frame, cull-none, scissor-on, MSAA/AA-
                  * line raster words (never parsed),
                  * alpha-to-coverage, independent blend,
                  * dual-source factors, stencil-on.
                  * Draws: multi-viewport/scissor (only
                  * [0] applied), negative viewport origin,
                  * partial depth range, partial scissor,
                  * empty/off-target scissor skips (was
                  * stale scissor), depth-clip-off draws,
                  * IB format split, negative baseVertex,
                  * nonzero startInstance, GS fallback by
                  * topology, adjacency vs patch skips +
                  * patch control points, layout slot with
                  * no valid VB (was stale bind, now
                  * placeholder), stride 0/>2048/<layout
                  * need, zero-count draw no-ops (was
                  * pipeline compile + 0-count encode). */
                 uint64_t layout_creates, layout_elems,
                          layout_append, layout_inst_elems,
                          layout_step_gt1, layout_approx_fmt,
                          layout_unknown_fmt, layout_slot_ge16,
                          layout_elem_gt31, layout_mixed_class,
                          raster_depthclip_off, raster_wireframe,
                          raster_cull_none, raster_scissor,
                          raster_msaa_line, blend_a2c,
                          blend_indep, blend_dual_src,
                          depth_stencil_on, vp_multi, vp_neg,
                          vp_zpartial, sc_multi, sc_partial,
                          sc_empty_skip, depthclip_off_draws,
                          ib16_draws, ib32_draws, ib_other_draws,
                          base_vtx_neg, start_inst_nz,
                          gs_point_draws, gs_line_draws,
                          gs_tri_draws, adj_skip19, patch_skip,
                          patch_ctrl_pts, vb_missing_bind,
                          stride_zero, stride_big,
                          stride_lt_need, zero_draw_skip;
                 /* Round20 deferred/state-cache/COM/query/
                  * fence/Map (appended). Deferred: finish/
                  * empty/immediate-finish (was: immediate ctx
                  * state reset), execute cmds replayed,
                  * unknown-list + execute-on-deferred (was:
                  * encoded early), restore-state executes,
                  * record-cap truncations (was silent whole-
                  * log clear), max list cmds. State cache:
                  * depth/sampler MTL state hit/miss/distinct/
                  * cap-bypass (D3D11 runtime dedups identical
                  * state descs; every create made a new MTL
                  * state). COM: singleton device/context
                  * returns now AddRef'd (was ref leak toward
                  * 0). Query: creates by D3D11_QUERY class,
                  * Begin/End/GetData, not-ready S_FALSE,
                  * DO_NOT_FLUSH, GetDataSize calls (was size
                  * 0 + zero data: occlusion read fully
                  * occluded, event BOOL false, disjoint freq
                  * 0). Fence: EnqueueSetEvent signalled/
                  * invalid (was never signalled = guest wait
                  * hang), Flush, WaitForVBlank. Map:
                  * DO_NOT_WAIT, invalid type, deferred-ctx
                  * maps + bad type there, texture slice>0
                  * (was mip=sub%levels, slice ignored),
                  * buffer sub!=0, unknown flags. */
                 uint64_t def_finish, def_finish_empty,
                          def_finish_immediate, def_replay_cmds,
                          def_execute_unknown,
                          def_execute_on_deferred, def_restore,
                          def_log_trunc, def_list_max_cmds,
                          state_cache_hit, state_cache_miss,
                          state_cache_distinct,
                          state_cache_bypass,
                          com_dev_addref, com_ctx_addref,
                          q_create_event, q_create_occ,
                          q_create_ts, q_create_disjoint,
                          q_create_pipe, q_create_pred,
                          q_create_other, q_begin, q_end,
                          q_getdata, q_getdata_notready,
                          q_getdata_noflush, q_datasize,
                          fence_enqueue, fence_signaled,
                          fence_invalid, flush_calls,
                          wait_vblank,
                          map_do_not_wait, map_invalid_type,
                          map_deferred, map_deferred_badtype,
                          map_tex_slice, map_buf_sub,
                          map_unknown_flags;
                 /* Round21 DXGI swapchain/present/output
                  * (appended). Create: zero w/h (was 1x1
                  * clamp), MSAA sample>1 (backend forces 1),
                  * flip effect, tearing/mode-switch flags,
                  * format bucket. Present: sync bucket
                  * (0/1/2-4/>4 invalid), TEST/DO_NOT_WAIT/
                  * ALLOW_TEARING/unknown flags (all dropped),
                  * TEST-occluded returns, DO_NOT_WAIT would-
                  * still-drawing at bound2, tearing flag
                  * invalid (sync!=0 or no swapchain flag).
                  * Resize/fullscreen/GetBuffer/frame-stats/
                  * containing-output/mode-list/window-assoc/
                  * frame-latency/offer-reclaim census;
                  * drawable format mismatch (was log-only,
                  * dirty cleared = permanent stale) + crop
                  * (min-size copy), adapter/output/factory
                  * singleton reuse, unhandled DXGI outs. */
                 uint64_t swap_create, swap_create_zero,
                          swap_create_msaa, swap_create_flip,
                          swap_create_tearing,
                          swap_create_modeswitch,
                          swap_fmt_rgba, swap_fmt_bgra,
                          swap_fmt_srgb, swap_fmt_other,
                          pres_sync0, pres_sync1, pres_sync_gt1,
                          pres_sync_invalid, pres_flag_test,
                          pres_flag_donotwait, pres_flag_tearing,
                          pres_flag_unknown, pres_test_occluded,
                          pres_would_still, pres_tearing_invalid,
                          swap_resize, swap_resize_zero,
                          swap_resize_fmt, swap_resize_bufcount,
                          swap_resize_flags, swap_resize_target,
                          swap_fullscreen_set, swap_fullscreen_get,
                          swap_getbuffer, swap_getbuffer_bad,
                          swap_framestats, swap_containing,
                          output_mode_list, output_mode_cap,
                          output_closest, factory_assoc_set,
                          factory_assoc_get, factory_iscurrent,
                          latency_set, latency_get, latency_value,
                          offer_calls, reclaim_calls,
                          drawable_fmt_mismatch, drawable_crop,
                          dxgi_singleton_reuse, dxgi_other;
                 /* 0.93 prebuild/cache (appended): pass
                  * descriptor template reuse, vertex
                  * descriptor cache, functions kept after
                  * bake, live pipeline cap in effect. */
                 uint64_t pass_desc_reuse, pass_desc_new,
                          vtx_desc_hit, vtx_desc_miss,
                          fn_kept_after_bake, pipe_cap;
                 /* 0.97 segment/fault (appended) */
                 uint64_t seg_commits, seg_discards,
                          fault_cb_ops, fault_isolate_level,
                          quarantine_keys, quarantine_skips,
                          poison_stale_ignored,
                          present_cb_errors, cs_bind_calls,
                          cs_ph_binds, copy_break_skipped,
                          attach_stencil_bytes;
                 /* 0.99 (appended): GPU-saturation frame skip,
                  * learned DontCare load, fragment-pixel census,
                  * top-PS by RT pixels (snapshot-filled). */
                 uint64_t skip_frames, skip_draws,
                          dc_load_passes, dc_load_bytes,
                          dc_learned, dc_unlearned,
                          pass_pixels, quad_pixels;
                 uint64_t ps_top_fnv[4], ps_top_mpix[4];
                 /* 1.00 phase101 (appended): learned store
                  * DontCare (overwrite-unread x2), stencil-unused
                  * sig DontCare, bind-plan skip, fault top key. */
                 uint64_t store_dc_passes, store_dc_bytes,
                          store_learned, store_unlearned,
                          store_waste_passes, store_waste_bytes,
                          stencil_dc_passes, stencil_dc_bytes,
                          stencil_learned, stencil_unlearned,
                          bind_plan_skip, bind_plan_miss,
                          ph_srv_cache_hits,
                          fault_distinct, fault_top_repeat,
                          fault_top_key;
                 /* phase102 local (appended): ring slice
                  * bound in a later CB than its alloc frame
                  * now marks its segment inflight for that
                  * CB (bind_touches / bind_seg_new = seg not
                  * already touched this CB); VB/IB partial
                  * Map renamed-with-copy only while the GPU
                  * lags (noov_rename_lag), backing maps
                  * while lagging counted (noov_backing_lag). */
                 uint64_t ring_bind_touches, ring_bind_seg_new,
                          noov_rename_lag, noov_backing_lag,
                          noov_rename_bytes;
                 /* phase103 (appended): vertex-fetch OOB
                  * guard (see ac4_metal_vb_capacity). */
                 uint64_t vb_oob_skip, vb_oob_excess,
                          ib_scan_indices, ib_unscanned,
                          inst_oob_skip;
                 /* phase104 (appended): top PS by drawn
                  * indices (snapshot-filled, k indices). */
                 uint64_t ps_idx_top_fnv[4], ps_idx_top_k[4];
                 /* phase105 1.04 (appended): IB span cache
                  * hits/misses/indices not rescanned, skip
                  * triggered by discard evidence, skip-frame
                  * Map ring bypasses. */
                 uint64_t ib_span_hit, ib_span_miss,
                          ib_span_saved, skip_trig_disc,
                          skip_map_bypass;
                 /* phase106 1.05 (appended): fault top-key
                  * quarantine candidate hits/adds, circular
                  * op-ring overwrites (no memmove). */
                 uint64_t qtop_hits, qtop_added, op_ring_wraps;
                 uint64_t skip_budget_frames, skip_budget_set;
                 uint64_t pad_trim_buffers, pad_trim_saved_kb;
                 uint64_t skip_hold_frames, skip_hold_release;
                 /* phase111 1.10: skip-hold entries + last
                  * big-frame CB gpu ms (passes>=16) + tiny-CB
                  * completions that used to reset the gate. */
                 uint64_t skip_hold_entries, frame_gpu_ms_last,
                          tiny_cb_completions;
                 /* phase112 1.11: inert skip frame counters. */
                 uint64_t skip_clear_pended, skip_cb_dropped,
                          skip_hold_reentry, skip_hold_max;
                 /* phase113 1.12 log100k: worst big CB named,
                  * first error cause, encode CPU, torn-blit
                  * guard, stale present age. Counters only. */
                 uint64_t log113_worst_gpu_ms, log113_worst_seq,
                          log113_worst_present, log113_worst_passes,
                          log113_worst_draws, log113_worst_attach_mb,
                          log113_worst_binds, log113_first_err_present,
                          log113_first_err_code, log113_first_err_topkey,
                          log113_encode_us, log113_encode_calls,
                          log113_torn_blit_skipped,
                          log113_last_blit_present,
                          log113_frame_committed,
                          log113_frame_discarded;
                 /* phase116 whole-game resident cache. */
                 uint64_t wg_cache_count, wg_cache_mb,
                          wg_adopted, wg_evicted;
                 /* phase118: wg adoption miss reasons + bytes,
                  * resident reloads, map-coalesce opportunity
                  * (counters only), bind-plan CB-always binds. */
                 uint64_t wg_miss_mips, wg_miss_fmt, wg_miss_dims,
                          wg_miss_noentry, wg_adopt_bytes,
                          wg_resident_reloaded, wg_pressure_evicted,
                          map_coalesce_opp, map_coalesce_bytes,
                          bind_plan_cb_binds;
                 /* phase231 (1.18 scene traffic, counters
                  * only): worst-CB composition beyond
                  * passes/draws/attach/binds (indices,
                  * dispatch, copy, pass pixels, maps, ring
                  * KB, top op key by indices) + bind split
                  * by class + Map rename/backing bytes, so
                  * one run names which traffic class the
                  * seconds-long GPU CB actually carries.
                  * 1.18 worst CB 111 passes/899 draws/
                  * 139MB attach/11502 binds gpu7138ms with
                  * encode only 4-17ms/pf: CPU bind/map
                  * encode cannot explain GPU seconds, and
                  * 139MB attach is ~ms of bandwidth, so
                  * the hog class (vertex indices vs pass
                  * pixels vs copy/dispatch vs one shader
                  * pair) was unproven. No behaviour change. */
                 uint64_t log231_worst_indices,
                          log231_worst_dispatch,
                          log231_worst_copy_mb,
                          log231_worst_passpix_k,
                          log231_worst_maps,
                          log231_worst_ring_kb,
                          log231_worst_topkey,
                          log231_worst_top_draws,
                          log231_worst_top_indices,
                          bind_buf_calls, bind_tex_calls,
                          bind_samp_calls,
                          map_rename_bytes, map_backing_bytes;
                 /* phase356 (appended): depth-unused sig
                  * DontCare, mirror of stencil-unused.
                  * Hamza: keep the passes, speed them up.
                  * 1.19 census cds7807 color+DS passes,
                  * depthoff47632 draws, depth load was
                  * unconditional Load (clear aside) while
                  * stencil-unused DontCare already saved
                  * 3611 passes/793MB on a 1-byte plane;
                  * depth plane is 4 bytes. */
                 uint64_t depth_dc_passes, depth_dc_bytes,
                          depth_learned, depth_unlearned;
                 /* phase360 (appended): compute-encoder
                  * desired-state bind cache (render bc
                  * cache phase72/86, compute never had
                  * one: every dispatch re-encoded all
                  * CB/SRV/sampler/UAV/placeholder binds
                  * and re-resolved every handle for the
                  * placeholder scan). Actual encodes /
                  * cache hits; final state identical. */
                 uint64_t cs_bind_encodes, cs_bind_hits;
                 /* phase361 (appended): existing handle
                  * overwritten/repointed by a create or
                  * alias without release. res_gen bumped
                  * only on release, so a bind-plan hit
                  * (hash = handle values) skipped SRV/
                  * class-placeholder rebind and kept the
                  * stale, possibly wrong-class texture
                  * bound (err10-13 fault class); cached
                  * Res slots likewise served the old
                  * object. Count of such replaces. */
                 uint64_t res_replaces;
                 /* phase363 (appended): VB cached-Res use.
                  * vb[].res (owner) cached at CT_VB set
                  * round14, cleared release/replace, but
                  * apply VB loop + fetch guard slot_cap
                  * still buf_of(h) per draw (find_res +
                  * view recursion) for non-ring VBs.
                  * Cached owner buf/bdesc identical;
                  * hits = draws/guard slots served. */
                 uint64_t vb_res_cache_hits;
                 /* phase364 (appended): EffRT resolved-tex
                  * reuse. effective_rt tex_of'd every RT/DS
                  * per draw, then pipeline/pass_matches/
                  * ensure/apply tex_of'd the same handles
                  * again (~4x/draw). Resolved once, carried
                  * in EffRT; count = draws served. */
                 uint64_t eff_tex_reuse;
                 /* phase365 (appended): sampler Res cache.
                  * Sampler state re-resolved find_res per
                  * declared slot on every bind-plan miss,
                  * class-placeholder scan and dispatch
                  * (CS loop: all 16 slots/dispatch) although
                  * sets << draws. Cached at CT_SAMPLER set,
                  * cleared release/replace like om_uav. */
                 uint64_t samp_res_cache_hits, samp_res_cache_miss;
                 /* phase366 (appended): SRV Res+owner cache.
                  * bind_srv_sampler tex_of+buf_of+
                  * buf_view_offset did 3-5 finds per
                  * declared slot on every bind-plan miss,
                  * class loops re-tex_of'd the same slots,
                  * CS loop all 31 slots/dispatch. Cached
                  * at CT_SRV set, cleared release/replace
                  * like om_uav/sampler; view-owner falls
                  * back to tex_of/buf_of recursion. */
                 uint64_t srv_res_cache_hits, srv_res_cache_miss;
                 /* phase368 (appended): CS UAV Res+owner
                  * cache. Dispatch UAV loop/bufinfo/class
                  * loops/fog check tex_of+buf_of+
                  * buf_view_offset per slot per dispatch;
                  * OM UAV/SRV/sampler cached, CS UAV
                  * never did. Cached at CT_UAV set,
                  * cleared release/replace. */
                 uint64_t cs_uav_cache_hits, cs_uav_cache_miss;
                 /* phase370 (appended): RT/DSV Res+owner
                  * cache. effective_rt tex_of'd up to
                  * 8 RTV + DSV (1-2 finds each) on every
                  * draw although targets change per pass
                  * (113 passes vs 1084 draws worst CB);
                  * SRV/UAV/sampler cached, RT never did.
                  * Lazy-filled, cleared release/replace,
                  * tex derived fresh from Res each draw. */
                 uint64_t rt_res_cache_hits, rt_res_cache_miss;
                 /* phase371 (appended): cached res_key for
                  * pending-clear + CS hazard scans. Draw
                  * scan res_key'd 192 VS/PS SRV + OM UAV
                  * slots (find_res each) whenever a clear
                  * was pending, dispatch clear scan did
                  * it twice per hit, CS hazard scan up to
                  * 96 slots every dispatch, although
                  * SRV/OM/CS UAV Res are cached (362/
                  * 366/368). Key derived from cached Res,
                  * miss = exact prior res_key. */
                 uint64_t clear_res_cache_hits;
                 /* phase372 (appended): pipeline-key
                  * derived cache. pipeline_for_ctx
                  * re-hashed blend words and re-derived
                  * layout need[16] from elems on every
                  * draw (1084 draws worst CB) although
                  * words/elems are set once at create
                  * on a fresh Res and never mutated.
                  * Derived values now cached in the Res
                  * itself, so release/replace (new Res)
                  * can never serve stale; stride census
                  * + eff hash still per draw exact. */
                 uint64_t pipe_hash_cache_hits,
                          pipe_hash_cache_miss;
                 /* phase373 (appended): eff-stride
                  * state_fnv cache in Ctx. pipeline_
                  * for_ctx still ran the 16-slot eff
                  * loop + stride census + hash_words
                  * (eff,16) on every draw although
                  * consecutive draws repeat blend/
                  * layout/strides; final state_fnv +
                  * census deltas now cached keyed by
                  * blend/layout Res identity (held
                  * ResPtr, handle reuse cannot serve
                  * stale) + exact strides[16]. Hit
                  * replays identical census deltas. */
                 uint64_t eff_hash_cache_hits,
                          eff_hash_cache_miss;
                 /* phase374 (appended): layout guard/
                  * used-mask derived cache. apply_
                  * render_state re-walked layout elems
                  * for used19 and fetch_oob_guard
                  * re-derived need_v/need_i/step_i
                  * (vertex_format+bytes+dxgi bytes+
                  * append tracking per elem) on every
                  * draw although elems are set once
                  * at create on a fresh Res, append-
                  * resolved before publish, and never
                  * mutated after. Derived arrays now
                  * cached in the Res itself (phase372
                  * class, dies with Res); slot caps/
                  * verdicts still per draw exact. */
                 uint64_t guard_cache_hits,
                          guard_cache_miss;
                 /* phase375: GS/HS shader Res cache */
                 uint64_t gshs_cache_hits,
                          gshs_cache_miss;
                 /* phase376: shader class-slot mask cache */
                 uint64_t class_mask_cache_hits,
                          class_mask_cache_miss;
                 /* phase377: note_tex_read repeat cache */
                 uint64_t tex_read_cache_hits,
                          tex_read_cache_miss;
                 /* phase377: overflow-chunk bind verdict cache */
                 uint64_t ovf_bind_cache_hits,
                          ovf_bind_cache_miss;
                 /* phase378: per-PS census slot cache */
                 uint64_t ps_census_cache_hits,
                          ps_census_cache_miss;
                 /* phase379: PS UAV plan skip on bind-plan hit */
                 uint64_t uav_plan_skip, uav_plan_miss;
                 /* phase380: VB plan skip on bind-plan hit */
                 uint64_t vb_plan_skip, vb_plan_miss;
                 /* phase381: CB plan skip, identical inputs */
                 uint64_t cb_plan_skip, cb_plan_miss;
                 /* phase383: fixed-state plan skip */
                 uint64_t fx_plan_skip, fx_plan_miss;
                 /* phase384: last-PSO plan skip */
                 uint64_t pso_plan_skip, pso_plan_miss;
                 /* phase385: fetch-guard cap plan skip */
                 uint64_t guard_plan_skip, guard_plan_miss;
                 /* phase386: set-time re-resolve skip */
                 uint64_t set_res_skip, set_res_miss;
                 /* phase387: effective-RT plan skip */
                 uint64_t eff_plan_skip, eff_plan_miss;
                 /* phase388: CS bind-plan skip */
                 uint64_t cs_plan_skip, cs_plan_miss;
                 /* phase389: CS tail-plan skip */
                 uint64_t cstail_plan_skip, cstail_plan_miss;
                 /* phase390: draw clear-scan skip */
                 uint64_t clr_scan_skip, clr_scan_miss;
                 /* phase382: bind-plan generation shortcut */
                 uint64_t bp_gen_skip, bp_gen_miss;
                 /* phase379: recorded-key cache */
                 uint64_t rec_key_cache_hits,
                          rec_key_cache_miss;
                 /* phase391 (appended): present-source
                  * logging (zero-counter undo of phases
                  * 357/358/359/362/367 + this). Bounded
                  * AC4PRES391 lines naming the presented
                  * RT/texture; last-source identity kept
                  * here so every census names it too.
                  * Logging only, no behaviour change. */
                 uint64_t pres_src_logs, pres_src_changes,
                          pres_src_torn_presents,
                          pres_src_last_h, pres_src_last_uid,
                          pres_src_last_fmt, pres_src_last_w,
                          pres_src_last_hgt;
                 /* phase392: IB span front cache */
                 uint64_t ib_span_front_hits,
                          ib_span_front_miss;
                 /* phase393: dispatch clear-scan skip */
                 uint64_t cs_clr_scan_skip,
                          cs_clr_scan_miss;
                 /* phase394: quarantine verdict cache */
                 uint64_t q_plan_skip,
                          q_plan_miss;
                 /* phase395: VB-min scan skip */
                 uint64_t vbmin_plan_skip,
                          vbmin_plan_miss;
                 /* phase396: scene-census state no-copy */
                 uint64_t scene_state_nocopy,
                          scene_state_miss;
                 /* phase397: eff pending-clear verdict cache */
                 uint64_t eff_clr_plan_skip,
                          eff_clr_plan_miss;
                 /* phase398: scissor-empty verdict cache */
                 uint64_t sc19_plan_skip,
                          sc19_plan_miss;
                 /* phase399: layout state no-copy */
                 uint64_t layout_state_nocopy,
                          layout_state_miss;
                 /* phase400: placeholder 14/15 plan */
                 uint64_t ph1415_plan_skip,
                          ph1415_plan_miss;
                 /* phase401: CS hazard verdict cache */
                 uint64_t hz_plan_skip,
                          hz_plan_miss;
                 /* phase402: cb_latest Res no-copy */
                 uint64_t cb_latest_nocopy,
                          cb_latest_miss;
                 /* phase403: fx-plan generation shortcut */
                 uint64_t fx_gen_skip,
                          fx_gen_miss;
                 /* phase404: shader Res no-copy at draw */
                 uint64_t sh_res_nocopy,
                          sh_res_miss;
                 /* phase405: UAV-plan generation shortcut */
                 uint64_t uav_gen_skip,
                          uav_gen_miss;
                 /* phase406: PSO layout/blend Res no-copy */
                 uint64_t pso_res_nocopy,
                          pso_res_miss;
                 /* phase407: eff-plan generation shortcut */
                 uint64_t eff_gen_skip,
                          eff_gen_miss;
                 /* phase408: IB Res no-copy at indexed draw */
                 uint64_t ib_res_nocopy,
                          ib_res_miss;
                 /* phase409: PSO-plan generation shortcut */
                 uint64_t pso_gen_skip,
                          pso_gen_miss;
                 /* phase410: VB-plan generation shortcut */
                 uint64_t vb_gen_skip,
                          vb_gen_miss;
                 /* phase410: VB Res no-copy at draw/guard */
                 uint64_t vb_res_nocopy,
                          vb_res_miss;
                 /* phase412: sampler Res no-copy */
                 uint64_t samp_res_nocopy,
                          samp_res_miss;
                 /* phase413: guard-plan generation shortcut */
                 uint64_t guard_gen_skip,
                          guard_gen_miss;
                 /* phase415: 1.21 swap-write census
                  * (logging only). pres391 proved the
                  * presented source never changes, so
                  * glyph/cyan/staircase corruption is
                  * inside swap contents or a stale
                  * tornskip drawable. Count swap-attached
                  * passes by load action, blits whose
                  * last swap pass loaded DontCare, blits
                  * with no swap write this frame, and
                  * blits within 2 presents of a faulted
                  * CB, to name the sink before any fix. */
                 uint64_t swap415_pass_load,
                          swap415_pass_clear,
                          swap415_pass_dc,
                          swap415_blit_dc,
                          swap415_blit_nowrite,
                          swap415_blit_faultnear,
                          swap415_torn_dc,
                          swap415_last_passes;
                 /* phase416: CB-plan generation shortcut */
                 uint64_t cb_gen_skip,
                          cb_gen_miss;
                 /* phase417: scene-census verdict cache */
                 uint64_t scene_verdict_skip,
                          scene_verdict_miss;
                 /* phase418: CS-plan generation shortcut */
                 uint64_t cs_gen_skip,
                          cs_gen_miss;
                 /* phase419: SRV Res+owner no-copy */
                 uint64_t srv_res_nocopy,
                          srv_res_nocopy_miss;
                 /* phase420: strip-cut ranges no-copy */
                 uint64_t strip_nocopy,
                          strip_nocopy_idx;
                 /* phase421: strip ranges stack-first */
                 uint64_t strip_range_stack,
                          strip_range_heap;
                 /* phase422: CS UAV Res+owner no-copy */
                 uint64_t cs_uav_res_nocopy,
                          cs_uav_res_nocopy_miss;
                 /* phase423: fx depth/raster Res no-copy */
                 uint64_t fx_res_nocopy,
                          fx_res_nocopy_miss;
                 /* phase424: CS shader Res no-copy */
                 uint64_t cs_res_nocopy,
                          cs_res_nocopy_miss;
                 /* phase425: GS/HS stage Res no-copy */
                 uint64_t gshs_res_nocopy,
                          gshs_res_nocopy_miss;
                 /* phase426: pass-first Res no-copy */
                 uint64_t pass_first_res_nocopy,
                          pass_first_res_miss;
                 /* phase427: dc-sig PS Res no-copy */
                 uint64_t dc_sig_res_nocopy,
                          dc_sig_res_miss;
                 /* phase428: RT Res+owner no-copy */
                 uint64_t rt_res_nocopy,
                          rt_res_nocopy_miss;
                 /* phase429: tex/buf_of raw Res read */
                 uint64_t res_raw_nocopy,
                          res_raw_owner;
                 /* phase430: ensure-fn Res no-copy */
                 uint64_t ensure_fn_nocopy,
                          ensure_fn_miss;
                 /* phase431: clear-key Res raw read */
                 uint64_t clear_key_nocopy,
                          clear_key_miss;
                 /* phase432: sub-mip owner Res no-copy */
                 uint64_t sub_mip_nocopy,
                          sub_mip_miss;
                 /* phase433: ctx raw read, no shared_ptr copy */
                 uint64_t ctx_raw_nocopy,
                          ctx_raw_miss;
                 /* phase434: set-time Res fill direct to slot */
                 uint64_t set_fill_nocopy,
                          set_fill_miss;
                 /* phase435: lazy-fill Res direct to slot */
                 uint64_t lazy_fill_nocopy,
                          lazy_fill_miss;
                 /* phase436: VB/IB Res fill direct to slot */
                 uint64_t vb_ib_fill_nocopy,
                          vb_ib_fill_miss;
                 /* phase437: OM UAV Res raw read */
                 uint64_t om_uav_res_nocopy,
                          om_uav_res_miss;
                 /* phase438: clear-scan OM Res raw read */
                 uint64_t clr_om_res_nocopy,
                          clr_om_res_miss;
                 /* phase439: sc19 raster Res raw */
                 uint64_t sc19_res_nocopy,
                          sc19_res_miss;
                 /* phase440: OM UAV bind 1-resolve */
                 uint64_t om_uav_bind_nocopy,
                          om_uav_bind_miss;
                 /* phase441: cgen bump Res raw */
                 uint64_t cgen_res_nocopy,
                          cgen_res_miss;
                 /* phase442: copy tex+buf 1-resolve */
                 uint64_t copy_res_nocopy,
                          copy_res_miss;
                 /* phase443: genmips Res raw */
                 uint64_t genmip_res_nocopy,
                          genmip_res_miss;
                 /* phase445: update Res raw */
                 uint64_t upd_res_nocopy,
                          upd_res_miss;
                 /* phase444: clear tex+key 1-resolve */
                 uint64_t clear_res_nocopy,
                          clear_res_miss;
                 /* phase446: miss-path raw batch */
                 uint64_t miss_raw_nocopy,
                          miss_raw_miss;
                 /* phase447: tex/buf/owner 1-walk batch */
                 uint64_t tb_raw_nocopy,
                          tb_raw_miss;
                 /* phase448: dc verdict cache */
                 uint64_t dc_vcache_hits,
                          dc_vcache_miss;
                 /* phase449: clear/res key cache */
                 uint64_t clr_key_cache_hits,
                          clr_key_cache_miss;
                 /* phase450: attach property locals */
                 uint64_t attach_local_nocopy,
                          attach_local_miss;
                 /* phase451: map-family raw batch */
                 uint64_t map_raw_nocopy,
                          map_raw_miss;
                 /* phase452: fx attachment locals */
                 uint64_t fx_att_local_nocopy,
                          fx_att_local_miss;
                 /* phase453: class property locals */
                 uint64_t cls_prop_local_nocopy,
                          cls_prop_local_miss;
                 /* phase454: pipeline/VB/IB prop locals */
                 uint64_t key_prop_local_nocopy,
                          key_prop_local_miss;
                 /* phase455: CS fill count in bind loops */
                 uint64_t cs_fill_nocopy,
                          cs_fill_miss;
                 /* phase456: DS attachment locals */
                 uint64_t ds_att_local_nocopy,
                          ds_att_local_miss;
                 /* phase457: descprop locals */
                 uint64_t desc_prop_local_nocopy,
                          desc_prop_local_miss;
                 /* phase458: copy/resolve fmt locals */
                 uint64_t copy_fmt_local_nocopy,
                          copy_fmt_local_miss;
                 /* phase459: copyRegion fmt locals */
                 uint64_t region_fmt_local_nocopy,
                          region_fmt_local_miss;
                 /* phase460: texprop locals */
                 uint64_t tex_prop_local_nocopy,
                          tex_prop_local_miss;
                 /* phase461: bufprop locals */
                 uint64_t buf_prop_local_nocopy,
                          buf_prop_local_miss;
                 /* phase462: texcreate locals */
                 uint64_t tex_create_local_nocopy,
                          tex_create_local_miss;
                 /* phase463: view_create locals */
                 uint64_t view_create_local_nocopy,
                          view_create_local_miss;
                 /* phase464: present locals */
                 uint64_t present_local_nocopy,
                          present_local_miss;
                 /* phase465: create_rest locals */
                 uint64_t create_rest_local_nocopy,
                          create_rest_local_miss;
                 /* phase466: map_rest locals */
                 uint64_t map_rest_local_nocopy,
                          map_rest_local_miss;
                 /* phase467: replay locals */
                 uint64_t replay_local_nocopy,
                          replay_local_miss;
                 /* phase468: endenc locals */
                 uint64_t endenc_local_nocopy,
                          endenc_local_miss;
                 /* phase469: commitcb locals */
                 uint64_t commitcb_local_nocopy,
                          commitcb_local_miss;
                 /* phase470: ensure locals */
                 uint64_t ensure_local_nocopy,
                          ensure_local_miss;
                 /* phase471: swap locals */
                 uint64_t swap_local_nocopy,
                          swap_local_miss;
                 /* phase472: statecre locals */
                 uint64_t statecre_local_nocopy,
                          statecre_local_miss;
                 /* phase473: release locals */
                 uint64_t release_local_nocopy,
                          release_local_miss;
                 /* phase474: cmdrec locals */
                 uint64_t cmdrec_local_nocopy,
                          cmdrec_local_miss;
                 /* phase475: ctxnote locals */
                 uint64_t ctxnote_local_nocopy,
                          ctxnote_local_miss;
                 /* phase476: prebuild locals */
                 uint64_t prebuild_local_nocopy,
                          prebuild_local_miss;
                 /* phase477: bakeall locals */
                 uint64_t bakeall_local_nocopy,
                          bakeall_local_miss;
                 /* phase478: wgstats locals */
                 uint64_t wgstats_local_nocopy,
                          wgstats_local_miss;
                 /* phase479: statearch locals */
                 uint64_t statearch_local_nocopy,
                          statearch_local_miss;
                 /* phase480: initcmd locals */
                 uint64_t initcmd_local_nocopy,
                          initcmd_local_miss;
                 /* phase481: clearflush locals */
                 uint64_t clearflush_local_nocopy,
                          clearflush_local_miss;
                 /* phase482: storetrack locals */
                 uint64_t storetrack_local_nocopy,
                          storetrack_local_miss;
                 /* phase482: notescene locals */
                 uint64_t notescene_local_nocopy,
                          notescene_local_miss;
                 /* phase484: ringalloc locals */
                 uint64_t ringalloc_local_nocopy,
                          ringalloc_local_miss;
                 /* phase483: dispatch locals */
                 uint64_t dispatch_local_nocopy,
                          dispatch_local_miss;
                 /* phase484: ringupd locals */
                 uint64_t ringupd_local_nocopy,
                          ringupd_local_miss;
                 /* phase485: resolveclear locals */
                 uint64_t resolveclear_local_nocopy,
                          resolveclear_local_miss;
                 /* phase486: bindcache locals */
                 uint64_t bindcache_local_nocopy,
                          bindcache_local_miss;
                 /* phase487: srvbind locals */
                 uint64_t srvbind_local_nocopy,
                          srvbind_local_miss;
                 /* phase488: lensfill locals */
                 uint64_t lensfill_local_nocopy,
                          lensfill_local_miss;
                 /* phase489: classbind locals */
                 uint64_t classbind_local_nocopy,
                          classbind_local_miss;
                 /* phase490: rescache locals */
                 uint64_t rescache_local_nocopy,
                          rescache_local_miss;
                 /* phase491: shmeta locals */
                 uint64_t shmeta_local_nocopy,
                          shmeta_local_miss;
                 /* phase492: cblatest locals */
                 uint64_t cblatest_local_nocopy,
                          cblatest_local_miss;
                 /* phase493: evictarch locals */
                 uint64_t evictarch_local_nocopy,
                          evictarch_local_miss;
                 /* phase494: pressrc locals */
                 uint64_t pressrc_local_nocopy,
                          pressrc_local_miss;
                 /* phase495: maphot locals */
                 uint64_t maphot_local_nocopy,
                          maphot_local_miss;
                 /* phase496: wgcache locals */
                 uint64_t wgcache_local_nocopy,
                          wgcache_local_miss;
                 /* phase497: copyhot locals */
                 uint64_t copyhot_local_nocopy,
                          copyhot_local_miss;
                 /* phase498: psohot locals */
                 uint64_t psohot_local_nocopy,
                          psohot_local_miss;
                 /* phase499: preshot locals */
                 uint64_t preshot_local_nocopy,
                          preshot_local_miss;
                 /* phase500: drawhot locals */
                 uint64_t drawhot_local_nocopy,
                          drawhot_local_miss;
                 /* phase501: recordhot locals */
                 uint64_t recordhot_local_nocopy,
                          recordhot_local_miss;
                 /* phase502: guardhot locals */
                 uint64_t guardhot_local_nocopy,
                          guardhot_local_miss;
                          /* phase503: applystate locals */
                          uint64_t applystate_local_nocopy,
                                   applystate_local_miss;
                                   /* phase504: renderenc locals */
                                   uint64_t renderenc_local_nocopy,
                                            renderenc_local_miss;
                                            /* phase505: pipectx locals */
                                            uint64_t pipectx_local_nocopy,
                                                     pipectx_local_miss;
                                                     /* phase506: replayhot locals */
                                                     uint64_t replayhot_local_nocopy,
                                                              replayhot_local_miss;
                                                              /* phase507: endenchot locals */
                                                              uint64_t endenchot_local_nocopy,
                                                                       endenchot_local_miss;
                                                              /* phase509: commithot locals */
                                                              uint64_t commithot_local_nocopy,
                                                                       commithot_local_miss;
                                                              /* phase510: fmt18hot locals */
                                                              uint64_t fmt18hot_local_nocopy,
                                                                       fmt18hot_local_miss;
                                                              /* phase511: ensurecbhot locals */
                                                              uint64_t ensurecbhot_local_nocopy,
                                                                       ensurecbhot_local_miss;
                                                              /* phase512: clearflushhot locals */
                                                              uint64_t clearflushhot_local_nocopy,
                                                                       clearflushhot_local_miss;
                                                              /* phase513: genmipshot locals */
                                                              uint64_t genmipshot_local_nocopy,
                                                                       genmipshot_local_miss;
                                                              /* phase514: prebuildhot locals */
                                                              uint64_t prebuildhot_local_nocopy,
                                                                       prebuildhot_local_miss;
                                                              /* phase515: viewcreatehot locals */
                                                              uint64_t viewcreatehot_local_nocopy,
                                                                       viewcreatehot_local_miss;
                                                              /* phase516: texcreatehot locals */
                                                              uint64_t texcreatehot_local_nocopy,
                                                                       texcreatehot_local_miss;
                                                              /* phase517: layouthot locals */
                                                              uint64_t layouthot_local_nocopy,
                                                                       layouthot_local_miss;
                                                              /* phase518: statehot locals */
                                                              uint64_t statehot_local_nocopy,
                                                                       statehot_local_miss;
                                                              /* phase519: rthot locals */
                                                              uint64_t rthot_local_nocopy,
                                                                       rthot_local_miss;
                                                              /* phase520: effrthot locals */
                                                              uint64_t effrthot_local_nocopy,
                                                                       effrthot_local_miss;
                                                              /* phase521: renderdeschot locals */
                                                              uint64_t renderdeschot_local_nocopy,
                                                                       renderdeschot_local_miss;
                                                              /* phase522: srvreshot locals */
                                                              uint64_t srvreshot_local_nocopy,
                                                                       srvreshot_local_miss;
                                                              /* phase523: clearhot locals */
                                                              uint64_t clearhot_local_nocopy,
                                                                       clearhot_local_miss;
                                                              /* phase524: buildallhot locals */
                                                              uint64_t buildallhot_local_nocopy,
                                                                       buildallhot_local_miss;
                                                              /* phase525: reswalkhot locals */
                                                              uint64_t reswalkhot_local_nocopy,
                                                                       reswalkhot_local_miss;
                                                              /* phase526: shaderhot locals */
                                                              uint64_t shaderhot_local_nocopy,
                                                                       shaderhot_local_miss;
                                                              /* phase527: ctxhot locals */
                                                              uint64_t ctxhot_local_nocopy,
                                                                       ctxhot_local_miss;
                                                              /* phase528: updwalkhot locals */
                                                              uint64_t updwalkhot_local_nocopy,
                                                                       updwalkhot_local_miss;
                                                              /* phase529: anyclr cache */
                                                              uint64_t anyclr_cache_nocopy,
                                                                       anyclr_cache_miss;
                                                              /* phase530: cbhandhot locals */
                                                              uint64_t cbhandhot_local_nocopy,
                                                                       cbhandhot_local_miss;
                                                              /* phase531: fxplanhot locals */
                                                              uint64_t fxplanhot_local_nocopy,
                                                                       fxplanhot_local_miss;
                                                              /* phase532: cstailhot locals */
                                                              uint64_t cstailhot_local_nocopy,
                                                                       cstailhot_local_miss;
                                                              /* phase533: psoplanhot locals */
                                                              uint64_t psoplanhot_local_nocopy,
                                                                       psoplanhot_local_miss;
                                                              /* phase534: preskiphot locals */
                                                              uint64_t preskiphot_local_nocopy,
                                                                       preskiphot_local_miss;
                                                              /* phase535: drawscanhot locals */
                                                              uint64_t drawscanhot_local_nocopy,
                                                                       drawscanhot_local_miss;
                                                              /* phase536: effplanhot locals */
                                                              uint64_t effplanhot_local_nocopy,
                                                                       effplanhot_local_miss;
                                                              /* phase537: scenehot locals */
                                                              uint64_t scenehot_local_nocopy,
                                                                       scenehot_local_miss;
                                                              /* phase538: guardplanhot locals */
                                                              uint64_t guardplanhot_local_nocopy,
                                                                       guardplanhot_local_miss;
                                                              /* phase539: rencpasshot locals */
                                                              uint64_t rencpasshot_local_nocopy,
                                                                       rencpasshot_local_miss;
                                                              /* phase543: endencpasshot locals */
                                                              uint64_t endencpasshot_local_nocopy,
                                                                       endencpasshot_local_miss;
                                                              /* phase544: cbcommithot locals */
                                                              uint64_t cbcommithot_local_nocopy,
                                                                       cbcommithot_local_miss;
                                                              /* phase545: ensureflushhot locals */
                                                              uint64_t ensureflushhot_local_nocopy,
                                                                       ensureflushhot_local_miss;
                                                              /* phase540: applybchot locals */
                                                              uint64_t applybchot_local_nocopy,
                                                                       applybchot_local_miss;
                                                              /* phase541: csphhot locals */
                                                              uint64_t csphhot_local_nocopy,
                                                                       csphhot_local_miss;
                                                              /* phase542: drawplanhot locals */
                                                              uint64_t drawplanhot_local_nocopy,
                                                                       drawplanhot_local_miss;
                                                              /* phase547: presdirtyhot locals */
                                                              uint64_t presdirtyhot_local_nocopy,
                                                                       presdirtyhot_local_miss;
                                                              /* phase548: ringalloc2hot locals */
                                                              uint64_t ringalloc2hot_local_nocopy,
                                                                       ringalloc2hot_local_miss;
                                                              /* phase549: effclrhot locals */
                                                              uint64_t effclrhot_local_nocopy,
                                                                       effclrhot_local_miss;
                                                              /* phase548: ccbindhot locals */
                                                              uint64_t ccbindhot_local_nocopy,
                                                                       ccbindhot_local_miss;
                                                              /* phase550: csplanhot locals */
                                                              uint64_t csplanhot_local_nocopy,
                                                                       csplanhot_local_miss;
                                                              /* phase551: dispatchhot2 locals */
                                                              uint64_t dispatchhot2_local_nocopy,
                                                                       dispatchhot2_local_miss;
                                                              /* phase552: applyhot2 locals */
                                                              uint64_t applyhot2_local_nocopy,
                                                                       applyhot2_local_miss;
                                                              /* phase553: recipehot locals */
                                                              uint64_t recipehot_local_nocopy,
                                                                       recipehot_local_miss;
                                                              /* phase554: shmetahot locals */
                                                              uint64_t shmetahot_local_nocopy,
                                                                       shmetahot_local_miss;
                                                              /* phase555: statshot locals */
                                                              uint64_t statshot_local_nocopy,
                                                                       statshot_local_miss;
                                                              /* phase556: pipectx2hot locals */
                                                              uint64_t pipectx2hot_local_nocopy,
                                                                       pipectx2hot_local_miss;
                                                              /* phase557: guard2hot locals */
                                                              uint64_t guard2hot_local_nocopy,
                                                                       guard2hot_local_miss;
                                                              /* phase558: texcreate2hot locals */
                                                              uint64_t texcreate2hot_local_nocopy,
                                                                       texcreate2hot_local_miss;
                                                              /* phase559: endcommit2hot locals */
                                                              uint64_t endcommit2hot_local_nocopy,
                                                                       endcommit2hot_local_miss;
                                                              /* phase560: drawnotehot locals */
                                                              uint64_t drawnotehot_local_nocopy,
                                                                       drawnotehot_local_miss;
                                                              /* phase561: renc2hot locals */
                                                              uint64_t renc2hot_local_nocopy,
                                                                       renc2hot_local_miss;
                                                              /* phase562: pipecreatehot locals */
                                                              uint64_t pipecreatehot_local_nocopy,
                                                                       pipecreatehot_local_miss;
                                                              /* phase563: pressrc2hot locals */
                                                              uint64_t pressrc2hot_local_nocopy,
                                                                       pressrc2hot_local_miss;
                                                              /* phase564: wholegamehot locals */
                                                              uint64_t wholegamehot_local_nocopy,
                                                                       wholegamehot_local_miss;
                                                              /* phase565: relmaphot locals */
                                                              uint64_t relmaphot_local_nocopy,
                                                                       relmaphot_local_miss;
                                                              /* phase566: ensurecb2hot locals */
                                                              uint64_t ensurecb2hot_local_nocopy,
                                                                       ensurecb2hot_local_miss;
               /* phase567: pres2hot locals */
                                                              uint64_t pres2hot_local_nocopy,
                                                                       pres2hot_local_miss;
                                                               /* phase567: reslookuphot locals */
                                                              uint64_t reslookuphot_local_nocopy,
                                                                       reslookuphot_local_miss;
               /* phase568: initshuthot locals */
                                                              uint64_t initshuthot_local_nocopy,
                                                                       initshuthot_local_miss;
                /* phase569: ringbind2hot locals */
                                                              uint64_t ringbind2hot_local_nocopy,
                                                                       ringbind2hot_local_miss;
                /* phase570: prebuild2hot locals */
                                                              uint64_t prebuild2hot_local_nocopy,
                                                                       prebuild2hot_local_miss;
                                                               /* phase571: reckeyhot locals */
                                                              uint64_t reckeyhot_local_nocopy,
                                                                       reckeyhot_local_miss;
                                                              /* phase572: statecachehot locals */
                                                              uint64_t statecachehot_local_nocopy,
                                                                       statecachehot_local_miss;
                                                              /* phase573: pipearchivehot locals */
                                                              uint64_t pipearchivehot_local_nocopy,
                                                                       pipearchivehot_local_miss;
                                                              /* phase574: clear2hot locals */
                                                              uint64_t clear2hot_local_nocopy,
                                                                       clear2hot_local_miss;
                                                              /* phase575: passphhot locals */
                                                              uint64_t passphhot_local_nocopy,
                                                                       passphhot_local_miss;
                                                              /* phase578: ccupdhot locals */
                                                              uint64_t ccupdhot_local_nocopy,
                                                                       ccupdhot_local_miss;
                                                              /* phase579: tailbindhot locals */
                                                              uint64_t tailbindhot_local_nocopy,
                                                                       tailbindhot_local_miss;
                                                              /* phase580: census2gsplit locals */
                                                              uint64_t census2gsplit_local_nocopy,
                                                                       census2gsplit_local_miss;
                                                              /* phase575: tex13dstatehot locals */
                                                              uint64_t tex13dstatehot_local_nocopy,
                                                                       tex13dstatehot_local_miss;
                                                              /* phase576: unmaphot locals */
                                                              uint64_t unmaphot_local_nocopy,
                                                                       unmaphot_local_miss;
                                                              /* phase577: texreadhot locals */
                                                              uint64_t texreadhot_local_nocopy,
                                                                       texreadhot_local_miss;
                                                              /* phase581: copyreshot locals */
                                                              uint64_t copyreshot_local_nocopy,
                                                                       copyreshot_local_miss;
                                                              /* phase582: ctxwraphot locals */
                                                              uint64_t ctxwraphot_local_nocopy,
                                                                       ctxwraphot_local_miss;
                                                              /* phase583: lookup2hot locals */
                                                              uint64_t lookup2hot_local_nocopy,
                                                                       lookup2hot_local_miss;
                                                              /* phase584: rawownhot locals */
                                                              uint64_t rawownhot_local_nocopy,
                                                                       rawownhot_local_miss;
                                                              /* phase585: srvuavhot locals */
                                                              uint64_t srvuavhot_local_nocopy,
                                                                       srvuavhot_local_miss;
                                                              /* phase586: classlenshot locals */
                                                              uint64_t classlenshot_local_nocopy,
                                                                       classlenshot_local_miss;
                                                              /* phase587: lastghot locals */
                                                              uint64_t lastghot_local_nocopy,
                                                                       lastghot_local_miss;
                                                              /* phase588: cmdreservehot locals */
                                                              uint64_t cmdreservehot_local_nocopy,
                                                                       cmdreservehot_local_miss;
                                                              /* phase589: ctxsethot locals */
                                                              uint64_t ctxsethot_local_nocopy,
                                                                       ctxsethot_local_miss;
                                                              /* phase590: cbhandlerhot locals */
                                                              uint64_t cbhandlerhot_local_nocopy,
                                                                       cbhandlerhot_local_miss;
                                                              /* phase591: vecassignhot locals */
                                                              uint64_t vecassignhot_local_nocopy,
                                                                       vecassignhot_local_miss;
                                                              /* phase592: statemvhot locals */
                                                              uint64_t statemvhot_local_nocopy,
                                                                       statemvhot_local_miss;
                                                              /* phase593: recipemvhot locals */
                                                              uint64_t recipemvhot_local_nocopy,
                                                                       recipemvhot_local_miss;
                                                              /* phase594: shaderloadhot locals */
                                                              uint64_t shaderloadhot_local_nocopy,
                                                                       shaderloadhot_local_miss;
                                                              /* phase595: shmetapubhot locals */
                                                              uint64_t shmetapubhot_local_nocopy,
                                                                       shmetapubhot_local_miss;
                                                              /* phase596: shparsehot locals */
                                                              uint64_t shparsehot_local_nocopy,
                                                                       shparsehot_local_miss;
                                                              /* phase597: buildidenthot locals */
                                                              uint64_t buildidenthot_local_nocopy,
                                                                       buildidenthot_local_miss;
                                                              /* phase598: archstathot locals */
                                                              uint64_t archstathot_local_nocopy,
                                                                       archstathot_local_miss;
                                                              /* phase599: classscanboundhot locals */
                                                              uint64_t classscanboundhot_local_nocopy,
                                                                       classscanboundhot_local_miss;
                                                              /* phase600: progwritehot locals */
                                                              uint64_t progwritehot_local_nocopy,
                                                                       progwritehot_local_miss;
                                                              /* phase601: buildpathhot locals */
                                                              uint64_t buildpathhot_local_nocopy,
                                                                       buildpathhot_local_miss;
                                                              /* phase602: shnamehot locals */
                                                              uint64_t shnamehot_local_nocopy,
                                                                       shnamehot_local_miss;
                                                              /* phase603: wgindexhot locals */
                                                              uint64_t wgindexhot_local_nocopy,
                                                                       wgindexhot_local_miss;
                                                              /* phase604: shpathhot locals */
                                                              uint64_t shpathhot_local_nocopy,
                                                                       shpathhot_local_miss;
                                                              /* phase605: recipebulkhot locals */
                                                              uint64_t recipebulkhot_local_nocopy,
                                                                       recipebulkhot_local_miss;
                                                              /* phase606: bakeloghot locals */
                                                              uint64_t bakeloghot_local_nocopy,
                                                                       bakeloghot_local_miss;
                                                              /* phase607: recloadbulkhot locals */
                                                              uint64_t recloadbulkhot_local_nocopy,
                                                                       recloadbulkhot_local_miss;
                                                              /* phase608: dedupehashhot locals */
                                                              uint64_t dedupehashhot_local_nocopy,
                                                                       dedupehashhot_local_miss;
                                                              /* phase609: archskiphot locals */
                                                              uint64_t archskiphot_local_nocopy,
                                                                       archskiphot_local_miss;
                                                              /* phase610: buildnamehot locals */
                                                              uint64_t buildnamehot_local_nocopy,
                                                                       buildnamehot_local_miss;
                                                              /* phase611: progtmphot locals */
                                                              uint64_t progtmphot_local_nocopy,
                                                                       progtmphot_local_miss;
                                                              /* phase612: recipeemplacehot locals */
                                                              uint64_t recipeemplacehot_local_nocopy,
                                                                       recipeemplacehot_local_miss;
                                                              /* phase613: rdefhot locals */
                                                              uint64_t rdefhot_local_nocopy,
                                                                       rdefhot_local_miss;
                                                              /* phase614: slotnamehot locals */
                                                              uint64_t slotnamehot_local_nocopy,
                                                                       slotnamehot_local_miss;
                                                              /* phase615: slotparsehot locals */
                                                              uint64_t slotparsehot_local_nocopy,
                                                                       slotparsehot_local_miss;
                                                              /* phase616: readfilehot locals */
                                                              uint64_t readfilehot_local_nocopy,
                                                                       readfilehot_local_miss;
                                                                             /* phase617: census2hsplit locals */
                                                              uint64_t census2hsplit_local_nocopy,
                                                                       census2hsplit_local_miss;
                                                              /* phase618: tgparsehot locals */
                                                              uint64_t tgparsehot_local_nocopy,
                                                                       tgparsehot_local_miss;
                                                              /* phase619: buildsuffixhot locals */
                                                              uint64_t buildsuffixhot_local_nocopy,
                                                                       buildsuffixhot_local_miss;
                                                              /* phase620: wgfilehot locals */
                                                              uint64_t wgfilehot_local_nocopy,
                                                                       wgfilehot_local_miss;
                                                              /* phase621: progreadhot locals */
                                                              uint64_t progreadhot_local_nocopy,
                                                                       progreadhot_local_miss;
                                                              /* phase622: identfnvhot locals */
                                                              uint64_t identfnvhot_local_nocopy,
                                                                       identfnvhot_local_miss;
                                                              /* phase623: wgstatehot locals */
                                                              uint64_t wgstatehot_local_nocopy,
                                                                       wgstatehot_local_miss;
                                                              /* phase624: uavstagehot locals */
                                                              uint64_t uavstagehot_local_nocopy,
                                                                       uavstagehot_local_miss;
                                                              /* phase625: identstagehot locals */
                                                              uint64_t identstagehot_local_nocopy,
                                                                       identstagehot_local_miss;
                                                              /* phase626: fnvhexhot locals */
                                                              uint64_t fnvhexhot_local_nocopy,
                                                                       fnvhexhot_local_miss;
                                                              /* phase627: fnvdechot locals */
                                                              uint64_t fnvdechot_local_nocopy,
                                                                       fnvdechot_local_miss;
                                                              /* phase628: vdkeyhot locals */
                                                              uint64_t vdkeyhot_local_nocopy,
                                                                       vdkeyhot_local_miss;
                                                              /* phase629: findlenhot locals */
                                                              uint64_t findlenhot_local_nocopy,
                                                                       findlenhot_local_miss;
                                                              /* phase630: withinnhot locals */
                                                              uint64_t withinnhot_local_nocopy,
                                                                       withinnhot_local_miss;
                                                              /* phase631: slotdispatchhot locals */
                                                              uint64_t slotdispatchhot_local_nocopy,
                                                                       slotdispatchhot_local_miss;
                                                              /* phase632: coloroutshot locals */
                                                              uint64_t coloroutshot_local_nocopy,
                                                                       coloroutshot_local_miss;
                                                              /* phase633: manpathhot locals */
                                                              uint64_t manpathhot_local_nocopy,
                                                                       manpathhot_local_miss;
                                                              /* phase634: sidecarhot locals */
                                                              uint64_t sidecarhot_local_nocopy,
                                                                       sidecarhot_local_miss;
                                                              /* phase635: shprogfmthot locals */
                                                              uint64_t shprogfmthot_local_nocopy,
                                                                       shprogfmthot_local_miss;
                                                              /* phase636: wgprogfmthot locals */
                                                              uint64_t wgprogfmthot_local_nocopy,
                                                                       wgprogfmthot_local_miss;
                                                              /* phase637: wgidxfmthot locals */
                                                              uint64_t wgidxfmthot_local_nocopy,
                                                                       wgidxfmthot_local_miss;
                                                              /* phase638: entrynamehot locals */
                                                              uint64_t entrynamehot_local_nocopy,
                                                                       entrynamehot_local_miss;
                                                              /* phase639: candpathhot locals */
                                                              uint64_t candpathhot_local_nocopy,
                                                                       candpathhot_local_miss;
                                                              /* phase640: readstathot locals */
                                                              uint64_t readstathot_local_nocopy,
                                                                       readstathot_local_miss;
                                                              /* phase641: wgprogparsehot locals */
                                                              uint64_t wgprogparsehot_local_nocopy,
                                                                       wgprogparsehot_local_miss;
                                                              /* phase642: shprogparsehot locals */
                                                              uint64_t shprogparsehot_local_nocopy,
                                                                       shprogparsehot_local_miss;
                                                              /* phase643: srclocalshot locals */
                                                              uint64_t srclocalshot_local_nocopy,
                                                                       srclocalshot_local_miss;
                                                              /* phase644: entrycstrhot locals */
                                                              uint64_t entrycstrhot_local_nocopy,
                                                                       entrycstrhot_local_miss;
                                                              /* phase645: phmslhot locals */
                                                              uint64_t phmslhot_local_nocopy,
                                                                       phmslhot_local_miss;
                                                              /* phase646: stagenamehot locals */
                                                              uint64_t stagenamehot_local_nocopy,
                                                                       stagenamehot_local_miss;
                                                              /* phase647: identlenhot locals */
                                                              uint64_t identlenhot_local_nocopy,
                                                                       identlenhot_local_miss;
                                                              /* phase648: entrynshot locals */
                                                              uint64_t entrynshot_local_nocopy,
                                                                       entrynshot_local_miss;
                                                              /* phase649: pipekeyhot locals */
                                                              uint64_t pipekeyhot_local_nocopy,
                                                                       pipekeyhot_local_miss;
                                                              /* phase650: evictbatchhot locals */
                                                              uint64_t evictbatchhot_local_nocopy,
                                                                       evictbatchhot_local_miss;
                                                              /* phase651: recloadkeyhot locals */
                                                              uint64_t recloadkeyhot_local_nocopy,
                                                                       recloadkeyhot_local_miss;
                                                              /* phase652: statstop4hot locals */
                                                              uint64_t statstop4hot_local_nocopy,
                                                                       statstop4hot_local_miss;
                                                              /* phase653: census2isplit locals */
                                                              uint64_t census2isplit_local_nocopy,
                                                                       census2isplit_local_miss;
                                                              /* phase654: census2jarghot locals */
                                                              uint64_t census2jarghot_local_nocopy,
                                                                       census2jarghot_local_miss;
                                                              /* phase655: ovfcompacthot locals */
                                                              uint64_t ovfcompacthot_local_nocopy,
                                                                       ovfcompacthot_local_miss;
                                                              /* phase656: framepcthot locals */
                                                              uint64_t framepcthot_local_nocopy,
                                                                       framepcthot_local_miss;
                                                              /* phase657: metavecskiphot locals */
                                                              uint64_t metavecskiphot_local_nocopy,
                                                                       metavecskiphot_local_miss;
                                                              /* phase658: clearkeyvechot locals */
                                                              uint64_t clearkeyvechot_local_nocopy,
                                                                       clearkeyvechot_local_miss;
                                                              /* phase659: faultkeyfillhot locals */
                                                              uint64_t faultkeyfillhot_local_nocopy,
                                                                       faultkeyfillhot_local_miss;
                                                              /* phase660: prestexhot locals */
                                                              uint64_t prestexhot_local_nocopy,
                                                                       prestexhot_local_miss;
                                                              /* phase661: presspendhot locals */
                                                              uint64_t presspendhot_local_nocopy,
                                                                       presspendhot_local_miss;
                                                              /* phase662: vbwordsbulkhot locals */
                                                              uint64_t vbwordsbulkhot_local_nocopy,
                                                                       vbwordsbulkhot_local_miss;
                                                              /* phase663: rtpadresizehot locals */
                                                              uint64_t rtpadresizehot_local_nocopy,
                                                                       rtpadresizehot_local_miss;
                                                              /* phase664: rtuavbulkhot locals */
                                                              uint64_t rtuavbulkhot_local_nocopy,
                                                                       rtuavbulkhot_local_miss;
                                                              /* phase665: framepctskiphot locals */
                                                              uint64_t framepctskiphot_local_nocopy,
                                                                       framepctskiphot_local_miss;
                                                              /* phase666: dclearnorderhot locals */
                                                              uint64_t dclearnorderhot_local_nocopy,
                                                                       dclearnorderhot_local_miss;
                                                              /* phase667: frameheadhot locals */
                                                              uint64_t frameheadhot_local_nocopy,
                                                                       frameheadhot_local_miss;
                                                              /* phase668: submipmodhot locals */
                                                              uint64_t submipmodhot_local_nocopy,
                                                                       submipmodhot_local_miss;
                                                              /* phase669: framep95maxhot locals */
                                                              uint64_t framep95maxhot_local_nocopy,
                                                                       framep95maxhot_local_miss;
                                                              /* phase670: clearanybreakhot locals */
                                                              uint64_t clearanybreakhot_local_nocopy,
                                                                       clearanybreakhot_local_miss;
                                                              /* phase671: ibscanhot locals */
                                                              uint64_t ibscanhot_local_nocopy,
                                                                       ibscanhot_local_miss;
                                                              /* phase672: greyfillhot locals */
                                                              uint64_t greyfillhot_local_nocopy,
                                                                       greyfillhot_local_miss;
                                                              /* phase673: effclrcounthot locals */
                                                              uint64_t effclrcounthot_local_nocopy,
                                                                       effclrcounthot_local_miss;
                                                              /* phase674: pipefailhot locals */
                                                              uint64_t pipefailhot_local_nocopy,
                                                                       pipefailhot_local_miss;
                                                              /* phase675: fncachehot locals */
                                                              uint64_t fncachehot_local_nocopy,
                                                                       fncachehot_local_miss;
                                                              /* phase676: dcvhot locals */
                                                              uint64_t dcvhot_local_nocopy,
                                                                       dcvhot_local_miss;
                                                              /* phase677: reccounthot locals */
                                                              uint64_t reccounthot_local_nocopy,
                                                                       reccounthot_local_miss;
                                                              /* phase678: vdinststephot locals */
                                                              uint64_t vdinststephot_local_nocopy,
                                                                       vdinststephot_local_miss;
                                                              /* phase679: stripscanhot locals */
                                                              uint64_t stripscanhot_local_nocopy,
                                                                       stripscanhot_local_miss;
                                                              /* phase680: vdkeymovehot locals */
                                                              uint64_t vdkeymovehot_local_nocopy,
                                                                       vdkeymovehot_local_miss;
                                                              /* phase681: ibspaninserthot locals */
                                                              uint64_t ibspaninserthot_local_nocopy,
                                                                       ibspaninserthot_local_miss;
                                                              /* phase682: ctxinserthot locals */
                                                              uint64_t ctxinserthot_local_nocopy,
                                                                       ctxinserthot_local_miss;
                                                              /* phase683: listinserthot locals */
                                                              uint64_t listinserthot_local_nocopy,
                                                                       listinserthot_local_miss;
                                                              /* phase684: progmodhot locals */
                                                              uint64_t progmodhot_local_nocopy,
                                                                       progmodhot_local_miss;
                                                              /* phase685: identpathhot locals */
                                                              uint64_t identpathhot_local_nocopy,
                                                                       identpathhot_local_miss;
                                                              /* phase686: pipeinserthot locals */
                                                              uint64_t pipeinserthot_local_nocopy,
                                                                       pipeinserthot_local_miss;
                                                              /* phase687: pendmapinserthot locals */
                                                              uint64_t pendmapinserthot_local_nocopy,
                                                                       pendmapinserthot_local_miss;
                                                              /* phase688: aliasinserthot locals */
                                                              uint64_t aliasinserthot_local_nocopy,
                                                                       aliasinserthot_local_miss;
                                                              /* phase689: streakresethot locals */
                                                              uint64_t streakresethot_local_nocopy,
                                                                       streakresethot_local_miss;
                                                              /* phase694: clrrtvinserthot locals */
                                                              uint64_t clrrtvinserthot_local_nocopy,
                                                                       clrrtvinserthot_local_miss;
                                                              /* phase691: clrdsvinserthot locals */
                                                              uint64_t clrdsvinserthot_local_nocopy,
                                                                       clrdsvinserthot_local_miss;
                                                              /* phase692: blendinserthot locals */
                                                              uint64_t blendinserthot_local_nocopy,
                                                                       blendinserthot_local_miss;
                                                              /* phase693: storeemplacehot locals */
                                                              uint64_t storeemplacehot_local_nocopy,
                                                                       storeemplacehot_local_miss;
                                                              /* phase694: census2jsplit locals */
                                                              uint64_t census2jsplit_local_nocopy,
                                                                       census2jsplit_local_miss;
                                                              /* phase695: dclearncounthot locals */
                                                              uint64_t dclearncounthot_local_nocopy,
                                                                       dclearncounthot_local_miss;
                                                              /* phase696: ovfmovehot locals */
                                                              uint64_t ovfmovehot_local_nocopy,
                                                                       ovfmovehot_local_miss;
                                                              /* phase697: cbdonehot locals */
                                                              uint64_t cbdonehot_local_nocopy,
                                                                       cbdonehot_local_miss;
                                                              /* phase698: streakinchot locals */
                                                              uint64_t streakinchot_local_nocopy,
                                                                       streakinchot_local_miss;
                                                              /* phase699: dcerasehot locals */
                                                              uint64_t dcerasehot_local_nocopy,
                                                                       dcerasehot_local_miss;
                                                              /* phase700: clrfindhot locals */
                                                              uint64_t clrfindhot_local_nocopy,
                                                                       clrfindhot_local_miss;
                                                              /* phase701: fnfindhot locals */
                                                              uint64_t fnfindhot_local_nocopy,
                                                                       fnfindhot_local_miss;
                                                              /* phase702: vtxfindhot locals */
                                                              uint64_t vtxfindhot_local_nocopy,
                                                                       vtxfindhot_local_miss;
                                                              /* phase703: dcerasefixhot locals */
                                                              uint64_t dcerasefixhot_local_nocopy,
                                                                       dcerasefixhot_local_miss;
                                                              /* phase704: pipefindhot locals */
                                                              uint64_t pipefindhot_local_nocopy,
                                                                       pipefindhot_local_miss;
                                                              /* phase705: metafindhot locals */
                                                              uint64_t metafindhot_local_nocopy,
                                                                       metafindhot_local_miss;
                                                              /* phase706: resfindhot locals */
                                                              uint64_t resfindhot_local_nocopy,
                                                                       resfindhot_local_miss;
                                                              /* phase707: wgfindhot locals */
                                                              uint64_t wgfindhot_local_nocopy,
                                                                       wgfindhot_local_miss;
                                                              /* phase708: pendfindhot locals */
                                                              uint64_t pendfindhot_local_nocopy,
                                                                       pendfindhot_local_miss;
                                                              /* phase709: ibspanfindhot locals */
                                                              uint64_t ibspanfindhot_local_nocopy,
                                                                       ibspanfindhot_local_miss;
                                                              /* phase710: listfindhot locals */
                                                              uint64_t listfindhot_local_nocopy,
                                                                       listfindhot_local_miss;
                                                              /* phase711: fnbyfnvfindhot locals */
                                                              uint64_t fnbyfnvfindhot_local_nocopy,
                                                                       fnbyfnvfindhot_local_miss;
                                                              /* phase712: blendfindhot locals */
                                                              uint64_t blendfindhot_local_nocopy,
                                                                       blendfindhot_local_miss;
                                                              /* phase713: placefindhot locals */
                                                              uint64_t placefindhot_local_nocopy,
                                                                       placefindhot_local_miss;
                                                              /* phase714: wgfind2hot locals */
                                                              uint64_t wgfind2hot_local_nocopy,
                                                                       wgfind2hot_local_miss;
                                                              /* phase715: relerasehot locals */
                                                              uint64_t relerasehot_local_nocopy,
                                                                       relerasehot_local_miss;
                                                              /* phase716: clrflusherasehot locals */
                                                              uint64_t clrflusherasehot_local_nocopy,
                                                                       clrflusherasehot_local_miss;
                                                              /* phase717: slotclearhot locals */
                                                              uint64_t slotclearhot_local_nocopy,
                                                                       slotclearhot_local_miss;
                                                              /* phase718: census2ksplit locals */
                                                              uint64_t census2ksplit_local_nocopy,
                                                                       census2ksplit_local_miss;
                                                              /* phase719: trackfindhot locals */
                                                              uint64_t trackfindhot_local_nocopy,
                                                                       trackfindhot_local_miss;
                                                              /* phase720: clrkeyclearhot locals */
                                                              uint64_t clrkeyclearhot_local_nocopy,
                                                                       clrkeyclearhot_local_miss;
                                                              /* phase718: csprevclearhot locals */
                                                              uint64_t csprevclearhot_local_nocopy,
                                                                       csprevclearhot_local_miss;
                                                              /* phase721: ctxlogclearhot locals */
                                                              uint64_t ctxlogclearhot_local_nocopy,
                                                                       ctxlogclearhot_local_miss;
                                                              /* phase722: tgfindhot locals */
                                                              uint64_t tgfindhot_local_nocopy,
                                                                       tgfindhot_local_miss;
                                                              /* phase723: identpclearhot locals */
                                                              uint64_t identpclearhot_local_nocopy,
                                                                       identpclearhot_local_miss;
                                                              /* phase724: candpclearhot locals */
                                                              uint64_t candpclearhot_local_nocopy,
                                                                       candpclearhot_local_miss;
                                                              /* phase725: shutclearhot locals */
                                                              uint64_t shutclearhot_local_nocopy,
                                                                       shutclearhot_local_miss;
                                                              /* phase726: dcclearhot locals */
                                                              uint64_t dcclearhot_local_nocopy,
                                                                       dcclearhot_local_miss;
                                                              /* phase727: pressfnclearhot locals */
                                                              uint64_t pressfnclearhot_local_nocopy,
                                                                       pressfnclearhot_local_miss;
                                                              /* phase728: bakedirclrhot locals */
                                                              uint64_t bakedirclrhot_local_nocopy,
                                                                       bakedirclrhot_local_miss;
                                                              /* phase729: readresizehot locals */
                                                              uint64_t readresizehot_local_nocopy,
                                                                       readresizehot_local_miss;
                                                              /* phase730: clruavwordshot locals */
                                                              uint64_t clruavwordshot_local_nocopy,
                                                                       clruavwordshot_local_miss;
                                                              /* phase731: mapstagehot locals */
                                                              uint64_t mapstagehot_local_nocopy,
                                                                       mapstagehot_local_miss;
                                                              /* phase732: statewordshot locals */
                                                              uint64_t statewordshot_local_nocopy,
                                                                       statewordshot_local_miss;
                                                              /* phase733: elemshot locals */
                                                              uint64_t elemshot_local_nocopy,
                                                                       elemshot_local_miss;
                                                              /* phase734: cmdhshot locals */
                                                              uint64_t cmdhshot_local_nocopy,
                                                                       cmdhshot_local_miss;
                                                              /* phase735: csprevcpyhot locals */
                                                              uint64_t csprevcpyhot_local_nocopy,
                                                                       csprevcpyhot_local_miss;
                                                              /* phase736: recipereadhot locals */
                                                              uint64_t recipereadhot_local_nocopy,
                                                                       recipereadhot_local_miss;
                                                              /* phase737: vbwordshot locals */
                                                              uint64_t vbwordshot_local_nocopy,
                                                                       vbwordshot_local_miss;
                                                              /* phase738: rtuavhshot locals */
                                                              uint64_t rtuavhshot_local_nocopy,
                                                                       rtuavhshot_local_miss;
                                                              /* phase739: ovfresizehot locals */
                                                              uint64_t ovfresizehot_local_nocopy,
                                                                       ovfresizehot_local_miss;
                                                              /* phase740: elemcopyhot locals */
                                                              uint64_t elemcopyhot_local_nocopy,
                                                                       elemcopyhot_local_miss;
                                                              /* phase741: vdkeyapphot locals */
                                                              uint64_t vdkeyapphot_local_nocopy,
                                                                       vdkeyapphot_local_miss;
                                                              /* phase742: scwordshot locals */
                                                              uint64_t scwordshot_local_nocopy,
                                                                       scwordshot_local_miss;
                                                              /* phase743: updbyteshot locals */
                                                              uint64_t updbyteshot_local_nocopy,
                                                                       updbyteshot_local_miss;
                                                              /* phase744: clruavvalhot locals */
                                                              uint64_t clruavvalhot_local_nocopy,
                                                                       clruavvalhot_local_miss;
                                                              /* phase745: cpyregwordshot locals */
                                                              uint64_t cpyregwordshot_local_nocopy,
                                                                       cpyregwordshot_local_miss;
                                                              /* phase746: resolvewordshot locals */
                                                              uint64_t resolvewordshot_local_nocopy,
                                                                       resolvewordshot_local_miss;
                                                              /* phase747: wgdepthwordshot locals */
                                                              uint64_t wgdepthwordshot_local_nocopy,
                                                                       wgdepthwordshot_local_miss;
                                                              /* phase748: wgsamplerwordshot locals */
                                                              uint64_t wgsamplerwordshot_local_nocopy,
                                                                       wgsamplerwordshot_local_miss;
                                                              /* phase749: metaslotcopyhot locals */
                                                              uint64_t metaslotcopyhot_local_nocopy,
                                                                       metaslotcopyhot_local_miss;
                                                              /* phase750: defstatewordshot locals */
                                                              uint64_t defstatewordshot_local_nocopy,
                                                                       defstatewordshot_local_miss;
                                                              /* phase751: recipeelemshot locals */
                                                              uint64_t recipeelemshot_local_nocopy,
                                                                       recipeelemshot_local_miss;
                                                              /* phase752: vpwordshot locals */
                                                              uint64_t vpwordshot_local_nocopy,
                                                                       vpwordshot_local_miss;
                                                              /* phase753: uavstage2hot locals */
                                                              uint64_t uavstage2hot_local_nocopy,
                                                                       uavstage2hot_local_miss;
                                                              /* phase754: greybufhot locals */
                                                              uint64_t greybufhot_local_nocopy,
                                                                       greybufhot_local_miss;
                                                              /* phase755: downsamplehot locals */
                                                              uint64_t downsamplehot_local_nocopy,
                                                                       downsamplehot_local_miss;
                                                              /* phase756: striprangehot locals */
                                                              uint64_t striprangehot_local_nocopy,
                                                                       striprangehot_local_miss;
                                                              /* phase757: census2lsplit locals */
                                                              uint64_t census2lsplit_local_nocopy,
                                                                       census2lsplit_local_miss;
                                                              /* phase757: rawrecipehot locals */
                                                              uint64_t rawrecipehot_local_nocopy,
                                                                       rawrecipehot_local_miss;
                                                              /* phase758: vdkeylenhot locals */
                                                              uint64_t vdkeylenhot_local_nocopy,
                                                                       vdkeylenhot_local_miss;
                                                              /* phase759: recemplacehot locals */
                                                              uint64_t recemplacehot_local_nocopy,
                                                                       recemplacehot_local_miss;
                                                              /* phase760: progpathhot locals */
                                                              uint64_t progpathhot_local_nocopy,
                                                                       progpathhot_local_miss;
                                                              /* phase761: faultsorthot locals */
                                                              uint64_t faultsorthot_local_nocopy,
                                                                       faultsorthot_local_miss;
                                                              /* phase762: frametrivhot locals */
                                                              uint64_t frametrivhot_local_nocopy,
                                                                       frametrivhot_local_miss;
                                                              /* phase763: recipededuphot locals */
                                                              uint64_t recipededuphot_local_nocopy,
                                                                       recipededuphot_local_miss;
                                                              /* phase764: stateenthot locals */
                                                              uint64_t stateenthot_local_nocopy,
                                                                       stateenthot_local_miss;
                                                              /* phase765: seedrecipehot locals */
                                                              uint64_t seedrecipehot_local_nocopy,
                                                                       seedrecipehot_local_miss;
                                                              /* phase766: evictcandhot locals */
                                                              uint64_t evictcandhot_local_nocopy,
                                                                       evictcandhot_local_miss;
                                                              /* phase767: logemplacehot locals */
                                                              uint64_t logemplacehot_local_nocopy,
                                                                       logemplacehot_local_miss;
                                                              /* phase768: recpathhot locals */
                                                              uint64_t recpathhot_local_nocopy,
                                                                       recpathhot_local_miss;
                                                              /* phase769: keyspathhot locals */
                                                              uint64_t keyspathhot_local_nocopy,
                                                                       keyspathhot_local_miss;
                                                              /* phase770: rectmppathhot locals */
                                                              uint64_t rectmppathhot_local_nocopy,
                                                                       rectmppathhot_local_miss;
                                                              /* phase771: sidecarpathhot locals */
                                                              uint64_t sidecarpathhot_local_nocopy,
                                                                       sidecarpathhot_local_miss;
                                                              /* phase772: bakelogpathhot locals */
                                                              uint64_t bakelogpathhot_local_nocopy,
                                                                       bakelogpathhot_local_miss;
                                                              /* phase773: seedkeyspathhot locals */
                                                              uint64_t seedkeyspathhot_local_nocopy,
                                                                       seedkeyspathhot_local_miss;
                                                              /* phase774: wgpathshot locals */
                                                              uint64_t wgpathshot_local_nocopy,
                                                                       wgpathshot_local_miss;
                                                              /* phase775: wgtmppathhot locals */
                                                              uint64_t wgtmppathhot_local_nocopy,
                                                                       wgtmppathhot_local_miss;
                                                              /* phase776: slotemplacehot locals */
                                                              uint64_t slotemplacehot_local_nocopy,
                                                                       slotemplacehot_local_miss;
                                                              /* phase777: clrkeyemplacehot locals */
                                                              uint64_t clrkeyemplacehot_local_nocopy,
                                                                       clrkeyemplacehot_local_miss;
                                                              /* phase778: wglruemplacehot locals */
                                                              uint64_t wglruemplacehot_local_nocopy,
                                                                       wglruemplacehot_local_miss;
                                                              /* phase779: rtdsvemplacehot locals */
                                                              uint64_t rtdsvemplacehot_local_nocopy,
                                                                       rtdsvemplacehot_local_miss;
                                                              /* phase780: ovfchunkemplacehot locals */
                                                              uint64_t ovfchunkemplacehot_local_nocopy,
                                                                       ovfchunkemplacehot_local_miss;
                                                              /* phase781: candpathappendhot locals */
                                                              uint64_t candpathappendhot_local_nocopy,
                                                                       candpathappendhot_local_miss;
                                                              /* phase782: identpathappendhot locals */
                                                              uint64_t identpathappendhot_local_nocopy,
                                                                       identpathappendhot_local_miss;
                                                              /* phase783: vdkeyappendhot locals */
                                                              uint64_t vdkeyappendhot_local_nocopy,
                                                                       vdkeyappendhot_local_miss;
                                                              /* phase784: dcemplacehot locals */
                                                              uint64_t dcemplacehot_local_nocopy,
                                                                       dcemplacehot_local_miss;
                                                              /* phase785: stdepdcemplacehot locals */
                                                              uint64_t stdepdcemplacehot_local_nocopy,
                                                                       stdepdcemplacehot_local_miss;
                                                              /* phase786: recipehashemplacehot locals */
                                                              uint64_t recipehashemplacehot_local_nocopy,
                                                                       recipehashemplacehot_local_miss;
                                                              /* phase787: pipefailemplacehot locals */
                                                              uint64_t pipefailemplacehot_local_nocopy,
                                                                       pipefailemplacehot_local_miss;
                                                              /* phase788: cbdonefixhot locals */
                                                              uint64_t cbdonefixhot_local_nocopy,
                                                                       cbdonefixhot_local_miss;
                                                              /* phase789: reckeysetemplacehot locals */
                                                              uint64_t reckeysetemplacehot_local_nocopy,
                                                                       reckeysetemplacehot_local_miss;
                                                              /* phase790: seedhashemplacehot locals */
                                                              uint64_t seedhashemplacehot_local_nocopy,
                                                                       seedhashemplacehot_local_miss;
                                                              /* phase791: seenemplacehot locals */
                                                              uint64_t seenemplacehot_local_nocopy,
                                                                       seenemplacehot_local_miss;
                                                              /* phase792: fncounthot locals */
                                                              uint64_t fncounthot_local_nocopy,
                                                                       fncounthot_local_miss;
                                                              /* phase793: clrcounthot locals */
                                                              uint64_t clrcounthot_local_nocopy,
                                                                       clrcounthot_local_miss;
                                                              /* phase794: dccounthot locals */
                                                              uint64_t dccounthot_local_nocopy,
                                                                       dccounthot_local_miss;
                                                              /* phase795: pendcounthot locals */
                                                              uint64_t pendcounthot_local_nocopy,
                                                                       pendcounthot_local_miss;
                                                              /* phase796: census2msplit locals */
                                                              uint64_t census2msplit_local_nocopy,
                                                                       census2msplit_local_miss;
                                                              /* phase797: resassignhot locals */
                                                              uint64_t resassignhot_local_nocopy,
                                                                       resassignhot_local_miss;
                                                              /* phase798: readfilebufhot locals */
                                                              uint64_t readfilebufhot_local_nocopy,
                                                                       readfilebufhot_local_miss;
                                                              /* phase799: manpathappendhot locals */
                                                              uint64_t manpathappendhot_local_nocopy,
                                                                       manpathappendhot_local_miss;
                                                              /* phase800: dclearnfindhot locals */
                                                              uint64_t dclearnfindhot_local_nocopy,
                                                                       dclearnfindhot_local_miss;
                                                              /* phase801: recfindhot locals */
                                                              uint64_t recfindhot_local_nocopy,
                                                                       recfindhot_local_miss;
                                                              /* phase802: pipefailfindhot locals */
                                                              uint64_t pipefailfindhot_local_nocopy,
                                                                       pipefailfindhot_local_miss;
                                                              /* phase803: proglinehot locals */
                                                              uint64_t proglinehot_local_nocopy,
                                                                       proglinehot_local_miss;
                                                              /* phase804: recpathappendhot locals */
                                                              uint64_t recpathappendhot_local_nocopy,
                                                                       recpathappendhot_local_miss;
                                                              /* phase805: keyspathappendhot locals */
                                                              uint64_t keyspathappendhot_local_nocopy,
                                                                       keyspathappendhot_local_miss;
                                                              /* phase806: rectmpappendhot locals */
                                                              uint64_t rectmpappendhot_local_nocopy,
                                                                       rectmpappendhot_local_miss;
                                                              /* phase807: sidecarappendhot locals */
                                                              uint64_t sidecarappendhot_local_nocopy,
                                                                       sidecarappendhot_local_miss;
                                                              /* phase808: bakelogappendhot locals */
                                                              uint64_t bakelogappendhot_local_nocopy,
                                                                       bakelogappendhot_local_miss;
                                                              /* phase809: keystmpappendhot locals */
                                                              uint64_t keystmpappendhot_local_nocopy,
                                                                       keystmpappendhot_local_miss;
                                                              /* phase810: seedkeysappendhot locals */
                                                              uint64_t seedkeysappendhot_local_nocopy,
                                                                       seedkeysappendhot_local_miss;
                                                              /* phase811: progappendhot locals */
                                                              uint64_t progappendhot_local_nocopy,
                                                                       progappendhot_local_miss;
                                                              /* phase812: wgpathsappendhot locals */
                                                              uint64_t wgpathsappendhot_local_nocopy,
                                                                       wgpathsappendhot_local_miss;
                                                              /* phase813: wgtmpappendhot locals */
                                                              uint64_t wgtmpappendhot_local_nocopy,
                                                                       wgtmpappendhot_local_miss;
                                                              /* phase814: buflensfindhot locals */
                                                              uint64_t buflensfindhot_local_nocopy,
                                                                       buflensfindhot_local_miss;
                                                              /* phase815: discardfindhot locals */
                                                              uint64_t discardfindhot_local_nocopy,
                                                                       discardfindhot_local_miss;
                                                              /* phase816: countfindhot locals */
                                                              uint64_t countfindhot_local_nocopy,
                                                                       countfindhot_local_miss;
                                                              /* phase817: depthfindhot locals */
                                                              uint64_t depthfindhot_local_nocopy,
                                                                       depthfindhot_local_miss;
                                                              /* phase818: cmpfindhot locals */
                                                              uint64_t cmpfindhot_local_nocopy,
                                                                       cmpfindhot_local_miss;
                                                              /* phase819: tex3dfindhot locals */
                                                              uint64_t tex3dfindhot_local_nocopy,
                                                                       tex3dfindhot_local_miss;
                                                              /* phase820: msfindhot locals */
                                                              uint64_t msfindhot_local_nocopy,
                                                                       msfindhot_local_miss;
                                                              /* phase821: cubefindhot locals */
                                                              uint64_t cubefindhot_local_nocopy,
                                                                       cubefindhot_local_miss;
                                                              /* phase822: arrayfindhot locals */
                                                              uint64_t arrayfindhot_local_nocopy,
                                                                       arrayfindhot_local_miss;
                                                              /* phase823: tgstrfindhot locals */
                                                              uint64_t tgstrfindhot_local_nocopy,
                                                                       tgstrfindhot_local_miss;
                                                              /* phase824: cmpslotemplacehot locals */
                                                              uint64_t cmpslotemplacehot_local_nocopy,
                                                                       cmpslotemplacehot_local_miss;
                                                              /* phase825: tex3dslotemplacehot locals */
                                                              uint64_t tex3dslotemplacehot_local_nocopy,
                                                                       tex3dslotemplacehot_local_miss;
                                                              /* phase826: msslotemplacehot locals */
                                                              uint64_t msslotemplacehot_local_nocopy,
                                                                       msslotemplacehot_local_miss;
                                                              /* phase827: cubeslotemplacehot locals */
                                                              uint64_t cubeslotemplacehot_local_nocopy,
                                                                       cubeslotemplacehot_local_miss;
                                                              /* phase828: seedrecfindhot locals */
                                                              uint64_t seedrecfindhot_local_nocopy,
                                                                       seedrecfindhot_local_miss;
                                                              /* phase829: hsresizehot locals */
                                                              uint64_t hsresizehot_local_nocopy,
                                                                       hsresizehot_local_miss;
                                                              /* phase830: archpathstrhot locals */
                                                              uint64_t archpathstrhot_local_nocopy,
                                                                       archpathstrhot_local_miss;
                                                              /* phase831: dirpathstrhot locals */
                                                              uint64_t dirpathstrhot_local_nocopy,
                                                                       dirpathstrhot_local_miss;
                                                              /* phase832: archloadpathstrhot locals */
                                                              uint64_t archloadpathstrhot_local_nocopy,
                                                                       archloadpathstrhot_local_miss;
                                                              /* phase833: mslsorthot locals */
                                                              uint64_t mslsorthot_local_nocopy,
                                                                       mslsorthot_local_miss;
                                                              /* phase834: msllenhot locals */
                                                              uint64_t msllenhot_local_nocopy,
                                                                       msllenhot_local_miss;
                                                              /* phase835: fnfirsthot locals */
                                                              uint64_t fnfirsthot_local_nocopy,
                                                                       fnfirsthot_local_miss;
                                                              /* phase836: arrayslotemplacehot locals */
                                                              uint64_t arrayslotemplacehot_local_nocopy,
                                                                       arrayslotemplacehot_local_miss;
                                                              /* phase837: clrdsvkeyemplacehot locals */
                                                              uint64_t clrdsvkeyemplacehot_local_nocopy,
                                                                       clrdsvkeyemplacehot_local_miss;
                                                              /* phase838: recipedstemplacehot locals */
                                                              uint64_t recipedstemplacehot_local_nocopy,
                                                                       recipedstemplacehot_local_miss;
                                                              /* phase839: countassignhot locals */
                                                              uint64_t countassignhot_local_nocopy,
                                                                       countassignhot_local_miss;
                                                              /* phase840: lensassignhot locals */
                                                              uint64_t lensassignhot_local_nocopy,
                                                                       lensassignhot_local_miss;
                                                              /* phase841: placeassignhot locals */
                                                              uint64_t placeassignhot_local_nocopy,
                                                                       placeassignhot_local_miss;
                                                              /* phase842: classassignhot locals */
                                                              uint64_t classassignhot_local_nocopy,
                                                                       classassignhot_local_miss;
                                                              /* phase843: fnassignhot locals */
                                                              uint64_t fnassignhot_local_nocopy,
                                                                       fnassignhot_local_miss;
                                                              /* phase844: census2nsplit locals */
                                                              uint64_t census2nsplit_local_nocopy,
                                                                       census2nsplit_local_miss;
                                                              /* phase845: tgassignhot locals */
                                                              uint64_t tgassignhot_local_nocopy,
                                                                       tgassignhot_local_miss;
                                                              /* phase846: maskassignhot locals */
                                                              uint64_t maskassignhot_local_nocopy,
                                                                       maskassignhot_local_miss;
                                                              /* phase847: depthassignhot locals */
                                                              uint64_t depthassignhot_local_nocopy,
                                                                       depthassignhot_local_miss;
                                                              /* phase848: cmpassignhot locals */
                                                              uint64_t cmpassignhot_local_nocopy,
                                                                       cmpassignhot_local_miss;
                                                              /* phase849: tex3dassignhot locals */
                                                              uint64_t tex3dassignhot_local_nocopy,
                                                                       tex3dassignhot_local_miss;
                                                              /* phase850: msassignhot locals */
                                                              uint64_t msassignhot_local_nocopy,
                                                                       msassignhot_local_miss;
                                                              /* phase851: cubeassignhot locals */
                                                              uint64_t cubeassignhot_local_nocopy,
                                                                       cubeassignhot_local_miss;
                                                              /* phase852: arrayassignhot locals */
                                                              uint64_t arrayassignhot_local_nocopy,
                                                                       arrayassignhot_local_miss;
                                                              /* phase853: ensfnassignhot locals */
                                                              uint64_t ensfnassignhot_local_nocopy,
                                                                       ensfnassignhot_local_miss;
                                                              /* phase854: ensplaceassignhot locals */
                                                              uint64_t ensplaceassignhot_local_nocopy,
                                                                       ensplaceassignhot_local_miss;
                                                              /* phase855: ensdepthassignhot locals */
                                                              uint64_t ensdepthassignhot_local_nocopy,
                                                                       ensdepthassignhot_local_miss;
                                                              /* phase856: enscmpassignhot locals */
                                                              uint64_t enscmpassignhot_local_nocopy,
                                                                       enscmpassignhot_local_miss;
                                                              /* phase857: enstex3dassignhot locals */
                                                              uint64_t enstex3dassignhot_local_nocopy,
                                                                       enstex3dassignhot_local_miss;
                                                              /* phase858: ensmsassignhot locals */
                                                              uint64_t ensmsassignhot_local_nocopy,
                                                                       ensmsassignhot_local_miss;
                                                              /* phase859: enscubeassignhot locals */
                                                              uint64_t enscubeassignhot_local_nocopy,
                                                                       enscubeassignhot_local_miss;
                                                              /* phase860: ensarrayassignhot locals */
                                                              uint64_t ensarrayassignhot_local_nocopy,
                                                                       ensarrayassignhot_local_miss;
                                                              /* phase861: enslensassignhot locals */
                                                              uint64_t enslensassignhot_local_nocopy,
                                                                       enslensassignhot_local_miss;
                                                              /* phase862: enscountassignhot locals */
                                                              uint64_t enscountassignhot_local_nocopy,
                                                                       enscountassignhot_local_miss;
                                                              /* phase863: ensmaskassignhot locals */
                                                              uint64_t ensmaskassignhot_local_nocopy,
                                                                       ensmaskassignhot_local_miss;
                                                              /* phase864: ensclassassignhot locals */
                                                              uint64_t ensclassassignhot_local_nocopy,
                                                                       ensclassassignhot_local_miss;
                                                              /* phase865: enstgassignhot locals */
                                                              uint64_t enstgassignhot_local_nocopy,
                                                                       enstgassignhot_local_miss;
                                                              /* phase866: vdcacheassignhot locals */
                                                              uint64_t vdcacheassignhot_local_nocopy,
                                                                       vdcacheassignhot_local_miss;
                                                              /* phase867: wgcacheassignhot locals */
                                                              uint64_t wgcacheassignhot_local_nocopy,
                                                                       wgcacheassignhot_local_miss;
                                                              /* phase868: pipeassignhot locals */
                                                              uint64_t pipeassignhot_local_nocopy,
                                                                       pipeassignhot_local_miss;
                                                              /* phase869: cpipeassignhot locals */
                                                              uint64_t cpipeassignhot_local_nocopy,
                                                                       cpipeassignhot_local_miss;
                                                              /* phase870: ibspanassignhot locals */
                                                              uint64_t ibspanassignhot_local_nocopy,
                                                                       ibspanassignhot_local_miss;
                                                              /* phase871: ctxaliasassignhot locals */
                                                              uint64_t ctxaliasassignhot_local_nocopy,
                                                                       ctxaliasassignhot_local_miss;
                                                              /* phase872: ctxstoreassignhot locals */
                                                              uint64_t ctxstoreassignhot_local_nocopy,
                                                                       ctxstoreassignhot_local_miss;
                                                              /* phase873: ststreakassignhot locals */
                                                              uint64_t ststreakassignhot_local_nocopy,
                                                                       ststreakassignhot_local_miss;
                                                              /* phase874: depstreakassignhot locals */
                                                              uint64_t depstreakassignhot_local_nocopy,
                                                                       depstreakassignhot_local_miss;
                                                              /* phase875: resaliasassignhot locals */
                                                              uint64_t resaliasassignhot_local_nocopy,
                                                                       resaliasassignhot_local_miss;
                                                              /* phase876: census2osplit locals */
                                                              uint64_t census2osplit_local_nocopy,
                                                                       census2osplit_local_miss;
                                                              /* phase877: clrrtvassignhot locals */
                                                              uint64_t clrrtvassignhot_local_nocopy,
                                                                       clrrtvassignhot_local_miss;
                                                              /* phase878: clrdsvassignhot locals */
                                                              uint64_t clrdsvassignhot_local_nocopy,
                                                                       clrdsvassignhot_local_miss;
                                                              /* phase879: pendmapassignhot locals */
                                                              uint64_t pendmapassignhot_local_nocopy,
                                                                       pendmapassignhot_local_miss;
                                                              /* phase880: blendassignhot locals */
                                                              uint64_t blendassignhot_local_nocopy,
                                                                       blendassignhot_local_miss;
                                                              /* phase881: listassignhot locals */
                                                              uint64_t listassignhot_local_nocopy,
                                                                       listassignhot_local_miss;
                                                              /* phase882: resstoreassignhot locals */
                                                              uint64_t resstoreassignhot_local_nocopy,
                                                                       resstoreassignhot_local_miss;
                                                              /* phase883: metaslotresizehot locals */
                                                              uint64_t metaslotresizehot_local_nocopy,
                                                                       metaslotresizehot_local_miss;
                                                              /* phase884: csprevresizehot locals */
                                                              uint64_t csprevresizehot_local_nocopy,
                                                                       csprevresizehot_local_miss;
                                                              /* phase885: mapstageresizehot locals */
                                                              uint64_t mapstageresizehot_local_nocopy,
                                                                       mapstageresizehot_local_miss;
                                                              /* phase886: layoutelemsresizehot locals */
                                                              uint64_t layoutelemsresizehot_local_nocopy,
                                                                       layoutelemsresizehot_local_miss;
                                                              /* phase887: statewordsresizehot locals */
                                                              uint64_t statewordsresizehot_local_nocopy,
                                                                       statewordsresizehot_local_miss;
                                                              /* phase888: cmdhsresizehot locals */
                                                              uint64_t cmdhsresizehot_local_nocopy,
                                                                       cmdhsresizehot_local_miss;
                                                              /* phase889: vbwordsresizehot locals */
                                                              uint64_t vbwordsresizehot_local_nocopy,
                                                                       vbwordsresizehot_local_miss;
                                                              /* phase890: cpyregwordsresizehot locals */
                                                              uint64_t cpyregwordsresizehot_local_nocopy,
                                                                       cpyregwordsresizehot_local_miss;
                                                              /* phase891: resolvewordsresizehot locals */
                                                              uint64_t resolvewordsresizehot_local_nocopy,
                                                                       resolvewordsresizehot_local_miss;
                                                              /* phase892: elemcopyresizehot locals */
                                                              uint64_t elemcopyresizehot_local_nocopy,
                                                                       elemcopyresizehot_local_miss;
                                                              /* phase893: defdwresizehot locals */
                                                              uint64_t defdwresizehot_local_nocopy,
                                                                       defdwresizehot_local_miss;
                                                              /* phase894: defswresizehot locals */
                                                              uint64_t defswresizehot_local_nocopy,
                                                                       defswresizehot_local_miss;
                                                              /* phase895: clruavwordsresizehot locals */
                                                              uint64_t clruavwordsresizehot_local_nocopy,
                                                                       clruavwordsresizehot_local_miss;
                                                              /* phase896: rtuavhsresizehot locals */
                                                              uint64_t rtuavhsresizehot_local_nocopy,
                                                                       rtuavhsresizehot_local_miss;
                                                              /* phase897: recipeelemsresizehot locals */
                                                              uint64_t recipeelemsresizehot_local_nocopy,
                                                                       recipeelemsresizehot_local_miss;
                                                              /* phase898: wgdepthwordsresizehot locals */
                                                              uint64_t wgdepthwordsresizehot_local_nocopy,
                                                                       wgdepthwordsresizehot_local_miss;
                                                              /* phase899: wgsamplerwordsresizehot locals */
                                                              uint64_t wgsamplerwordsresizehot_local_nocopy,
                                                                       wgsamplerwordsresizehot_local_miss;
                                                              /* phase900: vpwordsassignhot locals */
                                                              uint64_t vpwordsassignhot_local_nocopy,
                                                                       vpwordsassignhot_local_miss;
                                                              /* phase901: scwordsassignhot locals */
                                                              uint64_t scwordsassignhot_local_nocopy,
                                                                       scwordsassignhot_local_miss;
                                                              /* phase902: updbytesassignhot locals */
                                                              uint64_t updbytesassignhot_local_nocopy,
                                                                       updbytesassignhot_local_miss;
                                                              /* phase903: clruavvalassignhot locals */
                                                              uint64_t clruavvalassignhot_local_nocopy,
                                                                       clruavvalassignhot_local_miss;
                                                              /* phase904: statedepwordsassignhot locals */
                                                              uint64_t statedepwordsassignhot_local_nocopy,
                                                                       statedepwordsassignhot_local_miss;
                                                              /* phase905: statesampwordsassignhot locals */
                                                              uint64_t statesampwordsassignhot_local_nocopy,
                                                                       statesampwordsassignhot_local_miss;
                                                              /* phase906: blendfactorassignhot locals */
                                                              uint64_t blendfactorassignhot_local_nocopy,
                                                                       blendfactorassignhot_local_miss;
                                                              /* phase907: clrrtvrgbaassignhot locals */
                                                              uint64_t clrrtvrgbaassignhot_local_nocopy,
                                                                       clrrtvrgbaassignhot_local_miss;
                                                              /* phase910: fault-tainted swap hold */
                                                              uint64_t swap910_hold, swap910_recover,
                                                                       swap910_cap;
                                                              /* phase911: nowrite swap hold */
                                                              uint64_t swap911_hold, swap911_keep;
                                                              /* phase912: blit class census */
                                                              uint64_t swap912_blit_clear,
                                                                       swap912_blit_loadonly;
                                                              /* phase913: color attachment bytes once */
                                                              uint64_t attach913_nocopy, attach913_miss;
                                                              /* phase914: depth attachment bytes once */
                                                              uint64_t dattach914_nocopy, dattach914_miss;
                                                              /* phase915: bind reset inline valid check */
                                                              uint64_t bindreset915_nocopy, bindreset915_miss;
                                                              /* phase916: swap415 census folded into attach loop */
                                                              uint64_t swapfold916_nocopy, swapfold916_miss;
                                                              /* phase917: pending-clear verdict once per pass */
                                                              uint64_t pendclr917_nocopy, pendclr917_miss;
                                                              /* phase918: pass-desc nil-slot reset skip */
                                                              uint64_t passdesc918_nocopy, passdesc918_miss;
                                                              /* phase919: attach load-action known enum */
                                                              uint64_t attachla919_nocopy, attachla919_miss;
                                                              /* phase921: store-dc known load action */
                                                              uint64_t storela921_nocopy, storela921_miss;
                                                              /* phase922: depth store-dc known load action */
                                                              uint64_t depthla922_nocopy, depthla922_miss;
                                                              /* phase923: swap census load-action once */
                                                              uint64_t swapla923_nocopy, swapla923_miss;
                                                              /* phase924: dead attached texture stores removed */
                                                              uint64_t attachdead924_nocopy, attachdead924_miss;
                                                              /* phase925: color attachment msaa bytes once */
                                                              uint64_t attachmsaa925_nocopy, attachmsaa925_miss;
                                                              /* phase926: depth attachment msaa bytes once */
                                                              uint64_t dattachmsaa926_nocopy, dattachmsaa926_miss;
                                                              /* phase927: stencil format verdict once */
                                                              uint64_t stencilfmt927_nocopy, stencilfmt927_miss;
                                                              /* phase928: dsv slot verdict once */
                                                              uint64_t dsvslot928_nocopy, dsvslot928_miss;
                                                              /* phase929: swap identity verdict once */
                                                              uint64_t swap929_nocopy, swap929_miss;
                                                              /* phase930: color load verdict once */
                                                              uint64_t loadla930_nocopy, loadla930_miss;
                                                              /* phase931: depth clear flags once */
                                                              uint64_t clrflags931_nocopy, clrflags931_miss;
                                                              /* phase932: depth single-sample verdict once */
                                                              uint64_t singlesample932_nocopy, singlesample932_miss;
                                                              /* phase933: effective RTV count once */
                                                              uint64_t nrtv933_nocopy, nrtv933_miss;
                                                              /* phase934: live encoder verdict once */
                                                              uint64_t hasrenc934_nocopy, hasrenc934_miss;
                                                              /* phase935: color RTV handle once */
                                                              uint64_t rtv935_nocopy, rtv935_miss;
                                                              /* phase936: depth pending-clear verdict once */
                                                              uint64_t hasclr936_nocopy, hasclr936_miss;
                                                              /* phase937: color single-sample verdict once */
                                                              uint64_t csingle937_nocopy, csingle937_miss;
                                                              /* phase938: effective fallback verdict once */
                                                              uint64_t fallback938_nocopy, fallback938_miss;
                                                              /* phase939: pass has-color verdict once */
                                                              uint64_t hascolor939_nocopy, hascolor939_miss;
                                                              /* phase940: depth DSV handle once */
                                                              uint64_t dsv940_nocopy, dsv940_miss;
                                                              /* phase942: depth ds_tex once */
                                                              uint64_t dstex942_nocopy, dstex942_miss;
                                                              /* phase943: pass has-ds verdict once */
                                                              uint64_t hasds943_nocopy, hasds943_miss;
                                                              /* phase944: pass size casts once */
                                                              uint64_t passwh944_nocopy, passwh944_miss;
                                                              /* phase945: rtv loop limit once */
                                                              uint64_t rtvlim945_nocopy, rtvlim945_miss;
                                                              /* phase946: pass pixels casts once */
                                                              uint64_t passpix946_nocopy, passpix946_miss;
                                                              /* phase947: pass mrt verdict once */
                                                              uint64_t passmrt947_nocopy, passmrt947_miss;
                                                              /* phase948: pass msaa verdict once */
                                                              uint64_t passmsaa948_nocopy, passmsaa948_miss;
                                                              /* phase949: pass ds-only verdict once */
                                                              uint64_t dsonly949_nocopy, dsonly949_miss;
                                                              /* phase950: pass color-ds verdict once */
                                                              uint64_t colords950_nocopy, colords950_miss;
                                                              /* phase951: depth dc bytes twice once */
                                                              uint64_t depthdcbytes951_nocopy, depthdcbytes951_miss;
                                                              /* phase952: depth clear flag once */
                                                              uint64_t depthflag952_nocopy, depthflag952_miss;
                                                              /* phase953: stencil clear flag once */
                                                              uint64_t stencilflag953_nocopy, stencilflag953_miss;
                                                              /* phase954: stencil dc bytes twice once */
                                                              uint64_t stencildcbytes954_nocopy, stencildcbytes954_miss;
                                                              /* phase955: pass no-color verdict once */
                                                              uint64_t nocolor955_nocopy, nocolor955_miss;
                                                              /* phase956: pass ds-atlas verdict once */
                                                              uint64_t passatlas956_nocopy, passatlas956_miss;
                                                              /* phase957: stencil clear verdict once */
                                                              uint64_t stclear957_nocopy, stclear957_miss;
                                                              /* phase958: depth clear verdict once */
                                                              uint64_t depthclear958_nocopy, depthclear958_miss;
                                                              /* phase959: pass color-no-ds verdict once */
                                                              uint64_t colnods959_nocopy, colnods959_miss;
                                                              /* phase960: pass ds-only small verdict once */
                                                              uint64_t dssmall960_nocopy, dssmall960_miss;
                                                              /* phase961: color attach bytes twice once */
                                                              uint64_t attachbytes961_nocopy, attachbytes961_miss;
                                                              /* phase962: depth attach bytes twice once */
                                                              uint64_t dattachbytes962_nocopy, dattachbytes962_miss;
                                                              /* phase963: dc sig state words once */
                                                              uint64_t dcsigstate963_nocopy, dcsigstate963_miss;
                                                              /* phase964: pass snapshot arrays once */
                                                              uint64_t passsnap964_nocopy, passsnap964_miss;
                                                              /* phase966: color clear rgba once */
                                                              uint64_t clrrgba966_nocopy, clrrgba966_miss;
                                                              /* phase967: depth clear values once */
                                                              uint64_t depthclr967_nocopy, depthclr967_miss;
                                                              /* phase968: pass load/clear verdicts once */
                                                              uint64_t passload968_nocopy, passload968_miss;
                                                              /* phase972: dc sig eff tex base once */
                                                              uint64_t efftex972_nocopy, efftex972_miss;
                                                              /* phase973: dc sig ps slot once */
                                                              uint64_t psslot973_nocopy, psslot973_miss;
                                                              /* phase974: dc verdict gen once */
                                                              uint64_t dcgen974_nocopy, dcgen974_miss;
                                                              /* phase975: pass any-load verdict once */
                                                              uint64_t passany975_nocopy, passany975_miss;
                                                              /* phase977: eff rtv base once */
                                                              uint64_t effrtv977_nocopy, effrtv977_miss;
                                                              /* phase978: color attachments base once */
                                                              uint64_t catt978_nocopy, catt978_miss;
                                                              /* phase979: dc sig vp sc bases once */
                                                              uint64_t dcvpsc979_nocopy, dcvpsc979_miss;
                                                              /* phase980: dc verdict set refs once */
                                                              uint64_t dcsets980_nocopy, dcsets980_miss;
                                                              /* phase981: rt res bases once */
                                                              uint64_t rtres981_nocopy, rtres981_miss;
                                                              /* phase982: swap tex cached once */
                                                              uint64_t swaptex982_nocopy, swaptex982_miss;
                                                              /* phase983: depth clear array base once */
                                                              uint64_t dclrarr983_nocopy, dclrarr983_miss;
                                                              /* phase984: dc sig ps res bases once */
                                                              uint64_t psres984_nocopy, psres984_miss;
                                                              /* phase985: swapchain handle once */
                                                              uint64_t swaph985_nocopy, swaph985_miss;
                                                              /* phase986: clear rtv end once */
                                                              uint64_t clrend986_nocopy, clrend986_miss;
                                                              /* phase988: depth clear end once */
                                                              uint64_t cldend988_nocopy, cldend988_miss;
                                                              /* phase989: pass snapshot eff bases reuse */
                                                              uint64_t snapbase989_nocopy, snapbase989_miss;
                                                              /* phase990: clear rtv empty verdict once */
                                                              uint64_t clrempty990_nocopy, clrempty990_miss;
                                                              /* phase991: swap tex cached hoist */
                                                              uint64_t swtex991_nocopy, swtex991_miss;
                                                              /* phase992: depth clear empty hoist */
                                                              uint64_t cldempty992_nocopy, cldempty992_miss;
                                                              /* phase993: attached load action once */
                                                              uint64_t attachla993_nocopy, attachla993_miss;
                                                              /* phase994: depth has-aw verdict once */
                                                              uint64_t hasaw994_nocopy, hasaw994_miss;
                                                              /* phase995: pass desc color attachments base once */
                                                              uint64_t catt995_nocopy, catt995_miss;
                                                              /* phase996: depth has-stencil verdict once */
                                                              uint64_t hasstencil996_nocopy, hasstencil996_miss;
                                                              /* phase997: depth DontCare verdict once */
                                                              uint64_t depthdc997_nocopy, depthdc997_miss;
                                                              /* phase998: redundant stencil reset skip */
                                                              uint64_t streset998_nocopy, streset998_miss;
                                                              /* phase999: depth tex presence once */
                                                              uint64_t hast999_nocopy, hast999_miss;
                                                              /* phase1000: depth attach local verdict reuse */
                                                              uint64_t dattachlocal1000_nocopy, dattachlocal1000_miss;
                                                              /* phase1001: color attach local verdict known */
                                                              uint64_t cattachlocal1001_nocopy, cattachlocal1001_miss;
                                                              /* phase1002: pass snapshot alias removal */
                                                              uint64_t snapalias1002_nocopy, snapalias1002_miss;
                                                              /* phase1003: depth tex guard verdict once */
                                                              uint64_t dtexguard1003_nocopy, dtexguard1003_miss;
                                                              /* phase1004: dc count verdict once */
                                                              uint64_t dccount1004_nocopy, dccount1004_miss;
                                                              /* phase1005: depth clear alias removal */
                                                              uint64_t clalias1005_nocopy, clalias1005_miss;
                                                              /* phase1006: depth bytes alias removal */
                                                              uint64_t dbsalias1006_nocopy, dbsalias1006_miss;
                                                              /* phase1007: swap tex alias removal */
                                                              uint64_t swtexalias1007_nocopy, swtexalias1007_miss;
                                                              /* phase1008: sbfix */
                                                              uint64_t sbfix1008_nocopy, sbfix1008_miss;
                                                              /* phase1009: laalias */
                                                              uint64_t laalias1009_nocopy, laalias1009_miss;
                                                              /* phase1010: sbalias */
                                                              uint64_t sbalias1010_nocopy, sbalias1010_miss;
                                                              /* phase1011: census2p6split */
                                                              uint64_t census2p6split1011_nocopy, census2p6split1011_miss;
                                                              /* phase1012: cflagsalias */
                                                              uint64_t cflagsalias1012_nocopy, cflagsalias1012_miss;
                                                              /* phase1013: dclralias */
                                                              uint64_t dclralias1013_nocopy, dclralias1013_miss;
                                                              /* phase1014: absalias */
                                                              uint64_t absalias1014_nocopy, absalias1014_miss;
                                                              /* phase1015: dbsalias */
                                                              uint64_t dbsalias1015_nocopy, dbsalias1015_miss;
                                                              /* phase1016: sb954alias */
                                                              uint64_t sb954alias1016_nocopy, sb954alias1016_miss;
                                                              /* phase1017: sb951alias */
                                                              uint64_t sb951alias1017_nocopy, sb951alias1017_miss;
                                                              /* phase1018: hastalias */
                                                              uint64_t hastalias1018_nocopy, hastalias1018_miss;
                                                              /* phase1019: hasdsalias */
                                                              uint64_t hasdsalias1019_nocopy, hasdsalias1019_miss;
                                                              /* phase1020: hasstencilalias1020 */
                                                              uint64_t hasstencilalias1020_nocopy, hasstencilalias1020_miss;
                                                              /* phase1021: passanyalias1021 */
                                                              uint64_t passanyalias1021_nocopy, passanyalias1021_miss;
                                                              /* phase1022: dcstatealias1022 */
                                                              uint64_t dcstatealias1022_nocopy, dcstatealias1022_miss;
                                                              /* phase1023: dcrasteralias1023 */
                                                              uint64_t dcrasteralias1023_nocopy, dcrasteralias1023_miss;
                                                              /* phase1024: dcvpscalias1024 */
                                                              uint64_t dcvpscalias1024_nocopy, dcvpscalias1024_miss;
                                                              /* phase1025: snapptralias1025 */
                                                              uint64_t snapptralias1025_nocopy, snapptralias1025_miss;
                                                              /* phase1026: nocoloralias1026 */
                                                              uint64_t nocoloralias1026_nocopy, nocoloralias1026_miss;
                                                              /* phase1027: passmrtalias1027 */
                                                              uint64_t passmrtalias1027_nocopy, passmrtalias1027_miss;
                                                              /* phase1028: colordsalias1028 */
                                                              uint64_t colordsalias1028_nocopy, colordsalias1028_miss;
                                                              /* phase1029: colnodsalias1029 */
                                                              uint64_t colnodsalias1029_nocopy, colnodsalias1029_miss;
                                                              /* phase1030: passmsaaalias1030 */
                                                              uint64_t passmsaaalias1030_nocopy, passmsaaalias1030_miss;
                                                              /* phase1031: dsonlyalias1031 */
                                                              uint64_t dsonlyalias1031_nocopy, dsonlyalias1031_miss;
                                                              /* phase1032: census2p7split1032 */
                                                              uint64_t census2p7split1032_nocopy, census2p7split1032_miss;
                                                              /* phase1033: dssmallalias1033 */
                                                              uint64_t dssmallalias1033_nocopy, dssmallalias1033_miss;
                                                              /* phase1034: stclearalias1034 */
                                                              uint64_t stclearalias1034_nocopy, stclearalias1034_miss;
                                                              /* phase1035: depthclearalias1035 */
                                                              uint64_t depthclearalias1035_nocopy, depthclearalias1035_miss;
                                                              /* phase1036: isswapalias1036 */
                                                              uint64_t isswapalias1036_nocopy, isswapalias1036_miss;
                                                              /* phase1037: csinglealias1037 */
                                                              uint64_t csinglealias1037_nocopy, csinglealias1037_miss;
                                                              /* phase1038: loadlaalias1038 */
                                                              uint64_t loadlaalias1038_nocopy, loadlaalias1038_miss;
                                                              /* phase1039: hasawalias1039 */
                                                              uint64_t hasawalias1039_nocopy, hasawalias1039_miss;
                                                              /* phase1040: hasrencalias1040 */
                                                              uint64_t hasrencalias1040_nocopy, hasrencalias1040_miss;
                                                              /* phase1041: dcgenalias1041 */
                                                              uint64_t dcgenalias1041_nocopy, dcgenalias1041_miss;
                                                              /* phase1042: fallbackalias1042 */
                                                              uint64_t fallbackalias1042_nocopy, fallbackalias1042_miss;
                                                              /* phase1043: nrtvalias1043 */
                                                              uint64_t nrtvalias1043_nocopy, nrtvalias1043_miss;
                                                              /* phase1044: dstexalias1044 */
                                                              uint64_t dstexalias1044_nocopy, dstexalias1044_miss;
                                                              /* phase1045: etexalias1045 */
                                                              uint64_t etexalias1045_nocopy, etexalias1045_miss;
                                                              /* phase1046: ertvalias1046 */
                                                              uint64_t ertvalias1046_nocopy, ertvalias1046_miss;
                                                              /* phase1047: swaphalias1047 */
                                                              uint64_t swaphalias1047_nocopy, swaphalias1047_miss;
                                                              /* phase1048: cattalias1048 */
                                                              uint64_t cattalias1048_nocopy, cattalias1048_miss;
                                                              /* phase1049: rtvlimalias1049 */
                                                              uint64_t rtvlimalias1049_nocopy, rtvlimalias1049_miss;
                                                              /* phase1050: pshalias1050 */
                                                              uint64_t pshalias1050_nocopy, pshalias1050_miss;
                                                              /* phase1051: swtexalias1051 */
                                                              uint64_t swtexalias1051_nocopy, swtexalias1051_miss;
                                                              /* census2p8split1052 */
                                                              uint64_t census2p8split1052_nocopy, census2p8split1052_miss;
                                                              /* clrendalias1053 */
                                                              uint64_t clrendalias1053_nocopy, clrendalias1053_miss;
                                                              /* cldemptyalias1054 */
                                                              uint64_t cldemptyalias1054_nocopy, cldemptyalias1054_miss;
                                                              /* laalias1055 */
                                                              uint64_t laalias1055_nocopy, laalias1055_miss;
                                                              /* psresalias1056 */
                                                              uint64_t psresalias1056_nocopy, psresalias1056_miss;
                                                              /* dcsetsalias1057 */
                                                              uint64_t dcsetsalias1057_nocopy, dcsetsalias1057_miss;
                                                              /* rtresalias1058 */
                                                              uint64_t rtresalias1058_nocopy, rtresalias1058_miss;
                                                              /* clremptyalias1059 */
                                                              uint64_t clremptyalias1059_nocopy, clremptyalias1059_miss;
                                                              /* rtvlimfix1060 */
                                                              uint64_t rtvlimfix1060_nocopy, rtvlimfix1060_miss;
                                                              /* hascoloralias1061 */
                                                              uint64_t hascoloralias1061_nocopy, hascoloralias1061_miss;
                                                              /* passwhalias1062 */
                                                              uint64_t passwhalias1062_nocopy, passwhalias1062_miss;
                                                              /* passatlasalias1063 */
                                                              uint64_t passatlasalias1063_nocopy, passatlasalias1063_miss;
                                                              /* singlealias1064 */
                                                              uint64_t singlealias1064_nocopy, singlealias1064_miss;
                                                              /* dsvslotalias1065 */
                                                              uint64_t dsvslotalias1065_nocopy, dsvslotalias1065_miss;
                                                              /* stencilflagalias1066 */
                                                              uint64_t stencilflagalias1066_nocopy, stencilflagalias1066_miss;
                                                              /* depthflagalias1067 */
                                                              uint64_t depthflagalias1067_nocopy, depthflagalias1067_miss;
                                                              /* eligalias1068 */
                                                              uint64_t eligalias1068_nocopy, eligalias1068_miss;
                                                              /* hasclralias1069 */
                                                              uint64_t hasclralias1069_nocopy, hasclralias1069_miss;
                                                              /* cflagsalias1070 */
                                                              uint64_t cflagsalias1070_nocopy, cflagsalias1070_miss;
                                                              /* dclalias1071 */
                                                              uint64_t dclalias1071_nocopy, dclalias1071_miss;
                                                              /* clr966alias1072 */
                                                              uint64_t clr966alias1072_nocopy, clr966alias1072_miss;
                                                              /* rtv935alias1073 */
                                                              uint64_t rtv935alias1073_nocopy, rtv935alias1073_miss;
                                                              /* dsv940alias1074 */
                                                              uint64_t dsv940alias1074_nocopy, dsv940alias1074_miss;
                                                              /* attalias1075 */
                                                              uint64_t attalias1075_nocopy, attalias1075_miss;
                                                              /* census2p9split1076 */
                                                              uint64_t census2p9split1076_nocopy, census2p9split1076_miss;
                                                              /* sbalias1077 */
                                                              uint64_t sbalias1077_nocopy, sbalias1077_miss;
                                                              /* dsvresalias1078 */
                                                              uint64_t dsvresalias1078_nocopy, dsvresalias1078_miss;
                                                              /* depthdcalias1079 */
                                                              uint64_t depthdcalias1079_nocopy, depthdcalias1079_miss;
                                                              /* da456alias1080 */
                                                              uint64_t da456alias1080_nocopy, da456alias1080_miss;
                                                              /* dt1003alias1081 */
                                                              uint64_t dt1003alias1081_nocopy, dt1003alias1081_miss;
                                                              /* dccountalias1082 */
                                                              uint64_t dccountalias1082_nocopy, dccountalias1082_miss;
                                                              /* fmt450alias1083 */
                                                              uint64_t fmt450alias1083_nocopy, fmt450alias1083_miss;
                                                              /* dt1003fix1084 */
                                                              uint64_t dt1003fix1084_nocopy, dt1003fix1084_miss;
                                                              /* da456dead1085 */
                                                              uint64_t da456dead1085_nocopy, da456dead1085_miss;
                                                              /* dfmt450alias1086 */
                                                              uint64_t dfmt450alias1086_nocopy, dfmt450alias1086_miss;
                                                              /* cbpp450alias1087 */
                                                              uint64_t cbpp450alias1087_nocopy, cbpp450alias1087_miss;
                                                              /* fmt450fix1088 */
                                                              uint64_t fmt450fix1088_nocopy, fmt450fix1088_miss;
                                                              /* dbpp450alias1089 */
                                                              uint64_t dbpp450alias1089_nocopy, dbpp450alias1089_miss;
                                                              /* crr448alias1090 */
                                                              uint64_t crr448alias1090_nocopy, crr448alias1090_miss;
                                                              /* drr448alias1091 */
                                                              uint64_t drr448alias1091_nocopy, drr448alias1091_miss;
                                                              /* abs925alias1092 */
                                                              uint64_t abs925alias1092_nocopy, abs925alias1092_miss;
                                                              /* dbs926alias1093 */
                                                              uint64_t dbs926alias1093_nocopy, dbs926alias1093_miss;
                                                              /* ctwthalias1094 */
                                                              uint64_t ctwthalias1094_nocopy, ctwthalias1094_miss;
                                                              /* ctscalias1095 */
                                                              uint64_t ctscalias1095_nocopy, ctscalias1095_miss;
                                                              /* census2p10split1096 */
                                                              uint64_t census2p10split1096_nocopy, census2p10split1096_miss;
                                                              /* dtwthalias1097 */
                                                              uint64_t dtwthalias1097_nocopy, dtwthalias1097_miss;
                                                              /* dtscalias1098 */
                                                              uint64_t dtscalias1098_nocopy, dtscalias1098_miss;
                                                              /* cldendalias1099 */
                                                              uint64_t cldendalias1099_nocopy, cldendalias1099_miss;
                                                              /* gen482alias1100 */
                                                              uint64_t gen482alias1100_nocopy, gen482alias1100_miss;
                                                              /* tshape453alias1101 */
                                                              uint64_t tshape453alias1101_nocopy, tshape453alias1101_miss;
                                                              /* cbring492alias1102 */
                                                              uint64_t cbring492alias1102_nocopy, cbring492alias1102_miss;
                                                              /* rring492alias1103 */
                                                              uint64_t rring492alias1103_nocopy, rring492alias1103_miss;
                                                              /* pendread482alias1104 */
                                                              uint64_t pendread482alias1104_nocopy, pendread482alias1104_miss;
                                                              /* etpt482alias1105 */
                                                              uint64_t etpt482alias1105_nocopy, etpt482alias1105_miss;
                                                              /* ovfgen486alias1106 */
                                                              uint64_t ovfgen486alias1106_nocopy, ovfgen486alias1106_miss;
                                                              /* cbrow487alias1107 */
                                                              uint64_t cbrow487alias1107_nocopy, cbrow487alias1107_miss;
                                                              /* texmask487alias1108 */
                                                              uint64_t texmask487alias1108_nocopy, texmask487alias1108_miss;
                                                              /* bufmask487alias1109 */
                                                              uint64_t bufmask487alias1109_nocopy, bufmask487alias1109_miss;
                                                              /* sampmask487alias1110 */
                                                              uint64_t sampmask487alias1110_nocopy, sampmask487alias1110_miss;
                                                              /* shph487alias1111 */
                                                              uint64_t shph487alias1111_nocopy, shph487alias1111_miss;
                                                              /* phtex487alias1112 */
                                                              uint64_t phtex487alias1112_nocopy, phtex487alias1112_miss;
                                                              /* phbuf487alias1113 */
                                                              uint64_t phbuf487alias1113_nocopy, phbuf487alias1113_miss;
                                                              /* phcmp487alias1114 */
                                                              uint64_t phcmp487alias1114_nocopy, phcmp487alias1114_miss;
                                                              /* defsamp487alias1115 */
                                                              uint64_t defsamp487alias1115_nocopy, defsamp487alias1115_miss;
                                                              /* census2p11split1116 */
                                                              uint64_t census2p11split1116_nocopy, census2p11split1116_miss;
                                                              /* tfmt453alias1117 */
                                                              uint64_t tfmt453alias1117_nocopy, tfmt453alias1117_miss;
                                                              /* cmpownedalias1118 */
                                                              uint64_t cmpownedalias1118_nocopy, cmpownedalias1118_miss;
                                                              /* ssalias1119 */
                                                              uint64_t ssalias1119_nocopy, ssalias1119_miss;
                                                              /* parsedalias1120 */
                                                              uint64_t parsedalias1120_nocopy, parsedalias1120_miss;
                                                              /* wanttexalias1121 */
                                                              uint64_t wanttexalias1121_nocopy, wanttexalias1121_miss;
                                                              /* wantbufalias1122 */
                                                              uint64_t wantbufalias1122_nocopy, wantbufalias1122_miss;
                                                              /* tty453alias1123 */
                                                              uint64_t tty453alias1123_nocopy, tty453alias1123_miss;
                                                              /* srvlensmask488alias1124 */
                                                              uint64_t srvlensmask488alias1124_nocopy, srvlensmask488alias1124_miss;
                                                              /* uavlensmask488alias1125 */
                                                              uint64_t uavlensmask488alias1125_nocopy, uavlensmask488alias1125_miss;
                                                              /* srvrow488alias1126 */
                                                              uint64_t srvrow488alias1126_nocopy, srvrow488alias1126_miss;
                                                              /* guardrawalias1127 */
                                                              uint64_t guardrawalias1127_nocopy, guardrawalias1127_miss;
                                                              /* vdesc488alias1128 */
                                                              uint64_t vdesc488alias1128_nocopy, vdesc488alias1128_miss;
                                                              /* stride488alias1129 */
                                                              uint64_t stride488alias1129_nocopy, stride488alias1129_miss;
                                                              /* lenshalias1130 */
                                                              uint64_t lenshalias1130_nocopy, lenshalias1130_miss;
                                                              /* guardslotalias1131 */
                                                              uint64_t guardslotalias1131_nocopy, guardslotalias1131_miss;
                                                              /* tyalias1132 */
                                                              uint64_t tyalias1132_nocopy, tyalias1132_miss;
                                                              /* guardbytesalias1133 */
                                                              uint64_t guardbytesalias1133_nocopy, guardbytesalias1133_miss;
                                                              /* guardabytesalias1134 */
                                                              uint64_t guardabytesalias1134_nocopy, guardabytesalias1134_miss;
                                                              /* viewlenalias1135 */
                                                              uint64_t viewlenalias1135_nocopy, viewlenalias1135_miss;
                                                              /* viewlenclampalias1136 */
                                                              uint64_t viewlenclampalias1136_nocopy, viewlenclampalias1136_miss;
                                                              /* fxattwalias1137 */
                                                              uint64_t fxattwalias1137_nocopy, fxattwalias1137_miss;
                                                              /* fxatthalias1138 */
                                                              uint64_t fxatthalias1138_nocopy, fxatthalias1138_miss;
                                                              /* smcalias1139 */
                                                              uint64_t smcalias1139_nocopy, smcalias1139_miss;
                                                              /* census2p12split1140 */
                                                              uint64_t census2p12split1140_nocopy, census2p12split1140_miss;
                                                              /* ph400samealias1141 */
                                                              uint64_t ph400samealias1141_nocopy, ph400samealias1141_miss;
                                                              /* fxattsamealias1142 */
                                                              uint64_t fxattsamealias1142_nocopy, fxattsamealias1142_miss;
                                                              /* fxgenhitalias1143 */
                                                              uint64_t fxgenhitalias1143_nocopy, fxgenhitalias1143_miss;
                                                              /* fxsamealias1144 */
                                                              uint64_t fxsamealias1144_nocopy, fxsamealias1144_miss;
                                                              /* dsalias1145 */
                                                              uint64_t dsalias1145_nocopy, dsalias1145_miss;
                                                              /* cullalias1146 */
                                                              uint64_t cullalias1146_nocopy, cullalias1146_miss;
                                                              /* windalias1147 */
                                                              uint64_t windalias1147_nocopy, windalias1147_miss;
                                                              /* fillalias1148 */
                                                              uint64_t fillalias1148_nocopy, fillalias1148_miss;
                                                              /* dbiasalias1149 */
                                                              uint64_t dbiasalias1149_nocopy, dbiasalias1149_miss;
                                                              /* att0alias1150 */
                                                              uint64_t att0alias1150_nocopy, att0alias1150_miss;
                                                              /* rt0alias1151 */
                                                              uint64_t rt0alias1151_nocopy, rt0alias1151_miss;
                                                              /* effalias1152 */
                                                              uint64_t effalias1152_nocopy, effalias1152_miss;
                                                              /* depthalias1153 */
                                                              uint64_t depthalias1153_nocopy, depthalias1153_miss;
                                                              /* rasteralias1154 */
                                                              uint64_t rasteralias1154_nocopy, rasteralias1154_miss;
                                                              /* rpalias1155 */
                                                              uint64_t rpalias1155_nocopy, rpalias1155_miss;
                                                              /* stagesalias1156 */
                                                              uint64_t stagesalias1156_nocopy, stagesalias1156_miss;
                                                              /* cbstagesalias1157 */
                                                              uint64_t cbstagesalias1157_nocopy, cbstagesalias1157_miss;
                                                              /* vshpshalias1158 */
                                                              uint64_t vshpshalias1158_nocopy, vshpshalias1158_miss;
                                                              /* vertexalias1159 */
                                                              uint64_t vertexalias1159_nocopy, vertexalias1159_miss;
                                                              /* census2p13split1160 */
                                                              uint64_t census2p13split1160_nocopy, census2p13split1160_miss;
                                                              /* stagealias1161 */
                                                              uint64_t stagealias1161_nocopy, stagealias1161_miss;
                                                              /* dtfmt453alias1162 */
                                                              uint64_t dtfmt453alias1162_nocopy, dtfmt453alias1162_miss;
                                                              /* tty453alias1163 */
                                                              uint64_t tty453alias1163_nocopy, tty453alias1163_miss;
                                                              /* shalias1164 */
                                                              uint64_t shalias1164_nocopy, shalias1164_miss;
                                                              /* lialias1165 */
                                                              uint64_t lialias1165_nocopy, lialias1165_miss;
                                                              /* pshalias1166 */
                                                              uint64_t pshalias1166_nocopy, pshalias1166_miss;
                                                              /* parsedalias1167 */
                                                              uint64_t parsedalias1167_nocopy, parsedalias1167_miss;
                                                              /* uavshalias1168 */
                                                              uint64_t uavshalias1168_nocopy, uavshalias1168_miss;
                                                              /* used380alias1169 */
                                                              uint64_t used380alias1169_nocopy, used380alias1169_miss;
                                                              /* vbgenhitalias1170 */
                                                              uint64_t vbgenhitalias1170_nocopy, vbgenhitalias1170_miss;
                                                              /* vr380alias1171 */
                                                              uint64_t vr380alias1171_nocopy, vr380alias1171_miss;
                                                              /* vbgenhitfix1172 */
                                                              uint64_t vbgenhitfix1172_nocopy, vbgenhitfix1172_miss;
                                                              /* vralias1173 */
                                                              uint64_t vralias1173_nocopy, vralias1173_miss;
                                                              /* vsalias1174 */
                                                              uint64_t vsalias1174_nocopy, vsalias1174_miss;
                                                              /* psalias1175 */
                                                              uint64_t psalias1175_nocopy, psalias1175_miss;
                                                              /* layoutalias1176 */
                                                              uint64_t layoutalias1176_nocopy, layoutalias1176_miss;
                                                              /* layoutfix1177 */
                                                              uint64_t layoutfix1177_nocopy, layoutfix1177_miss;
                                                              /* effalias1178 */
                                                              uint64_t effalias1178_nocopy, effalias1178_miss;
                                                              /* blendalias1179 */
                                                              uint64_t blendalias1179_nocopy, blendalias1179_miss;
                                                              /* needalias1180 */
                                                              uint64_t needalias1180_nocopy, needalias1180_miss;
                                                              /* pipetexalias1181 */
                                                              uint64_t pipetexalias1181_nocopy, pipetexalias1181_miss;
                                                              /* census2p14split1182 */
                                                              uint64_t census2p14split1182_nocopy, census2p14split1182_miss;
                                                              /* pipedtscalias1183 */
                                                              uint64_t pipedtscalias1183_nocopy, pipedtscalias1183_miss;
                                                              /* pipefmtalias1184 */
                                                              uint64_t pipefmtalias1184_nocopy, pipefmtalias1184_miss;
                                                              /* pipedfmtalias1185 */
                                                              uint64_t pipedfmtalias1185_nocopy, pipedfmtalias1185_miss;
                                                              /* pipestalias1186 */
                                                              uint64_t pipestalias1186_nocopy, pipestalias1186_miss;
                                                              /* pipeslotalias1187 */
                                                              uint64_t pipeslotalias1187_nocopy, pipeslotalias1187_miss;
                                                              /* pipecolortexalias1188 */
                                                              uint64_t pipecolortexalias1188_nocopy, pipecolortexalias1188_miss;
                                                              /* pipedepthtexalias1189 */
                                                              uint64_t pipedepthtexalias1189_nocopy, pipedepthtexalias1189_miss;
                                                              /* logalias1190 */
                                                              uint64_t logalias1190_nocopy, logalias1190_miss;
                                                              /* idx482alias1191 */
                                                              uint64_t idx482alias1191_nocopy, idx482alias1191_miss;
                                                              /* passwhalias1192 */
                                                              uint64_t passwhalias1192_nocopy, passwhalias1192_miss;
                                                              /* scissoralias1193 */
                                                              uint64_t scissoralias1193_nocopy, scissoralias1193_miss;
                                                              /* sceneidxalias1194 */
                                                              uint64_t sceneidxalias1194_nocopy, sceneidxalias1194_miss;
                                                              /* outsalias1195 */
                                                              uint64_t outsalias1195_nocopy, outsalias1195_miss;
                                                              /* pfnvalias1196 */
                                                              uint64_t pfnvalias1196_nocopy, pfnvalias1196_miss;
                                                              /* pixalias1197 */
                                                              uint64_t pixalias1197_nocopy, pixalias1197_miss;
                                                              /* dendwralias1198 */
                                                              uint64_t dendwralias1198_nocopy, dendwralias1198_miss;
                                                              /* qtalias1199 */
                                                              uint64_t qtalias1199_nocopy, qtalias1199_miss;
                                                              /* cap385alias1200 */
                                                              uint64_t cap385alias1200_nocopy, cap385alias1200_miss;
                                                              /* sc385alias1201 */
                                                              uint64_t sc385alias1201_nocopy, sc385alias1201_miss;
                                                              /* census2p15split1202_nocopy */
                                                              uint64_t census2p15split1202_nocopy, census2p15split1202_miss;
                                                              /* nw1203all0fcs_a */
                                                              uint64_t nw1203all0fcs_a, nw1203all0fcs_b;
                                                              /* nw1203all0fcsx_a */
                                                              uint64_t nw1203all0fcsx_a, nw1203all0fcsx_b;
                                                              /* nw1203fcs_a */
                                                              uint64_t nw1203fcs_a, nw1203fcs_b;
                                                              /* nw1203fcsx_a */
                                                              uint64_t nw1203fcsx_a, nw1203fcsx_b;
                                                              /* nw1203taint_a */
                                                              uint64_t nw1203taint_a, nw1203taint_b;
                                                              /* nw1203pd_a */
                                                              uint64_t nw1203pd_a, nw1203pd_b;
                                                              /* nw1203holds_a */
                                                              uint64_t nw1203holds_a, nw1203holds_b;
                                                              /* taint1204fcs_a */
                                                              uint64_t taint1204fcs_a, taint1204fcs_b;
                                                              /* taint1204fcsx_a */
                                                              uint64_t taint1204fcsx_a, taint1204fcsx_b;
                                                              /* taint1204clear_a */
                                                              uint64_t taint1204clear_a, taint1204clear_b;
                                                              /* taint1204pass_a */
                                                              uint64_t taint1204pass_a, taint1204pass_b;
                                                              /* cap1204holds_a */
                                                              uint64_t cap1204holds_a, cap1204holds_b;
                                                              /* cap1204pass_a */
                                                              uint64_t cap1204pass_a, cap1204pass_b;
                                                              /* cap1204age_a */
                                                              uint64_t cap1204age_a, cap1204age_b;
                                                              /* cap1204out_a */
                                                              uint64_t cap1204out_a, cap1204out_b;
                                                              /* fol1205nwpass_a */
                                                              uint64_t fol1205nwpass_a, fol1205nwpass_b;
                                                              /* fol1205nwclear_a */
                                                              uint64_t fol1205nwclear_a, fol1205nwclear_b;
                                                              /* fol1205nwload_a */
                                                              uint64_t fol1205nwload_a, fol1205nwload_b;
                                                              /* fol1205cappass_a */
                                                              uint64_t fol1205cappass_a, fol1205cappass_b;
                                                              /* fol1205capclear_a */
                                                              uint64_t fol1205capclear_a, fol1205capclear_b;
                                                              /* fol1205capload_a */
                                                              uint64_t fol1205capload_a, fol1205capload_b;
                                                              /* census2p16split1206_nocopy */
                                                              uint64_t census2p16split1206_nocopy, census2p16split1206_miss;
                                                              /* pre1207pass_a */
                                                              uint64_t pre1207pass_a, pre1207pass_b;
                                                              /* pre1207clear_a */
                                                              uint64_t pre1207clear_a, pre1207clear_b;
                                                              /* pre1207load_a */
                                                              uint64_t pre1207load_a, pre1207load_b;
                                                              /* pre1207fcs_a */
                                                              uint64_t pre1207fcs_a, pre1207fcs_b;
                                                              /* pre1207fcsx_a */
                                                              uint64_t pre1207fcsx_a, pre1207fcsx_b;
                                                              /* pre1207taint_a */
                                                              uint64_t pre1207taint_a, pre1207taint_b;
                                                              /* epi1208capage_a */
                                                              uint64_t epi1208capage_a, epi1208capage_b;
                                                              /* epi1208taintage_a */
                                                              uint64_t epi1208taintage_a, epi1208taintage_b;
                                                              /* epi1208capafternw_a */
                                                              uint64_t epi1208capafternw_a, epi1208capafternw_b;
                                                              /* epi1208nwaftercap_a */
                                                              uint64_t epi1208nwaftercap_a, epi1208nwaftercap_b;
                                                              /* epi1208cappass_a */
                                                              uint64_t epi1208cappass_a, epi1208cappass_b;
                                                              /* epi1208capclear_a */
                                                              uint64_t epi1208capclear_a, epi1208capclear_b;
                                                              /* seq1209nwprevblit_a */
                                                              uint64_t seq1209nwprevblit_a, seq1209nwprevblit_b;
                                                              /* seq1209nwprevtorn_a */
                                                              uint64_t seq1209nwprevtorn_a, seq1209nwprevtorn_b;
                                                              /* seq1209capprevblit_a */
                                                              uint64_t seq1209capprevblit_a, seq1209capprevblit_b;
                                                              /* seq1209capprevhold_a */
                                                              uint64_t seq1209capprevhold_a, seq1209capprevhold_b;
                                                              /* seq1209nwprevnw_a */
                                                              uint64_t seq1209nwprevnw_a, seq1209nwprevnw_b;
                                                              /* seq1209capprevcap_a */
                                                              uint64_t seq1209capprevcap_a, seq1209capprevcap_b;
                                                              /* census2p17split1210_nocopy */
                                                              uint64_t census2p17split1210_nocopy, census2p17split1210_miss;
                                                              /* gap1211nwle2_a */
                                                              uint64_t gap1211nwle2_a, gap1211nwle2_b;
                                                              /* gap1211caple2_a */
                                                              uint64_t gap1211caple2_a, gap1211caple2_b;
                                                              /* gap1211nwfault_a */
                                                              uint64_t gap1211nwfault_a, gap1211nwfault_b;
                                                              /* gap1211nwcap5_a */
                                                              uint64_t gap1211nwcap5_a, gap1211nwcap5_b;
                                                              /* gap1211capnw5_a */
                                                              uint64_t gap1211capnw5_a, gap1211capnw5_b;
                                                              /* gap1211first_a */
                                                              uint64_t gap1211first_a, gap1211first_b;
                                                              /* hold1212faultclear_a */
                                                              uint64_t hold1212faultclear_a, hold1212faultclear_b;
                                                              /* hold1212faultpass_a */
                                                              uint64_t hold1212faultpass_a, hold1212faultpass_b;
                                                              /* hold1212faultfcs_a */
                                                              uint64_t hold1212faultfcs_a, hold1212faultfcs_b;
                                                              /* hold1212nwprev_a */
                                                              uint64_t hold1212nwprev_a, hold1212nwprev_b;
                                                              /* hold1212torntaint_a */
                                                              uint64_t hold1212torntaint_a, hold1212torntaint_b;
                                                              /* hold1212tornpass_a */
                                                              uint64_t hold1212tornpass_a, hold1212tornpass_b;
                                                              /* blit1213cleartaint_a */
                                                              uint64_t blit1213cleartaint_a, blit1213cleartaint_b;
                                                              /* blit1213loadtaint_a */
                                                              uint64_t blit1213loadtaint_a, blit1213loadtaint_b;
                                                              /* blit1213fcs_a */
                                                              uint64_t blit1213fcs_a, blit1213fcs_b;
                                                              /* blit1213prevhold_a */
                                                              uint64_t blit1213prevhold_a, blit1213prevhold_b;
                                                              /* blit1213fault_a */
                                                              uint64_t blit1213fault_a, blit1213fault_b;
                                                              /* blit1213holds_a */
                                                              uint64_t blit1213holds_a, blit1213holds_b;
                                                              /* nonblit1214pd_a */
                                                              uint64_t nonblit1214pd_a, nonblit1214pd_b;
                                                              /* nonblit1214taint_a */
                                                              uint64_t nonblit1214taint_a, nonblit1214taint_b;
                                                              /* nonblit1214fcs_a */
                                                              uint64_t nonblit1214fcs_a, nonblit1214fcs_b;
                                                              /* nonblit1214pass_a */
                                                              uint64_t nonblit1214pass_a, nonblit1214pass_b;
                                                              /* nonblit1214clear_a */
                                                              uint64_t nonblit1214clear_a, nonblit1214clear_b;
                                                              /* nonblit1214prevhold_a */
                                                              uint64_t nonblit1214prevhold_a, nonblit1214prevhold_b;
                                                              /* census2p18split1215_nocopy */
                                                              uint64_t census2p18split1215_nocopy, census2p18split1215_miss;
                                                              /* rec1216clear_a */
                                                              uint64_t rec1216clear_a, rec1216clear_b;
                                                              /* rec1216fcs_a */
                                                              uint64_t rec1216fcs_a, rec1216fcs_b;
                                                              /* rec1216pass_a */
                                                              uint64_t rec1216pass_a, rec1216pass_b;
                                                              /* rec1216holds_a */
                                                              uint64_t rec1216holds_a, rec1216holds_b;
                                                              /* rec1216out_a */
                                                              uint64_t rec1216out_a, rec1216out_b;
                                                              /* rec1216prevclear_a */
                                                              uint64_t rec1216prevclear_a, rec1216prevclear_b;
                                                              /* pdf1217taint_a */
                                                              uint64_t pdf1217taint_a, pdf1217taint_b;
                                                              /* pdf1217fcs_a */
                                                              uint64_t pdf1217fcs_a, pdf1217fcs_b;
                                                              /* pdf1217fcsx_a */
                                                              uint64_t pdf1217fcsx_a, pdf1217fcsx_b;
                                                              /* pdf1217pass_a */
                                                              uint64_t pdf1217pass_a, pdf1217pass_b;
                                                              /* pdf1217clear_a */
                                                              uint64_t pdf1217clear_a, pdf1217clear_b;
                                                              /* pdf1217prevhold_a */
                                                              uint64_t pdf1217prevhold_a, pdf1217prevhold_b;
                                                              /* capload1218load_a */
                                                              uint64_t capload1218load_a, capload1218load_b;
                                                              /* capload1218dc_a */
                                                              uint64_t capload1218dc_a, capload1218dc_b;
                                                              /* capload1218eq_a */
                                                              uint64_t capload1218eq_a, capload1218eq_b;
                                                              /* capload1218prevclear_a */
                                                              uint64_t capload1218prevclear_a, capload1218prevclear_b;
                                                              /* capload1218prevpass_a */
                                                              uint64_t capload1218prevpass_a, capload1218prevpass_b;
                                                              /* capload1218fault_a */
                                                              uint64_t capload1218fault_a, capload1218fault_b;
                                                              /* census2p19split1219_nocopy */
                                                              uint64_t census2p19split1219_nocopy, census2p19split1219_miss;
                                                              /* nwload1220prevload_a */
                                                              uint64_t nwload1220prevload_a, nwload1220prevload_b;
                                                              /* nwload1220prevdc_a */
                                                              uint64_t nwload1220prevdc_a, nwload1220prevdc_b;
                                                              /* nwload1220prevfcs_a */
                                                              uint64_t nwload1220prevfcs_a, nwload1220prevfcs_b;
                                                              /* nwload1220holds_a */
                                                              uint64_t nwload1220holds_a, nwload1220holds_b;
                                                              /* nwload1220age_a */
                                                              uint64_t nwload1220age_a, nwload1220age_b;
                                                              /* nwload1220pd_a */
                                                              uint64_t nwload1220pd_a, nwload1220pd_b;
                                                              /* recframe1221load_a */
                                                              uint64_t recframe1221load_a, recframe1221load_b;
                                                              /* recframe1221dc_a */
                                                              uint64_t recframe1221dc_a, recframe1221dc_b;
                                                              /* recframe1221eq_a */
                                                              uint64_t recframe1221eq_a, recframe1221eq_b;
                                                              /* recframe1221prevload_a */
                                                              uint64_t recframe1221prevload_a, recframe1221prevload_b;
                                                              /* recframe1221prevdc_a */
                                                              uint64_t recframe1221prevdc_a, recframe1221prevdc_b;
                                                              /* recframe1221holds_a */
                                                              uint64_t recframe1221holds_a, recframe1221holds_b;
                                                              /* nwskip1222skip_a */
                                                              uint64_t nwskip1222skip_a, nwskip1222skip_b;
                                                              /* nwskip1222hold_a */
                                                              uint64_t nwskip1222hold_a, nwskip1222hold_b;
                                                              /* nwskip1222streak_a */
                                                              uint64_t nwskip1222streak_a, nwskip1222streak_b;
                                                              /* nwskip1222pci_a */
                                                              uint64_t nwskip1222pci_a, nwskip1222pci_b;
                                                              /* nwskip1222cbi_a */
                                                              uint64_t nwskip1222cbi_a, nwskip1222cbi_b;
                                                              /* nwskip1222poison_a */
                                                              uint64_t nwskip1222poison_a, nwskip1222poison_b;
                                                              /* census2p20split1223_nocopy */
                                                              uint64_t census2p20split1223_nocopy, census2p20split1223_miss;
                                                              /* capskip1224skip_a */
                                                              uint64_t capskip1224skip_a, capskip1224skip_b;
                                                              /* capskip1224hold_a */
                                                              uint64_t capskip1224hold_a, capskip1224hold_b;
                                                              /* capskip1224streak_a */
                                                              uint64_t capskip1224streak_a, capskip1224streak_b;
                                                              /* capskip1224pci_a */
                                                              uint64_t capskip1224pci_a, capskip1224pci_b;
                                                              /* capskip1224cbi_a */
                                                              uint64_t capskip1224cbi_a, capskip1224cbi_b;
                                                              /* capskip1224poison_a */
                                                              uint64_t capskip1224poison_a, capskip1224poison_b;
                                                              /* taintskip1225skip_a */
                                                              uint64_t taintskip1225skip_a, taintskip1225skip_b;
                                                              /* taintskip1225hold_a */
                                                              uint64_t taintskip1225hold_a, taintskip1225hold_b;
                                                              /* taintskip1225streak_a */
                                                              uint64_t taintskip1225streak_a, taintskip1225streak_b;
                                                              /* taintskip1225pci_a */
                                                              uint64_t taintskip1225pci_a, taintskip1225pci_b;
                                                              /* taintskip1225cbi_a */
                                                              uint64_t taintskip1225cbi_a, taintskip1225cbi_b;
                                                              /* taintskip1225poison_a */
                                                              uint64_t taintskip1225poison_a, taintskip1225poison_b;
                                                              /* tornskip1226skip_a */
                                                              uint64_t tornskip1226skip_a, tornskip1226skip_b;
                                                              /* tornskip1226hold_a */
                                                              uint64_t tornskip1226hold_a, tornskip1226hold_b;
                                                              /* tornskip1226streak_a */
                                                              uint64_t tornskip1226streak_a, tornskip1226streak_b;
                                                              /* tornskip1226pci_a */
                                                              uint64_t tornskip1226pci_a, tornskip1226pci_b;
                                                              /* tornskip1226cbi_a */
                                                              uint64_t tornskip1226cbi_a, tornskip1226cbi_b;
                                                              /* tornskip1226poison_a */
                                                              uint64_t tornskip1226poison_a, tornskip1226poison_b;
                                                              /* faultholdskip1227skip_a */
                                                              uint64_t faultholdskip1227skip_a, faultholdskip1227skip_b;
                                                              /* faultholdskip1227hold_a */
                                                              uint64_t faultholdskip1227hold_a, faultholdskip1227hold_b;
                                                              /* faultholdskip1227streak_a */
                                                              uint64_t faultholdskip1227streak_a, faultholdskip1227streak_b;
                                                              /* faultholdskip1227pci_a */
                                                              uint64_t faultholdskip1227pci_a, faultholdskip1227pci_b;
                                                              /* faultholdskip1227cbi_a */
                                                              uint64_t faultholdskip1227cbi_a, faultholdskip1227cbi_b;
                                                              /* faultholdskip1227poison_a */
                                                              uint64_t faultholdskip1227poison_a, faultholdskip1227poison_b;
                                                              /* census2p21split1228_nocopy */
                                                              uint64_t census2p21split1228_nocopy, census2p21split1228_miss;
                                                              /* nwholdskip1229skip_a */
                                                              uint64_t nwholdskip1229skip_a, nwholdskip1229skip_b;
                                                              /* nwholdskip1229hold_a */
                                                              uint64_t nwholdskip1229hold_a, nwholdskip1229hold_b;
                                                              /* nwholdskip1229streak_a */
                                                              uint64_t nwholdskip1229streak_a, nwholdskip1229streak_b;
                                                              /* nwholdskip1229pci_a */
                                                              uint64_t nwholdskip1229pci_a, nwholdskip1229pci_b;
                                                              /* nwholdskip1229cbi_a */
                                                              uint64_t nwholdskip1229cbi_a, nwholdskip1229cbi_b;
                                                              /* nwholdskip1229poison_a */
                                                              uint64_t nwholdskip1229poison_a, nwholdskip1229poison_b;
                                                              /* blitskip1230skip_a */
                                                              uint64_t blitskip1230skip_a, blitskip1230skip_b;
                                                              /* blitskip1230hold_a */
                                                              uint64_t blitskip1230hold_a, blitskip1230hold_b;
                                                              /* blitskip1230streak_a */
                                                              uint64_t blitskip1230streak_a, blitskip1230streak_b;
                                                              /* blitskip1230pci_a */
                                                              uint64_t blitskip1230pci_a, blitskip1230pci_b;
                                                              /* blitskip1230cbi_a */
                                                              uint64_t blitskip1230cbi_a, blitskip1230cbi_b;
                                                              /* blitskip1230poison_a */
                                                              uint64_t blitskip1230poison_a, blitskip1230poison_b;
                                                              /* retryskip1231skip_a */
                                                              uint64_t retryskip1231skip_a, retryskip1231skip_b;
                                                              /* retryskip1231hold_a */
                                                              uint64_t retryskip1231hold_a, retryskip1231hold_b;
                                                              /* retryskip1231streak_a */
                                                              uint64_t retryskip1231streak_a, retryskip1231streak_b;
                                                              /* retryskip1231pci_a */
                                                              uint64_t retryskip1231pci_a, retryskip1231pci_b;
                                                              /* retryskip1231cbi_a */
                                                              uint64_t retryskip1231cbi_a, retryskip1231cbi_b;
                                                              /* retryskip1231poison_a */
                                                              uint64_t retryskip1231poison_a, retryskip1231poison_b;
                                                              /* census2p22split1232_nocopy */
                                                              uint64_t census2p22split1232_nocopy, census2p22split1232_miss;
                                                              /* nodrawskip1233skip_a */
                                                              uint64_t nodrawskip1233skip_a, nodrawskip1233skip_b;
                                                              /* nodrawskip1233hold_a */
                                                              uint64_t nodrawskip1233hold_a, nodrawskip1233hold_b;
                                                              /* nodrawskip1233streak_a */
                                                              uint64_t nodrawskip1233streak_a, nodrawskip1233streak_b;
                                                              /* nodrawskip1233pci_a */
                                                              uint64_t nodrawskip1233pci_a, nodrawskip1233pci_b;
                                                              /* nodrawskip1233cbi_a */
                                                              uint64_t nodrawskip1233cbi_a, nodrawskip1233cbi_b;
                                                              /* nodrawskip1233poison_a */
                                                              uint64_t nodrawskip1233poison_a, nodrawskip1233poison_b;
                                                              /* noencskip1234skip_a */
                                                              uint64_t noencskip1234skip_a, noencskip1234skip_b;
                                                              /* noencskip1234hold_a */
                                                              uint64_t noencskip1234hold_a, noencskip1234hold_b;
                                                              /* noencskip1234streak_a */
                                                              uint64_t noencskip1234streak_a, noencskip1234streak_b;
                                                              /* noencskip1234pci_a */
                                                              uint64_t noencskip1234pci_a, noencskip1234pci_b;
                                                              /* noencskip1234cbi_a */
                                                              uint64_t noencskip1234cbi_a, noencskip1234cbi_b;
                                                              /* noencskip1234poison_a */
                                                              uint64_t noencskip1234poison_a, noencskip1234poison_b;
                                                              /* notexskip1235skip_a */
                                                              uint64_t notexskip1235skip_a, notexskip1235skip_b;
                                                              /* notexskip1235hold_a */
                                                              uint64_t notexskip1235hold_a, notexskip1235hold_b;
                                                              /* notexskip1235streak_a */
                                                              uint64_t notexskip1235streak_a, notexskip1235streak_b;
                                                              /* notexskip1235pci_a */
                                                              uint64_t notexskip1235pci_a, notexskip1235pci_b;
                                                              /* notexskip1235cbi_a */
                                                              uint64_t notexskip1235cbi_a, notexskip1235cbi_b;
                                                              /* notexskip1235poison_a */
                                                              uint64_t notexskip1235poison_a, notexskip1235poison_b;
                                                              /* census2p23split1236_nocopy */
                                                              uint64_t census2p23split1236_nocopy, census2p23split1236_miss;
                                                              /* fmtmissskip1237skip_a */
                                                              uint64_t fmtmissskip1237skip_a, fmtmissskip1237skip_b;
                                                              /* fmtmissskip1237hold_a */
                                                              uint64_t fmtmissskip1237hold_a, fmtmissskip1237hold_b;
                                                              /* fmtmissskip1237streak_a */
                                                              uint64_t fmtmissskip1237streak_a, fmtmissskip1237streak_b;
                                                              /* fmtmissskip1237pci_a */
                                                              uint64_t fmtmissskip1237pci_a, fmtmissskip1237pci_b;
                                                              /* fmtmissskip1237cbi_a */
                                                              uint64_t fmtmissskip1237cbi_a, fmtmissskip1237cbi_b;
                                                              /* fmtmissskip1237poison_a */
                                                              uint64_t fmtmissskip1237poison_a, fmtmissskip1237poison_b;
                                                              /* nonblitskip1238skip_a */
                                                              uint64_t nonblitskip1238skip_a, nonblitskip1238skip_b;
                                                              /* nonblitskip1238hold_a */
                                                              uint64_t nonblitskip1238hold_a, nonblitskip1238hold_b;
                                                              /* nonblitskip1238streak_a */
                                                              uint64_t nonblitskip1238streak_a, nonblitskip1238streak_b;
                                                              /* nonblitskip1238pci_a */
                                                              uint64_t nonblitskip1238pci_a, nonblitskip1238pci_b;
                                                              /* nonblitskip1238cbi_a */
                                                              uint64_t nonblitskip1238cbi_a, nonblitskip1238cbi_b;
                                                              /* nonblitskip1238poison_a */
                                                              uint64_t nonblitskip1238poison_a, nonblitskip1238poison_b;
                                                              /* retryframe1239taint_a */
                                                              uint64_t retryframe1239taint_a, retryframe1239taint_b;
                                                              /* retryframe1239fcs_a */
                                                              uint64_t retryframe1239fcs_a, retryframe1239fcs_b;
                                                              /* retryframe1239pass_a */
                                                              uint64_t retryframe1239pass_a, retryframe1239pass_b;
                                                              /* retryframe1239clear_a */
                                                              uint64_t retryframe1239clear_a, retryframe1239clear_b;
                                                              /* retryframe1239holds_a */
                                                              uint64_t retryframe1239holds_a, retryframe1239holds_b;
                                                              /* retryframe1239pd_a */
                                                              uint64_t retryframe1239pd_a, retryframe1239pd_b;
                                                              /* notexframe1240taint_a */
                                                              uint64_t notexframe1240taint_a, notexframe1240taint_b;
                                                              /* notexframe1240fcs_a */
                                                              uint64_t notexframe1240fcs_a, notexframe1240fcs_b;
                                                              /* notexframe1240pass_a */
                                                              uint64_t notexframe1240pass_a, notexframe1240pass_b;
                                                              /* notexframe1240clear_a */
                                                              uint64_t notexframe1240clear_a, notexframe1240clear_b;
                                                              /* notexframe1240holds_a */
                                                              uint64_t notexframe1240holds_a, notexframe1240holds_b;
                                                              /* notexframe1240pd_a */
                                                              uint64_t notexframe1240pd_a, notexframe1240pd_b;
                                                              /* census2p24split1241_nocopy */
                                                              uint64_t census2p24split1241_nocopy, census2p24split1241_miss;
                                                              /* nodrawframe1242taint_a */
                                                              uint64_t nodrawframe1242taint_a, nodrawframe1242taint_b;
                                                              /* nodrawframe1242fcs_a */
                                                              uint64_t nodrawframe1242fcs_a, nodrawframe1242fcs_b;
                                                              /* nodrawframe1242pass_a */
                                                              uint64_t nodrawframe1242pass_a, nodrawframe1242pass_b;
                                                              /* nodrawframe1242clear_a */
                                                              uint64_t nodrawframe1242clear_a, nodrawframe1242clear_b;
                                                              /* nodrawframe1242holds_a */
                                                              uint64_t nodrawframe1242holds_a, nodrawframe1242holds_b;
                                                              /* nodrawframe1242pd_a */
                                                              uint64_t nodrawframe1242pd_a, nodrawframe1242pd_b;
                                                              /* blitframe1243taint_a */
                                                              uint64_t blitframe1243taint_a, blitframe1243taint_b;
                                                              /* blitframe1243fcs_a */
                                                              uint64_t blitframe1243fcs_a, blitframe1243fcs_b;
                                                              /* blitframe1243pass_a */
                                                              uint64_t blitframe1243pass_a, blitframe1243pass_b;
                                                              /* blitframe1243clear_a */
                                                              uint64_t blitframe1243clear_a, blitframe1243clear_b;
                                                              /* blitframe1243holds_a */
                                                              uint64_t blitframe1243holds_a, blitframe1243holds_b;
                                                              /* blitframe1243pd_a */
                                                              uint64_t blitframe1243pd_a, blitframe1243pd_b;
                                                              /* faultholdframe1244taint_a */
                                                              uint64_t faultholdframe1244taint_a, faultholdframe1244taint_b;
                                                              /* faultholdframe1244fcs_a */
                                                              uint64_t faultholdframe1244fcs_a, faultholdframe1244fcs_b;
                                                              /* faultholdframe1244pass_a */
                                                              uint64_t faultholdframe1244pass_a, faultholdframe1244pass_b;
                                                              /* faultholdframe1244clear_a */
                                                              uint64_t faultholdframe1244clear_a, faultholdframe1244clear_b;
                                                              /* faultholdframe1244holds_a */
                                                              uint64_t faultholdframe1244holds_a, faultholdframe1244holds_b;
                                                              /* faultholdframe1244pd_a */
                                                              uint64_t faultholdframe1244pd_a, faultholdframe1244pd_b;
                                                              /* census2p25split1245_nocopy */
                                                              uint64_t census2p25split1245_nocopy, census2p25split1245_miss;
                                                              /* fmtmissframe1246taint_a */
                                                              uint64_t fmtmissframe1246taint_a, fmtmissframe1246taint_b;
                                                              /* fmtmissframe1246fcs_a */
                                                              uint64_t fmtmissframe1246fcs_a, fmtmissframe1246fcs_b;
                                                              /* fmtmissframe1246pass_a */
                                                              uint64_t fmtmissframe1246pass_a, fmtmissframe1246pass_b;
                                                              /* fmtmissframe1246clear_a */
                                                              uint64_t fmtmissframe1246clear_a, fmtmissframe1246clear_b;
                                                              /* fmtmissframe1246holds_a */
                                                              uint64_t fmtmissframe1246holds_a, fmtmissframe1246holds_b;
                                                              /* fmtmissframe1246pd_a */
                                                              uint64_t fmtmissframe1246pd_a, fmtmissframe1246pd_b;
                                                              /* tornframe1247taint_a */
                                                              uint64_t tornframe1247taint_a, tornframe1247taint_b;
                                                              /* tornframe1247fcs_a */
                                                              uint64_t tornframe1247fcs_a, tornframe1247fcs_b;
                                                              /* tornframe1247pass_a */
                                                              uint64_t tornframe1247pass_a, tornframe1247pass_b;
                                                              /* tornframe1247clear_a */
                                                              uint64_t tornframe1247clear_a, tornframe1247clear_b;
                                                              /* tornframe1247holds_a */
                                                              uint64_t tornframe1247holds_a, tornframe1247holds_b;
                                                              /* tornframe1247pd_a */
                                                              uint64_t tornframe1247pd_a, tornframe1247pd_b;
                                                              /* nwholdframe1248taint_a */
                                                              uint64_t nwholdframe1248taint_a, nwholdframe1248taint_b;
                                                              /* nwholdframe1248fcs_a */
                                                              uint64_t nwholdframe1248fcs_a, nwholdframe1248fcs_b;
                                                              /* nwholdframe1248pass_a */
                                                              uint64_t nwholdframe1248pass_a, nwholdframe1248pass_b;
                                                              /* nwholdframe1248clear_a */
                                                              uint64_t nwholdframe1248clear_a, nwholdframe1248clear_b;
                                                              /* nwholdframe1248holds_a */
                                                              uint64_t nwholdframe1248holds_a, nwholdframe1248holds_b;
                                                              /* nwholdframe1248pd_a */
                                                              uint64_t nwholdframe1248pd_a, nwholdframe1248pd_b;
                                                              /* census2p26split1249_nocopy */
                                                              uint64_t census2p26split1249_nocopy, census2p26split1249_miss;
                                                              /* noencframe1250taint_a */
                                                              uint64_t noencframe1250taint_a, noencframe1250taint_b;
                                                              /* noencframe1250fcs_a */
                                                              uint64_t noencframe1250fcs_a, noencframe1250fcs_b;
                                                              /* noencframe1250pass_a */
                                                              uint64_t noencframe1250pass_a, noencframe1250pass_b;
                                                              /* noencframe1250clear_a */
                                                              uint64_t noencframe1250clear_a, noencframe1250clear_b;
                                                              /* noencframe1250holds_a */
                                                              uint64_t noencframe1250holds_a, noencframe1250holds_b;
                                                              /* noencframe1250pd_a */
                                                              uint64_t noencframe1250pd_a, noencframe1250pd_b;
                                                              /* blitload1251load_a */
                                                              uint64_t blitload1251load_a, blitload1251load_b;
                                                              /* blitload1251dc_a */
                                                              uint64_t blitload1251dc_a, blitload1251dc_b;
                                                              /* blitload1251eq_a */
                                                              uint64_t blitload1251eq_a, blitload1251eq_b;
                                                              /* blitload1251cleareq_a */
                                                              uint64_t blitload1251cleareq_a, blitload1251cleareq_b;
                                                              /* blitload1251fault_a */
                                                              uint64_t blitload1251fault_a, blitload1251fault_b;
                                                              /* blitload1251cap_a */
                                                              uint64_t blitload1251cap_a, blitload1251cap_b;
                                                              /* faultholdload1252load_a */
                                                              uint64_t faultholdload1252load_a, faultholdload1252load_b;
                                                              /* faultholdload1252dc_a */
                                                              uint64_t faultholdload1252dc_a, faultholdload1252dc_b;
                                                              /* faultholdload1252eq_a */
                                                              uint64_t faultholdload1252eq_a, faultholdload1252eq_b;
                                                              /* faultholdload1252cleareq_a */
                                                              uint64_t faultholdload1252cleareq_a, faultholdload1252cleareq_b;
                                                              /* faultholdload1252fault_a */
                                                              uint64_t faultholdload1252fault_a, faultholdload1252fault_b;
                                                              /* faultholdload1252cap_a */
                                                              uint64_t faultholdload1252cap_a, faultholdload1252cap_b;
                                                              /* tornload1253load_a */
                                                              uint64_t tornload1253load_a, tornload1253load_b;
                                                              /* tornload1253dc_a */
                                                              uint64_t tornload1253dc_a, tornload1253dc_b;
                                                              /* tornload1253eq_a */
                                                              uint64_t tornload1253eq_a, tornload1253eq_b;
                                                              /* tornload1253cleareq_a */
                                                              uint64_t tornload1253cleareq_a, tornload1253cleareq_b;
                                                              /* tornload1253fault_a */
                                                              uint64_t tornload1253fault_a, tornload1253fault_b;
                                                              /* tornload1253cap_a */
                                                              uint64_t tornload1253cap_a, tornload1253cap_b;
                                                              /* census2p27split1254_nocopy */
                                                              uint64_t census2p27split1254_nocopy, census2p27split1254_miss;
                                                              /* nwholdload1255load_a */
                                                              uint64_t nwholdload1255load_a, nwholdload1255load_b;
                                                              /* nwholdload1255dc_a */
                                                              uint64_t nwholdload1255dc_a, nwholdload1255dc_b;
                                                              /* nwholdload1255eq_a */
                                                              uint64_t nwholdload1255eq_a, nwholdload1255eq_b;
                                                              /* nwholdload1255cleareq_a */
                                                              uint64_t nwholdload1255cleareq_a, nwholdload1255cleareq_b;
                                                              /* nwholdload1255fault_a */
                                                              uint64_t nwholdload1255fault_a, nwholdload1255fault_b;
                                                              /* nwholdload1255cap_a */
                                                              uint64_t nwholdload1255cap_a, nwholdload1255cap_b;
                                                              /* noencload1256load_a */
                                                              uint64_t noencload1256load_a, noencload1256load_b;
                                                              /* noencload1256dc_a */
                                                              uint64_t noencload1256dc_a, noencload1256dc_b;
                                                              /* noencload1256eq_a */
                                                              uint64_t noencload1256eq_a, noencload1256eq_b;
                                                              /* noencload1256cleareq_a */
                                                              uint64_t noencload1256cleareq_a, noencload1256cleareq_b;
                                                              /* noencload1256fault_a */
                                                              uint64_t noencload1256fault_a, noencload1256fault_b;
                                                              /* noencload1256cap_a */
                                                              uint64_t noencload1256cap_a, noencload1256cap_b;
                                                              /* retryload1257load_a */
                                                              uint64_t retryload1257load_a, retryload1257load_b;
                                                              /* retryload1257dc_a */
                                                              uint64_t retryload1257dc_a, retryload1257dc_b;
                                                              /* retryload1257eq_a */
                                                              uint64_t retryload1257eq_a, retryload1257eq_b;
                                                              /* retryload1257cleareq_a */
                                                              uint64_t retryload1257cleareq_a, retryload1257cleareq_b;
                                                              /* retryload1257fault_a */
                                                              uint64_t retryload1257fault_a, retryload1257fault_b;
                                                              /* retryload1257cap_a */
                                                              uint64_t retryload1257cap_a, retryload1257cap_b;
                                                              /* census2p28split1258_nocopy */
                                                              uint64_t census2p28split1258_nocopy, census2p28split1258_miss;
                                                              /* nodrawload1259load_a */
                                                              uint64_t nodrawload1259load_a, nodrawload1259load_b;
                                                              /* nodrawload1259dc_a */
                                                              uint64_t nodrawload1259dc_a, nodrawload1259dc_b;
                                                              /* nodrawload1259eq_a */
                                                              uint64_t nodrawload1259eq_a, nodrawload1259eq_b;
                                                              /* nodrawload1259cleareq_a */
                                                              uint64_t nodrawload1259cleareq_a, nodrawload1259cleareq_b;
                                                              /* nodrawload1259fault_a */
                                                              uint64_t nodrawload1259fault_a, nodrawload1259fault_b;
                                                              /* nodrawload1259cap_a */
                                                              uint64_t nodrawload1259cap_a, nodrawload1259cap_b;
                                                              /* fmtload1260load_a */
                                                              uint64_t fmtload1260load_a, fmtload1260load_b;
                                                              /* fmtload1260dc_a */
                                                              uint64_t fmtload1260dc_a, fmtload1260dc_b;
                                                              /* fmtload1260eq_a */
                                                              uint64_t fmtload1260eq_a, fmtload1260eq_b;
                                                              /* fmtload1260cleareq_a */
                                                              uint64_t fmtload1260cleareq_a, fmtload1260cleareq_b;
                                                              /* fmtload1260fault_a */
                                                              uint64_t fmtload1260fault_a, fmtload1260fault_b;
                                                              /* fmtload1260cap_a */
                                                              uint64_t fmtload1260cap_a, fmtload1260cap_b;
                                                              /* notexload1261load_a */
                                                              uint64_t notexload1261load_a, notexload1261load_b;
                                                              /* notexload1261dc_a */
                                                              uint64_t notexload1261dc_a, notexload1261dc_b;
                                                              /* notexload1261eq_a */
                                                              uint64_t notexload1261eq_a, notexload1261eq_b;
                                                              /* notexload1261cleareq_a */
                                                              uint64_t notexload1261cleareq_a, notexload1261cleareq_b;
                                                              /* notexload1261fault_a */
                                                              uint64_t notexload1261fault_a, notexload1261fault_b;
                                                              /* notexload1261cap_a */
                                                              uint64_t notexload1261cap_a, notexload1261cap_b;
                                                              /* census2p29split1262_nocopy */
                                                              uint64_t census2p29split1262_nocopy, census2p29split1262_miss;
                                                              /* blitpass1263p0_a */
                                                              uint64_t blitpass1263p0_a, blitpass1263p0_b;
                                                              /* blitpass1263p1_a */
                                                              uint64_t blitpass1263p1_a, blitpass1263p1_b;
                                                              /* blitpass1263pgt_a */
                                                              uint64_t blitpass1263pgt_a, blitpass1263pgt_b;
                                                              /* blitpass1263c0_a */
                                                              uint64_t blitpass1263c0_a, blitpass1263c0_b;
                                                              /* blitpass1263c1_a */
                                                              uint64_t blitpass1263c1_a, blitpass1263c1_b;
                                                              /* blitpass1263cgt_a */
                                                              uint64_t blitpass1263cgt_a, blitpass1263cgt_b;
                                                              /* faultholdpass1264p0_a */
                                                              uint64_t faultholdpass1264p0_a, faultholdpass1264p0_b;
                                                              /* faultholdpass1264p1_a */
                                                              uint64_t faultholdpass1264p1_a, faultholdpass1264p1_b;
                                                              /* faultholdpass1264pgt_a */
                                                              uint64_t faultholdpass1264pgt_a, faultholdpass1264pgt_b;
                                                              /* faultholdpass1264c0_a */
                                                              uint64_t faultholdpass1264c0_a, faultholdpass1264c0_b;
                                                              /* faultholdpass1264c1_a */
                                                              uint64_t faultholdpass1264c1_a, faultholdpass1264c1_b;
                                                              /* faultholdpass1264cgt_a */
                                                              uint64_t faultholdpass1264cgt_a, faultholdpass1264cgt_b;
                                                              /* tornpass1265p0_a */
                                                              uint64_t tornpass1265p0_a, tornpass1265p0_b;
                                                              /* tornpass1265p1_a */
                                                              uint64_t tornpass1265p1_a, tornpass1265p1_b;
                                                              /* tornpass1265pgt_a */
                                                              uint64_t tornpass1265pgt_a, tornpass1265pgt_b;
                                                              /* tornpass1265c0_a */
                                                              uint64_t tornpass1265c0_a, tornpass1265c0_b;
                                                              /* tornpass1265c1_a */
                                                              uint64_t tornpass1265c1_a, tornpass1265c1_b;
                                                              /* tornpass1265cgt_a */
                                                              uint64_t tornpass1265cgt_a, tornpass1265cgt_b;
                                                              /* census2p30split1266_nocopy */
                                                              uint64_t census2p30split1266_nocopy, census2p30split1266_miss;
                                                              /* nwholdpass1267p0_a */
                                                              uint64_t nwholdpass1267p0_a, nwholdpass1267p0_b;
                                                              /* nwholdpass1267p1_a */
                                                              uint64_t nwholdpass1267p1_a, nwholdpass1267p1_b;
                                                              /* nwholdpass1267pgt_a */
                                                              uint64_t nwholdpass1267pgt_a, nwholdpass1267pgt_b;
                                                              /* nwholdpass1267c0_a */
                                                              uint64_t nwholdpass1267c0_a, nwholdpass1267c0_b;
                                                              /* nwholdpass1267c1_a */
                                                              uint64_t nwholdpass1267c1_a, nwholdpass1267c1_b;
                                                              /* nwholdpass1267cgt_a */
                                                              uint64_t nwholdpass1267cgt_a, nwholdpass1267cgt_b;
                                                              /* noencpass1268p0_a */
                                                              uint64_t noencpass1268p0_a, noencpass1268p0_b;
                                                              /* noencpass1268p1_a */
                                                              uint64_t noencpass1268p1_a, noencpass1268p1_b;
                                                              /* noencpass1268pgt_a */
                                                              uint64_t noencpass1268pgt_a, noencpass1268pgt_b;
                                                              /* noencpass1268c0_a */
                                                              uint64_t noencpass1268c0_a, noencpass1268c0_b;
                                                              /* noencpass1268c1_a */
                                                              uint64_t noencpass1268c1_a, noencpass1268c1_b;
                                                              /* noencpass1268cgt_a */
                                                              uint64_t noencpass1268cgt_a, noencpass1268cgt_b;
                                                              /* retrypass1269p0_a */
                                                              uint64_t retrypass1269p0_a, retrypass1269p0_b;
                                                              /* retrypass1269p1_a */
                                                              uint64_t retrypass1269p1_a, retrypass1269p1_b;
                                                              /* retrypass1269pgt_a */
                                                              uint64_t retrypass1269pgt_a, retrypass1269pgt_b;
                                                              /* retrypass1269c0_a */
                                                              uint64_t retrypass1269c0_a, retrypass1269c0_b;
                                                              /* retrypass1269c1_a */
                                                              uint64_t retrypass1269c1_a, retrypass1269c1_b;
                                                              /* retrypass1269cgt_a */
                                                              uint64_t retrypass1269cgt_a, retrypass1269cgt_b;
                                                              /* nodrawpass1270p0_a */
                                                              uint64_t nodrawpass1270p0_a, nodrawpass1270p0_b;
                                                              /* nodrawpass1270p1_a */
                                                              uint64_t nodrawpass1270p1_a, nodrawpass1270p1_b;
                                                              /* nodrawpass1270pgt_a */
                                                              uint64_t nodrawpass1270pgt_a, nodrawpass1270pgt_b;
                                                              /* nodrawpass1270c0_a */
                                                              uint64_t nodrawpass1270c0_a, nodrawpass1270c0_b;
                                                              /* nodrawpass1270c1_a */
                                                              uint64_t nodrawpass1270c1_a, nodrawpass1270c1_b;
                                                              /* nodrawpass1270cgt_a */
                                                              uint64_t nodrawpass1270cgt_a, nodrawpass1270cgt_b;
                                                              /* census2p31split1271_nocopy */
                                                              uint64_t census2p31split1271_nocopy, census2p31split1271_miss;
                                                              /* fmtmisspass1272p0_a */
                                                              uint64_t fmtmisspass1272p0_a, fmtmisspass1272p0_b;
                                                              /* fmtmisspass1272p1_a */
                                                              uint64_t fmtmisspass1272p1_a, fmtmisspass1272p1_b;
                                                              /* fmtmisspass1272pgt_a */
                                                              uint64_t fmtmisspass1272pgt_a, fmtmisspass1272pgt_b;
                                                              /* fmtmisspass1272c0_a */
                                                              uint64_t fmtmisspass1272c0_a, fmtmisspass1272c0_b;
                                                              /* fmtmisspass1272c1_a */
                                                              uint64_t fmtmisspass1272c1_a, fmtmisspass1272c1_b;
                                                              /* fmtmisspass1272cgt_a */
                                                              uint64_t fmtmisspass1272cgt_a, fmtmisspass1272cgt_b;
/* notexpass1273p0_a */
                                                              uint64_t notexpass1273p0_a, notexpass1273p0_b;
                                                              /* notexpass1273p1_a */
                                                              uint64_t notexpass1273p1_a, notexpass1273p1_b;
                                                              /* notexpass1273pgt_a */
                                                              uint64_t notexpass1273pgt_a, notexpass1273pgt_b;
                                                              /* notexpass1273c0_a */
                                                              uint64_t notexpass1273c0_a, notexpass1273c0_b;
                                                              /* notexpass1273c1_a */
                                                              uint64_t notexpass1273c1_a, notexpass1273c1_b;
                                                              /* notexpass1273cgt_a */
                                                              uint64_t notexpass1273cgt_a, notexpass1273cgt_b;
                                                              /* nonblitpass1274p0_a */
                                                              uint64_t nonblitpass1274p0_a, nonblitpass1274p0_b;
                                                              /* nonblitpass1274p1_a */
                                                              uint64_t nonblitpass1274p1_a, nonblitpass1274p1_b;
                                                              /* nonblitpass1274pgt_a */
                                                              uint64_t nonblitpass1274pgt_a, nonblitpass1274pgt_b;
                                                              /* nonblitpass1274c0_a */
                                                              uint64_t nonblitpass1274c0_a, nonblitpass1274c0_b;
                                                              /* nonblitpass1274c1_a */
                                                              uint64_t nonblitpass1274c1_a, nonblitpass1274c1_b;
                                                              /* nonblitpass1274cgt_a */
                                                              uint64_t nonblitpass1274cgt_a, nonblitpass1274cgt_b;
                                                              /* census2p32split1275_nocopy */
                                                              uint64_t census2p32split1275_nocopy, census2p32split1275_miss;
                                                              /* blitprev1276pb_a */
                                                              uint64_t blitprev1276pb_a, blitprev1276pb_b;
                                                              /* blitprev1276pt_a */
                                                              uint64_t blitprev1276pt_a, blitprev1276pt_b;
                                                              /* blitprev1276ph_a */
                                                              uint64_t blitprev1276ph_a, blitprev1276ph_b;
                                                              /* blitprev1276po_a */
                                                              uint64_t blitprev1276po_a, blitprev1276po_b;
                                                              /* blitprev1276pnw_a */
                                                              uint64_t blitprev1276pnw_a, blitprev1276pnw_b;
                                                              /* blitprev1276pcap_a */
                                                              uint64_t blitprev1276pcap_a, blitprev1276pcap_b;
                                                              /* fholdprev1277pb_a */
                                                              uint64_t fholdprev1277pb_a, fholdprev1277pb_b;
                                                              /* fholdprev1277pt_a */
                                                              uint64_t fholdprev1277pt_a, fholdprev1277pt_b;
                                                              /* fholdprev1277ph_a */
                                                              uint64_t fholdprev1277ph_a, fholdprev1277ph_b;
                                                              /* fholdprev1277po_a */
                                                              uint64_t fholdprev1277po_a, fholdprev1277po_b;
                                                              /* fholdprev1277pnw_a */
                                                              uint64_t fholdprev1277pnw_a, fholdprev1277pnw_b;
                                                              /* fholdprev1277pcap_a */
                                                              uint64_t fholdprev1277pcap_a, fholdprev1277pcap_b;
                                                              /* tornprev1278pb_a */
                                                              uint64_t tornprev1278pb_a, tornprev1278pb_b;
                                                              /* tornprev1278pt_a */
                                                              uint64_t tornprev1278pt_a, tornprev1278pt_b;
                                                              /* tornprev1278ph_a */
                                                              uint64_t tornprev1278ph_a, tornprev1278ph_b;
                                                              /* tornprev1278po_a */
                                                              uint64_t tornprev1278po_a, tornprev1278po_b;
                                                              /* tornprev1278pnw_a */
                                                              uint64_t tornprev1278pnw_a, tornprev1278pnw_b;
                                                              /* tornprev1278pcap_a */
                                                              uint64_t tornprev1278pcap_a, tornprev1278pcap_b;
                                                              /* nwholdprev1279pb_a */
                                                              uint64_t nwholdprev1279pb_a, nwholdprev1279pb_b;
                                                              /* nwholdprev1279pt_a */
                                                              uint64_t nwholdprev1279pt_a, nwholdprev1279pt_b;
                                                              /* nwholdprev1279ph_a */
                                                              uint64_t nwholdprev1279ph_a, nwholdprev1279ph_b;
                                                              /* nwholdprev1279po_a */
                                                              uint64_t nwholdprev1279po_a, nwholdprev1279po_b;
                                                              /* nwholdprev1279pnw_a */
                                                              uint64_t nwholdprev1279pnw_a, nwholdprev1279pnw_b;
                                                              /* nwholdprev1279pcap_a */
                                                              uint64_t nwholdprev1279pcap_a, nwholdprev1279pcap_b;
                                                              /* census2p33split1280_nocopy */
                                                              uint64_t census2p33split1280_nocopy, census2p33split1280_miss;
                                                              /* noencprev1281pb_a */
                                                              uint64_t noencprev1281pb_a, noencprev1281pb_b;
                                                              /* noencprev1281pt_a */
                                                              uint64_t noencprev1281pt_a, noencprev1281pt_b;
                                                              /* noencprev1281ph_a */
                                                              uint64_t noencprev1281ph_a, noencprev1281ph_b;
                                                              /* noencprev1281po_a */
                                                              uint64_t noencprev1281po_a, noencprev1281po_b;
                                                              /* noencprev1281pnw_a */
                                                              uint64_t noencprev1281pnw_a, noencprev1281pnw_b;
                                                              /* noencprev1281pcap_a */
                                                              uint64_t noencprev1281pcap_a, noencprev1281pcap_b;
                                                              /* retryprev1282pb_a */
                                                              uint64_t retryprev1282pb_a, retryprev1282pb_b;
                                                              /* retryprev1282pt_a */
                                                              uint64_t retryprev1282pt_a, retryprev1282pt_b;
                                                              /* retryprev1282ph_a */
                                                              uint64_t retryprev1282ph_a, retryprev1282ph_b;
                                                              /* retryprev1282po_a */
                                                              uint64_t retryprev1282po_a, retryprev1282po_b;
                                                              /* retryprev1282pnw_a */
                                                              uint64_t retryprev1282pnw_a, retryprev1282pnw_b;
                                                              /* retryprev1282pcap_a */
                                                              uint64_t retryprev1282pcap_a, retryprev1282pcap_b;
                                                              /* nodrawprev1283pb_a */
                                                              uint64_t nodrawprev1283pb_a, nodrawprev1283pb_b;
                                                              /* nodrawprev1283pt_a */
                                                              uint64_t nodrawprev1283pt_a, nodrawprev1283pt_b;
                                                              /* nodrawprev1283ph_a */
                                                              uint64_t nodrawprev1283ph_a, nodrawprev1283ph_b;
                                                              /* nodrawprev1283po_a */
                                                              uint64_t nodrawprev1283po_a, nodrawprev1283po_b;
                                                              /* nodrawprev1283pnw_a */
                                                              uint64_t nodrawprev1283pnw_a, nodrawprev1283pnw_b;
                                                              /* nodrawprev1283pcap_a */
                                                              uint64_t nodrawprev1283pcap_a, nodrawprev1283pcap_b;
                                                              /* census2p34split1284_nocopy */
                                                              uint64_t census2p34split1284_nocopy, census2p34split1284_miss;
                                                              /* fmtprev1285pb_a */
                                                              uint64_t fmtprev1285pb_a, fmtprev1285pb_b;
                                                              /* fmtprev1285pt_a */
                                                              uint64_t fmtprev1285pt_a, fmtprev1285pt_b;
                                                              /* fmtprev1285ph_a */
                                                              uint64_t fmtprev1285ph_a, fmtprev1285ph_b;
                                                              /* fmtprev1285po_a */
                                                              uint64_t fmtprev1285po_a, fmtprev1285po_b;
                                                              /* fmtprev1285pnw_a */
                                                              uint64_t fmtprev1285pnw_a, fmtprev1285pnw_b;
                                                              /* fmtprev1285pcap_a */
                                                              uint64_t fmtprev1285pcap_a, fmtprev1285pcap_b;
                                                              /* notexprev1286pb_a */
                                                              uint64_t notexprev1286pb_a, notexprev1286pb_b;
                                                              /* notexprev1286pt_a */
                                                              uint64_t notexprev1286pt_a, notexprev1286pt_b;
                                                              /* notexprev1286ph_a */
                                                              uint64_t notexprev1286ph_a, notexprev1286ph_b;
                                                              /* notexprev1286po_a */
                                                              uint64_t notexprev1286po_a, notexprev1286po_b;
                                                              /* notexprev1286pnw_a */
                                                              uint64_t notexprev1286pnw_a, notexprev1286pnw_b;
                                                              /* notexprev1286pcap_a */
                                                              uint64_t notexprev1286pcap_a, notexprev1286pcap_b;
                                                              /* nonblitprev1287pb_a */
                                                              uint64_t nonblitprev1287pb_a, nonblitprev1287pb_b;
                                                              /* nonblitprev1287pt_a */
                                                              uint64_t nonblitprev1287pt_a, nonblitprev1287pt_b;
                                                              /* nonblitprev1287ph_a */
                                                              uint64_t nonblitprev1287ph_a, nonblitprev1287ph_b;
                                                              /* nonblitprev1287po_a */
                                                              uint64_t nonblitprev1287po_a, nonblitprev1287po_b;
                                                              /* nonblitprev1287pnw_a */
                                                              uint64_t nonblitprev1287pnw_a, nonblitprev1287pnw_b;
                                                              /* nonblitprev1287pcap_a */
                                                              uint64_t nonblitprev1287pcap_a, nonblitprev1287pcap_b;
                                                              /* census2p35split1288_nocopy */
                                                              uint64_t census2p35split1288_nocopy, census2p35split1288_miss;
                                                              /* blitfault1289fn_a */
                                                              uint64_t blitfault1289fn_a, blitfault1289fn_b;
                                                              /* blitfault1289fnear_a */
                                                              uint64_t blitfault1289fnear_a, blitfault1289fnear_b;
                                                              /* blitfault1289fmid_a */
                                                              uint64_t blitfault1289fmid_a, blitfault1289fmid_b;
                                                              /* blitfault1289fold_a */
                                                              uint64_t blitfault1289fold_a, blitfault1289fold_b;
                                                              /* blitfault1289taint_a */
                                                              uint64_t blitfault1289taint_a, blitfault1289taint_b;
                                                              /* blitfault1289cap_a */
                                                              uint64_t blitfault1289cap_a, blitfault1289cap_b;
                                                              /* fholdfault1290fn_a */
                                                              uint64_t fholdfault1290fn_a, fholdfault1290fn_b;
                                                              /* fholdfault1290fnear_a */
                                                              uint64_t fholdfault1290fnear_a, fholdfault1290fnear_b;
                                                              /* fholdfault1290fmid_a */
                                                              uint64_t fholdfault1290fmid_a, fholdfault1290fmid_b;
                                                              /* fholdfault1290fold_a */
                                                              uint64_t fholdfault1290fold_a, fholdfault1290fold_b;
                                                              /* fholdfault1290taint_a */
                                                              uint64_t fholdfault1290taint_a, fholdfault1290taint_b;
                                                              /* fholdfault1290cap_a */
                                                              uint64_t fholdfault1290cap_a, fholdfault1290cap_b;
                                                              /* tornfault1291fn_a */
                                                              uint64_t tornfault1291fn_a, tornfault1291fn_b;
                                                              /* tornfault1291fnear_a */
                                                              uint64_t tornfault1291fnear_a, tornfault1291fnear_b;
                                                              /* tornfault1291fmid_a */
                                                              uint64_t tornfault1291fmid_a, tornfault1291fmid_b;
                                                              /* tornfault1291fold_a */
                                                              uint64_t tornfault1291fold_a, tornfault1291fold_b;
                                                              /* tornfault1291taint_a */
                                                              uint64_t tornfault1291taint_a, tornfault1291taint_b;
                                                              /* tornfault1291cap_a */
                                                              uint64_t tornfault1291cap_a, tornfault1291cap_b;
                                                              /* nwholdfault1292fn_a */
                                                              uint64_t nwholdfault1292fn_a, nwholdfault1292fn_b;
                                                              /* nwholdfault1292fnear_a */
                                                              uint64_t nwholdfault1292fnear_a, nwholdfault1292fnear_b;
                                                              /* nwholdfault1292fmid_a */
                                                              uint64_t nwholdfault1292fmid_a, nwholdfault1292fmid_b;
                                                              /* nwholdfault1292fold_a */
                                                              uint64_t nwholdfault1292fold_a, nwholdfault1292fold_b;
                                                              /* nwholdfault1292taint_a */
                                                              uint64_t nwholdfault1292taint_a, nwholdfault1292taint_b;
                                                              /* nwholdfault1292cap_a */
                                                              uint64_t nwholdfault1292cap_a, nwholdfault1292cap_b;
                                                              /* census2p36split1293_nocopy */
                                                              uint64_t census2p36split1293_nocopy, census2p36split1293_miss;
                                                              /* noencfault1294fn_a */
                                                              uint64_t noencfault1294fn_a, noencfault1294fn_b;
                                                              /* noencfault1294fnear_a */
                                                              uint64_t noencfault1294fnear_a, noencfault1294fnear_b;
                                                              /* noencfault1294fmid_a */
                                                              uint64_t noencfault1294fmid_a, noencfault1294fmid_b;
                                                              /* noencfault1294fold_a */
                                                              uint64_t noencfault1294fold_a, noencfault1294fold_b;
                                                              /* noencfault1294taint_a */
                                                              uint64_t noencfault1294taint_a, noencfault1294taint_b;
                                                              /* noencfault1294cap_a */
                                                              uint64_t noencfault1294cap_a, noencfault1294cap_b;
                                                              /* retryfault1295fn_a */
                                                              uint64_t retryfault1295fn_a, retryfault1295fn_b;
                                                              /* retryfault1295fnear_a */
                                                              uint64_t retryfault1295fnear_a, retryfault1295fnear_b;
                                                              /* retryfault1295fmid_a */
                                                              uint64_t retryfault1295fmid_a, retryfault1295fmid_b;
                                                              /* retryfault1295fold_a */
                                                              uint64_t retryfault1295fold_a, retryfault1295fold_b;
                                                              /* retryfault1295taint_a */
                                                              uint64_t retryfault1295taint_a, retryfault1295taint_b;
                                                              /* retryfault1295cap_a */
                                                              uint64_t retryfault1295cap_a, retryfault1295cap_b;
                                                              /* nodrawfault1296fn_a */
                                                              uint64_t nodrawfault1296fn_a, nodrawfault1296fn_b;
                                                              /* nodrawfault1296fnear_a */
                                                              uint64_t nodrawfault1296fnear_a, nodrawfault1296fnear_b;
                                                              /* nodrawfault1296fmid_a */
                                                              uint64_t nodrawfault1296fmid_a, nodrawfault1296fmid_b;
                                                              /* nodrawfault1296fold_a */
                                                              uint64_t nodrawfault1296fold_a, nodrawfault1296fold_b;
                                                              /* nodrawfault1296taint_a */
                                                              uint64_t nodrawfault1296taint_a, nodrawfault1296taint_b;
                                                              /* nodrawfault1296cap_a */
                                                              uint64_t nodrawfault1296cap_a, nodrawfault1296cap_b;
                                                              /* census2p37split1297_nocopy */
                                                              uint64_t census2p37split1297_nocopy, census2p37split1297_miss;
                                                              /* fmtfault1298fn_a */
                                                              uint64_t fmtfault1298fn_a, fmtfault1298fn_b;
                                                              /* fmtfault1298fnear_a */
                                                              uint64_t fmtfault1298fnear_a, fmtfault1298fnear_b;
                                                              /* fmtfault1298fmid_a */
                                                              uint64_t fmtfault1298fmid_a, fmtfault1298fmid_b;
                                                              /* fmtfault1298fold_a */
                                                              uint64_t fmtfault1298fold_a, fmtfault1298fold_b;
                                                              /* fmtfault1298taint_a */
                                                              uint64_t fmtfault1298taint_a, fmtfault1298taint_b;
                                                              /* fmtfault1298cap_a */
                                                              uint64_t fmtfault1298cap_a, fmtfault1298cap_b;
                                                              /* notexfault1299fn_a */
                                                              uint64_t notexfault1299fn_a, notexfault1299fn_b;
                                                              /* notexfault1299fnear_a */
                                                              uint64_t notexfault1299fnear_a, notexfault1299fnear_b;
                                                              /* notexfault1299fmid_a */
                                                              uint64_t notexfault1299fmid_a, notexfault1299fmid_b;
                                                              /* notexfault1299fold_a */
                                                              uint64_t notexfault1299fold_a, notexfault1299fold_b;
                                                              /* notexfault1299taint_a */
                                                              uint64_t notexfault1299taint_a, notexfault1299taint_b;
                                                              /* notexfault1299cap_a */
                                                              uint64_t notexfault1299cap_a, notexfault1299cap_b;
                                                              /* nonblitfault1300fn_a */
                                                              uint64_t nonblitfault1300fn_a, nonblitfault1300fn_b;
                                                              /* nonblitfault1300fnear_a */
                                                              uint64_t nonblitfault1300fnear_a, nonblitfault1300fnear_b;
                                                              /* nonblitfault1300fmid_a */
                                                              uint64_t nonblitfault1300fmid_a, nonblitfault1300fmid_b;
                                                              /* nonblitfault1300fold_a */
                                                              uint64_t nonblitfault1300fold_a, nonblitfault1300fold_b;
                                                              /* nonblitfault1300taint_a */
                                                              uint64_t nonblitfault1300taint_a, nonblitfault1300taint_b;
                                                              /* nonblitfault1300cap_a */
                                                              uint64_t nonblitfault1300cap_a, nonblitfault1300cap_b;
                                                              /* census2p38split1301_nocopy */
                                                              uint64_t census2p38split1301_nocopy, census2p38split1301_miss;
                                                              /* blitholds1302h0_a */
                                                              uint64_t blitholds1302h0_a, blitholds1302h0_b;
                                                              /* blitholds1302h1_a */
                                                              uint64_t blitholds1302h1_a, blitholds1302h1_b;
                                                              /* blitholds1302h2_a */
                                                              uint64_t blitholds1302h2_a, blitholds1302h2_b;
                                                              /* blitholds1302h3_a */
                                                              uint64_t blitholds1302h3_a, blitholds1302h3_b;
                                                              /* blitholds1302taint_a */
                                                              uint64_t blitholds1302taint_a, blitholds1302taint_b;
                                                              /* blitholds1302cap_a */
                                                              uint64_t blitholds1302cap_a, blitholds1302cap_b;
                                                              /* fholdholds1303h0_a */
                                                              uint64_t fholdholds1303h0_a, fholdholds1303h0_b;
                                                              /* fholdholds1303h1_a */
                                                              uint64_t fholdholds1303h1_a, fholdholds1303h1_b;
                                                              /* fholdholds1303h2_a */
                                                              uint64_t fholdholds1303h2_a, fholdholds1303h2_b;
                                                              /* fholdholds1303h3_a */
                                                              uint64_t fholdholds1303h3_a, fholdholds1303h3_b;
                                                              /* fholdholds1303taint_a */
                                                              uint64_t fholdholds1303taint_a, fholdholds1303taint_b;
                                                              /* fholdholds1303cap_a */
                                                              uint64_t fholdholds1303cap_a, fholdholds1303cap_b;
                                                              /* tornholds1304h0_a */
                                                              uint64_t tornholds1304h0_a, tornholds1304h0_b;
                                                              /* tornholds1304h1_a */
                                                              uint64_t tornholds1304h1_a, tornholds1304h1_b;
                                                              /* tornholds1304h2_a */
                                                              uint64_t tornholds1304h2_a, tornholds1304h2_b;
                                                              /* tornholds1304h3_a */
                                                              uint64_t tornholds1304h3_a, tornholds1304h3_b;
                                                              /* tornholds1304taint_a */
                                                              uint64_t tornholds1304taint_a, tornholds1304taint_b;
                                                              /* tornholds1304cap_a */
                                                              uint64_t tornholds1304cap_a, tornholds1304cap_b;
                                                              /* nwholdholds1305h0_a */
                                                              uint64_t nwholdholds1305h0_a, nwholdholds1305h0_b;
                                                              /* nwholdholds1305h1_a */
                                                              uint64_t nwholdholds1305h1_a, nwholdholds1305h1_b;
                                                              /* nwholdholds1305h2_a */
                                                              uint64_t nwholdholds1305h2_a, nwholdholds1305h2_b;
                                                              /* nwholdholds1305h3_a */
                                                              uint64_t nwholdholds1305h3_a, nwholdholds1305h3_b;
                                                              /* nwholdholds1305taint_a */
                                                              uint64_t nwholdholds1305taint_a, nwholdholds1305taint_b;
                                                              /* nwholdholds1305cap_a */
                                                              uint64_t nwholdholds1305cap_a, nwholdholds1305cap_b;
                                                              /* census2p39split1306_nocopy */
                                                              uint64_t census2p39split1306_nocopy, census2p39split1306_miss;
                                                              /* noenholds1307h0_a */
                                                              uint64_t noenholds1307h0_a, noenholds1307h0_b;
                                                              /* noenholds1307h1_a */
                                                              uint64_t noenholds1307h1_a, noenholds1307h1_b;
                                                              /* noenholds1307h2_a */
                                                              uint64_t noenholds1307h2_a, noenholds1307h2_b;
                                                              /* noenholds1307h3_a */
                                                              uint64_t noenholds1307h3_a, noenholds1307h3_b;
                                                              /* noenholds1307taint_a */
                                                              uint64_t noenholds1307taint_a, noenholds1307taint_b;
                                                              /* noenholds1307cap_a */
                                                              uint64_t noenholds1307cap_a, noenholds1307cap_b;
                                                              /* retryholds1308h0_a */
                                                              uint64_t retryholds1308h0_a, retryholds1308h0_b;
                                                              /* retryholds1308h1_a */
                                                              uint64_t retryholds1308h1_a, retryholds1308h1_b;
                                                              /* retryholds1308h2_a */
                                                              uint64_t retryholds1308h2_a, retryholds1308h2_b;
                                                              /* retryholds1308h3_a */
                                                              uint64_t retryholds1308h3_a, retryholds1308h3_b;
                                                              /* retryholds1308taint_a */
                                                              uint64_t retryholds1308taint_a, retryholds1308taint_b;
                                                              /* retryholds1308cap_a */
                                                              uint64_t retryholds1308cap_a, retryholds1308cap_b;
                                                              /* nodrawholds1309h0_a */
                                                              uint64_t nodrawholds1309h0_a, nodrawholds1309h0_b;
                                                              /* nodrawholds1309h1_a */
                                                              uint64_t nodrawholds1309h1_a, nodrawholds1309h1_b;
                                                              /* nodrawholds1309h2_a */
                                                              uint64_t nodrawholds1309h2_a, nodrawholds1309h2_b;
                                                              /* nodrawholds1309h3_a */
                                                              uint64_t nodrawholds1309h3_a, nodrawholds1309h3_b;
                                                              /* nodrawholds1309taint_a */
                                                              uint64_t nodrawholds1309taint_a, nodrawholds1309taint_b;
                                                              /* nodrawholds1309cap_a */
                                                              uint64_t nodrawholds1309cap_a, nodrawholds1309cap_b;
                                                              /* census2p40split1310_nocopy */
                                                              uint64_t census2p40split1310_nocopy, census2p40split1310_miss;
                                                              /* fmtholds1311h0_a */
                                                              uint64_t fmtholds1311h0_a, fmtholds1311h0_b;
                                                              /* fmtholds1311h1_a */
                                                              uint64_t fmtholds1311h1_a, fmtholds1311h1_b;
                                                              /* fmtholds1311h2_a */
                                                              uint64_t fmtholds1311h2_a, fmtholds1311h2_b;
                                                              /* fmtholds1311h3_a */
                                                              uint64_t fmtholds1311h3_a, fmtholds1311h3_b;
                                                              /* fmtholds1311taint_a */
                                                              uint64_t fmtholds1311taint_a, fmtholds1311taint_b;
                                                              /* fmtholds1311cap_a */
                                                              uint64_t fmtholds1311cap_a, fmtholds1311cap_b;
                                                              /* notexholds1312h0_a */
                                                              uint64_t notexholds1312h0_a, notexholds1312h0_b;
                                                              /* notexholds1312h1_a */
                                                              uint64_t notexholds1312h1_a, notexholds1312h1_b;
                                                              /* notexholds1312h2_a */
                                                              uint64_t notexholds1312h2_a, notexholds1312h2_b;
                                                              /* notexholds1312h3_a */
                                                              uint64_t notexholds1312h3_a, notexholds1312h3_b;
                                                              /* notexholds1312taint_a */
                                                              uint64_t notexholds1312taint_a, notexholds1312taint_b;
                                                              /* notexholds1312cap_a */
                                                              uint64_t notexholds1312cap_a, notexholds1312cap_b;
                                                              /* nonblitholds1313h0_a */
                                                              uint64_t nonblitholds1313h0_a, nonblitholds1313h0_b;
                                                              /* nonblitholds1313h1_a */
                                                              uint64_t nonblitholds1313h1_a, nonblitholds1313h1_b;
                                                              /* nonblitholds1313h2_a */
                                                              uint64_t nonblitholds1313h2_a, nonblitholds1313h2_b;
                                                              /* nonblitholds1313h3_a */
                                                              uint64_t nonblitholds1313h3_a, nonblitholds1313h3_b;
                                                              /* nonblitholds1313taint_a */
                                                              uint64_t nonblitholds1313taint_a, nonblitholds1313taint_b;
                                                              /* nonblitholds1313cap_a */
                                                              uint64_t nonblitholds1313cap_a, nonblitholds1313cap_b;
                                                              /* census2p41split1314_nocopy */
                                                              uint64_t census2p41split1314_nocopy, census2p41split1314_miss;
                                                              /* blitstate1315s0_a */
                                                              uint64_t blitstate1315s0_a, blitstate1315s0_b;
                                                              /* blitstate1315s1_a */
                                                              uint64_t blitstate1315s1_a, blitstate1315s1_b;
                                                              /* blitstate1315s2_a */
                                                              uint64_t blitstate1315s2_a, blitstate1315s2_b;
                                                              /* blitstate1315sx_a */
                                                              uint64_t blitstate1315sx_a, blitstate1315sx_b;
                                                              /* blitstate1315taint_a */
                                                              uint64_t blitstate1315taint_a, blitstate1315taint_b;
                                                              /* blitstate1315cap_a */
                                                              uint64_t blitstate1315cap_a, blitstate1315cap_b;
                                                              /* fholdstate1316s0_a */
                                                              uint64_t fholdstate1316s0_a, fholdstate1316s0_b;
                                                              /* fholdstate1316s1_a */
                                                              uint64_t fholdstate1316s1_a, fholdstate1316s1_b;
                                                              /* fholdstate1316s2_a */
                                                              uint64_t fholdstate1316s2_a, fholdstate1316s2_b;
                                                              /* fholdstate1316sx_a */
                                                              uint64_t fholdstate1316sx_a, fholdstate1316sx_b;
                                                              /* fholdstate1316taint_a */
                                                              uint64_t fholdstate1316taint_a, fholdstate1316taint_b;
                                                              /* fholdstate1316cap_a */
                                                              uint64_t fholdstate1316cap_a, fholdstate1316cap_b;
                                                              /* tornstate1317s0_a */
                                                              uint64_t tornstate1317s0_a, tornstate1317s0_b;
                                                              /* tornstate1317s1_a */
                                                              uint64_t tornstate1317s1_a, tornstate1317s1_b;
                                                              /* tornstate1317s2_a */
                                                              uint64_t tornstate1317s2_a, tornstate1317s2_b;
                                                              /* tornstate1317sx_a */
                                                              uint64_t tornstate1317sx_a, tornstate1317sx_b;
                                                              /* tornstate1317taint_a */
                                                              uint64_t tornstate1317taint_a, tornstate1317taint_b;
                                                              /* tornstate1317cap_a */
                                                              uint64_t tornstate1317cap_a, tornstate1317cap_b;
                                                              /* nwholdstate1318s0_a */
                                                              uint64_t nwholdstate1318s0_a, nwholdstate1318s0_b;
                                                              /* nwholdstate1318s1_a */
                                                              uint64_t nwholdstate1318s1_a, nwholdstate1318s1_b;
                                                              /* nwholdstate1318s2_a */
                                                              uint64_t nwholdstate1318s2_a, nwholdstate1318s2_b;
                                                              /* nwholdstate1318sx_a */
                                                              uint64_t nwholdstate1318sx_a, nwholdstate1318sx_b;
                                                              /* nwholdstate1318taint_a */
                                                              uint64_t nwholdstate1318taint_a, nwholdstate1318taint_b;
                                                              /* nwholdstate1318cap_a */
                                                              uint64_t nwholdstate1318cap_a, nwholdstate1318cap_b;
                                                              /* census2p42split1319_nocopy */
                                                              uint64_t census2p42split1319_nocopy, census2p42split1319_miss;
                                                              /* noencstate1320s0_a */
                                                              uint64_t noencstate1320s0_a, noencstate1320s0_b;
                                                              /* noencstate1320s1_a */
                                                              uint64_t noencstate1320s1_a, noencstate1320s1_b;
                                                              /* noencstate1320s2_a */
                                                              uint64_t noencstate1320s2_a, noencstate1320s2_b;
                                                              /* noencstate1320sx_a */
                                                              uint64_t noencstate1320sx_a, noencstate1320sx_b;
                                                              /* noencstate1320taint_a */
                                                              uint64_t noencstate1320taint_a, noencstate1320taint_b;
                                                              /* noencstate1320cap_a */
                                                              uint64_t noencstate1320cap_a, noencstate1320cap_b;
                                                              /* retrystate1321s0_a */
                                                              uint64_t retrystate1321s0_a, retrystate1321s0_b;
                                                              /* retrystate1321s1_a */
                                                              uint64_t retrystate1321s1_a, retrystate1321s1_b;
                                                              /* retrystate1321s2_a */
                                                              uint64_t retrystate1321s2_a, retrystate1321s2_b;
                                                              /* retrystate1321sx_a */
                                                              uint64_t retrystate1321sx_a, retrystate1321sx_b;
                                                              /* retrystate1321taint_a */
                                                              uint64_t retrystate1321taint_a, retrystate1321taint_b;
                                                              /* retrystate1321cap_a */
                                                              uint64_t retrystate1321cap_a, retrystate1321cap_b;
                                                              /* nodrawstate1322s0_a */
                                                              uint64_t nodrawstate1322s0_a, nodrawstate1322s0_b;
                                                              /* nodrawstate1322s1_a */
                                                              uint64_t nodrawstate1322s1_a, nodrawstate1322s1_b;
                                                              /* nodrawstate1322s2_a */
                                                              uint64_t nodrawstate1322s2_a, nodrawstate1322s2_b;
                                                              /* nodrawstate1322sx_a */
                                                              uint64_t nodrawstate1322sx_a, nodrawstate1322sx_b;
                                                              /* nodrawstate1322taint_a */
                                                              uint64_t nodrawstate1322taint_a, nodrawstate1322taint_b;
                                                              /* nodrawstate1322cap_a */
                                                              uint64_t nodrawstate1322cap_a, nodrawstate1322cap_b;
                                                              /* census2p43split1323_nocopy */
                                                              uint64_t census2p43split1323_nocopy, census2p43split1323_miss;
                                                              /* fmtstate1324s0_a */
                                                              uint64_t fmtstate1324s0_a, fmtstate1324s0_b;
                                                              /* fmtstate1324s1_a */
                                                              uint64_t fmtstate1324s1_a, fmtstate1324s1_b;
                                                              /* fmtstate1324s2_a */
                                                              uint64_t fmtstate1324s2_a, fmtstate1324s2_b;
                                                              /* fmtstate1324sx_a */
                                                              uint64_t fmtstate1324sx_a, fmtstate1324sx_b;
                                                              /* fmtstate1324taint_a */
                                                              uint64_t fmtstate1324taint_a, fmtstate1324taint_b;
                                                              /* fmtstate1324cap_a */
                                                              uint64_t fmtstate1324cap_a, fmtstate1324cap_b;
                                                              /* notexstate1325s0_a */
                                                              uint64_t notexstate1325s0_a, notexstate1325s0_b;
                                                              /* notexstate1325s1_a */
                                                              uint64_t notexstate1325s1_a, notexstate1325s1_b;
                                                              /* notexstate1325s2_a */
                                                              uint64_t notexstate1325s2_a, notexstate1325s2_b;
                                                              /* notexstate1325sx_a */
                                                              uint64_t notexstate1325sx_a, notexstate1325sx_b;
                                                              /* notexstate1325taint_a */
                                                              uint64_t notexstate1325taint_a, notexstate1325taint_b;
                                                              /* notexstate1325cap_a */
                                                              uint64_t notexstate1325cap_a, notexstate1325cap_b;
                                                              /* nonblitstate1326s0_a */
                                                              uint64_t nonblitstate1326s0_a, nonblitstate1326s0_b;
                                                              /* nonblitstate1326s1_a */
                                                              uint64_t nonblitstate1326s1_a, nonblitstate1326s1_b;
                                                              /* nonblitstate1326s2_a */
                                                              uint64_t nonblitstate1326s2_a, nonblitstate1326s2_b;
                                                              /* nonblitstate1326sx_a */
                                                              uint64_t nonblitstate1326sx_a, nonblitstate1326sx_b;
                                                              /* nonblitstate1326taint_a */
                                                              uint64_t nonblitstate1326taint_a, nonblitstate1326taint_b;
                                                              /* nonblitstate1326cap_a */
                                                              uint64_t nonblitstate1326cap_a, nonblitstate1326cap_b;
                                                              /* census2p44split1327_nocopy */
                                                              uint64_t census2p44split1327_nocopy, census2p44split1327_miss;
                                                              /* blitpd1328pd_a */
                                                              uint64_t blitpd1328pd_a, blitpd1328pd_b;
                                                              /* blitpd1328pass0_a */
                                                              uint64_t blitpd1328pass0_a, blitpd1328pass0_b;
                                                              /* blitpd1328clear0_a */
                                                              uint64_t blitpd1328clear0_a, blitpd1328clear0_b;
                                                              /* blitpd1328load0_a */
                                                              uint64_t blitpd1328load0_a, blitpd1328load0_b;
                                                              /* blitpd1328dc_a */
                                                              uint64_t blitpd1328dc_a, blitpd1328dc_b;
                                                              /* blitpd1328lastdc_a */
                                                              uint64_t blitpd1328lastdc_a, blitpd1328lastdc_b;
                                                              /* fholdpd1329pd_a */
                                                              uint64_t fholdpd1329pd_a, fholdpd1329pd_b;
                                                              /* fholdpd1329pass0_a */
                                                              uint64_t fholdpd1329pass0_a, fholdpd1329pass0_b;
                                                              /* fholdpd1329clear0_a */
                                                              uint64_t fholdpd1329clear0_a, fholdpd1329clear0_b;
                                                              /* fholdpd1329load0_a */
                                                              uint64_t fholdpd1329load0_a, fholdpd1329load0_b;
                                                              /* fholdpd1329dc_a */
                                                              uint64_t fholdpd1329dc_a, fholdpd1329dc_b;
                                                              /* fholdpd1329lastdc_a */
                                                              uint64_t fholdpd1329lastdc_a, fholdpd1329lastdc_b;
                                                              /* tornpd1330pd_a */
                                                              uint64_t tornpd1330pd_a, tornpd1330pd_b;
                                                              /* tornpd1330pass0_a */
                                                              uint64_t tornpd1330pass0_a, tornpd1330pass0_b;
                                                              /* tornpd1330clear0_a */
                                                              uint64_t tornpd1330clear0_a, tornpd1330clear0_b;
                                                              /* tornpd1330load0_a */
                                                              uint64_t tornpd1330load0_a, tornpd1330load0_b;
                                                              /* tornpd1330dc_a */
                                                              uint64_t tornpd1330dc_a, tornpd1330dc_b;
                                                              /* tornpd1330lastdc_a */
                                                              uint64_t tornpd1330lastdc_a, tornpd1330lastdc_b;
                                                              /* nwholdpd1331pd_a */
                                                              uint64_t nwholdpd1331pd_a, nwholdpd1331pd_b;
                                                              /* nwholdpd1331pass0_a */
                                                              uint64_t nwholdpd1331pass0_a, nwholdpd1331pass0_b;
                                                              /* nwholdpd1331clear0_a */
                                                              uint64_t nwholdpd1331clear0_a, nwholdpd1331clear0_b;
                                                              /* nwholdpd1331load0_a */
                                                              uint64_t nwholdpd1331load0_a, nwholdpd1331load0_b;
                                                              /* nwholdpd1331dc_a */
                                                              uint64_t nwholdpd1331dc_a, nwholdpd1331dc_b;
                                                              /* nwholdpd1331lastdc_a */
                                                              uint64_t nwholdpd1331lastdc_a, nwholdpd1331lastdc_b;
                                                              /* census2p45split1332_nocopy */
                                                              uint64_t census2p45split1332_nocopy, census2p45split1332_miss;
                                                              /* noencpd1333pd_a */
                                                              uint64_t noencpd1333pd_a, noencpd1333pd_b;
                                                              /* noencpd1333pass0_a */
                                                              uint64_t noencpd1333pass0_a, noencpd1333pass0_b;
                                                              /* noencpd1333clear0_a */
                                                              uint64_t noencpd1333clear0_a, noencpd1333clear0_b;
                                                              /* noencpd1333load0_a */
                                                              uint64_t noencpd1333load0_a, noencpd1333load0_b;
                                                              /* noencpd1333dc_a */
                                                              uint64_t noencpd1333dc_a, noencpd1333dc_b;
                                                              /* noencpd1333lastdc_a */
                                                              uint64_t noencpd1333lastdc_a, noencpd1333lastdc_b;
                                                              /* retrypd1334pd_a */
                                                              uint64_t retrypd1334pd_a, retrypd1334pd_b;
                                                              /* retrypd1334pass0_a */
                                                              uint64_t retrypd1334pass0_a, retrypd1334pass0_b;
                                                              /* retrypd1334clear0_a */
                                                              uint64_t retrypd1334clear0_a, retrypd1334clear0_b;
                                                              /* retrypd1334load0_a */
                                                              uint64_t retrypd1334load0_a, retrypd1334load0_b;
                                                              /* retrypd1334dc_a */
                                                              uint64_t retrypd1334dc_a, retrypd1334dc_b;
                                                              /* retrypd1334lastdc_a */
                                                              uint64_t retrypd1334lastdc_a, retrypd1334lastdc_b;
                                                              /* nodrawpd1335pd_a */
                                                              uint64_t nodrawpd1335pd_a, nodrawpd1335pd_b;
                                                              /* nodrawpd1335pass0_a */
                                                              uint64_t nodrawpd1335pass0_a, nodrawpd1335pass0_b;
                                                              /* nodrawpd1335clear0_a */
                                                              uint64_t nodrawpd1335clear0_a, nodrawpd1335clear0_b;
                                                              /* nodrawpd1335load0_a */
                                                              uint64_t nodrawpd1335load0_a, nodrawpd1335load0_b;
                                                              /* nodrawpd1335dc_a */
                                                              uint64_t nodrawpd1335dc_a, nodrawpd1335dc_b;
                                                              /* nodrawpd1335lastdc_a */
                                                              uint64_t nodrawpd1335lastdc_a, nodrawpd1335lastdc_b;
                                                              /* census2p46split1336_nocopy */
                                                              uint64_t census2p46split1336_nocopy, census2p46split1336_miss;
                                                              /* fmtpd1337pd_a */
                                                              uint64_t fmtpd1337pd_a, fmtpd1337pd_b;
                                                              /* fmtpd1337pass0_a */
                                                              uint64_t fmtpd1337pass0_a, fmtpd1337pass0_b;
                                                              /* fmtpd1337clear0_a */
                                                              uint64_t fmtpd1337clear0_a, fmtpd1337clear0_b;
                                                              /* fmtpd1337load0_a */
                                                              uint64_t fmtpd1337load0_a, fmtpd1337load0_b;
                                                              /* fmtpd1337dc_a */
                                                              uint64_t fmtpd1337dc_a, fmtpd1337dc_b;
                                                              /* fmtpd1337lastdc_a */
                                                              uint64_t fmtpd1337lastdc_a, fmtpd1337lastdc_b;
                                                              /* notexpd1338pd_a */
                                                              uint64_t notexpd1338pd_a, notexpd1338pd_b;
                                                              /* notexpd1338pass0_a */
                                                              uint64_t notexpd1338pass0_a, notexpd1338pass0_b;
                                                              /* notexpd1338clear0_a */
                                                              uint64_t notexpd1338clear0_a, notexpd1338clear0_b;
                                                              /* notexpd1338load0_a */
                                                              uint64_t notexpd1338load0_a, notexpd1338load0_b;
                                                              /* notexpd1338dc_a */
                                                              uint64_t notexpd1338dc_a, notexpd1338dc_b;
                                                              /* notexpd1338lastdc_a */
                                                              uint64_t notexpd1338lastdc_a, notexpd1338lastdc_b;
                                                              /* nonblitpd1339pd_a */
                                                              uint64_t nonblitpd1339pd_a, nonblitpd1339pd_b;
                                                              /* nonblitpd1339pass0_a */
                                                              uint64_t nonblitpd1339pass0_a, nonblitpd1339pass0_b;
                                                              /* nonblitpd1339clear0_a */
                                                              uint64_t nonblitpd1339clear0_a, nonblitpd1339clear0_b;
                                                              /* nonblitpd1339load0_a */
                                                              uint64_t nonblitpd1339load0_a, nonblitpd1339load0_b;
                                                              /* nonblitpd1339dc_a */
                                                              uint64_t nonblitpd1339dc_a, nonblitpd1339dc_b;
                                                              /* nonblitpd1339lastdc_a */
                                                              uint64_t nonblitpd1339lastdc_a, nonblitpd1339lastdc_b;
                                                              /* census2p47split1340_nocopy */
                                                              uint64_t census2p47split1340_nocopy, census2p47split1340_miss;
                                                              /* bliterr1341err_a */
                                                              uint64_t bliterr1341err_a, bliterr1341err_b;
                                                              /* bliterr1341disc_a */
                                                              uint64_t bliterr1341disc_a, bliterr1341disc_b;
                                                              /* bliterr1341torn_a */
                                                              uint64_t bliterr1341torn_a, bliterr1341torn_b;
                                                              /* bliterr1341taint_a */
                                                              uint64_t bliterr1341taint_a, bliterr1341taint_b;
                                                              /* bliterr1341cap_a */
                                                              uint64_t bliterr1341cap_a, bliterr1341cap_b;
                                                              /* bliterr1341fnear_a */
                                                              uint64_t bliterr1341fnear_a, bliterr1341fnear_b;
                                                              /* fholderr1342err_a */
                                                              uint64_t fholderr1342err_a, fholderr1342err_b;
                                                              /* fholderr1342disc_a */
                                                              uint64_t fholderr1342disc_a, fholderr1342disc_b;
                                                              /* fholderr1342torn_a */
                                                              uint64_t fholderr1342torn_a, fholderr1342torn_b;
                                                              /* fholderr1342taint_a */
                                                              uint64_t fholderr1342taint_a, fholderr1342taint_b;
                                                              /* fholderr1342cap_a */
                                                              uint64_t fholderr1342cap_a, fholderr1342cap_b;
                                                              /* fholderr1342fnear_a */
                                                              uint64_t fholderr1342fnear_a, fholderr1342fnear_b;
                                                              /* tornerr1343err_a */
                                                              uint64_t tornerr1343err_a, tornerr1343err_b;
                                                              /* tornerr1343disc_a */
                                                              uint64_t tornerr1343disc_a, tornerr1343disc_b;
                                                              /* tornerr1343torn_a */
                                                              uint64_t tornerr1343torn_a, tornerr1343torn_b;
                                                              /* tornerr1343taint_a */
                                                              uint64_t tornerr1343taint_a, tornerr1343taint_b;
                                                              /* tornerr1343cap_a */
                                                              uint64_t tornerr1343cap_a, tornerr1343cap_b;
                                                              /* tornerr1343fnear_a */
                                                              uint64_t tornerr1343fnear_a, tornerr1343fnear_b;
                                                              /* nwholderr1344err_a */
                                                              uint64_t nwholderr1344err_a, nwholderr1344err_b;
                                                              /* nwholderr1344disc_a */
                                                              uint64_t nwholderr1344disc_a, nwholderr1344disc_b;
                                                              /* nwholderr1344torn_a */
                                                              uint64_t nwholderr1344torn_a, nwholderr1344torn_b;
                                                              /* nwholderr1344taint_a */
                                                              uint64_t nwholderr1344taint_a, nwholderr1344taint_b;
                                                              /* nwholderr1344cap_a */
                                                              uint64_t nwholderr1344cap_a, nwholderr1344cap_b;
                                                              /* nwholderr1344fnear_a */
                                                              uint64_t nwholderr1344fnear_a, nwholderr1344fnear_b;
                                                              /* census2p48split1345_nocopy */
                                                              uint64_t census2p48split1345_nocopy, census2p48split1345_miss;
                                                              /* noencerr1346err_a */
                                                              uint64_t noencerr1346err_a, noencerr1346err_b;
                                                              /* noencerr1346disc_a */
                                                              uint64_t noencerr1346disc_a, noencerr1346disc_b;
                                                              /* noencerr1346torn_a */
                                                              uint64_t noencerr1346torn_a, noencerr1346torn_b;
                                                              /* noencerr1346taint_a */
                                                              uint64_t noencerr1346taint_a, noencerr1346taint_b;
                                                              /* noencerr1346cap_a */
                                                              uint64_t noencerr1346cap_a, noencerr1346cap_b;
                                                              /* noencerr1346fnear_a */
                                                              uint64_t noencerr1346fnear_a, noencerr1346fnear_b;
                                                              /* retryerr1347err_a */
                                                              uint64_t retryerr1347err_a, retryerr1347err_b;
                                                              /* retryerr1347disc_a */
                                                              uint64_t retryerr1347disc_a, retryerr1347disc_b;
                                                              /* retryerr1347torn_a */
                                                              uint64_t retryerr1347torn_a, retryerr1347torn_b;
                                                              /* retryerr1347taint_a */
                                                              uint64_t retryerr1347taint_a, retryerr1347taint_b;
                                                              /* retryerr1347cap_a */
                                                              uint64_t retryerr1347cap_a, retryerr1347cap_b;
                                                              /* retryerr1347fnear_a */
                                                              uint64_t retryerr1347fnear_a, retryerr1347fnear_b;
                                                              /* nodrawerr1348err_a */
                                                              uint64_t nodrawerr1348err_a, nodrawerr1348err_b;
                                                              /* nodrawerr1348disc_a */
                                                              uint64_t nodrawerr1348disc_a, nodrawerr1348disc_b;
                                                              /* nodrawerr1348torn_a */
                                                              uint64_t nodrawerr1348torn_a, nodrawerr1348torn_b;
                                                              /* nodrawerr1348taint_a */
                                                              uint64_t nodrawerr1348taint_a, nodrawerr1348taint_b;
                                                              /* nodrawerr1348cap_a */
                                                              uint64_t nodrawerr1348cap_a, nodrawerr1348cap_b;
                                                              /* nodrawerr1348fnear_a */
                                                              uint64_t nodrawerr1348fnear_a, nodrawerr1348fnear_b;
                                                              /* census2p49split1349_nocopy */
                                                              uint64_t census2p49split1349_nocopy, census2p49split1349_miss;
                                                              /* fmterr1350err_a */
                                                              uint64_t fmterr1350err_a, fmterr1350err_b;
                                                              /* fmterr1350disc_a */
                                                              uint64_t fmterr1350disc_a, fmterr1350disc_b;
                                                              /* fmterr1350torn_a */
                                                              uint64_t fmterr1350torn_a, fmterr1350torn_b;
                                                              /* fmterr1350taint_a */
                                                              uint64_t fmterr1350taint_a, fmterr1350taint_b;
                                                              /* fmterr1350cap_a */
                                                              uint64_t fmterr1350cap_a, fmterr1350cap_b;
                                                              /* fmterr1350fnear_a */
                                                              uint64_t fmterr1350fnear_a, fmterr1350fnear_b;
                                                              /* notexerr1351err_a */
                                                              uint64_t notexerr1351err_a, notexerr1351err_b;
                                                              /* notexerr1351disc_a */
                                                              uint64_t notexerr1351disc_a, notexerr1351disc_b;
                                                              /* notexerr1351torn_a */
                                                              uint64_t notexerr1351torn_a, notexerr1351torn_b;
                                                              /* notexerr1351taint_a */
                                                              uint64_t notexerr1351taint_a, notexerr1351taint_b;
                                                              /* notexerr1351cap_a */
                                                              uint64_t notexerr1351cap_a, notexerr1351cap_b;
                                                              /* notexerr1351fnear_a */
                                                              uint64_t notexerr1351fnear_a, notexerr1351fnear_b;
                                                              /* nonbliterr1352err_a */
                                                              uint64_t nonbliterr1352err_a, nonbliterr1352err_b;
                                                              /* nonbliterr1352disc_a */
                                                              uint64_t nonbliterr1352disc_a, nonbliterr1352disc_b;
                                                              /* nonbliterr1352torn_a */
                                                              uint64_t nonbliterr1352torn_a, nonbliterr1352torn_b;
                                                              /* nonbliterr1352taint_a */
                                                              uint64_t nonbliterr1352taint_a, nonbliterr1352taint_b;
                                                              /* nonbliterr1352cap_a */
                                                              uint64_t nonbliterr1352cap_a, nonbliterr1352cap_b;
                                                              /* nonbliterr1352fnear_a */
                                                              uint64_t nonbliterr1352fnear_a, nonbliterr1352fnear_b;
                                                              /* census2p50split1353_nocopy */
                                                              uint64_t census2p50split1353_nocopy, census2p50split1353_miss;
                                                              /* blitq1354pci_a */
                                                              uint64_t blitq1354pci_a, blitq1354pci_b;
                                                              /* blitq1354pcifull_a */
                                                              uint64_t blitq1354pcifull_a, blitq1354pcifull_b;
                                                              /* blitq1354poison_a */
                                                              uint64_t blitq1354poison_a, blitq1354poison_b;
                                                              /* blitq1354pcberr_a */
                                                              uint64_t blitq1354pcberr_a, blitq1354pcberr_b;
                                                              /* blitq1354dskip_a */
                                                              uint64_t blitq1354dskip_a, blitq1354dskip_b;
                                                              /* blitq1354fmtmis_a */
                                                              uint64_t blitq1354fmtmis_a, blitq1354fmtmis_b;
                                                              /* fholdq1355pci_a */
                                                              uint64_t fholdq1355pci_a, fholdq1355pci_b;
                                                              /* fholdq1355pcifull_a */
                                                              uint64_t fholdq1355pcifull_a, fholdq1355pcifull_b;
                                                              /* fholdq1355poison_a */
                                                              uint64_t fholdq1355poison_a, fholdq1355poison_b;
                                                              /* fholdq1355pcberr_a */
                                                              uint64_t fholdq1355pcberr_a, fholdq1355pcberr_b;
                                                              /* fholdq1355dskip_a */
                                                              uint64_t fholdq1355dskip_a, fholdq1355dskip_b;
                                                              /* fholdq1355fmtmis_a */
                                                              uint64_t fholdq1355fmtmis_a, fholdq1355fmtmis_b;
                                                              /* tornq1356pci_a */
                                                              uint64_t tornq1356pci_a, tornq1356pci_b;
                                                              /* tornq1356pcifull_a */
                                                              uint64_t tornq1356pcifull_a, tornq1356pcifull_b;
                                                              /* tornq1356poison_a */
                                                              uint64_t tornq1356poison_a, tornq1356poison_b;
                                                              /* tornq1356pcberr_a */
                                                              uint64_t tornq1356pcberr_a, tornq1356pcberr_b;
                                                              /* tornq1356dskip_a */
                                                              uint64_t tornq1356dskip_a, tornq1356dskip_b;
                                                              /* tornq1356fmtmis_a */
                                                              uint64_t tornq1356fmtmis_a, tornq1356fmtmis_b;
                                                              /* nwholdq1357pci_a */
                                                              uint64_t nwholdq1357pci_a, nwholdq1357pci_b;
                                                              /* nwholdq1357pcifull_a */
                                                              uint64_t nwholdq1357pcifull_a, nwholdq1357pcifull_b;
                                                              /* nwholdq1357poison_a */
                                                              uint64_t nwholdq1357poison_a, nwholdq1357poison_b;
                                                              /* nwholdq1357pcberr_a */
                                                              uint64_t nwholdq1357pcberr_a, nwholdq1357pcberr_b;
                                                              /* nwholdq1357dskip_a */
                                                              uint64_t nwholdq1357dskip_a, nwholdq1357dskip_b;
                                                              /* nwholdq1357fmtmis_a */
                                                              uint64_t nwholdq1357fmtmis_a, nwholdq1357fmtmis_b;
                                                              /* census2p51split1358_nocopy */
                                                              uint64_t census2p51split1358_nocopy, census2p51split1358_miss;
                                                              /* noencq1359pci_a */
                                                              uint64_t noencq1359pci_a, noencq1359pci_b;
                                                              /* noencq1359pcifull_a */
                                                              uint64_t noencq1359pcifull_a, noencq1359pcifull_b;
                                                              /* noencq1359poison_a */
                                                              uint64_t noencq1359poison_a, noencq1359poison_b;
                                                              /* noencq1359pcberr_a */
                                                              uint64_t noencq1359pcberr_a, noencq1359pcberr_b;
                                                              /* noencq1359dskip_a */
                                                              uint64_t noencq1359dskip_a, noencq1359dskip_b;
                                                              /* noencq1359fmtmis_a */
                                                              uint64_t noencq1359fmtmis_a, noencq1359fmtmis_b;
                                                              /* retryq1360pci_a */
                                                              uint64_t retryq1360pci_a, retryq1360pci_b;
                                                              /* retryq1360pcifull_a */
                                                              uint64_t retryq1360pcifull_a, retryq1360pcifull_b;
                                                              /* retryq1360poison_a */
                                                              uint64_t retryq1360poison_a, retryq1360poison_b;
                                                              /* retryq1360pcberr_a */
                                                              uint64_t retryq1360pcberr_a, retryq1360pcberr_b;
                                                              /* retryq1360dskip_a */
                                                              uint64_t retryq1360dskip_a, retryq1360dskip_b;
                                                              /* retryq1360fmtmis_a */
                                                              uint64_t retryq1360fmtmis_a, retryq1360fmtmis_b;
                                                              /* nodrawq1361pci_a */
                                                              uint64_t nodrawq1361pci_a, nodrawq1361pci_b;
                                                              /* nodrawq1361pcifull_a */
                                                              uint64_t nodrawq1361pcifull_a, nodrawq1361pcifull_b;
                                                              /* nodrawq1361poison_a */
                                                              uint64_t nodrawq1361poison_a, nodrawq1361poison_b;
                                                              /* nodrawq1361pcberr_a */
                                                              uint64_t nodrawq1361pcberr_a, nodrawq1361pcberr_b;
                                                              /* nodrawq1361dskip_a */
                                                              uint64_t nodrawq1361dskip_a, nodrawq1361dskip_b;
                                                              /* nodrawq1361fmtmis_a */
                                                              uint64_t nodrawq1361fmtmis_a, nodrawq1361fmtmis_b;
                                                              /* census2p52split1362_nocopy */
                                                              uint64_t census2p52split1362_nocopy, census2p52split1362_miss;
                                                              /* fmtq1363pci_a */
                                                              uint64_t fmtq1363pci_a, fmtq1363pci_b;
                                                              /* fmtq1363pcifull_a */
                                                              uint64_t fmtq1363pcifull_a, fmtq1363pcifull_b;
                                                              /* fmtq1363poison_a */
                                                              uint64_t fmtq1363poison_a, fmtq1363poison_b;
                                                              /* fmtq1363pcberr_a */
                                                              uint64_t fmtq1363pcberr_a, fmtq1363pcberr_b;
                                                              /* fmtq1363dskip_a */
                                                              uint64_t fmtq1363dskip_a, fmtq1363dskip_b;
                                                              /* fmtq1363fmtmis_a */
                                                              uint64_t fmtq1363fmtmis_a, fmtq1363fmtmis_b;
                                                              /* notexq1364pci_a */
                                                              uint64_t notexq1364pci_a, notexq1364pci_b;
                                                              /* notexq1364pcifull_a */
                                                              uint64_t notexq1364pcifull_a, notexq1364pcifull_b;
                                                              /* notexq1364poison_a */
                                                              uint64_t notexq1364poison_a, notexq1364poison_b;
                                                              /* notexq1364pcberr_a */
                                                              uint64_t notexq1364pcberr_a, notexq1364pcberr_b;
                                                              /* notexq1364dskip_a */
                                                              uint64_t notexq1364dskip_a, notexq1364dskip_b;
                                                              /* notexq1364fmtmis_a */
                                                              uint64_t notexq1364fmtmis_a, notexq1364fmtmis_b;
                                                              /* nonblitq1365pci_a */
                                                              uint64_t nonblitq1365pci_a, nonblitq1365pci_b;
                                                              /* nonblitq1365pcifull_a */
                                                              uint64_t nonblitq1365pcifull_a, nonblitq1365pcifull_b;
                                                              /* nonblitq1365poison_a */
                                                              uint64_t nonblitq1365poison_a, nonblitq1365poison_b;
                                                              /* nonblitq1365pcberr_a */
                                                              uint64_t nonblitq1365pcberr_a, nonblitq1365pcberr_b;
                                                              /* nonblitq1365dskip_a */
                                                              uint64_t nonblitq1365dskip_a, nonblitq1365dskip_b;
                                                              /* nonblitq1365fmtmis_a */
                                                              uint64_t nonblitq1365fmtmis_a, nonblitq1365fmtmis_b;
                                                              /* census2p53split1366_nocopy */
                                                              uint64_t census2p53split1366_nocopy, census2p53split1366_miss;
                                                              /* blitmix1367taint_a */
                                                              uint64_t blitmix1367taint_a, blitmix1367taint_b;
                                                              /* blitmix1367pd_a */
                                                              uint64_t blitmix1367pd_a, blitmix1367pd_b;
                                                              /* blitmix1367holds_a */
                                                              uint64_t blitmix1367holds_a, blitmix1367holds_b;
                                                              /* blitmix1367cap_a */
                                                              uint64_t blitmix1367cap_a, blitmix1367cap_b;
                                                              /* blitmix1367nw_a */
                                                              uint64_t blitmix1367nw_a, blitmix1367nw_b;
                                                              /* blitmix1367fnear_a */
                                                              uint64_t blitmix1367fnear_a, blitmix1367fnear_b;
                                                              /* fholdmix1368taint_a */
                                                              uint64_t fholdmix1368taint_a, fholdmix1368taint_b;
                                                              /* fholdmix1368pd_a */
                                                              uint64_t fholdmix1368pd_a, fholdmix1368pd_b;
                                                              /* fholdmix1368holds_a */
                                                              uint64_t fholdmix1368holds_a, fholdmix1368holds_b;
                                                              /* fholdmix1368cap_a */
                                                              uint64_t fholdmix1368cap_a, fholdmix1368cap_b;
                                                              /* fholdmix1368nw_a */
                                                              uint64_t fholdmix1368nw_a, fholdmix1368nw_b;
                                                              /* fholdmix1368fnear_a */
                                                              uint64_t fholdmix1368fnear_a, fholdmix1368fnear_b;
                                                              /* tornmix1369taint_a */
                                                              uint64_t tornmix1369taint_a, tornmix1369taint_b;
                                                              /* tornmix1369pd_a */
                                                              uint64_t tornmix1369pd_a, tornmix1369pd_b;
                                                              /* tornmix1369holds_a */
                                                              uint64_t tornmix1369holds_a, tornmix1369holds_b;
                                                              /* tornmix1369cap_a */
                                                              uint64_t tornmix1369cap_a, tornmix1369cap_b;
                                                              /* tornmix1369nw_a */
                                                              uint64_t tornmix1369nw_a, tornmix1369nw_b;
                                                              /* tornmix1369fnear_a */
                                                              uint64_t tornmix1369fnear_a, tornmix1369fnear_b;
                                                              /* nwholdmix1370taint_a */
                                                              uint64_t nwholdmix1370taint_a, nwholdmix1370taint_b;
                                                              /* nwholdmix1370pd_a */
                                                              uint64_t nwholdmix1370pd_a, nwholdmix1370pd_b;
                                                              /* nwholdmix1370holds_a */
                                                              uint64_t nwholdmix1370holds_a, nwholdmix1370holds_b;
                                                              /* nwholdmix1370cap_a */
                                                              uint64_t nwholdmix1370cap_a, nwholdmix1370cap_b;
                                                              /* nwholdmix1370nw_a */
                                                              uint64_t nwholdmix1370nw_a, nwholdmix1370nw_b;
                                                              /* nwholdmix1370fnear_a */
                                                              uint64_t nwholdmix1370fnear_a, nwholdmix1370fnear_b;
                                                              uint64_t census2p54split1371_nocopy, census2p54split1371_miss;
                                                              /* noencmix1372taint_a */
                                                              uint64_t noencmix1372taint_a, noencmix1372taint_b;
                                                              /* noencmix1372pd_a */
                                                              uint64_t noencmix1372pd_a, noencmix1372pd_b;
                                                              /* noencmix1372holds_a */
                                                              uint64_t noencmix1372holds_a, noencmix1372holds_b;
                                                              /* noencmix1372cap_a */
                                                              uint64_t noencmix1372cap_a, noencmix1372cap_b;
                                                              /* noencmix1372nw_a */
                                                              uint64_t noencmix1372nw_a, noencmix1372nw_b;
                                                              /* noencmix1372fnear_a */
                                                              uint64_t noencmix1372fnear_a, noencmix1372fnear_b;
                                                              /* retrymix1373taint_a */
                                                              uint64_t retrymix1373taint_a, retrymix1373taint_b;
                                                              /* retrymix1373pd_a */
                                                              uint64_t retrymix1373pd_a, retrymix1373pd_b;
                                                              /* retrymix1373holds_a */
                                                              uint64_t retrymix1373holds_a, retrymix1373holds_b;
                                                              /* retrymix1373cap_a */
                                                              uint64_t retrymix1373cap_a, retrymix1373cap_b;
                                                              /* retrymix1373nw_a */
                                                              uint64_t retrymix1373nw_a, retrymix1373nw_b;
                                                              /* retrymix1373fnear_a */
                                                              uint64_t retrymix1373fnear_a, retrymix1373fnear_b;
                                                              /* nodrawmix1374taint_a */
                                                              uint64_t nodrawmix1374taint_a, nodrawmix1374taint_b;
                                                              /* nodrawmix1374pd_a */
                                                              uint64_t nodrawmix1374pd_a, nodrawmix1374pd_b;
                                                              /* nodrawmix1374holds_a */
                                                              uint64_t nodrawmix1374holds_a, nodrawmix1374holds_b;
                                                              /* nodrawmix1374cap_a */
                                                              uint64_t nodrawmix1374cap_a, nodrawmix1374cap_b;
                                                              /* nodrawmix1374nw_a */
                                                              uint64_t nodrawmix1374nw_a, nodrawmix1374nw_b;
                                                              /* nodrawmix1374fnear_a */
                                                              uint64_t nodrawmix1374fnear_a, nodrawmix1374fnear_b;
                                                              uint64_t census2p55split1375_nocopy, census2p55split1375_miss;
                                                              /* fmtmix1376taint_a */
                                                              uint64_t fmtmix1376taint_a, fmtmix1376taint_b;
                                                              /* fmtmix1376pd_a */
                                                              uint64_t fmtmix1376pd_a, fmtmix1376pd_b;
                                                              /* fmtmix1376holds_a */
                                                              uint64_t fmtmix1376holds_a, fmtmix1376holds_b;
                                                              /* fmtmix1376cap_a */
                                                              uint64_t fmtmix1376cap_a, fmtmix1376cap_b;
                                                              /* fmtmix1376nw_a */
                                                              uint64_t fmtmix1376nw_a, fmtmix1376nw_b;
                                                              /* fmtmix1376fnear_a */
                                                              uint64_t fmtmix1376fnear_a, fmtmix1376fnear_b;
                                                              /* notexmix1377taint_a */
                                                              uint64_t notexmix1377taint_a, notexmix1377taint_b;
                                                              /* notexmix1377pd_a */
                                                              uint64_t notexmix1377pd_a, notexmix1377pd_b;
                                                              /* notexmix1377holds_a */
                                                              uint64_t notexmix1377holds_a, notexmix1377holds_b;
                                                              /* notexmix1377cap_a */
                                                              uint64_t notexmix1377cap_a, notexmix1377cap_b;
                                                              /* notexmix1377nw_a */
                                                              uint64_t notexmix1377nw_a, notexmix1377nw_b;
                                                              /* notexmix1377fnear_a */
                                                              uint64_t notexmix1377fnear_a, notexmix1377fnear_b;
                                                              /* nonblitmix1378taint_a */
                                                              uint64_t nonblitmix1378taint_a, nonblitmix1378taint_b;
                                                              /* nonblitmix1378pd_a */
                                                              uint64_t nonblitmix1378pd_a, nonblitmix1378pd_b;
                                                              /* nonblitmix1378holds_a */
                                                              uint64_t nonblitmix1378holds_a, nonblitmix1378holds_b;
                                                              /* nonblitmix1378cap_a */
                                                              uint64_t nonblitmix1378cap_a, nonblitmix1378cap_b;
                                                              /* nonblitmix1378nw_a */
                                                              uint64_t nonblitmix1378nw_a, nonblitmix1378nw_b;
                                                              /* nonblitmix1378fnear_a */
                                                              uint64_t nonblitmix1378fnear_a, nonblitmix1378fnear_b;
                                                              uint64_t census2p56split1379_nocopy, census2p56split1379_miss;
                                                              /* blitprevf1380pp0_a */
                                                              uint64_t blitprevf1380pp0_a, blitprevf1380pp0_b;
                                                              /* blitprevf1380pc0_a */
                                                              uint64_t blitprevf1380pc0_a, blitprevf1380pc0_b;
                                                              /* blitprevf1380pl0_a */
                                                              uint64_t blitprevf1380pl0_a, blitprevf1380pl0_b;
                                                              /* blitprevf1380pdc_a */
                                                              uint64_t blitprevf1380pdc_a, blitprevf1380pdc_b;
                                                              /* blitprevf1380pfcs0_a */
                                                              uint64_t blitprevf1380pfcs0_a, blitprevf1380pfcs0_b;
                                                              /* blitprevf1380ptaint_a */
                                                              uint64_t blitprevf1380ptaint_a, blitprevf1380ptaint_b;
                                                              /* fholdprevf1381pp0_a */
                                                              uint64_t fholdprevf1381pp0_a, fholdprevf1381pp0_b;
                                                              /* fholdprevf1381pc0_a */
                                                              uint64_t fholdprevf1381pc0_a, fholdprevf1381pc0_b;
                                                              /* fholdprevf1381pl0_a */
                                                              uint64_t fholdprevf1381pl0_a, fholdprevf1381pl0_b;
                                                              /* fholdprevf1381pdc_a */
                                                              uint64_t fholdprevf1381pdc_a, fholdprevf1381pdc_b;
                                                              /* fholdprevf1381pfcs0_a */
                                                              uint64_t fholdprevf1381pfcs0_a, fholdprevf1381pfcs0_b;
                                                              /* fholdprevf1381ptaint_a */
                                                              uint64_t fholdprevf1381ptaint_a, fholdprevf1381ptaint_b;
                                                              /* tornprevf1382pp0_a */
                                                              uint64_t tornprevf1382pp0_a, tornprevf1382pp0_b;
                                                              /* tornprevf1382pc0_a */
                                                              uint64_t tornprevf1382pc0_a, tornprevf1382pc0_b;
                                                              /* tornprevf1382pl0_a */
                                                              uint64_t tornprevf1382pl0_a, tornprevf1382pl0_b;
                                                              /* tornprevf1382pdc_a */
                                                              uint64_t tornprevf1382pdc_a, tornprevf1382pdc_b;
                                                              /* tornprevf1382pfcs0_a */
                                                              uint64_t tornprevf1382pfcs0_a, tornprevf1382pfcs0_b;
                                                              /* tornprevf1382ptaint_a */
                                                              uint64_t tornprevf1382ptaint_a, tornprevf1382ptaint_b;
                                                              /* nwholdprevf1383pp0_a */
                                                              uint64_t nwholdprevf1383pp0_a, nwholdprevf1383pp0_b;
                                                              /* nwholdprevf1383pc0_a */
                                                              uint64_t nwholdprevf1383pc0_a, nwholdprevf1383pc0_b;
                                                              /* nwholdprevf1383pl0_a */
                                                              uint64_t nwholdprevf1383pl0_a, nwholdprevf1383pl0_b;
                                                              /* nwholdprevf1383pdc_a */
                                                              uint64_t nwholdprevf1383pdc_a, nwholdprevf1383pdc_b;
                                                              /* nwholdprevf1383pfcs0_a */
                                                              uint64_t nwholdprevf1383pfcs0_a, nwholdprevf1383pfcs0_b;
                                                              /* nwholdprevf1383ptaint_a */
                                                              uint64_t nwholdprevf1383ptaint_a, nwholdprevf1383ptaint_b;
                                                              uint64_t census2p57split1384_nocopy, census2p57split1384_miss;
                                                              /* noencprevf1385pp0_a */
                                                              uint64_t noencprevf1385pp0_a, noencprevf1385pp0_b;
                                                              /* noencprevf1385pc0_a */
                                                              uint64_t noencprevf1385pc0_a, noencprevf1385pc0_b;
                                                              /* noencprevf1385pl0_a */
                                                              uint64_t noencprevf1385pl0_a, noencprevf1385pl0_b;
                                                              /* noencprevf1385pdc_a */
                                                              uint64_t noencprevf1385pdc_a, noencprevf1385pdc_b;
                                                              /* noencprevf1385pfcs0_a */
                                                              uint64_t noencprevf1385pfcs0_a, noencprevf1385pfcs0_b;
                                                              /* noencprevf1385ptaint_a */
                                                              uint64_t noencprevf1385ptaint_a, noencprevf1385ptaint_b;
                                                              /* retryprevf1386pp0_a */
                                                              uint64_t retryprevf1386pp0_a, retryprevf1386pp0_b;
                                                              /* retryprevf1386pc0_a */
                                                              uint64_t retryprevf1386pc0_a, retryprevf1386pc0_b;
                                                              /* retryprevf1386pl0_a */
                                                              uint64_t retryprevf1386pl0_a, retryprevf1386pl0_b;
                                                              /* retryprevf1386pdc_a */
                                                              uint64_t retryprevf1386pdc_a, retryprevf1386pdc_b;
                                                              /* retryprevf1386pfcs0_a */
                                                              uint64_t retryprevf1386pfcs0_a, retryprevf1386pfcs0_b;
                                                              /* retryprevf1386ptaint_a */
                                                              uint64_t retryprevf1386ptaint_a, retryprevf1386ptaint_b;
                                                              /* nodrawprevf1387pp0_a */
                                                              uint64_t nodrawprevf1387pp0_a, nodrawprevf1387pp0_b;
                                                              /* nodrawprevf1387pc0_a */
                                                              uint64_t nodrawprevf1387pc0_a, nodrawprevf1387pc0_b;
                                                              /* nodrawprevf1387pl0_a */
                                                              uint64_t nodrawprevf1387pl0_a, nodrawprevf1387pl0_b;
                                                              /* nodrawprevf1387pdc_a */
                                                              uint64_t nodrawprevf1387pdc_a, nodrawprevf1387pdc_b;
                                                              /* nodrawprevf1387pfcs0_a */
                                                              uint64_t nodrawprevf1387pfcs0_a, nodrawprevf1387pfcs0_b;
                                                              /* nodrawprevf1387ptaint_a */
                                                              uint64_t nodrawprevf1387ptaint_a, nodrawprevf1387ptaint_b;
                                                              /* census2p58split1388_nocopy */
                                                              uint64_t census2p58split1388_nocopy, census2p58split1388_miss;
                                                              /* fmtprevf1389pp0_a */
                                                              uint64_t fmtprevf1389pp0_a, fmtprevf1389pp0_b;
                                                              /* fmtprevf1389pc0_a */
                                                              uint64_t fmtprevf1389pc0_a, fmtprevf1389pc0_b;
                                                              /* fmtprevf1389pl0_a */
                                                              uint64_t fmtprevf1389pl0_a, fmtprevf1389pl0_b;
                                                              /* fmtprevf1389pdc_a */
                                                              uint64_t fmtprevf1389pdc_a, fmtprevf1389pdc_b;
                                                              /* fmtprevf1389pfcs0_a */
                                                              uint64_t fmtprevf1389pfcs0_a, fmtprevf1389pfcs0_b;
                                                              /* fmtprevf1389ptaint_a */
                                                              uint64_t fmtprevf1389ptaint_a, fmtprevf1389ptaint_b;
                                                              /* notexprevf1390pp0_a */
                                                              uint64_t notexprevf1390pp0_a, notexprevf1390pp0_b;
                                                              /* notexprevf1390pc0_a */
                                                              uint64_t notexprevf1390pc0_a, notexprevf1390pc0_b;
                                                              /* notexprevf1390pl0_a */
                                                              uint64_t notexprevf1390pl0_a, notexprevf1390pl0_b;
                                                              /* notexprevf1390pdc_a */
                                                              uint64_t notexprevf1390pdc_a, notexprevf1390pdc_b;
                                                              /* notexprevf1390pfcs0_a */
                                                              uint64_t notexprevf1390pfcs0_a, notexprevf1390pfcs0_b;
                                                              /* notexprevf1390ptaint_a */
                                                              uint64_t notexprevf1390ptaint_a, notexprevf1390ptaint_b;
                                                              /* nonblitprevf1391pp0_a */
                                                              uint64_t nonblitprevf1391pp0_a, nonblitprevf1391pp0_b;
                                                              /* nonblitprevf1391pc0_a */
                                                              uint64_t nonblitprevf1391pc0_a, nonblitprevf1391pc0_b;
                                                              /* nonblitprevf1391pl0_a */
                                                              uint64_t nonblitprevf1391pl0_a, nonblitprevf1391pl0_b;
                                                              /* nonblitprevf1391pdc_a */
                                                              uint64_t nonblitprevf1391pdc_a, nonblitprevf1391pdc_b;
                                                              /* nonblitprevf1391pfcs0_a */
                                                              uint64_t nonblitprevf1391pfcs0_a, nonblitprevf1391pfcs0_b;
                                                              /* nonblitprevf1391ptaint_a */
                                                              uint64_t nonblitprevf1391ptaint_a, nonblitprevf1391ptaint_b;
                                                              /* census2p59split1392_nocopy */
                                                              uint64_t census2p59split1392_nocopy, census2p59split1392_miss;
                                                              /* blitseq1393pblit_a */
                                                              uint64_t blitseq1393pblit_a, blitseq1393pblit_b;
                                                              /* blitseq1393ptorn_a */
                                                              uint64_t blitseq1393ptorn_a, blitseq1393ptorn_b;
                                                              /* blitseq1393phold_a */
                                                              uint64_t blitseq1393phold_a, blitseq1393phold_b;
                                                              /* blitseq1393pnw_a */
                                                              uint64_t blitseq1393pnw_a, blitseq1393pnw_b;
                                                              /* blitseq1393pcap_a */
                                                              uint64_t blitseq1393pcap_a, blitseq1393pcap_b;
                                                              /* blitseq1393page_a */
                                                              uint64_t blitseq1393page_a, blitseq1393page_b;
                                                              /* fholdseq1394pblit_a */
                                                              uint64_t fholdseq1394pblit_a, fholdseq1394pblit_b;
                                                              /* fholdseq1394ptorn_a */
                                                              uint64_t fholdseq1394ptorn_a, fholdseq1394ptorn_b;
                                                              /* fholdseq1394phold_a */
                                                              uint64_t fholdseq1394phold_a, fholdseq1394phold_b;
                                                              /* fholdseq1394pnw_a */
                                                              uint64_t fholdseq1394pnw_a, fholdseq1394pnw_b;
                                                              /* fholdseq1394pcap_a */
                                                              uint64_t fholdseq1394pcap_a, fholdseq1394pcap_b;
                                                              /* fholdseq1394page_a */
                                                              uint64_t fholdseq1394page_a, fholdseq1394page_b;
                                                              /* tornseq1395pblit_a */
                                                              uint64_t tornseq1395pblit_a, tornseq1395pblit_b;
                                                              /* tornseq1395ptorn_a */
                                                              uint64_t tornseq1395ptorn_a, tornseq1395ptorn_b;
                                                              /* tornseq1395phold_a */
                                                              uint64_t tornseq1395phold_a, tornseq1395phold_b;
                                                              /* tornseq1395pnw_a */
                                                              uint64_t tornseq1395pnw_a, tornseq1395pnw_b;
                                                              /* tornseq1395pcap_a */
                                                              uint64_t tornseq1395pcap_a, tornseq1395pcap_b;
                                                              /* tornseq1395page_a */
                                                              uint64_t tornseq1395page_a, tornseq1395page_b;
                                                              /* nwholdseq1396pblit_a */
                                                              uint64_t nwholdseq1396pblit_a, nwholdseq1396pblit_b;
                                                              /* nwholdseq1396ptorn_a */
                                                              uint64_t nwholdseq1396ptorn_a, nwholdseq1396ptorn_b;
                                                              /* nwholdseq1396phold_a */
                                                              uint64_t nwholdseq1396phold_a, nwholdseq1396phold_b;
                                                              /* nwholdseq1396pnw_a */
                                                              uint64_t nwholdseq1396pnw_a, nwholdseq1396pnw_b;
                                                              /* nwholdseq1396pcap_a */
                                                              uint64_t nwholdseq1396pcap_a, nwholdseq1396pcap_b;
                                                              /* nwholdseq1396page_a */
                                                              uint64_t nwholdseq1396page_a, nwholdseq1396page_b;
                                                              /* census2p60split1397_nocopy */
                                                              uint64_t census2p60split1397_nocopy, census2p60split1397_miss;
                                                              /* noencseq1398pblit_a */
                                                              uint64_t noencseq1398pblit_a, noencseq1398pblit_b;
                                                              /* noencseq1398ptorn_a */
                                                              uint64_t noencseq1398ptorn_a, noencseq1398ptorn_b;
                                                              /* noencseq1398phold_a */
                                                              uint64_t noencseq1398phold_a, noencseq1398phold_b;
                                                              /* noencseq1398pnw_a */
                                                              uint64_t noencseq1398pnw_a, noencseq1398pnw_b;
                                                              /* noencseq1398pcap_a */
                                                              uint64_t noencseq1398pcap_a, noencseq1398pcap_b;
                                                              /* noencseq1398page_a */
                                                              uint64_t noencseq1398page_a, noencseq1398page_b;
                                                              /* retryseq1399pblit_a */
                                                              uint64_t retryseq1399pblit_a, retryseq1399pblit_b;
                                                              /* retryseq1399ptorn_a */
                                                              uint64_t retryseq1399ptorn_a, retryseq1399ptorn_b;
                                                              /* retryseq1399phold_a */
                                                              uint64_t retryseq1399phold_a, retryseq1399phold_b;
                                                              /* retryseq1399pnw_a */
                                                              uint64_t retryseq1399pnw_a, retryseq1399pnw_b;
                                                              /* retryseq1399pcap_a */
                                                              uint64_t retryseq1399pcap_a, retryseq1399pcap_b;
                                                              /* retryseq1399page_a */
                                                              uint64_t retryseq1399page_a, retryseq1399page_b;
                                                              /* nodrawseq1400pblit_a */
                                                              uint64_t nodrawseq1400pblit_a, nodrawseq1400pblit_b;
                                                              /* nodrawseq1400ptorn_a */
                                                              uint64_t nodrawseq1400ptorn_a, nodrawseq1400ptorn_b;
                                                              /* nodrawseq1400phold_a */
                                                              uint64_t nodrawseq1400phold_a, nodrawseq1400phold_b;
                                                              /* nodrawseq1400pnw_a */
                                                              uint64_t nodrawseq1400pnw_a, nodrawseq1400pnw_b;
                                                              /* nodrawseq1400pcap_a */
                                                              uint64_t nodrawseq1400pcap_a, nodrawseq1400pcap_b;
                                                              /* nodrawseq1400page_a */
                                                              uint64_t nodrawseq1400page_a, nodrawseq1400page_b;
                                                              /* census2p61split1401_nocopy */
                                                              uint64_t census2p61split1401_nocopy, census2p61split1401_miss;
                                                              /* fmtseq1402pblit_a */
                                                              uint64_t fmtseq1402pblit_a, fmtseq1402pblit_b;
                                                              /* fmtseq1402ptorn_a */
                                                              uint64_t fmtseq1402ptorn_a, fmtseq1402ptorn_b;
                                                              /* fmtseq1402phold_a */
                                                              uint64_t fmtseq1402phold_a, fmtseq1402phold_b;
                                                              /* fmtseq1402pnw_a */
                                                              uint64_t fmtseq1402pnw_a, fmtseq1402pnw_b;
                                                              /* fmtseq1402pcap_a */
                                                              uint64_t fmtseq1402pcap_a, fmtseq1402pcap_b;
                                                              /* fmtseq1402page_a */
                                                              uint64_t fmtseq1402page_a, fmtseq1402page_b;
                                                              /* notexseq1403pblit_a */
                                                              uint64_t notexseq1403pblit_a, notexseq1403pblit_b;
                                                              /* notexseq1403ptorn_a */
                                                              uint64_t notexseq1403ptorn_a, notexseq1403ptorn_b;
                                                              /* notexseq1403phold_a */
                                                              uint64_t notexseq1403phold_a, notexseq1403phold_b;
                                                              /* notexseq1403pnw_a */
                                                              uint64_t notexseq1403pnw_a, notexseq1403pnw_b;
                                                              /* notexseq1403pcap_a */
                                                              uint64_t notexseq1403pcap_a, notexseq1403pcap_b;
                                                              /* notexseq1403page_a */
                                                              uint64_t notexseq1403page_a, notexseq1403page_b;
                                                              /* nonblitseq1404pblit_a */
                                                              uint64_t nonblitseq1404pblit_a, nonblitseq1404pblit_b;
                                                              /* nonblitseq1404ptorn_a */
                                                              uint64_t nonblitseq1404ptorn_a, nonblitseq1404ptorn_b;
                                                              /* nonblitseq1404phold_a */
                                                              uint64_t nonblitseq1404phold_a, nonblitseq1404phold_b;
                                                              /* nonblitseq1404pnw_a */
                                                              uint64_t nonblitseq1404pnw_a, nonblitseq1404pnw_b;
                                                              /* nonblitseq1404pcap_a */
                                                              uint64_t nonblitseq1404pcap_a, nonblitseq1404pcap_b;
                                                              /* nonblitseq1404page_a */
                                                              uint64_t nonblitseq1404page_a, nonblitseq1404page_b;
                                                              /* census2p62split1405_nocopy */
                                                              uint64_t census2p62split1405_nocopy, census2p62split1405_miss;
                                                              /* blitage1406age0_a */
                                                              uint64_t blitage1406age0_a, blitage1406age0_b;
                                                              /* blitage1406age1_a */
                                                              uint64_t blitage1406age1_a, blitage1406age1_b;
                                                              /* blitage1406age2_a */
                                                              uint64_t blitage1406age2_a, blitage1406age2_b;
                                                              /* blitage1406age3p_a */
                                                              uint64_t blitage1406age3p_a, blitage1406age3p_b;
                                                              /* blitage1406afternw_a */
                                                              uint64_t blitage1406afternw_a, blitage1406afternw_b;
                                                              /* blitage1406aftercap_a */
                                                              uint64_t blitage1406aftercap_a, blitage1406aftercap_b;
                                                              /* fholdage1407age0_a */
                                                              uint64_t fholdage1407age0_a, fholdage1407age0_b;
                                                              /* fholdage1407age1_a */
                                                              uint64_t fholdage1407age1_a, fholdage1407age1_b;
                                                              /* fholdage1407age2_a */
                                                              uint64_t fholdage1407age2_a, fholdage1407age2_b;
                                                              /* fholdage1407age3p_a */
                                                              uint64_t fholdage1407age3p_a, fholdage1407age3p_b;
                                                              /* fholdage1407afternw_a */
                                                              uint64_t fholdage1407afternw_a, fholdage1407afternw_b;
                                                              /* fholdage1407aftercap_a */
                                                              uint64_t fholdage1407aftercap_a, fholdage1407aftercap_b;
                                                              /* tornage1408age0_a */
                                                              uint64_t tornage1408age0_a, tornage1408age0_b;
                                                              /* tornage1408age1_a */
                                                              uint64_t tornage1408age1_a, tornage1408age1_b;
                                                              /* tornage1408age2_a */
                                                              uint64_t tornage1408age2_a, tornage1408age2_b;
                                                              /* tornage1408age3p_a */
                                                              uint64_t tornage1408age3p_a, tornage1408age3p_b;
                                                              /* tornage1408afternw_a */
                                                              uint64_t tornage1408afternw_a, tornage1408afternw_b;
                                                              /* tornage1408aftercap_a */
                                                              uint64_t tornage1408aftercap_a, tornage1408aftercap_b;
                                                              /* nwholdage1409age0_a */
                                                              uint64_t nwholdage1409age0_a, nwholdage1409age0_b;
                                                              /* nwholdage1409age1_a */
                                                              uint64_t nwholdage1409age1_a, nwholdage1409age1_b;
                                                              /* nwholdage1409age2_a */
                                                              uint64_t nwholdage1409age2_a, nwholdage1409age2_b;
                                                              /* nwholdage1409age3p_a */
                                                              uint64_t nwholdage1409age3p_a, nwholdage1409age3p_b;
                                                              /* nwholdage1409afternw_a */
                                                              uint64_t nwholdage1409afternw_a, nwholdage1409afternw_b;
                                                              /* nwholdage1409aftercap_a */
                                                              uint64_t nwholdage1409aftercap_a, nwholdage1409aftercap_b;
                                                              /* census2p63split1410_nocopy */
                                                              uint64_t census2p63split1410_nocopy, census2p63split1410_miss;
                                                              /* noencage1411age0_a */
                                                              uint64_t noencage1411age0_a, noencage1411age0_b;
                                                              /* noencage1411age1_a */
                                                              uint64_t noencage1411age1_a, noencage1411age1_b;
                                                              /* noencage1411age2_a */
                                                              uint64_t noencage1411age2_a, noencage1411age2_b;
                                                              /* noencage1411age3p_a */
                                                              uint64_t noencage1411age3p_a, noencage1411age3p_b;
                                                              /* noencage1411afternw_a */
                                                              uint64_t noencage1411afternw_a, noencage1411afternw_b;
                                                              /* noencage1411aftercap_a */
                                                              uint64_t noencage1411aftercap_a, noencage1411aftercap_b;
                                                              /* retryage1412age0_a */
                                                              uint64_t retryage1412age0_a, retryage1412age0_b;
                                                              /* retryage1412age1_a */
                                                              uint64_t retryage1412age1_a, retryage1412age1_b;
                                                              /* retryage1412age2_a */
                                                              uint64_t retryage1412age2_a, retryage1412age2_b;
                                                              /* retryage1412age3p_a */
                                                              uint64_t retryage1412age3p_a, retryage1412age3p_b;
                                                              /* retryage1412afternw_a */
                                                              uint64_t retryage1412afternw_a, retryage1412afternw_b;
                                                              /* retryage1412aftercap_a */
                                                              uint64_t retryage1412aftercap_a, retryage1412aftercap_b;
                                                              /* nodrawage1413age0_a */
                                                              uint64_t nodrawage1413age0_a, nodrawage1413age0_b;
                                                              /* nodrawage1413age1_a */
                                                              uint64_t nodrawage1413age1_a, nodrawage1413age1_b;
                                                              /* nodrawage1413age2_a */
                                                              uint64_t nodrawage1413age2_a, nodrawage1413age2_b;
                                                              /* nodrawage1413age3p_a */
                                                              uint64_t nodrawage1413age3p_a, nodrawage1413age3p_b;
                                                              /* nodrawage1413afternw_a */
                                                              uint64_t nodrawage1413afternw_a, nodrawage1413afternw_b;
                                                              /* nodrawage1413aftercap_a */
                                                              uint64_t nodrawage1413aftercap_a, nodrawage1413aftercap_b;
                                                              /* census2p64split1414_nocopy */
                                                              uint64_t census2p64split1414_nocopy, census2p64split1414_miss;
                                                              /* fmtage1415age0_a */
                                                              uint64_t fmtage1415age0_a, fmtage1415age0_b;
                                                              /* fmtage1415age1_a */
                                                              uint64_t fmtage1415age1_a, fmtage1415age1_b;
                                                              /* fmtage1415age2_a */
                                                              uint64_t fmtage1415age2_a, fmtage1415age2_b;
                                                              /* fmtage1415age3p_a */
                                                              uint64_t fmtage1415age3p_a, fmtage1415age3p_b;
                                                              /* fmtage1415afternw_a */
                                                              uint64_t fmtage1415afternw_a, fmtage1415afternw_b;
                                                              /* fmtage1415aftercap_a */
                                                              uint64_t fmtage1415aftercap_a, fmtage1415aftercap_b;
                                                              /* notexage1416age0_a */
                                                              uint64_t notexage1416age0_a, notexage1416age0_b;
                                                              /* notexage1416age1_a */
                                                              uint64_t notexage1416age1_a, notexage1416age1_b;
                                                              /* notexage1416age2_a */
                                                              uint64_t notexage1416age2_a, notexage1416age2_b;
                                                              /* notexage1416age3p_a */
                                                              uint64_t notexage1416age3p_a, notexage1416age3p_b;
                                                              /* notexage1416afternw_a */
                                                              uint64_t notexage1416afternw_a, notexage1416afternw_b;
                                                              /* notexage1416aftercap_a */
                                                              uint64_t notexage1416aftercap_a, notexage1416aftercap_b;
                                                              /* nonblitage1417age0_a */
                                                              uint64_t nonblitage1417age0_a, nonblitage1417age0_b;
                                                              /* nonblitage1417age1_a */
                                                              uint64_t nonblitage1417age1_a, nonblitage1417age1_b;
                                                              /* nonblitage1417age2_a */
                                                              uint64_t nonblitage1417age2_a, nonblitage1417age2_b;
                                                              /* nonblitage1417age3p_a */
                                                              uint64_t nonblitage1417age3p_a, nonblitage1417age3p_b;
                                                              /* nonblitage1417afternw_a */
                                                              uint64_t nonblitage1417afternw_a, nonblitage1417afternw_b;
                                                              /* nonblitage1417aftercap_a */
                                                              uint64_t nonblitage1417aftercap_a, nonblitage1417aftercap_b;
                                                              /* census2p65split1418_nocopy */
                                                              uint64_t census2p65split1418_nocopy, census2p65split1418_miss;
                                                              /* blitgap1419nwgap0_a */
                                                              uint64_t blitgap1419nwgap0_a, blitgap1419nwgap0_b;
                                                              /* blitgap1419nwgap1_a */
                                                              uint64_t blitgap1419nwgap1_a, blitgap1419nwgap1_b;
                                                              /* blitgap1419nwgap2_a */
                                                              uint64_t blitgap1419nwgap2_a, blitgap1419nwgap2_b;
                                                              /* blitgap1419capgap0_a */
                                                              uint64_t blitgap1419capgap0_a, blitgap1419capgap0_b;
                                                              /* blitgap1419capgap1_a */
                                                              uint64_t blitgap1419capgap1_a, blitgap1419capgap1_b;
                                                              /* blitgap1419capgap2_a */
                                                              uint64_t blitgap1419capgap2_a, blitgap1419capgap2_b;
                                                              /* fholdgap1420nwgap0_a */
                                                              uint64_t fholdgap1420nwgap0_a, fholdgap1420nwgap0_b;
                                                              /* fholdgap1420nwgap1_a */
                                                              uint64_t fholdgap1420nwgap1_a, fholdgap1420nwgap1_b;
                                                              /* fholdgap1420nwgap2_a */
                                                              uint64_t fholdgap1420nwgap2_a, fholdgap1420nwgap2_b;
                                                              /* fholdgap1420capgap0_a */
                                                              uint64_t fholdgap1420capgap0_a, fholdgap1420capgap0_b;
                                                              /* fholdgap1420capgap1_a */
                                                              uint64_t fholdgap1420capgap1_a, fholdgap1420capgap1_b;
                                                              /* fholdgap1420capgap2_a */
                                                              uint64_t fholdgap1420capgap2_a, fholdgap1420capgap2_b;
                                                              /* torngap1421nwgap0_a */
                                                              uint64_t torngap1421nwgap0_a, torngap1421nwgap0_b;
                                                              /* torngap1421nwgap1_a */
                                                              uint64_t torngap1421nwgap1_a, torngap1421nwgap1_b;
                                                              /* torngap1421nwgap2_a */
                                                              uint64_t torngap1421nwgap2_a, torngap1421nwgap2_b;
                                                              /* torngap1421capgap0_a */
                                                              uint64_t torngap1421capgap0_a, torngap1421capgap0_b;
                                                              /* torngap1421capgap1_a */
                                                              uint64_t torngap1421capgap1_a, torngap1421capgap1_b;
                                                              /* torngap1421capgap2_a */
                                                              uint64_t torngap1421capgap2_a, torngap1421capgap2_b;
                                                              /* nwholdgap1422nwgap0_a */
                                                              uint64_t nwholdgap1422nwgap0_a, nwholdgap1422nwgap0_b;
                                                              /* nwholdgap1422nwgap1_a */
                                                              uint64_t nwholdgap1422nwgap1_a, nwholdgap1422nwgap1_b;
                                                              /* nwholdgap1422nwgap2_a */
                                                              uint64_t nwholdgap1422nwgap2_a, nwholdgap1422nwgap2_b;
                                                              /* nwholdgap1422capgap0_a */
                                                              uint64_t nwholdgap1422capgap0_a, nwholdgap1422capgap0_b;
                                                              /* nwholdgap1422capgap1_a */
                                                              uint64_t nwholdgap1422capgap1_a, nwholdgap1422capgap1_b;
                                                              /* nwholdgap1422capgap2_a */
                                                              uint64_t nwholdgap1422capgap2_a, nwholdgap1422capgap2_b;
                                                              /* census2p66split1423_nocopy */
                                                              uint64_t census2p66split1423_nocopy, census2p66split1423_miss;
                                                              /* noencgap1424nwgap0_a */
                                                              uint64_t noencgap1424nwgap0_a, noencgap1424nwgap0_b;
                                                              /* noencgap1424nwgap1_a */
                                                              uint64_t noencgap1424nwgap1_a, noencgap1424nwgap1_b;
                                                              /* noencgap1424nwgap2_a */
                                                              uint64_t noencgap1424nwgap2_a, noencgap1424nwgap2_b;
                                                              /* noencgap1424capgap0_a */
                                                              uint64_t noencgap1424capgap0_a, noencgap1424capgap0_b;
                                                              /* noencgap1424capgap1_a */
                                                              uint64_t noencgap1424capgap1_a, noencgap1424capgap1_b;
                                                              /* noencgap1424capgap2_a */
                                                              uint64_t noencgap1424capgap2_a, noencgap1424capgap2_b;
                                                              /* retrygap1425nwgap0_a */
                                                              uint64_t retrygap1425nwgap0_a, retrygap1425nwgap0_b;
                                                              /* retrygap1425nwgap1_a */
                                                              uint64_t retrygap1425nwgap1_a, retrygap1425nwgap1_b;
                                                              /* retrygap1425nwgap2_a */
                                                              uint64_t retrygap1425nwgap2_a, retrygap1425nwgap2_b;
                                                              /* retrygap1425capgap0_a */
                                                              uint64_t retrygap1425capgap0_a, retrygap1425capgap0_b;
                                                              /* retrygap1425capgap1_a */
                                                              uint64_t retrygap1425capgap1_a, retrygap1425capgap1_b;
                                                              /* retrygap1425capgap2_a */
                                                              uint64_t retrygap1425capgap2_a, retrygap1425capgap2_b;
                                                              /* nodrawgap1426nwgap0_a */
                                                              uint64_t nodrawgap1426nwgap0_a, nodrawgap1426nwgap0_b;
                                                              /* nodrawgap1426nwgap1_a */
                                                              uint64_t nodrawgap1426nwgap1_a, nodrawgap1426nwgap1_b;
                                                              /* nodrawgap1426nwgap2_a */
                                                              uint64_t nodrawgap1426nwgap2_a, nodrawgap1426nwgap2_b;
                                                              /* nodrawgap1426capgap0_a */
                                                              uint64_t nodrawgap1426capgap0_a, nodrawgap1426capgap0_b;
                                                              /* nodrawgap1426capgap1_a */
                                                              uint64_t nodrawgap1426capgap1_a, nodrawgap1426capgap1_b;
                                                              /* nodrawgap1426capgap2_a */
                                                              uint64_t nodrawgap1426capgap2_a, nodrawgap1426capgap2_b;
                                                              /* census2p67split1427_nocopy */
                                                              uint64_t census2p67split1427_nocopy, census2p67split1427_miss;
                                                              /* fmtgap1428nwgap0_a */
                                                              uint64_t fmtgap1428nwgap0_a, fmtgap1428nwgap0_b;
                                                              /* fmtgap1428nwgap1_a */
                                                              uint64_t fmtgap1428nwgap1_a, fmtgap1428nwgap1_b;
                                                              /* fmtgap1428nwgap2_a */
                                                              uint64_t fmtgap1428nwgap2_a, fmtgap1428nwgap2_b;
                                                              /* fmtgap1428capgap0_a */
                                                              uint64_t fmtgap1428capgap0_a, fmtgap1428capgap0_b;
                                                              /* fmtgap1428capgap1_a */
                                                              uint64_t fmtgap1428capgap1_a, fmtgap1428capgap1_b;
                                                              /* fmtgap1428capgap2_a */
                                                              uint64_t fmtgap1428capgap2_a, fmtgap1428capgap2_b;
                                                              /* notexgap1429nwgap0_a */
                                                              uint64_t notexgap1429nwgap0_a, notexgap1429nwgap0_b;
                                                              /* notexgap1429nwgap1_a */
                                                              uint64_t notexgap1429nwgap1_a, notexgap1429nwgap1_b;
                                                              /* notexgap1429nwgap2_a */
                                                              uint64_t notexgap1429nwgap2_a, notexgap1429nwgap2_b;
                                                              /* notexgap1429capgap0_a */
                                                              uint64_t notexgap1429capgap0_a, notexgap1429capgap0_b;
                                                              /* notexgap1429capgap1_a */
                                                              uint64_t notexgap1429capgap1_a, notexgap1429capgap1_b;
                                                              /* notexgap1429capgap2_a */
                                                              uint64_t notexgap1429capgap2_a, notexgap1429capgap2_b;
                                                              /* nonblitgap1430nwgap0_a */
                                                              uint64_t nonblitgap1430nwgap0_a, nonblitgap1430nwgap0_b;
                                                              /* nonblitgap1430nwgap1_a */
                                                              uint64_t nonblitgap1430nwgap1_a, nonblitgap1430nwgap1_b;
                                                              /* nonblitgap1430nwgap2_a */
                                                              uint64_t nonblitgap1430nwgap2_a, nonblitgap1430nwgap2_b;
                                                              /* nonblitgap1430capgap0_a */
                                                              uint64_t nonblitgap1430capgap0_a, nonblitgap1430capgap0_b;
                                                              /* nonblitgap1430capgap1_a */
                                                              uint64_t nonblitgap1430capgap1_a, nonblitgap1430capgap1_b;
                                                              /* nonblitgap1430capgap2_a */
                                                              uint64_t nonblitgap1430capgap2_a, nonblitgap1430capgap2_b;
                                                              /* census2p68split1431_nocopy */
                                                              uint64_t census2p68split1431_nocopy, census2p68split1431_miss;
                                                              /* blitgapage1432nwge3_a */
                                                              uint64_t blitgapage1432nwge3_a, blitgapage1432nwge3_b;
                                                              /* blitgapage1432capge3_a */
                                                              uint64_t blitgapage1432capge3_a, blitgapage1432capge3_b;
                                                              /* blitgapage1432agege3_a */
                                                              uint64_t blitgapage1432agege3_a, blitgapage1432agege3_b;
                                                              /* blitgapage1432prevnw_a */
                                                              uint64_t blitgapage1432prevnw_a, blitgapage1432prevnw_b;
                                                              /* blitgapage1432prevcap_a */
                                                              uint64_t blitgapage1432prevcap_a, blitgapage1432prevcap_b;
                                                              /* blitgapage1432prevtaint_a */
                                                              uint64_t blitgapage1432prevtaint_a, blitgapage1432prevtaint_b;
                                                              /* fholdgapage1433nwge3_a */
                                                              uint64_t fholdgapage1433nwge3_a, fholdgapage1433nwge3_b;
                                                              /* fholdgapage1433capge3_a */
                                                              uint64_t fholdgapage1433capge3_a, fholdgapage1433capge3_b;
                                                              /* fholdgapage1433agege3_a */
                                                              uint64_t fholdgapage1433agege3_a, fholdgapage1433agege3_b;
                                                              /* fholdgapage1433prevnw_a */
                                                              uint64_t fholdgapage1433prevnw_a, fholdgapage1433prevnw_b;
                                                              /* fholdgapage1433prevcap_a */
                                                              uint64_t fholdgapage1433prevcap_a, fholdgapage1433prevcap_b;
                                                              /* fholdgapage1433prevtaint_a */
                                                              uint64_t fholdgapage1433prevtaint_a, fholdgapage1433prevtaint_b;
                                                              /* torngapage1434nwge3_a */
                                                              uint64_t torngapage1434nwge3_a, torngapage1434nwge3_b;
                                                              /* torngapage1434capge3_a */
                                                              uint64_t torngapage1434capge3_a, torngapage1434capge3_b;
                                                              /* torngapage1434agege3_a */
                                                              uint64_t torngapage1434agege3_a, torngapage1434agege3_b;
                                                              /* torngapage1434prevnw_a */
                                                              uint64_t torngapage1434prevnw_a, torngapage1434prevnw_b;
                                                              /* torngapage1434prevcap_a */
                                                              uint64_t torngapage1434prevcap_a, torngapage1434prevcap_b;
                                                              /* torngapage1434prevtaint_a */
                                                              uint64_t torngapage1434prevtaint_a, torngapage1434prevtaint_b;
                                                              /* nwholdgapage1435nwge3_a */
                                                              uint64_t nwholdgapage1435nwge3_a, nwholdgapage1435nwge3_b;
                                                              /* nwholdgapage1435capge3_a */
                                                              uint64_t nwholdgapage1435capge3_a, nwholdgapage1435capge3_b;
                                                              /* nwholdgapage1435agege3_a */
                                                              uint64_t nwholdgapage1435agege3_a, nwholdgapage1435agege3_b;
                                                              /* nwholdgapage1435prevnw_a */
                                                              uint64_t nwholdgapage1435prevnw_a, nwholdgapage1435prevnw_b;
                                                              /* nwholdgapage1435prevcap_a */
                                                              uint64_t nwholdgapage1435prevcap_a, nwholdgapage1435prevcap_b;
                                                              /* nwholdgapage1435prevtaint_a */
                                                              uint64_t nwholdgapage1435prevtaint_a, nwholdgapage1435prevtaint_b;
                                                              /* census2p69split1436_nocopy */
                                                              uint64_t census2p69split1436_nocopy, census2p69split1436_miss;
                                                              /* noencgapage1437nwge3_a */
                                                              uint64_t noencgapage1437nwge3_a, noencgapage1437nwge3_b;
                                                              /* noencgapage1437capge3_a */
                                                              uint64_t noencgapage1437capge3_a, noencgapage1437capge3_b;
                                                              /* noencgapage1437agege3_a */
                                                              uint64_t noencgapage1437agege3_a, noencgapage1437agege3_b;
                                                              /* noencgapage1437prevnw_a */
                                                              uint64_t noencgapage1437prevnw_a, noencgapage1437prevnw_b;
                                                              /* noencgapage1437prevcap_a */
                                                              uint64_t noencgapage1437prevcap_a, noencgapage1437prevcap_b;
                                                              /* noencgapage1437prevtaint_a */
                                                              uint64_t noencgapage1437prevtaint_a, noencgapage1437prevtaint_b;
                                                              /* retrygapage1438nwge3_a */
                                                              uint64_t retrygapage1438nwge3_a, retrygapage1438nwge3_b;
                                                              /* retrygapage1438capge3_a */
                                                              uint64_t retrygapage1438capge3_a, retrygapage1438capge3_b;
                                                              /* retrygapage1438agege3_a */
                                                              uint64_t retrygapage1438agege3_a, retrygapage1438agege3_b;
                                                              /* retrygapage1438prevnw_a */
                                                              uint64_t retrygapage1438prevnw_a, retrygapage1438prevnw_b;
                                                              /* retrygapage1438prevcap_a */
                                                              uint64_t retrygapage1438prevcap_a, retrygapage1438prevcap_b;
                                                              /* retrygapage1438prevtaint_a */
                                                              uint64_t retrygapage1438prevtaint_a, retrygapage1438prevtaint_b;
                                                              /* nodrawgapage1439nwge3_a */
                                                              uint64_t nodrawgapage1439nwge3_a, nodrawgapage1439nwge3_b;
                                                              /* nodrawgapage1439capge3_a */
                                                              uint64_t nodrawgapage1439capge3_a, nodrawgapage1439capge3_b;
                                                              /* nodrawgapage1439agege3_a */
                                                              uint64_t nodrawgapage1439agege3_a, nodrawgapage1439agege3_b;
                                                              /* nodrawgapage1439prevnw_a */
                                                              uint64_t nodrawgapage1439prevnw_a, nodrawgapage1439prevnw_b;
                                                              /* nodrawgapage1439prevcap_a */
                                                              uint64_t nodrawgapage1439prevcap_a, nodrawgapage1439prevcap_b;
                                                              /* nodrawgapage1439prevtaint_a */
                                                              uint64_t nodrawgapage1439prevtaint_a, nodrawgapage1439prevtaint_b;
                                                              /* census2p70split1440_nocopy */
                                                              uint64_t census2p70split1440_nocopy, census2p70split1440_miss;
                                                              /* fmtgapage1441nwge3_a */
                                                              uint64_t fmtgapage1441nwge3_a, fmtgapage1441nwge3_b;
                                                              /* fmtgapage1441capge3_a */
                                                              uint64_t fmtgapage1441capge3_a, fmtgapage1441capge3_b;
                                                              /* fmtgapage1441agege3_a */
                                                              uint64_t fmtgapage1441agege3_a, fmtgapage1441agege3_b;
                                                              /* fmtgapage1441prevnw_a */
                                                              uint64_t fmtgapage1441prevnw_a, fmtgapage1441prevnw_b;
                                                              /* fmtgapage1441prevcap_a */
                                                              uint64_t fmtgapage1441prevcap_a, fmtgapage1441prevcap_b;
                                                              /* fmtgapage1441prevtaint_a */
                                                              uint64_t fmtgapage1441prevtaint_a, fmtgapage1441prevtaint_b;
                                                              /* notexgapage1442nwge3_a */
                                                              uint64_t notexgapage1442nwge3_a, notexgapage1442nwge3_b;
                                                              /* notexgapage1442capge3_a */
                                                              uint64_t notexgapage1442capge3_a, notexgapage1442capge3_b;
                                                              /* notexgapage1442agege3_a */
                                                              uint64_t notexgapage1442agege3_a, notexgapage1442agege3_b;
                                                              /* notexgapage1442prevnw_a */
                                                              uint64_t notexgapage1442prevnw_a, notexgapage1442prevnw_b;
                                                              /* notexgapage1442prevcap_a */
                                                              uint64_t notexgapage1442prevcap_a, notexgapage1442prevcap_b;
                                                              /* notexgapage1442prevtaint_a */
                                                              uint64_t notexgapage1442prevtaint_a, notexgapage1442prevtaint_b;
} Ac4MetalStats;
/* D3D11 RenderTargetWriteMask bits R=1 G=2 B=4 A=8; Metal
 * MTLColorWriteMask bits are reversed A=1 B=2 G=4 R=8. Casting
 * D3D 0x7 (RGB) straight to Metal gave G+B+A: red never written
 * (0.76 teal scene; magenta ASTC placeholder -> blue tiles). */
static inline uint32_t ac4_metal_color_write_mask(uint32_t d3d){
    return ((d3d&1)?8u:0u)|((d3d&2)?4u:0u)|
           ((d3d&4)?2u:0u)|((d3d&8)?1u:0u); }
/* Round5: top16 giant CSM shadow-resolve PS fnvs (round3
 * census, round4 RDEF: tShadowMapArray PCF taps). One list
 * for create + draw counters. */
static inline int ac4_metal_is_big_ps(uint32_t fnv){
    static const uint32_t big_ps[] = {
        0xf47b6110u,0x681b8a1eu,0x755b365cu,0x1a3628cbu,
        0x3d44054au,0x6fdcc07bu,0x234f5951u,0xf8e5f4c0u,
        0x8daefc9eu,0x0391995eu,0x2a80af93u,0x6b016e1du,
        0x6ee4ced9u,0x32b0b192u,0xc27a5b15u,0x004769f8u};
    for(unsigned i=0;i<sizeof big_ps/sizeof big_ps[0];i++)
        if(fnv==big_ps[i]) return 1;
    return 0; }
/* Round17 pure helpers (host-tested). CS class by fnv from
 * the 66-CS census (RDEF names): 1 volumetric fog (all 8
 * tex3d-volume writers; fx0 skip listed only 2), 2 rain
 * (19, phase92 list), 3 SSR (5), 4 blur (4), 5 depth
 * downsample (3), 6 shadowmap copy (6), 0 other (21:
 * unnamed 8x8x16 x15 + LUT/buffer/misc). SSAO has no CS
 * (PS231 input class), so no SSAO CS skip exists to fix. */
static inline int ac4_metal_cs_class(uint32_t fnv){
    static const uint32_t fog[]={0x19a49da9u,0x34051fcfu,
        0x49984a2au,0x721a1299u,0x74a59024u,0x8e03a232u,
        0xe938eda6u,0xeaeb6197u};
    static const uint32_t rain[]={0x03abf03eu,0x05124178u,
        0x0b306827u,0x16d7116cu,0x16e02f5cu,0x3100a52du,
        0x6b5915ceu,0x827d853eu,0x9f0b528du,0xb6ed71f1u,
        0xbd2d9a11u,0xc10601c4u,0xc466f090u,0xd7903aa7u,
        0xe0b3729eu,0xe9c6011fu,0xeabd3f88u,0xec9cee57u,
        0xee855b5cu};
    static const uint32_t ssr[]={0x574e30beu,0x8fdaaa08u,
        0xb005d96bu,0xf5750437u,0xffcd8327u};
    static const uint32_t blur[]={0x2cc567b3u,0x5f72d1d2u,
        0xc6c7ae27u,0xe1ed4183u};
    static const uint32_t dd[]={0x08b6c611u,0x4e7f1aaeu,
        0xb8fd5229u};
    static const uint32_t sh[]={0x0f0a91deu,0x20c8399du,
        0x37134e94u,0x99905ba9u,0xa9033c5fu,0xebc576bau};
    const uint32_t *lists[6]={fog,rain,ssr,blur,dd,sh};
    const unsigned ns[6]={8,19,5,4,3,6};
    for(int k=0;k<6;k++)
        for(unsigned i=0;i<ns[k];i++)
            if(fnv==lists[k][i]) return k+1;
    return 0; }
static inline int ac4_metal_dispatch_zero(uint32_t x,
        uint32_t y,uint32_t z){ return !x||!y||!z; }
static inline int ac4_metal_tg_bucket(uint32_t n){
    return n<=64?0:n<=256?1:n<=512?2:3; }
static inline uint32_t ac4_metal_view_len_bytes(
        uint64_t guest_len,uint64_t offset,
        uint32_t num_elements,uint32_t stride){
    uint64_t avail=guest_len>offset?guest_len-offset:0;
    if(num_elements&&stride){
        uint64_t want=(uint64_t)num_elements*stride;
        if(want<avail) avail=want; }
    return avail>0xffffffffull?0xffffffffu:(uint32_t)avail; }
/* Phase128: buffer UAV clear length is the view length
 * (NumElements*stride from FirstElement), not guest-end:
 * impl_clear_uav honoured the view offset but cleared to
 * the end of the buffer, overwriting everything past a
 * subrange view (plus fill/copy traffic for the tail).
 * FirstElement at/past guest end clears nothing (the
 * shader bind-0 fallback must not become a clear-from-0).
 * Full view / NumElements 0 = exact prior guest-off. */
static inline uint32_t ac4_metal_view_clear_len(
        uint64_t guest_len,uint32_t first_element,
        uint32_t num_elements,uint32_t stride){
    uint64_t off=(uint64_t)first_element*stride;
    if(first_element&&stride&&off>=guest_len) return 0;
    return ac4_metal_view_len_bytes(
        guest_len,off,num_elements,stride); }
/* Phase129: tex->tex copy depth clamped to both mip
 * depths from the box/dst origins (was z1-z0 unclamped,
 * min 1 even for empty box: a box past the mip depth
 * encoded an out-of-range blit, Metal validation discards
 * the whole command buffer). Origin at/past depth = 0
 * (skip). Normal in-range box exact prior. */
static inline uint32_t ac4_metal_copy_depth(
        uint32_t src_depth,uint32_t dst_depth,
        uint32_t z0,uint32_t dz,uint32_t z1){
    if(z0>=src_depth||dz>=dst_depth||z1<=z0) return 0;
    uint32_t d=z1-z0;
    if(d>src_depth-z0) d=src_depth-z0;
    if(d>dst_depth-dz) d=dst_depth-dz;
    return d; }
/* Phase130: copy box extent: an empty/inverted guest
 * box copies nothing, not the full resource (buf->buf
 * fell back to the whole tail, buf<->tex to full w/h:
 * an empty box overwrote the destination and encoded
 * full-size blit traffic). No box = full, exact prior. */
static inline uint32_t ac4_metal_copy_extent(
        int has_box,uint32_t lo,uint32_t hi,uint32_t full){
    if(!has_box) return full;
    return hi>lo?hi-lo:0; }
/* Phase131: MSAA resolve destination mip/slice must be
 * in range before encoding. impl_resolve_tex set
 * resolveLevel/resolveSlice unchecked, and the tex->tex
 * copy path called it BEFORE its phase130 range check:
 * an out-of-range guest subresource encoded a resolve
 * Metal validation discards (whole command buffer).
 * In-range exact prior. */
static inline int ac4_metal_resolve_range_ok(
        uint32_t mip,uint32_t mip_count,
        uint32_t slice,uint32_t slice_count){
    return mip<mip_count&&slice<slice_count; }
/* Phase135: mip dimension without shift UB. Guest
 * mip_levels is retained raw in tdesc (create clamps
 * the MTL chain to maxmips), so subresource decode can
 * yield mip>=32; impl_update and texture Map shifted
 * uint32 guest width/height by it BEFORE any range
 * check (UB, in practice a garbage huge staging size
 * or wrong region). In-range exact prior max(1,dim>>mip);
 * mip>=32 = 1, and the existing range checks then skip
 * the upload. */
static inline uint32_t ac4_metal_mip_dim(
        uint32_t dim,uint32_t mip){
    if(mip>=32) return 1;
    dim>>=mip; return dim?dim:1; }
/* Phase138: bind-array count bound by the slot table.
 * replay() caps CB14/SRV64/sampler16/UAV64/VB16, but the
 * ctx_set_* entries copied the RAW guest count of handles
 * (plus VB strides/offsets) into the Cmd first: a huge n
 * read the guest arrays out of bounds and allocated a huge
 * Cmd for entries replay could only drop. RT/VP/SC/RT_UAV
 * already cap at entry. In-range (slot+n<=cap) exact prior;
 * slot at/past cap binds nothing, as replay did. */
static inline uint32_t ac4_metal_bind_count(
        uint32_t slot,uint32_t n,uint32_t cap){
    if(slot>=cap) return 0;
    return n<cap-slot?n:cap-slot; }
/* Phase139: guest array span in 64-bit. RSSetViewports/
 * ScissorRects checked gok(ptr,24*n / 16*n) in uint32:
 * n=2^29 viewports wrapped the byte count to 0, gok
 * passed, and the backend then read min(n,16) entries
 * (384B) from an unchecked guest pointer; scissors
 * n=2^28 wrapped to 0 likewise (256B read). Same class
 * in bootshims SetChannelVolumes gok(ptr,4*n), n=2^30
 * wrapped to 0 before a capped 2-float read. Span and
 * range check now 64-bit; in-range exact prior, huge
 * counts fail the check and bind nothing/zero as the
 * existing NULL path already did. */
static inline uint64_t ac4_metal_span_bytes(
        uint32_t count,uint32_t elem){
    return (uint64_t)count*(uint64_t)elem; }
static inline int ac4_metal_guest_span_ok(
        uint32_t addr,uint64_t bytes,uint64_t mem_size){
    return addr&&(uint64_t)addr+bytes<=mem_size; }
/* Phase156: ini name-list guest bound. kernel32
 * ini_put_names trusted the guest cap (WCHARs) with
 * no guest check at all, so a buf near/past guest
 * end wrote the double-null name list past guest
 * memory host-side. Cap is clamped to the WCHARs
 * that fit; normal buf/cap exact prior, bad buf
 * writes nothing and returns the existing 0. */
static inline uint32_t ac4_metal_wchar_cap(
        uint32_t addr,uint32_t cap,uint64_t mem_size){
    if(!addr||(uint64_t)addr>=mem_size) return 0;
    uint64_t fit=(mem_size-addr)/2;
    return (uint64_t)cap>fit?(uint32_t)fit:cap; }
/* Phase157: Uplay offline list alloc failure. The
 * cdkey/achievement/save lists are {count,items}
 * guest structs the caller dereferences; on heap
 * alloc failure (returns 0, phase154/155 class) the
 * old code still published count>0 with items/item/
 * name = 0 (and cached the cdkey list forever), so
 * the guest dereferenced null. A list may publish
 * only when the list struct exists and, for a
 * non-empty count, the items array exists too;
 * callers additionally require every item/name
 * alloc. Normal path exact prior; failure takes a
 * 0 return / empty list instead of a null deref. */
static inline int ac4_metal_list_ok(
        uint32_t count,uint32_t list,uint32_t items){
    return list&&(!count||items); }
/* Phase158: resolver/Map alloc-failure publish.
 * gethostbyname cached/published a hostent even
 * when its name/addr/list alloc failed (null fields
 * the guest dereferences, cached forever);
 * getaddrinfo returned success with ai_addr=0 and
 * ai_addrlen=16 when the sockaddr alloc failed;
 * D3D11 Map wrote pData=0 with pitches and S_OK
 * when the backing alloc failed, so the guest
 * wrote through null. Publish only complete
 * structs; failure takes the existing error
 * return (*res/hostent 0, E_OUTOFMEMORY for Map).
 * ai_canonname may legitimately be null. Normal
 * path exact prior. */
static inline int ac4_metal_all_ok(
        uint32_t a,uint32_t b,uint32_t cc,uint32_t d){
    return a&&b&&cc&&d; }
/* Phase159: D3DCompile blob alloc-failure publish.
 * blob_new published obj with buf=0,size>0 when the
 * buffer alloc failed, and D3DCompile returned S_OK
 * even when obj alloc failed (*out=0), so the guest
 * dereferenced null. Publish only a complete blob. */
static inline int ac4_metal_blob_ok(
        uint32_t size,uint32_t buf,uint32_t obj){
    return obj&&(!size||buf); }
/* Phase160: display/monitor struct truncated at guest
 * end. EnumDisplayDevicesA/GetMonitorInfoA capped the
 * memset at min(cb,424/104) and skipped it when that
 * span did not fit, but still wrote fields/strings
 * past the remaining guest bytes and returned success.
 * The capped span must fit before any field write;
 * normal structs exact prior. */
static inline int ac4_metal_capped_struct_ok(
        uint32_t ptr,uint64_t mem_size,
        uint32_t declared,uint32_t cap){
    uint32_t span=declared<cap?declared:cap;
    return ptr&&(uint64_t)ptr+span<=mem_size; }
/* Phase161: COM object publish gate. CoCreateInstance
 * and the audio/DirectInput/D3D9 out-interface paths
 * returned S_OK even when the guest out pointer did
 * not fit guest memory (nothing written, guest then
 * dereferences garbage) or the object alloc failed
 * (*out=0 published as success, phase155/159 class).
 * Publish only when the out span fits and the object
 * exists; callers take E_POINTER / E_OUTOFMEMORY.
 * Normal path exact prior. */
static inline int ac4_metal_com_publish_ok(
        int out_fits,uint32_t obj){
    return out_fits&&obj; }
/* Phase162: graphics creation publish gate. Required
 * outs (CreateDXGIFactory1 ppFactory, D3DCompile
 * ppCode, blob QueryInterface) reuse the phase161
 * gate; D3D11CreateDevice ppDevice/pFeatureLevel/
 * ppContext and D3DCompile ppErrorMsgs are optional
 * (NULL is a legal feature-level-only query), so an
 * optional out is ok when NULL or fitting, and a
 * requested object must exist. Normal exact prior. */
static inline int ac4_metal_optional_out_ok(
        uint32_t out,int out_fits){
    return !out||out_fits; }
static inline int ac4_metal_optional_publish_ok(
        uint32_t out,int out_fits,uint32_t obj){
    return ac4_metal_optional_out_ok(out,out_fits)&&
        (!out||obj); }
/* Phase163: fixed-string/info out success gate.
 * SHGetSpecialFolderPathW and gethostname returned
 * success even when the out buffer ended before the
 * fixed string + NUL fit guest memory (bounded put
 * wrote a partial string, guest then used it as the
 * save path / host name); GetUserObjectInformationW
 * returned TRUE with needed=0 even for a truncated
 * pvInfo span or needed pointer. A wide fixed string
 * needs (chars+1)*2 guest bytes; an info query needs
 * its pvInfo span (NULL only with zero length) and
 * its optional needed pointer to fit. Normal exact. */
static inline uint64_t ac4_metal_wstr_out_bytes(
        uint32_t chars){
    return ((uint64_t)chars+1)*2; }
static inline int ac4_metal_info_out_ok(
        uint32_t pv,uint32_t pv_len,int pv_fits,
        uint32_t needed,int needed_fits){
    return ((!pv&&!pv_len)||(pv&&pv_fits))&&
        ac4_metal_optional_out_ok(needed,needed_fits); }
/* Phase164: required-out success gate, missed paths.
 * GFSDK Shadow/Godrays/GSA, Uplay overlapped/list/
 * save-open and getaddrinfo returned success even
 * when a required out pointer ended before its
 * 4-byte span fit guest memory (nothing written,
 * guest dereferences garbage), and Shadow_AddBuffer
 * also succeeded when its id alloc failed (*out=0).
 * Success now needs every required out to fit (and
 * a published object to exist, phase161 gate); the
 * callers' existing failure values apply. Normal
 * path exact prior. */
static inline int ac4_metal_required_outs_ok(
        int a_fits,int b_fits){
    return a_fits&&b_fits; }
/* Phase165: required-out success gate, Steam/audio.
 * Steam dispatch returned true (1) and audio scalar
 * getters returned S_OK even when the required out
 * (or a second out: achievement unlock time, image
 * height, CSER port, APICall failed flag) ended
 * before its span fit guest memory, so nothing was
 * written and the guest read garbage as success.
 * A second out only gates when the method has one;
 * normal path exact prior. */
static inline int ac4_metal_second_out_ok(
        int has_second,int second_fits){
    return !has_second||second_fits; }
/* Phase166: required-out success gate, kernel32.
 * GetDiskFreeSpaceA/W (four [out] DWORDs, not
 * optional unlike the Ex form), GetProcessAffinityMask
 * (two [out] masks) returned TRUE, and FormatMessageA
 * ALLOCATE_BUFFER returned the length, even when a
 * required out was null or ended before its 4-byte
 * span fit guest memory, so nothing was written and
 * the guest read garbage as success; FormatMessageA
 * also returned the length when its alloc failed and
 * lost the alloc when the out did not fit. Success
 * needs every required out to fit (unused slots pass
 * 1) and, for FormatMessageA, the alloc to exist;
 * normal path exact prior. */
static inline int ac4_metal_required_outs4_ok(
        int a_fits,int b_fits,int c_fits,int d_fits){
    return a_fits&&b_fits&&c_fits&&d_fits; }
/* Phase167: kernel32 string/required-out success
 * gate, missed paths. IsWow64Process returned TRUE
 * with a null/truncated BOOL out, and the string
 * getters (GetCurrentDirectory, GetModuleFileName,
 * GetFullPathName, GetTempPath, GetLogicalDrive-
 * Strings) returned the length even when the out
 * buffer ended before the copied string + NUL fit
 * guest memory, so the bounded put wrote a partial
 * string the guest then used as a path. A copied
 * string of N chars (incl. NUL where written) needs
 * N guest bytes, 2N wide; success needs that span
 * (and any non-NULL optional out) to fit. Normal
 * path exact prior. */
static inline uint64_t ac4_metal_str_out_bytes(
        uint32_t chars,int wide){
    return (uint64_t)chars*(wide?2u:1u); }
/* Phase168: remaining kernel32 string-out paths
 * (GetEnvironmentVariable, GetLocaleInfo,
 * ExpandEnvironmentStrings, FormatMessage non-alloc)
 * returned the success length even when the declared
 * buffer was truncated at guest end, so the bounded
 * put left a partial string the guest used as whole.
 * Success needs declared cap >= need chars AND the
 * copied span (need chars, 2*need wide) in guest. */
static inline int ac4_metal_str_out_ok(
        uint32_t cap,uint32_t need,int wide,int guest_fits){
    (void)wide; return cap>=need&&guest_fits; }
/* Phase169: GetPrivateProfileStringW single-value
 * paths returned strlen(default) even when cap
 * truncated the copy or the buffer was truncated at
 * guest end (bounded put left a partial ini value
 * reported whole); only the found-value path used
 * the Win32 cap-1 truncation return. Copied chars
 * are min(len,cap-1) with cap, len without (exact
 * prior no-buffer return), and a real buffer must
 * fit copied chars + NUL in guest. */
static inline uint32_t ac4_metal_profile_str_chars(
        uint32_t cap,uint32_t len){
    return !cap?len:(len<cap?len:cap-1); }
static inline int ac4_metal_profile_str_ok(
        uint32_t buf,uint32_t cap,int guest_fits){
    return !buf||!cap||guest_fits; }
/* Phase170: getnameinfo string-out guest bound.
 * put_str truncates to cap and guest end, but the
 * shim returned success, so a too-small or guest-
 * truncated host/serv buffer held a partial numeric
 * string reported whole. No buffer requested
 * (cap 0) is exact prior; otherwise the whole
 * string plus NUL must fit cap and guest. */
static inline int ac4_metal_nameinfo_str_ok(
        uint32_t buf,uint32_t cap,uint32_t len,
        uint64_t mem_size){
    if(!cap) return 1;
    if(!buf) return 0;
    return (uint64_t)len+1<=cap &&
           (uint64_t)buf+len+1<=mem_size; }
/* Phase171: FindFirst/NextFile required-out gate.
 * fill_find_data writes nothing unless the whole
 * 318-byte WIN32_FIND_DATAA fits guest, but the
 * callers still returned a handle / TRUE and
 * consumed the entry, so the guest read garbage
 * as a found file. Success needs the full struct
 * to fit; normal path exact prior. */
static inline int ac4_metal_find_data_ok(
        uint32_t buf,uint64_t mem_size){
    return buf && (uint64_t)buf+318<=mem_size; }
/* Phase172: LCMapStringW/GetStringTypeW wide-span
 * guest bound. LCMapStringW checked the source span
 * and declared dst cap but never that dst itself fit
 * guest, then mem_w16 wrote past the guest allocation
 * for a dst truncated at guest end and returned the
 * length as success. GetStringTypeW scanned a
 * NUL-terminated source with unbounded mem_r16 and
 * wrote the type array the same way, returning TRUE
 * for truncated src/out. A wide span of N chars
 * needs 2N guest bytes; success needs it to fit.
 * Normal path exact prior. */
static inline int ac4_metal_wide_span_ok(
        uint32_t buf,uint32_t chars,uint64_t mem_size){
    return buf && (uint64_t)buf+2ull*chars<=mem_size; }
/* Phase173: HeapQueryInformation required-out guest
 * bound. It returned TRUE for every class/buffer,
 * writing the compatibility ULONG only when the
 * buffer happened to fit and ignoring ReturnLength,
 * so a truncated/NULL/short buffer or bad class was
 * reported as success with garbage left in place.
 * Class 0 success needs the 4-byte buffer (declared
 * length >= 4) and the optional ReturnLength, when
 * present, to fit guest; a NULL/short buffer with a
 * fitting ReturnLength is the insufficient-buffer
 * case (required size 4), not success. Normal path
 * exact prior. */
static inline int ac4_metal_heap_query_ok(
        uint32_t cls,uint32_t buf,uint32_t len,
        uint32_t ret,uint64_t mem_size){
    return cls==0 && buf && len>=4 &&
           (uint64_t)buf+4<=mem_size &&
           (!ret || (uint64_t)ret+4<=mem_size); }
static inline int ac4_metal_heap_query_insufficient(
        uint32_t cls,uint32_t buf,uint32_t len,
        uint32_t ret,uint64_t mem_size){
    return cls==0 && ret &&
           (uint64_t)ret+4<=mem_size && (!buf || len<4); }
/* Phase174: HeapSetInformation guest bound, the set
 * twin of phase173. It returned TRUE for every
 * class/buffer/length without reading the buffer,
 * so a truncated/NULL/short compatibility buffer, a
 * bad compatibility value, or a bad class was
 * reported as success. Class 0 (compatibility/LFH)
 * needs the 4-byte buffer to fit guest with declared
 * length >= 4 and value 0..2; class 1 (termination
 * on corruption) takes no buffer. Normal documented
 * calls exact prior (accepted, arena unchanged). */
static inline int ac4_metal_heap_set_ok(
        uint32_t cls,uint32_t buf,uint32_t len,
        uint32_t value,uint64_t mem_size){
    if(cls==1) return !buf && !len;
    return cls==0 && buf && len>=4 && value<=2 &&
           (uint64_t)buf+4<=mem_size; }
/* Phase175: affinity-mask set twin of phase166 Get.
 * GetProcessAffinityMask reports system mask 0x3f
 * (6 processors), but SetProcessAffinityMask
 * returned TRUE and SetThreadAffinityMask returned
 * previous mask 0x3f for every mask, including 0
 * (no processor) and bits outside the system mask,
 * which Windows rejects with ERROR_INVALID_PARAMETER
 * (thread form returns 0). A mask must name at
 * least one system processor and no others.
 * Normal in-system masks exact prior. */
static inline int ac4_metal_affinity_mask_ok(
        uint32_t mask,uint32_t system_mask){
    return mask && !(mask & ~system_mask); }
/* Phase176: SetThreadPriority returned TRUE for every
 * priority value and applied it to the host thread,
 * but Windows accepts only THREAD_PRIORITY_IDLE(-15),
 * LOWEST(-2), BELOW_NORMAL(-1), NORMAL(0),
 * ABOVE_NORMAL(1), HIGHEST(2) and TIME_CRITICAL(15);
 * any other value fails ERROR_INVALID_PARAMETER and
 * leaves the priority unchanged. Valid values exact
 * prior (stats, host apply, TRUE). */
static inline int ac4_metal_thread_priority_ok(
        int32_t prio){
    return prio==-15 || (prio>=-2 && prio<=2) ||
           prio==15; }
/* Phase177: SetPriorityClass returned TRUE for every
 * class value, but Windows accepts only one priority
 * class: IDLE(0x40), BELOW_NORMAL(0x4000),
 * NORMAL(0x20), ABOVE_NORMAL(0x8000), HIGH(0x80) or
 * REALTIME(0x100), optionally with a single
 * PROCESS_MODE_BACKGROUND_BEGIN(0x100000) or
 * _END(0x200000); anything else (0, combined
 * classes, unknown bits) fails
 * ERROR_INVALID_PARAMETER and leaves the class
 * unchanged. Valid values exact prior (TRUE). */
static inline int ac4_metal_priority_class_ok(
        uint32_t cls){
    uint32_t bg=cls&0x300000u, base=cls&~0x300000u;
    if(bg==0x300000u) return 0;
    if(!base) return bg!=0;
    return base==0x40u || base==0x4000u ||
           base==0x20u || base==0x8000u ||
           base==0x80u || base==0x100u; }
/* Phase178: SetStdHandle returned TRUE for every
 * selector, but Windows accepts only
 * STD_INPUT_HANDLE(-10), STD_OUTPUT_HANDLE(-11) or
 * STD_ERROR_HANDLE(-12); any other selector fails
 * ERROR_INVALID_PARAMETER and changes nothing.
 * Valid selectors exact prior (TRUE). */
static inline int ac4_metal_std_handle_ok(
        int32_t which){
    return which==-10 || which==-11 || which==-12; }
/* Phase179: SetFileAttributesA returned TRUE for
 * every path, including nonexistent files (and
 * unreadable guest strings), but Windows fails
 * ERROR_FILE_NOT_FOUND / ERROR_PATH_NOT_FOUND when
 * the file does not exist, exactly as
 * GetFileAttributesA already reports here via
 * file_attrs_common (INVALID_FILE_ATTRIBUTES).
 * Existing file/dir exact prior (TRUE). */
static inline int ac4_metal_file_attrs_ok(
        uint32_t attrs){
    return attrs!=0xffffffffu; }
/* Phase180: GetFileTime/SetFileTime FILETIME
 * pointers are optional (NULL is legal), but a
 * non-NULL pointer truncated at guest end was
 * silently skipped/ignored while TRUE was
 * returned, leaving the guest to read garbage
 * times or believe a time was applied. Success
 * now needs every non-NULL pointer's 8-byte span
 * to fit guest memory (fit_mask bit i = pointer
 * i fits); NULL/valid pointers exact prior. */
static inline int ac4_metal_filetime_ptrs_ok(
        uint32_t p1,uint32_t p2,uint32_t p3,
        uint32_t fit_mask){
    return (!p1||(fit_mask&1u)) &&
           (!p2||(fit_mask&2u)) &&
           (!p3||(fit_mask&4u)); }
/* Phase181: SetEnvironmentVariableA returned TRUE
 * for every name, including an unreadable guest
 * string, an empty name, and a name containing
 * '=' (documented as not allowed in the name), so
 * the guest believed a variable was set/deleted
 * when Windows fails ERROR_INVALID_PARAMETER.
 * Success now needs a readable non-empty name with
 * no '='; a NULL value (delete) stays legal and
 * valid names exact prior. */
static inline int ac4_metal_env_name_ok(
        int readable,uint32_t len,int has_equals){
    return readable && len>0 && !has_equals; }
/* Phase182: SetThreadPriorityBoost returned TRUE
 * for every handle, including NULL, file/event
 * handles and garbage, but Windows requires a
 * thread handle (the GetCurrentThread pseudo
 * handle counts) and fails ERROR_INVALID_HANDLE
 * otherwise, so the guest believed boost was set
 * on a thread that does not exist. Valid thread /
 * pseudo handles exact prior. */
static inline int ac4_metal_thread_boost_ok(
        int is_pseudo_current,int is_thread_handle){
    return is_pseudo_current || is_thread_handle; }
/* Phase183: IsWow64Process returned TRUE for every
 * process handle, including NULL, file/thread
 * handles and garbage, but the only process handle
 * this runtime issues is the GetCurrentProcess
 * pseudo handle; Windows fails ERROR_INVALID_HANDLE
 * for a non-process handle, so the guest believed
 * it had queried a process that does not exist.
 * Pseudo handle + fitting out exact prior. */
static inline int ac4_metal_wow64_process_ok(
        int is_pseudo_current,int out_fits){
    return is_pseudo_current && out_fits; }
/* Phase184: SetThreadAffinityMask/SetThreadPriority
 * reported success for every handle, including NULL,
 * file/event handles and garbage (phase182 fixed the
 * boost twin only), but Windows requires a thread
 * handle (the GetCurrentThread pseudo handle counts)
 * and fails ERROR_INVALID_HANDLE otherwise, so the
 * guest believed affinity/priority was set on a
 * thread that does not exist. Valid thread / pseudo
 * handles exact prior. */
static inline int ac4_metal_thread_setter_ok(
        int is_pseudo_current,int is_thread_handle){
    return is_pseudo_current || is_thread_handle; }
/* Phase185: Get/SetProcessAffinityMask and
 * SetPriorityClass ignored their handle entirely,
 * reporting success for NULL, thread/file handles
 * and garbage, but Windows requires a process
 * handle and fails ERROR_INVALID_HANDLE otherwise.
 * The only process handle this runtime issues is
 * the GetCurrentProcess pseudo handle (phase183),
 * so that alone succeeds; pseudo exact prior. */
static inline int ac4_metal_process_handle_ok(
        int is_pseudo_current){
    return is_pseudo_current; }
/* Phase186: GetDriveTypeA/W returned DRIVE_FIXED (3)
 * for every root, including a non-NULL root string
 * that does not fit guest memory, but Windows
 * returns DRIVE_UNKNOWN (0) when it cannot determine
 * the drive type. NULL means the root of the current
 * directory (legal, fixed here) and any readable
 * root keeps the exact prior DRIVE_FIXED; only an
 * unreadable non-NULL root changes, to UNKNOWN. */
static inline int ac4_metal_drive_type(
        int root_is_null,int root_readable){
    return (root_is_null||root_readable)?3:0; }
/* Phase187: FlushConsoleInputBuffer returned TRUE
 * for every handle, including NULL, file/event
 * handles and garbage, but Windows requires a
 * console input handle and fails
 * ERROR_INVALID_HANDLE otherwise. The only console
 * input handle this runtime issues is the std-in
 * handle (GetConsoleMode/ReadConsoleInputA already
 * fail invalid-handle here); std-in keeps the exact
 * prior TRUE (no input queued), anything else
 * changes to failure. */
static inline int ac4_metal_console_flush_ok(
        int is_std_in){
    return is_std_in; }
/* Phase188: WriteConsoleW returned TRUE for every
 * handle and reported the full length even when the
 * buffer was truncated at guest end (the bounded loop
 * wrote only a prefix), so the guest believed text
 * was written to a console that does not exist. The
 * only console output handles here are std-out and
 * std-err; success now also needs the whole buffer
 * to fit guest memory and the reserved argument to
 * be NULL as documented. Normal writes exact prior. */
static inline int ac4_metal_write_console_ok(
        int is_std_out_or_err,int buffer_fits,
        int reserved_is_null){
    return is_std_out_or_err&&buffer_fits
        &&reserved_is_null; }
/* Phase189: GlobalMemoryStatus filled the 32-byte
 * MEMORYSTATUS for a valid buffer but still returned
 * FALSE (0) for every call, so the guest believed the
 * query failed and discarded the values just written,
 * unlike GlobalMemoryStatusEx here which returns TRUE
 * on success. Success now needs the whole struct to
 * fit guest memory with dwLength>=32 as documented;
 * bad buffers fail FALSE/ERROR_INVALID_PARAMETER and
 * valid calls return TRUE with exact prior contents. */
static inline int ac4_metal_memory_status_ok(
        int buffer_fits,unsigned dw_length){
    return buffer_fits&&dw_length>=32u; }
/* Phase190: EnumSystemLocalesA returned TRUE even
 * when its locale-string alloc failed (no callback
 * ran, guest believed locales were enumerated) and
 * for dwFlags 0 / unknown bits. Documented flags are
 * LCID_INSTALLED(1)|LCID_SUPPORTED(2)|
 * LCID_ALTERNATE_SORTS(4). Success now needs a
 * callback, valid flags and the alloc; normal
 * documented calls exact prior. */
static inline int ac4_metal_enum_locales_ok(
        int has_callback,unsigned flags,int alloc_ok){
    return has_callback&&flags&&!(flags&~7u)&&alloc_ok; }
/* Phase191: FreeEnvironmentStringsW returned TRUE
 * for every pointer and never freed the block that
 * GetEnvironmentStringsW allocated, so NULL/garbage
 * was reported freed and real blocks leaked. Success
 * now needs a valid heap block, which is actually
 * freed; invalid pointers fail FALSE/
 * ERROR_INVALID_PARAMETER like HeapFree here, and
 * freeing a real block returns exact prior TRUE. */
static inline int ac4_metal_free_env_strings_ok(
        int block_valid){
    return block_valid; }
/* Phase192: DeregisterEventSource and ReportEventA
 * returned TRUE for every handle, including NULL and
 * garbage, but the only event-source handle this
 * runtime issues is 0x70002 from RegisterEventSourceA.
 * Success now needs that handle; anything else fails
 * FALSE/ERROR_INVALID_HANDLE, and the issued handle
 * keeps exact prior TRUE. */
static inline int ac4_metal_event_source_ok(
        unsigned handle){
    return handle==0x70002u; }
/* Phase193: IsProcessorFeaturePresent returned TRUE
 * for every feature except 0/1/21, including AVX/
 * AVX2/AVX512, 3DNow, ARM/PPC/Alpha features and
 * unknown ids, while CPUID here advertises plain
 * SSE2/SSE3/SSSE3/SSE4.1/SSE4.2 with no VEX (lifter
 * has no AVX). TRUE now only for the implemented
 * x86 set: CMPXCHG8B(2) MMX(3) SSE(6) RDTSC(8)
 * PAE(9) SSE2(10) SSE-DAZ(11) NX(12) SSE3(13)
 * CMPXCHG16B(14) SSSE3(36) SSE4.1(37) SSE4.2(38),
 * exact prior for those. */
static inline int ac4_metal_processor_feature_ok(
        unsigned f){
    return f==2||f==3||f==6||f==8||f==9||f==10||
           f==11||f==12||f==13||f==14||
           f==36||f==37||f==38; }
/* Phase194: SysReAllocStringLen returned TRUE doing
 * nothing, so *pbstr kept the old (possibly NULL or
 * shorter) BSTR while the guest believed it now held
 * cch chars and could write past it. It now really
 * allocates 4+(cch+1)*2, copies psz (NULL = zeroes),
 * publishes the new BSTR and frees the old block;
 * success needs the out pointer to fit guest, the
 * source span to fit when present and read, and the
 * size to fit guest in 64-bit (phase140 model), else
 * FALSE with *pbstr unchanged. */
/* Phase195: SysFreeString was a no-op, so every
 * BSTR from SysAllocString/Len/ReAlloc leaked its
 * heap block forever (phase191 class). It now frees
 * bstr-4 (the length prefix block start our allocs
 * publish); NULL is a legal no-op, bstr<4 cannot
 * name a prefix, and ac4_heap_free validates the
 * heap magic so garbage/double-free stay no-ops. */
static inline int ac4_metal_free_bstr_ok(unsigned bstr){
    return bstr>=4; }
/* Phase196: MonitorFromWindow returned the monitor
 * for every hwnd, including NULL/garbage, even with
 * MONITOR_DEFAULTTONULL (0), which documentedly
 * returns NULL when no monitor intersects the
 * window. A real window, or a default-to-primary/
 * nearest flag, keeps the exact prior monitor. */
static inline int ac4_metal_monitor_from_window_ok(
        int is_window,unsigned flags){
    /* phase213: only DEFAULTTONULL(0)/PRIMARY(1)/
     * NEAREST(2) exist; any other flag also returned
     * the monitor, as if a default had been asked. */
    return flags<=2&&(is_window||flags!=0); }
/* Phase197: GetMonitorInfoA ignored its hMonitor
 * entirely, returning TRUE for NULL/garbage, but
 * the only monitor handle this runtime issues is
 * 0x50001 (MonitorFromWindow, DXGI output desc);
 * Windows fails ERROR_INVALID_MONITOR_HANDLE for
 * any other handle. The issued handle is exact
 * prior. */
static inline int ac4_metal_monitor_info_ok(
        unsigned hmonitor){
    return hmonitor==0x50001u; }
/* Phase198: UnregisterDeviceNotification returned
 * TRUE for every handle >=0x40001, including
 * 0x40001-0x40004 (never issued: first issued is
 * 0x40005, stepping by 4), future/garbage handles,
 * and repeats. Issued handles are now tracked and
 * removed on unregister; anything else fails
 * ERROR_INVALID_HANDLE. First unregister of an
 * issued handle is exact prior. */
static inline int ac4_metal_device_notify_handle_ok(
        unsigned handle,unsigned next){
    return handle>=0x40005u&&handle<next&&
           ((handle-0x40005u)&3u)==0; }
/* Phase214: RegisterDeviceNotificationA/W issued a
 * handle for a NULL recipient, a NULL/guest-
 * truncated filter, and any Flags value, so the
 * guest believed device notifications were armed
 * on no window with no filter. Only
 * DEVICE_NOTIFY_WINDOW_HANDLE(0)/SERVICE_HANDLE(1)/
 * ALL_INTERFACE_CLASSES(4) exist, the recipient
 * here must be a real window (service handles
 * already failed), and the filter block must fit
 * guest at its declared size. Valid calls exact
 * prior. */
static inline int ac4_metal_device_notify_register_ok(
        int recipient_is_window,int filter_fits,
        unsigned flags){
    return recipient_is_window&&filter_fits&&
           (flags&~5u)==0; }
/* Phase199: SHCreateDirectoryExW returned
 * ERROR_SUCCESS for every path, including NULL,
 * empty and guest-unreadable/unterminated paths, so
 * the guest believed a directory was created at a
 * path that does not exist. Success now needs a
 * readable non-empty NUL-terminated wide path
 * (a path longer than the local read cap still
 * counts, exact prior); anything else fails
 * ERROR_BAD_PATHNAME. Valid paths are exact prior. */
static inline int ac4_metal_create_dir_path_ok(
        int len,int terminated){
    return len>0&&terminated; }
/* Phase200: ShellExecuteA returned 33 (success,
 * >32) for every lpFile, including NULL, empty and
 * guest-unreadable/unterminated names; for an
 * unreadable name gstr wrote nothing, so the log
 * also printed an uninitialised stack buffer.
 * Success now needs a readable non-empty
 * NUL-terminated file name (a name longer than
 * the local read cap still counts, exact prior);
 * anything else fails SE_ERR_FNF (2). Valid names
 * are exact prior. */
static inline int ac4_metal_shell_execute_file_ok(
        int len,int terminated){
    return len>0&&terminated; }
/* Phase201: CoInitialize/CoInitializeEx returned
 * S_OK for every argument, including a non-NULL
 * pvReserved (documented must be NULL) and unknown
 * dwCoInit bits, so the guest believed COM was
 * initialised with a threading model that does not
 * exist. Success now needs pvReserved NULL and, for
 * Ex, only COINIT_APARTMENTTHREADED(2)/
 * DISABLE_OLE1DDE(4)/SPEED_OVER_MEMORY(8) bits
 * (MULTITHREADED is 0); anything else fails
 * E_INVALIDARG. Valid calls are exact prior. */
static inline int ac4_metal_co_init_ok(
        int reserved_null,unsigned flags){
    return reserved_null&&!(flags&~0xeu); }
/* Phase202: CoSetProxyBlanket returned S_OK for
 * every argument, including a NULL pProxy and
 * auth/impersonation levels that do not exist, so
 * the guest believed a security blanket was set on
 * no proxy. Success now needs a proxy, a documented
 * RPC_C_AUTHN_* service (or DEFAULT), a documented
 * RPC_C_AUTHZ_* service (or DEFAULT), authn level
 * 0..6 and impersonation level 0..4; anything else
 * fails E_INVALIDARG. Valid calls are exact prior. */
static inline int ac4_metal_proxy_blanket_ok(
        int proxy_present,unsigned authn,unsigned authz,
        unsigned authn_level,unsigned imp_level){
    int authn_ok=authn==0xffffffffu||authn==0||authn==1||
        authn==2||authn==4||authn==9||authn==10||
        authn==14||authn==16||authn==17||authn==18||
        authn==20||authn==21||authn==30||authn==31||
        authn==100;
    int authz_ok=authz==0xffffffffu||authz<=2;
    return proxy_present&&authn_ok&&authz_ok&&
           authn_level<=6&&imp_level<=4; }
/* Phase203: wglCreateContext returned the context
 * handle for every HDC including NULL/garbage, and
 * wglMakeCurrent/wglDeleteContext returned TRUE for
 * every context, so the guest believed a GL context
 * existed on no DC. The only DCs this runtime issues
 * are the GetDC/CreateDC table entries and the only
 * context is the issued one. op: 0=create (needs a
 * known DC), 1=make-current (NULL context deselects
 * and is legal; the issued context needs a known
 * DC), 2=delete (issued context only). Valid calls
 * are exact prior. */
static inline int ac4_metal_wgl_ok(
        int op,int dc_known,unsigned ctx,unsigned issued){
    if(op==0) return dc_known;
    if(op==1) return !ctx||(ctx==issued&&dc_known);
    if(op==2) return ctx==issued;
    return 0; }
/* Phase215: glGetString returned the string for every
 * name, including enums that do not exist, so the
 * guest believed a bogus query had a real answer.
 * Only GL_VENDOR(0x1f00)/RENDERER(0x1f01)/VERSION
 * (0x1f02)/EXTENSIONS(0x1f03)/SHADING_LANGUAGE_
 * VERSION(0x8b8c) exist; anything else fails NULL.
 * Valid names are exact prior. */
static inline int ac4_metal_gl_string_name_ok(
        unsigned name){
    return name==0x1f00u||name==0x1f01u||
           name==0x1f02u||name==0x1f03u||
           name==0x8b8cu; }
/* Phase216: InternetSetCookieExA returned success
 * for any non-NULL url/name, including empty and
 * guest-unreadable/unterminated strings, and for a
 * present unreadable data string, so the guest
 * believed a cookie was stored that does not exist.
 * Url and name must read non-empty; present data
 * must read (empty data and NULL data stay exact
 * prior). Valid calls exact prior. */
static inline int ac4_metal_cookie_ok(
        int url_ok,int name_ok,int data_ok){
    return url_ok&&name_ok&&data_ok; }
/* Phase217: GetAsyncKeyState masked its argument
 * with &0xff, so a virtual-key code past 255 (or a
 * negative one) wrapped onto a real key -- 0x11b
 * read as ESC -- and reported it pressed, so the
 * guest believed a key that does not exist was
 * down. VK codes are 0..255; valid codes exact
 * prior, anything else reads not pressed. */
static inline int ac4_metal_async_vk_ok(unsigned vk){
    return vk<=0xffu; }
/* Phase218: ShowWindow accepted every nCmdShow,
 * so a command past SW_FORCEMINIMIZE(11) still
 * showed the window, and the guest believed a
 * show command that does not exist had run.
 * SW_HIDE(0)..SW_FORCEMINIMIZE(11) only; valid
 * commands exact prior, anything else changes
 * no state. */
static inline int ac4_metal_show_window_cmd_ok(
        unsigned cmd){
    return cmd<=11u; }
/* Phase221: EnumDisplayDevicesA ignored dwFlags,
 * so any flags value still returned DISPLAY1 and
 * the guest believed a query mode that does not
 * exist had run. Only 0 and
 * EDD_GET_DEVICE_INTERFACE_NAME(1) exist; valid
 * flags exact prior, anything else fails. */
static inline int ac4_metal_enum_display_flags_ok(
        unsigned flags){
    return flags<=1u; }
/* Phase222: RegSetValueExA stored any dwType, so a
 * type past REG_QWORD(11) still succeeded and a
 * later query returned that invented type, so the
 * guest believed a value of a type that does not
 * exist was in the registry. Only REG_NONE(0)..
 * REG_QWORD(11) exist; valid types exact prior,
 * anything else fails and stores nothing. */
static inline int ac4_metal_reg_value_type_ok(
        unsigned type){
    return type<=11u; }
/* Phase223: GetUserObjectInformationW ignored
 * nIndex, so any index still returned TRUE and
 * the guest believed information of a kind that
 * does not exist had been read. Only
 * UOI_FLAGS(1)..UOI_IO(6) exist; valid indexes
 * exact prior, anything else fails. */
static inline int ac4_metal_user_object_index_ok(
        unsigned index){
    return index>=1u&&index<=6u; }
/* Phase224: ReportEventA ignored wType, so any
 * event type still returned TRUE and the guest
 * believed an event of a kind that does not exist
 * had been logged. Only EVENTLOG_SUCCESS(0),
 * ERROR(1), WARNING(2), INFORMATION(4),
 * AUDIT_SUCCESS(8) and AUDIT_FAILURE(16) exist;
 * valid types exact prior, anything else fails. */
static inline int ac4_metal_report_event_type_ok(
        unsigned type){
    return type==0u||type==1u||type==2u||type==4u||
        type==8u||type==16u; }
/* Phase225: SHGetSpecialFolderPathW ignored csidl,
 * so any folder id still returned TRUE with the
 * save path and the guest believed a special folder
 * that does not exist had been resolved. Classic
 * CSIDL ids end at COMPUTERSNEARME(0x3d); the only
 * flag bits are PER_USER_INIT(0x0800), NO_ALIAS
 * (0x1000), DONT_VERIFY(0x4000) and CREATE(0x8000).
 * Valid ids/flags exact prior, anything else fails. */
static inline int ac4_metal_special_folder_csidl_ok(
        unsigned csidl){
    return !(csidl&~0xd8ffu)&&(csidl&0xffu)<=0x3du; }
/* Phase226: PeekMessageA only tested wRemoveMsg&1,
 * so any flag word with bit0 set still removed and
 * returned a message, and the guest believed flags
 * that do not exist had been honoured. Only
 * PM_NOREMOVE(0), PM_REMOVE(1) and PM_NOYIELD(2)
 * exist in the low bits, plus PM_QS_INPUT/PAINT/
 * POSTMESSAGE/SENDMESSAGE ((QS_INPUT 0x0407 |
 * QS_PAINT 0x0020 | QS_POSTMESSAGE 0x0008 |
 * QS_SENDMESSAGE 0x0040) << 16 = 0x046f0000).
 * Valid flags exact prior, anything else fails. */
static inline int ac4_metal_peek_remove_msg_ok(
        unsigned flags){
    return !(flags&~0x046f0003u); }
/* Phase227: SystemParametersInfoA never read
 * fWinIni, so any flag word still returned TRUE
 * and the guest believed profile-update/broadcast
 * flags that do not exist had been honoured. Only
 * SPIF_UPDATEINIFILE(0x0001) and SPIF_SENDCHANGE
 * (0x0002, alias SPIF_SENDWININICHANGE) exist.
 * Valid flags exact prior, anything else fails. */
static inline int ac4_metal_spi_winini_ok(
        unsigned flags){
    return !(flags&~0x3u); }
/* Phase228: LoadImageA never read arg(c,5) fuLoad,
 * so any flag word still returned a handle and the
 * guest believed load flags that do not exist had
 * been honoured. Documented fuLoad values are only
 * LR_MONOCHROME(0x0001), LR_LOADFROMFILE(0x0010),
 * LR_LOADTRANSPARENT(0x0020), LR_DEFAULTSIZE(0x0040),
 * LR_VGACOLOR(0x0080), LR_LOADMAP3DCOLORS(0x1000),
 * LR_CREATEDIBSECTION(0x2000) and LR_SHARED(0x8000)
 * (LR_DEFAULTCOLOR is 0); LR_COLOR/COPY* are
 * CopyImage flags, not LoadImage. Mask 0xb0f1.
 * Valid flags exact prior, anything else fails. */
static inline int ac4_metal_load_image_flags_ok(
        unsigned flags){
    return !(flags&~0xb0f1u); }
/* Phase204: LoadIconA/LoadCursorA/LoadImageA returned
 * a handle for every resource name, including NULL
 * and guest-unreadable/unterminated strings, so the
 * guest believed an icon/cursor/image existed that
 * does not. A name is an integer resource id
 * (<=0xffff, nonzero) or a readable non-empty
 * NUL-terminated string. Valid names exact prior. */
static inline int ac4_metal_load_resource_name_ok(
        unsigned name,int str_readable){
    if(!name) return 0;
    if(name<=0xffffu) return 1;
    return str_readable; }
/* Phase205: RegisterEventSourceA returned the issued
 * handle for every server/source name, including a
 * NULL, empty or guest-unreadable/unterminated source
 * name, so the guest believed an event source existed
 * that does not. The server name may be NULL (local
 * computer) but must be readable when present; the
 * source name must be readable and non-empty. Valid
 * names exact prior. */
static inline int ac4_metal_event_source_name_ok(
        int server_present,int server_readable,
        int source_readable){
    return (!server_present||server_readable)&&
           source_readable; }
/* phase206: registry subkey/value names. NULL (and
 * empty, read as length 0) names the root/default
 * value and stays legal, but a present name that is
 * guest-unreadable or unterminated was read as empty,
 * so open/query/set silently hit the root/default
 * value and succeeded. Present names must read. */
static inline int ac4_metal_reg_name_ok(
        int name_present,int name_readable){
    return !name_present||name_readable; }
/* phase207: CreateDCA driver name. NULL/empty and
 * "DISPLAY" created the display DC exact prior, and
 * other readable names already failed, but a present
 * guest-unreadable or unterminated driver name was
 * read as empty and also created the DC, so the
 * guest believed a bogus driver existed. Present
 * names must read and be empty or DISPLAY. */
static inline int ac4_metal_create_dc_driver_ok(
        int driver_present,int driver_readable,
        int driver_empty_or_display){
    return !driver_present||
           (driver_readable&&driver_empty_or_display); }
/* phase208: MessageBoxA/W. Button type low nibble
 * 0..6 (MB_OK..MB_CANCELTRYCONTINUE) answered exact
 * prior, but 7..15 also returned IDOK as if the user
 * clicked, and a present guest-unreadable text or
 * caption printed an uninitialised stack buffer.
 * NULL text/caption stay legal exact prior; present
 * strings must read, type must exist. */
static inline int ac4_metal_msgbox_ok(
        unsigned type,int text_present,int text_readable,
        int cap_present,int cap_readable){
    return (type&0xfu)<=6u&&
           (!text_present||text_readable)&&
           (!cap_present||cap_readable); }
/* phase209: CreateWindowExA. A nonzero atom or a
 * readable non-empty class name created the window
 * exact prior, and a NULL title stays legal, but a
 * NULL/empty/guest-unreadable class name (read as
 * empty or "#0") and a present unreadable title also
 * created it, so the guest believed a window of a
 * class that does not exist was on screen. Class
 * must name something, present title must read. */
static inline int ac4_metal_create_window_ok(
        int class_ok,int title_present,int title_readable){
    return class_ok&&(!title_present||title_readable); }
/* phase210: RegisterClassExA/RegisterClassA. A
 * nonzero atom or readable non-empty class name
 * registered exact prior, but atom 0 registered the
 * bogus class "#0" and a guest-unreadable or
 * unterminated class-name prefix registered its
 * truncated prefix, so the guest believed a class
 * that does not exist was registered. The class
 * must name something readable. */
static inline int ac4_metal_register_class_ok(
        int class_is_atom,unsigned atom,
        int name_readable,int name_nonempty){
    return class_is_atom?atom!=0:
           name_readable&&name_nonempty; }
/* phase211: UnregisterClassA. RegisterClass returns
 * atoms 0xc001+i, but unregister formatted a passed
 * atom as "#49153" and matched it against class
 * names, so the atom it had just issued could never
 * unregister its class. An atom must match the
 * class atom it was issued for. */
static inline int ac4_metal_unregister_atom_match(
        unsigned class_atom,unsigned requested_atom){
    return requested_atom!=0&&class_atom==requested_atom; }
/* phase212: GetWindowLongW. The documented negative
 * indexes (-21 userdata, -20 exstyle, -16 style,
 * -12 id, -6 instance, -4 wndproc) and the stored
 * 0..15 slots read exact prior, but every other
 * index also returned 0 with no error set, so the
 * guest could not tell a real stored 0 from an
 * index that does not exist (SetWindowLongW already
 * failed those). Index must exist. */
static inline int ac4_metal_window_long_index_ok(int idx){
    return idx==-21||idx==-20||idx==-16||idx==-12||
           idx==-6||idx==-4||(idx>=0&&idx<16); }
static inline int ac4_metal_realloc_bstr_ok(
        int out_fits,int src_present,int src_fits,
        unsigned len,unsigned long long mem_size){
    return out_fits&&(!src_present||!len||src_fits)&&
           (unsigned long long)len*2ull+6ull<=mem_size; }
/* Phase154: kernel32 unchecked out/alloc writes.
 * FormatMessageA ALLOCATE_BUFFER wrote the result
 * pointer to guest buf with no guest check (host
 * OOB write for a truncated/huge buf);
 * GetLogicalDriveStringsA wrote the second nul at
 * buf+4 unchecked (put_str was bounded, +4 was
 * not); RaiseException/RtlUnwind used heap_alloc
 * results unchecked, so an alloc failure (returns
 * 0) wrote the record/context over low guest
 * memory and handed handlers rec/ctx=0. Sites now
 * require the guest span / non-null alloc, normal
 * path exact prior, bad buf skips only that write
 * and alloc failure aborts loudly like the existing
 * unhandled-exception path. */
/* Phase155: vtable alloc-failure writes. Steam/COM/
 * audio/DirectInput/D3D9/blob (bootshims) and D3D
 * (d3d11trace) filled a fresh vtable with mem_w32
 * without checking ac4_heap_alloc: on alloc failure
 * (returns 0, phase154 class) the fill wrote method
 * VAs over low guest memory and the object was still
 * handed out with a null vtable. Sites now return 0
 * before the fill; normal path exact prior. */
/* Phase149: guest string helpers (bootshims gstr/gwstr/
 * put_str/put_wstr, kernel32 guest_str/guest_wstr/
 * guest_put_str/guest_put_wstr) checked a+i / a+2*i+1
 * in uint32: a near 2^32 wrapped the bound check to a
 * small value, so reads/writes landed in low guest
 * memory (gwstr a=0xffffffff passed a+1>=mem_size as
 * 0). Checks are now 64-bit span form; normal strings
 * exact prior, wrap pointers read/write nothing. */
/* Phase140: SysAllocStringLen guest length bound.
 * bootshims allocated 4+(len+1)*2 and memcpy'd len*2
 * from an unchecked guest pointer, all uint32: len
 * near 2^31 wrapped the allocation small while the
 * copy ran gigabytes past guest memory. BSTR payload
 * + prefix + terminator must fit guest memory in
 * 64-bit; normal lengths exact prior, impossible
 * lengths take the existing NULL failure return. */
static inline int ac4_metal_bstr_len_ok(
        uint32_t len,uint64_t mem_size){
    return (uint64_t)len*2+6<=mem_size; }
/* Phase141: DirectInput struct write guest bound.
 * GetObjectInfo checked gok(out,32) then memset
 * min(sz,0x208) bytes; GetDeviceInfo checked
 * gok(out,40) then memset min(sz,0x244). A struct
 * ending exactly at guest end passed the small
 * check and the memset ran 488B / 540B past guest
 * memory (put_str was bounded, memset was not).
 * The capped write span must fit guest; normal
 * structs exact prior, truncated ones take the
 * existing DIERR_INVALIDPARAM return.
 * Phase142 same class in bootshims user32: SPI
 * GETNONCLIENTMETRICS checked gok(pv,4) then wrote
 * fields to pv+16 (20B span, ui>=40); EnumDisplay-
 * DevicesA checked gok(dev,4) then wrote dev+164
 * when cb>=168 (put_str/memset were bounded, that
 * mem_w32 was not); GetMonitorInfoA checked
 * gok(mi,4) then wrote fields to mi+36 (40B span,
 * cb>=40). Structs ending at guest end passed the
 * head check and wrote 16B / 164B / 36B past guest
 * memory. Sites now require the full field span;
 * normal structs exact prior, truncated ones take
 * the existing error 87 / skip that one field.
 * Phase143 same class in bootshims Bink: NextFrame
 * and Goto checked gok(h,20) then read/wrote the
 * end-flag at h+200 (204B span; real handle is a
 * 256B heap alloc, so normal exact). A handle
 * ending at guest end passed the head check and
 * touched 184B past guest memory. The h+200
 * accesses now require gok(h,204); head frame
 * advance/seek exact prior, truncated handles
 * skip only that flag.
 * Phase144 same class in bootshims ID3DBlob:
 * GetBufferPointer/GetBufferSize read this+4 /
 * this+8 with no guest check at all (real blob is
 * a 64B heap alloc, so normal exact). A this
 * ending at guest end read 4B / 8B past guest
 * memory. Fields now require gok(this,8) /
 * gok(this,12); truncated this returns the
 * existing zero.
 * Phase145 same class in bootshims DirectInput:
 * this+4 kind / +8 acquired / +12 data size /
 * +20 buffer size read and written with no guest
 * check (real iface is a 64B heap alloc, normal
 * exact). Fields now require gok(this,8/12/16/24);
 * truncated this reads existing zero / skips the
 * write, guarded poll path unchanged. */
static inline int ac4_metal_capped_span_ok(
        uint32_t addr,uint32_t sz,uint32_t cap,
        uint64_t mem_size){
    uint32_t n=sz<cap?sz:cap;
    return addr&&(uint64_t)addr+n<=mem_size; }
/* Phase148: Bink plane guest bound. DoFrame gated
 * decode on gok(ptr,1) per plane, then the decoder
 * memcpy'd w bytes at pitch stride for h rows into
 * c->mem+ptr: a plane near guest end (or huge pitch)
 * wrote past the guest allocation host-side. Fill-
 * black checked gok(p+row*pitch,w) in uint32, so the
 * row offset wrapped and memset hit low guest. Full
 * plane span pitch*(h-1)+w must fit guest in 64-bit;
 * normal planes exact prior, bad planes take the
 * existing fill-black / no-decode path. */
static inline int ac4_metal_plane_span_ok(
        uint32_t addr,int32_t pitch,uint32_t w,uint32_t h,
        uint64_t mem_size){
    if(!addr||!w||!h||pitch<(int32_t)w) return 0;
    uint64_t span=(uint64_t)(uint32_t)pitch*(h-1)+w;
    return (uint64_t)addr+span<=mem_size; }
/* Phase149: texture-init guest span. Both CreateTexture2D
 * paths computed span=pitch*(rows-1)+row in uint32: a huge
 * guest pitch wrapped span small, gok(sys,span) passed, and
 * rows were then memcpy'd at pitch stride from c->mem+sys
 * (pix45 mip0 store) / handed to the backend with the
 * wrapped byte count. Span is 64-bit now; 0 = invalid
 * (pitch<row or empty), caller gok()s the full span.
 * Normal pitches exact prior. */
static inline uint64_t ac4_metal_pitch_span(
        uint32_t pitch,uint32_t row,uint32_t rows){
    if(!row||!rows||pitch<row) return 0;
    return (uint64_t)pitch*(rows-1)+row; }
/* Phase132: UpdateSubresource bytesPerImage bound by the
 * guest bytes actually supplied. The pitch/bytes check
 * admits a tight last row (bytes = pitch*(h-1)+row), but
 * impl_update passed bytesPerImage=pitch*h to both the
 * private staging blit and replaceRegion: the driver was
 * told the image extends past the staging buffer (length
 * = guest bytes) / guest allocation. Full pitch*h guest
 * data exact prior. */
static inline uint64_t ac4_metal_update_image_bytes(
        uint32_t pitch,uint32_t height,uint64_t guest_bytes){
    uint64_t full=(uint64_t)pitch*height;
    return full<guest_bytes?full:guest_bytes; }
/* Phase133: texture-init bytesPerImage bound by the sub
 * bytes actually validated. Caller sets bytes to the
 * tight-last-row span pitch*(rows-1)+row, but the init
 * upload declared slice_pitch (raw guest SysMemSlicePitch,
 * normally pitch*rows) or pitch*mh: the driver was told
 * the image extends past the validated guest span.
 * Declared <= guest bytes (full data, tight ASTC subs,
 * downsampled buffer) exact prior. */
static inline uint64_t ac4_metal_init_image_bytes(
        uint64_t declared,uint64_t guest_bytes){
    return declared<guest_bytes?declared:guest_bytes; }
static inline uint32_t ac4_metal_bufinfo_count(
        uint32_t num_elements,uint32_t view_len_bytes,
        uint32_t stride){
    /* phase127: view NumElements can overstate the clamped
     * guest allocation (256MB clamp / view offset); count
     * loops must stop at real elements. Exact prior when
     * num fits view bytes or stride unknown. */
    if(stride){
        uint32_t real=view_len_bytes/stride;
        if(num_elements) return num_elements<real?num_elements:real;
        return real; }
    return num_elements; }
static inline int ac4_metal_hazard_overlap(
        const uint32_t *prev_writes,unsigned nprev,
        const uint32_t *cur,unsigned ncur){
    for(unsigned i=0;i<nprev;i++) if(prev_writes[i])
        for(unsigned j=0;j<ncur;j++)
            if(cur[j]&&cur[j]==prev_writes[i]) return 1;
    return 0; }
/* Round7 pure helpers (host-tested). Texture resident bytes:
 * exact mip-chain sum x array x samples (was w*h*bpp*4/3 for
 * every texture: single-mip +33%, array/MSAA undercounted,
 * ASTC placeholder at bpp=4 inflated ~12x vs 6x6 blocks, so
 * the 640MB budget gate fired on phantom bytes). */
/* Phase136: chain helpers shift w/h by m<mips; a raw
 * guest mip_levels (budget estimate at create, before
 * the maxmips clamp below it) can exceed 31, making
 * w>>m shift UB and the loop itself near-unbounded.
 * Clamp the count to 32 (every uint32 dim is 1 by then):
 * exact prior for mips<=32. Create also clamps its
 * estimate to the real MTL geometry (maxmips/12288
 * slices), so an out-of-range guest count no longer
 * inflates/wraps the budget estimate. */
static inline uint64_t ac4_metal_tex_chain_bytes(uint32_t w,uint32_t h,
        uint32_t mips,uint32_t array_len,uint32_t samples,uint32_t bpp){
    uint64_t total=0; if(!mips)mips=1; if(mips>32)mips=32;
    if(!array_len)array_len=1;
    if(!samples)samples=1;
    for(uint32_t m=0;m<mips;m++){ uint32_t mw=w>>m?w>>m:1;
        uint32_t mh=h>>m?h>>m:1; total+=(uint64_t)mw*mh*bpp; }
    return total*array_len*samples; }
static inline uint64_t ac4_metal_astc_tex_bytes(uint32_t w,uint32_t h,
        uint32_t mips,uint32_t array_len,uint32_t blk){
    uint64_t total=0; if(!mips)mips=1; if(mips>32)mips=32;
    if(!array_len)array_len=1;
    if(!blk)blk=6;
    for(uint32_t m=0;m<mips;m++){ uint32_t mw=w>>m?w>>m:1;
        uint32_t mh=h>>m?h>>m:1;
        total+=(uint64_t)((mw+blk-1)/blk)*((mh+blk-1)/blk)*16; }
    return total*array_len; }
/* Round7 ASTC budget: round2 gate only fired at want==0
 * (tex2); default Low tex1 want=1 never added the over-budget
 * drop, so sampled ASTC streamed past 640MB unchecked. Over
 * budget adds one drop (cap 2) at any preset; under budget
 * (menu) exact prior want. */
static inline uint32_t ac4_metal_budget_mip_want(uint32_t want,
        uint64_t resident,uint64_t add,uint64_t budget){
    if(budget&&resident+add>budget&&want<2) return want+1;
    return want; }
/* Phase118 pure helpers (host-tested).
 * WG geometry must mirror the guest create exactly (phase85
 * guest geometry guarded, cache side fixed): guest halved
 * dims w/ht, maxmips=floor(log2(max(w,ht)))+1 on the HALVED
 * dims, mips=min(guest_mip_levels or maxmips, maxmips), then
 * mips-=drop. Cache side previously used e.mips-drop with no
 * maxmips clamp, so entries whose chain exceeded the halved
 * maxmips never adopted (mips mismatch). wg_mips here =
 * min(e_mips, maxmips(halved)) - drop; e_mips=0 means full
 * chain (guest mip_levels=0), i.e. maxmips+drop before drop.
 * Drop rule unchanged: quality 0->2, 1->1, sampled >512. */
static inline uint32_t ac4_metal_maxmips(uint32_t w,uint32_t h){
    uint32_t m=w>h?w:h, n=1; if(!m)m=1;
    while(m>1){ m>>=1; n++; } return n; }
static inline void ac4_metal_wg_geometry(uint32_t ew,uint32_t eh,
        uint32_t e_mips,uint32_t quality,
        uint32_t *out_w,uint32_t *out_h,
        uint32_t *out_mips,uint32_t *out_drop){
    uint32_t want=quality==0?2u:quality==1?1u:0u;
    uint32_t gm=e_mips?e_mips:1u;
    uint32_t drop=(want&&(ew>512||eh>512)&&gm>want)?want:0u;
    uint32_t w=ew?ew:1u, h=eh?eh:1u;
    for(uint32_t i=0;i<drop;i++){ w=w/2?w/2:1u; h=h/2?h/2:1u; }
    uint32_t mm=ac4_metal_maxmips(w,h);
    uint32_t chain=e_mips?e_mips:mm+drop;
    uint32_t mips=(chain<mm?chain:mm);
    mips=mips>drop?mips-drop:1u;
    if(out_w)*out_w=w;
    if(out_h)*out_h=h;
    if(out_mips)*out_mips=mips;
    if(out_drop)*out_drop=drop; }
/* Graded pressure target for wg cache bytes: warn (1) evict
 * oldest 50%, critical (2) evict down to a 128MB floor,
 * never a whole clear unless still over the floor. */
static inline uint64_t ac4_metal_wg_pressure_target(int level,
        uint64_t bytes){
    if(level>=2){ uint64_t f=128ull<<20;
        return bytes<f?bytes:f; }
    if(level==1) return bytes/2;
    return bytes; }
/* Adoption miss reason: 0 adopt, 1 mips, 2 fmt, 3 dims
 * (w/h/slices), 4 noentry. First mismatch in
 * noentry>fmt>dims>mips order so one create counts once. */
static inline int ac4_metal_wg_miss_reason(int has_entry,
        int fmt_ok,int dims_ok,int mips_ok){
    if(!has_entry) return 4;
    if(!fmt_ok) return 2;
    if(!dims_ok) return 3;
    if(!mips_ok) return 1;
    return 0; }
/* Budget residency counts guest textures + wg cache (phase118:
 * wg bytes were invisible to the gates, so total residency
 * streamed past budget). Saturating add. */
static inline uint64_t ac4_metal_budget_resident(
        uint64_t tex_bytes,uint64_t wg_bytes){
    uint64_t s=tex_bytes+wg_bytes;
    return s<tex_bytes?~(uint64_t)0:s; }
/* Phase119 budget add for an ASTC create: kept_base is the
 * guest bytes at the BASE preset drop (not the full chain).
 * Phase118 used full_chain-wg_have; for >512 tex1 wg_have is
 * the kept ~1/4, so add was ~3/4 of the chain, resident+add
 * crossed budget, the gate added a second drop, and the
 * resulting geometry could never adopt the wg entry it was
 * meant to transfer. Subtract wg_have only when the wg
 * entry will actually adopt (geometry/fmt/type match);
 * on a miss the wg entry stays resident and the whole
 * kept_base is the add. */
static inline uint64_t ac4_metal_wg_budget_add(
        uint64_t kept_base,uint64_t wg_have,int will_adopt){
    if(!will_adopt) return kept_base;
    return kept_base>wg_have?kept_base-wg_have:0; }
/* Phase119 adoption texture type: wg build creates Cube for
 * slices==6 square, 2DArray for slices>1, else 2D. Guest
 * creates Cube only for misc-cube square array6. Adoption
 * checked dims/slices/fmt/mips but not type, so a square
 * 6-slice non-cube guest array adopted a Cube texture.
 * Types: 0=2D, 1=2DArray, 2=Cube. */
static inline uint32_t ac4_metal_wg_tex_type(uint32_t slices,
        uint32_t w,uint32_t h){
    if(slices==6&&w==h) return 2;
    return slices>1?1u:0u; }
/* Map coalesce opportunity (counters only phase118): a rename
 * Map of a resource whose previous rename slice was unmapped
 * in the same encode epoch, with no CB commit since, could
 * reuse that slice because no draw/dispatch encoded against
 * it yet. Not implemented as reuse: the reader set (copy/
 * clear/UAV/deferred replay/committed CB) is not provably
 * closed host-side, so this only proves the opportunity. */
static inline int ac4_metal_map_coalesce_opp(int ring_valid,
        uint64_t prev_epoch,uint64_t epoch,
        uint64_t prev_commit,uint64_t commit){
    return ring_valid&&prev_epoch==epoch&&prev_commit==commit; }
/* Phase119 bind-plan exact inputs: the plan skips only
 * SRV/sampler binds, class placeholders and buffer lens.
 * Of the OM UAVs, only PS-declared UAV *buffer* slots
 * (buffer(24+slot), slot<7) feed the lens; UAV binds and
 * UAV class placeholders run outside the plan every draw,
 * as do the VB loop, layout/pipeline and CB binds
 * (phase118). Hashing VB/layout/all-15-UAV therefore
 * missed the plan on draws whose skipped state was
 * identical (1.16: bindplan skip8954/miss214837,
 * ph_srv cache hits1440776). Mask of om_uav slots whose
 * handle must enter the plan hash. */
static inline uint32_t ac4_metal_bind_plan_uav_lens_mask(
        uint32_t ps_slot_buf_mask){
    return (ps_slot_buf_mask>>24)&0x7fu; }
/* Round7 recipe blend: PipeRecipe blend_words stride 7/RT has
 * no slot for BlendOpAlpha (parse_blend word o+6), so exact
 * recipes prebuilt alpha blend op=Add always. Pack op_a into
 * mask word bits 8+ (mask is 4 bits); old recipes have bits
 * 0 -> op_a=1 Add, exact prior decode. */
static inline uint32_t ac4_metal_blend_mask_pack(uint32_t mask,
        uint32_t op_a){ return (mask&0xfu)|((op_a&0xfu)<<8); }
static inline uint32_t ac4_metal_blend_mask_unpack(uint32_t w){
    return w&0xfu; }
static inline uint32_t ac4_metal_blend_opa_unpack(uint32_t w){
    uint32_t op=(w>>8)&0xfu; return op?op:1; }
/* Phase93: declared MSL binding slots. dxbc2msl signatures carry
 * [[buffer(N)]]/[[texture(N)]]/[[sampler(N)]] for exactly the
 * slots the shader reads; binding every slot every pass cost
 * ~212 encoder calls/pass (0.90 binds_per_frame=24640 at 116
 * passes/frame). Masks bit N = slot N declared (N<31 buf/tex,
 * N<16 sampler). Returns 1 when a signature was found. */
/* phase599: bounded substring search. Returns first offset
 * >=pos and <=pos+limit where needle matches within len, or
 * (size_t)-1. Identical to unbounded find + (a-pos>limit)
 * reject: earliest match is the same, farther matches were
 * discarded by that check anyway. */
static inline size_t ac4_metal_find_within_n(const char *src,
        size_t len, size_t pos, const char *needle, size_t nl,
        size_t limit){ /*630 known needle length, no strlen*/
    if (!src || !nl || pos > len) return (size_t)-1;
    for (size_t i = pos; i <= pos + limit && i + nl <= len; i++)
        if (src[i] == needle[0] && !memcmp(src + i, needle, nl))
            return i;
    return (size_t)-1; }
/* phase599: last match starting in [pos-limit, pos], or -1.
 * Identical to rfind(needle,pos) + (pos-a>limit) reject. */
static inline size_t ac4_metal_find_within(const char *src,
        size_t len, size_t pos, const char *needle, size_t limit){
    return ac4_metal_find_within_n(src,len,pos,needle,
        needle?strlen(needle):0,limit); }
static inline size_t ac4_metal_rfind_within_n(const char *src,
        size_t len, size_t pos, const char *needle, size_t nl,
        size_t limit){ /*630*/
    if (!src || !nl || pos > len) return (size_t)-1;
    size_t hi = pos, lo = pos > limit ? pos - limit : 0;
    if (hi + nl > len) hi = len >= nl ? len - nl : 0;
    for (size_t i = hi + 1; i-- > lo; )
        if (src[i] == needle[0] && !memcmp(src + i, needle, nl))
            return i;
    if (lo <= hi && src[lo] == needle[0] &&
        lo + nl <= len && !memcmp(src + lo, needle, nl)) return lo;
    return (size_t)-1; }
static inline size_t ac4_metal_rfind_within(const char *src,
        size_t len, size_t pos, const char *needle, size_t limit){
    return ac4_metal_rfind_within_n(src,len,pos,needle,
        needle?strlen(needle):0,limit); }
/* phase600: trunc-write a small text file in one fwrite
 * (was std::ofstream << chained formatting per progress
 * write). Same bytes when caller formats identically;
 * returns 1 iff fopen+full write+close all succeeded. */
static inline int ac4_metal_write_small_file(const char *path,
        const char *text){
    if (!path || !text) return 0;
    FILE *f = fopen(path, "w");
    if (!f) return 0;
    size_t n = strlen(text);
    int ok = fwrite(text, 1, n, f) == n;
    if (fclose(f) != 0) ok = 0;
    return ok; }
static inline int ac4_metal_parse_slot_masks(const char *src,
        uint32_t *buf_mask, uint32_t *tex_mask, uint32_t *samp_mask){
    *buf_mask=*tex_mask=*samp_mask=0;
    if(!src) return 0;
    int found=0;
    /* phase596: single pass over "[[" occurrences instead of
     * 3 full strstr scans (one per name) over every MSL source
     * at first-launch load. Identical masks/found: each name
     * check is independent OR-accumulation, and the span a
     * per-name scan consumed past "[[" (spaces, name letters,
     * '(', digits) contains no '[', so no "[[" occurrence the
     * old scans examined is skipped here. */
    /* phase614: known name lengths + memcmp; was a strlen
     * loop per name per "[[" occurrence plus strncmp. */
    const char *names[3]={"buffer","texture","sampler"};
    const size_t nlens[3]={6,7,7};
    uint32_t *outs[3]={buf_mask,tex_mask,samp_mask};
    int lims[3]={31,31,16};
    const char *p=src;
    while((p=strstr(p,"[["))!=NULL){
        const char *base=p+2;
        while(*base==' '||*base=='\t') base++;
        for(int k=0;k<3;k++){
            size_t nl=nlens[k]; /*614*/
            if(base[0]!=names[k][0]) continue; /*631 b/t/s distinct: at most one memcmp per [[, identical masks*/
            if(memcmp(base,names[k],nl)!=0) continue;
            const char *q=base+nl;
            while(*q==' '||*q=='\t') q++;
            if(*q!='(') continue;
            q++; while(*q==' '||*q=='\t') q++;
            if(*q<'0'||*q>'9') continue;
            int v=0; while(*q>='0'&&*q<='9'){ v=v*10+(*q-'0'); q++; }
            if(v<lims[k]){ *outs[k]|=(1u<<v); found=1; }
        }
        p=base;
    }
    return found;
}
/* Phase93 round2 clear action: 0 pend (cleared RT not in live
 * pass; next binding loadClears, reads flush first), 1 end-only
 * (in live pass, nothing drawn), 2 restart clear-only pass
 * (in live pass after draws). */
static inline int ac4_metal_clear_action(int in_live_pass,
                                         uint64_t pass_draws){
    if(!in_live_pass) return 0;
    /* 0.95: in-pass after draws pends (was clear-only restart
     * pass); ensure_render_encoder restarts on pending clear
     * so LoadClear applies, reads flush first. */
    return pass_draws ? 0 : 1;
}
/* Next ring segment not in flight; returns cur when all busy
 * (caller then appends/overflows instead of overwriting). */
static inline int ac4_metal_ring_pick_seg(int cur, uint32_t inflight_mask){
    for(int i=1;i<3;i++){ int n=(cur+i)%3;
        if(!(inflight_mask&(1u<<n))) return n; }
    return cur;
}
/* Phase93 round3: throttled-log gate, exact prior semantics
 * (first 3 per reason, then every 1000th). */
static inline int ac4_metal_log_gate(uint64_t n){
    return n<=3 || (n%1000)==0; }
/* Round13 pure census helpers (host-tested). RT bucket by
 * pixel count: 0 <=256^2, 1 <=512^2, 2 <=1024^2, 3 <=2048^2,
 * 4 above. Zero size (no attachment) buckets 0. */
static inline int ac4_metal_rt_size_bucket(uint32_t w,uint32_t h){
    uint64_t px=(uint64_t)w*h;
    if(px<=256ull*256) return 0;
    if(px<=512ull*512) return 1;
    if(px<=1024ull*1024) return 2;
    if(px<=2048ull*2048) return 3;
    return 4; }
/* Draws-per-pass histogram bucket: 0 empty, 1 one, 2 2-8,
 * 3 9-64, 4 65+. */
static inline int ac4_metal_pass_draw_bucket(uint64_t draws){
    if(!draws) return 0;
    if(draws==1) return 1;
    if(draws<=8) return 2;
    if(draws<=64) return 3;
    return 4; }
/* Shadow-atlas shape: DS attachment at least 2048x2048 px
 * (4096x1024 / 2048x2048 CSM atlas class). */
static inline int ac4_metal_is_ds_atlas(uint32_t w,uint32_t h){
    return (uint64_t)w*h>=2048ull*2048; }
/* Post/composite quad pass: single color RT, exactly one
 * draw, that draw <=6 verts/indices, single instance. */
static inline int ac4_metal_is_post_quad(uint32_t ncolor,
        uint64_t draws,uint32_t max_verts,uint32_t max_inst){
    return ncolor==1&&draws==1&&max_verts>0&&max_verts<=6&&
           max_inst<=1; }
/* DontCare candidate (upper bound only): pass Loads at
 * least one attachment and its first draw is a <=6-vert
 * quad covering the full viewport unscissored, so the
 * loaded contents are plausibly overwritten unread. Blend,
 * discard and depth-test can still consume them; this never
 * changes load/store actions by itself. */
static inline int ac4_metal_dontcare_candidate(int any_load,
        uint32_t first_verts,int vp_full,int scissor_full){
    return any_load&&first_verts>0&&first_verts<=6&&vp_full&&
           scissor_full; }
/* Guest sample mask class: 0 full (0xffffffff, exact prior
 * behaviour), 1 zero, 2 partial. Metal render encoders have
 * no dynamic sample-mask state (fragment [[sample_mask]]
 * only), so classes 1/2 are counted, not applied. */
/* 1.00 store-DontCare learning (host-tested): a pending
 * attachment write is wasted iff nothing read it (SRV/UAV/
 * copy/resolve/present) before the next attach of the same
 * texture AND that attach does not Load it (clear/DontCare
 * load overwrites unread). Two consecutive wasted cycles
 * learn; any read/Load cycle unlearns. Swapchain/MSAA are
 * excluded by the caller, never by this helper. */
static inline int ac4_metal_store_wasted(int pending,int read,
        int next_load_is_load){
    return pending&&!read&&!next_load_is_load; }
static inline int ac4_metal_store_learned(uint32_t waste_streak){
    return waste_streak>=2; }
/* Stencil-unused sig learning: same x2 rule; a pass whose
 * draws never enable stencil (and no stencil clear) does
 * not consume loaded stencil, so load+store DontCare. */
static inline int ac4_metal_stencil_dc_learned(uint32_t unused_streak){
    return unused_streak>=2; }
/* Phase356 depth-unused sig learning: same x2 rule as
 * stencil. A draw consumes loaded depth iff depth test is
 * enabled and it either writes depth or compares against
 * the loaded value (D3D11 func 2..7; 8=ALWAYS and disabled
 * never read it, write is gated by enable in
 * make_depth_state). A pass whose draws never consume
 * depth (and no depth clear) does not need the depth
 * plane loaded or stored: load+store DontCare, every
 * pass kept, only its attachment traffic cut. */
static inline int ac4_metal_depth_used(uint32_t enable,
        uint32_t write_mask, uint32_t func){
    return enable&&(write_mask||(func>=2&&func<=7)); }
static inline int ac4_metal_depth_dc_learned(uint32_t unused_streak){
    return unused_streak>=2; }
/* Phase360: declared-but-unbound compute slots needing a
 * placeholder. Parsed shader: declared mask only; unparsed
 * keeps exact prior full-width scan. Width caps buf/tex at
 * 31 slots, sampler at 16. Bound mask is filled by the bind
 * loops themselves (one handle resolve per dispatch). */
static inline uint32_t ac4_metal_cs_placeholder_mask(
        uint32_t declared,uint32_t bound,int parsed,
        uint32_t width){
    return (parsed?declared:width)&~bound&width; }
/* Phase361: replacing a live handle with a different Res
 * object invalidates handle-keyed caches (bind plan,
 * cached Res slots, IB cache); a fresh handle or the same
 * object re-stored is exact prior. */
static inline int ac4_metal_res_replace_stale(int had_existing,
                                              int same_object){
    return had_existing && !same_object; }
/* Phase229 (1.18 pics/logs): learned DontCare thrashed in the
 * scene (dc learn1125/unlearn1023, store learn1066/unlearn997,
 * stencil learn2695/unlearn1063) because the load sig was the
 * attachment set alone: a fullscreen-quad pass learned it, the
 * next scene pass on the same RTs applied Load DontCare and
 * lost prior contents (flat white/grey blocks in Hamza pics),
 * then unlearned, forever. Mix first-draw identity (PS +
 * blend/depth/raster + viewport/scissor) into the sig so a
 * quad pass and a scene pass never share it, and blacklist a
 * sig/texture permanently after its first contradiction
 * (unlearn after apply = proven wrong frame, never relearn). */
static inline uint64_t ac4_metal_dc_sig_mix(uint64_t sig,
        uint64_t v){
    sig^=v+0x9e3779b97f4a7c15ull+(sig<<6)+(sig>>2);
    return sig*1099511628211ull; }
static inline int ac4_metal_dc_learn_ok(int blacklisted){
    return !blacklisted; }
/* Phase231: top op key by summed indices/verts in one CB
 * (op ring, n<=1024, completion handler on new worst CB
 * only). Key 0 = no op / unknown, never wins over a real
 * key; ties keep the first-seen key. Returns top draws. */
static inline uint64_t ac4_metal_op_top(const uint64_t *keys,
        const uint32_t *ns, uint32_t n, uint64_t *top_key,
        uint64_t *top_indices){
    uint64_t bk=0, bi=0, bd=0;
    for(uint32_t i=0;i<n;i++){
        if(!keys[i]) continue;
        int seen=0;
        for(uint32_t j=0;j<i;j++)
            if(keys[j]==keys[i]){ seen=1; break; }
        if(seen) continue;
        uint64_t idx=0, dr=0;
        for(uint32_t j=i;j<n;j++)
            if(keys[j]==keys[i]){ idx+=ns[j]; dr++; }
        if(idx>bi){ bi=idx; bk=keys[i]; bd=dr; }
    }
    if(top_key) *top_key=bk;
    if(top_indices) *top_indices=bi;
    return bd; }
/* Phase230: GetRawInputDeviceList cbSize is the size of a
 * 32-bit RAWINPUTDEVICELIST (HANDLE + DWORD = 8); the shim
 * never read it, so any cbSize succeeded with count 0 and
 * the guest believed a device list of a shape that does
 * not exist had been enumerated. Only cbSize==8 succeeds. */
static inline int ac4_metal_raw_input_list_ok(uint32_t cb_size){
    return cb_size==8u; }
/* Phase233: SetPixelFormat's ppfd is a PIXELFORMATDESCRIPTOR
 * (40 bytes, nVersion 1, same shape ChoosePixelFormat already
 * requires); the shim never read arg2, so NULL/truncated/wrong-
 * version descriptors succeeded and burned the DC's one-shot
 * pixel-format slot. Only a readable valid descriptor sets it. */
static inline int ac4_metal_pixel_format_desc_ok(int readable,
        uint32_t n_size,uint32_t n_version){
    return readable&&n_size>=40u&&n_version==1u; }
/* Phase235: ExtEscape's cbInput/lpszInData/cbOutput/
 * lpszOutData were never read, so negative sizes or a
 * nonzero size with a NULL/unreadable buffer returned 0
 * ("escape not implemented") instead of an error (<0).
 * Zero sizes need no buffer; valid calls exact prior. */
static inline int ac4_metal_ext_escape_args_ok(int32_t in_bytes,
        int in_readable,int32_t out_bytes,int out_readable){
    return in_bytes>=0&&out_bytes>=0&&
        (in_bytes==0||in_readable)&&
        (out_bytes==0||out_readable); }
/* Phase234: arg2 of RegOpenKeyExA is ulOptions (0 or
 * REG_OPTION_OPEN_LINK=8 only) and arg2 of
 * RegCreateKeyExA is Reserved (documented must be 0);
 * the shared shim never read it, so invalid values
 * succeeded, created keys and issued handles. */
static inline int ac4_metal_reg_open_arg2_ok(int create,
        uint32_t arg2){
    return create?arg2==0u:(arg2==0u||arg2==8u); }
/* Phase236: CreateSemaphoreA's lInitialCount/lMaximumCount
 * were never validated, so negative counts, a zero/negative
 * maximum, or initial above maximum issued a handle whose
 * count could never satisfy a wait correctly. Documented
 * shape is initial>=0, maximum>0, initial<=maximum. */
static inline int ac4_metal_semaphore_counts_ok(
        int32_t initial,int32_t maximum){
    return initial>=0&&maximum>0&&initial<=maximum; }
/* Phase237: ReleaseSemaphore never validated lReleaseCount,
 * so zero/negative releases lowered the count and a release
 * past the maximum was silently clamped and reported as
 * success. Documented shape is release>0 and the resulting
 * count must not exceed the maximum. */
static inline int ac4_metal_semaphore_release_ok(
        int32_t count,int32_t release,int32_t maximum){
    return release>0&&count>=0&&maximum>0&&count<=maximum&&
        release<=maximum-count; }
/* Phase238: LockFileEx never validated dwFlags/dwReserved,
 * so unknown flag bits were silently dropped and any
 * reserved value was accepted while a lock was taken.
 * Documented shape is flags subset of
 * LOCKFILE_FAIL_IMMEDIATELY(1)|LOCKFILE_EXCLUSIVE_LOCK(2)
 * and dwReserved==0. */
static inline int ac4_metal_lockfileex_args_ok(
        uint32_t flags,uint32_t reserved){
    return reserved==0u&&(flags&~3u)==0u; }
/* Phase239: TerminateProcess never read its handle, so
 * NULL, thread/file handles and garbage all exited this
 * process. Windows requires a process handle with
 * PROCESS_TERMINATE access and fails
 * ERROR_INVALID_HANDLE otherwise; the only process
 * handle this runtime issues is the GetCurrentProcess
 * pseudo handle, so that alone terminates (exact prior). */
static inline int ac4_metal_terminate_process_ok(
        uint32_t handle){
    return handle==0xffffffffu; }
/* Phase240: IsValidLocale never read dwFlags, so flags
 * 0 or with unknown bits returned TRUE for a known LCID.
 * Documented shape is a combination of LCID_INSTALLED(1)
 * and LCID_SUPPORTED(2) only, at least one set. */
static inline int ac4_metal_valid_locale_flags_ok(
        uint32_t flags){
    return flags!=0u&&(flags&~3u)==0u; }
/* Phase241: FreeLibrary(NULL) returned TRUE because
 * module_name(0) aliases the exe for GetModuleHandle
 * semantics (the leak GetProcAddress already bounds).
 * NULL is not a loaded-module handle, so it alone is
 * rejected; every non-NULL handle is exact prior. */
static inline int ac4_metal_free_library_ok(
        uint32_t handle){
    return handle!=0u; }
/* Phase245: HeapCreate never read any argument, so
 * unknown flOptions bits and dwInitialSize greater than
 * a nonzero dwMaximumSize issued a heap anyway.
 * Documented flOptions are HEAP_NO_SERIALIZE(1),
 * HEAP_GENERATE_EXCEPTIONS(4) and
 * HEAP_CREATE_ENABLE_EXECUTE(0x40000); a fixed-size
 * heap (maximum nonzero) cannot start larger than its
 * maximum. Valid calls exact prior. */
static inline int ac4_metal_heap_create_ok(
        uint32_t flags,uint32_t initial,uint32_t maximum){
    return (flags&~0x00040005u)==0u&&
           (maximum==0u||initial<=maximum); }
/* Phase246: HeapAlloc/Free/ReAlloc/Size only ever read
 * the ZERO_MEMORY / REALLOC_IN_PLACE_ONLY bits, so any
 * unknown dwFlags bit succeeded on a real arena block.
 * Documented masks: Alloc NO_SERIALIZE(1)|
 * GENERATE_EXCEPTIONS(4)|ZERO_MEMORY(8), Free/Size
 * NO_SERIALIZE only, ReAlloc Alloc mask|
 * REALLOC_IN_PLACE_ONLY(0x10). Valid flags exact prior. */
static inline int ac4_metal_heap_flags_ok(
        uint32_t flags,uint32_t allowed){
    return (flags&~allowed)==0u; }
/* Phase247: LocalAlloc only ever read LMEM_ZEROINIT(0x40),
 * so any unknown uFlags bit allocated anyway. Documented
 * LMEM_VALID_FLAGS is 0x0f72 (MOVEABLE 2, NOCOMPACT 0x10,
 * NODISCARD 0x20, ZEROINIT 0x40, DISCARDABLE 0xf00);
 * LMEM_FIXED is 0. Valid flags exact prior. */
static inline int ac4_metal_local_alloc_flags_ok(
        uint32_t flags){
    return (flags&~0x0f72u)==0u; }
/* Phase248: VirtualFree only ever tested the
 * MEM_DECOMMIT(0x4000)/MEM_RELEASE(0x8000) bits, so
 * combined or unknown dwFreeType bits still decommitted
 * or released a real reservation. Documented dwFreeType
 * is exactly one of those two values; valid exact prior. */
static inline int ac4_metal_virtual_free_type_ok(
        uint32_t type){
    return type==0x4000u||type==0x8000u; }
/* Phase249: LocalFree returned the handle on failure
 * (invalid/double-free) but never set last-error, so
 * GetLastError reported a stale code. Documented
 * failure is the handle plus extended error info;
 * success (NULL return) and NULL input exact prior,
 * no error written for either. */
static inline uint32_t ac4_metal_local_free_error(
        uint32_t handle,int freed){
    return (handle&&!freed)?6u:0u; }
/* Phase250: VirtualAlloc only required one of
 * MEM_COMMIT(0x1000)/MEM_RESERVE(0x2000)/MEM_RESET
 * (0x80000), so unknown flAllocationType bits (e.g.
 * MEM_DECOMMIT 0x4000, MEM_RELEASE 0x8000, MEM_FREE
 * 0x10000) still allocated. Documented allocation
 * types are those three plus MEM_TOP_DOWN(0x100000),
 * MEM_WRITE_WATCH(0x200000), MEM_PHYSICAL(0x400000),
 * MEM_RESET_UNDO(0x1000000), MEM_LARGE_PAGES
 * (0x20000000); mask 0x21783000. Valid exact prior. */
static inline int ac4_metal_virtual_alloc_type_ok(
        uint32_t type){
    return (type&0x83000u)!=0u&&
           (type&~0x21783000u)==0u; }
/* Phase251: GetTimeZoneInformation returned
 * TIME_ZONE_ID_INVALID(0xffffffff) for an unreadable
 * 172B buffer but never set last-error, so GetLastError
 * reported a stale code. Documented failure is that
 * return plus extended error info; a readable buffer
 * (success) exact prior, no error written. */
static inline uint32_t ac4_metal_timezone_info_error(
        int readable){
    return readable?0u:87u; }
/* Phase252: MoveFileA/CopyFileA/RemoveDirectoryA returned
 * FALSE for an unreadable path string but never set
 * last-error, so GetLastError reported a stale code.
 * Documented failure is FALSE plus extended error info;
 * readable paths exact prior, no error written here. */
static inline uint32_t ac4_metal_file_path_error(
        int src_readable,int dst_readable){
    return (src_readable&&dst_readable)?0u:87u; }
/* Phase253: GetFullPathNameA/W returned 0 for an
 * unreadable name string but never set last-error, so
 * GetLastError reported a stale code. Documented
 * failure is 0 plus extended error info; a readable
 * name exact prior, no error written here. */
static inline uint32_t ac4_metal_full_path_error(
        int name_readable){
    return name_readable?0u:87u; }
/* Phase254: ExpandEnvironmentStringsA returned 0 for
 * an unreadable source string but never set last-error,
 * so GetLastError reported a stale code. Documented
 * failure is 0 plus extended error info; a readable
 * source exact prior, no error written here. */
static inline uint32_t ac4_metal_expand_env_error(
        int src_readable){
    return src_readable?0u:87u; }
/* Phase255: SystemTimeToFileTime used a fixed Feb=29
 * month table and allowed second=60, so impossible
 * dates (2023-02-29, Apr 31) converted successfully
 * (timegm normalising them into a different day).
 * Documented SYSTEMTIME ranges are real calendar
 * dates, seconds 0-59; valid dates exact prior. */
static inline int ac4_metal_system_time_ok(
        uint32_t yr,uint32_t mo,uint32_t dy,
        uint32_t hh,uint32_t mi,uint32_t ss,uint32_t ms){
    static const uint8_t mdays[12]=
        {31,28,31,30,31,30,31,31,30,31,30,31};
    uint32_t dim;
    if(yr<1601u||yr>30827u||mo<1u||mo>12u||
       hh>23u||mi>59u||ss>59u||ms>999u) return 0;
    dim=mdays[mo-1];
    if(mo==2u&&(yr%4u)==0u&&
       ((yr%100u)!=0u||(yr%400u)==0u)) dim=29u;
    return dy>=1u&&dy<=dim; }
/* Phase256: GetStartupInfoW always wrote the full
 * 68-byte 32-bit STARTUPINFOW even when the guest
 * declared a smaller cb (1..67), overwriting guest
 * memory past the declared struct. cb==0 keeps the
 * prior tolerant full write and cb>=68 is exact
 * prior; a declared short struct is written only
 * up to its declared size. */
static inline uint32_t ac4_metal_startup_info_write_len(
        uint32_t cb){
    if(cb==0u||cb>=68u) return 68u;
    return cb; }
/* Phase257: GetExitCodeThread only accepted issued
 * thread handles, so the GetCurrentThread pseudo
 * handle (0xfffffffe, accepted by the thread setters
 * phases182-184) failed FALSE/ERROR_INVALID_HANDLE.
 * The calling thread is by definition still running,
 * so pseudo now succeeds with STILL_ACTIVE(259);
 * issued threads and invalid handles exact prior. */
static inline int ac4_metal_exit_code_thread_ok(
        uint32_t handle,int issued_thread,int out_ok){
    return out_ok&&(handle==0xfffffffeu||issued_thread); }
/* Phase259: GetFileSizeEx conflated its two failures,
 * reporting ERROR_INVALID_HANDLE(6) even when the file
 * handle was valid and only the 8-byte out pointer was
 * unreadable. Bad handle stays 6 (checked first, exact
 * prior), bad out alone is ERROR_INVALID_PARAMETER(87),
 * both good is 0; nothing is written on either failure. */
static inline uint32_t ac4_metal_file_size_ex_error(
        int handle_ok,int out_ok){
    if(!handle_ok) return 6u;
    if(!out_ok) return 87u;
    return 0u; }
/* Phase260: GetFileInformationByHandle had the same
 * conflation phase259 fixed in GetFileSizeEx: a valid
 * file handle with only the 52-byte out struct
 * unreadable reported ERROR_INVALID_HANDLE(6). Bad
 * handle stays 6 (checked first, exact prior), bad out
 * alone is ERROR_INVALID_PARAMETER(87), both good 0;
 * nothing is written on either failure. */
static inline uint32_t ac4_metal_file_info_error(
        int handle_ok,int out_ok){
    if(!handle_ok) return 6u;
    if(!out_ok) return 87u;
    return 0u; }
/* Phase261: FreeLibrary returned FALSE for a non-NULL
 * unknown module handle but never set last-error, so
 * GetLastError reported a stale code (phase241 fixed
 * NULL only, as FALSE/6). Documented failure is FALSE
 * plus extended error info; unknown module is
 * ERROR_MOD_NOT_FOUND(126), the code LoadLibrary/
 * GetModuleHandle/GetProcAddress already use here for
 * an unknown module. NULL stays 6, known module is
 * success with no error written, exact prior. */
static inline uint32_t ac4_metal_free_library_error(
        uint32_t handle,int known_module){
    if(!handle) return 6u;
    if(!known_module) return 126u;
    return 0u; }
/* Phase262: GetExitCodeThread had the same conflation
 * phases259/260 fixed in GetFileSizeEx/
 * GetFileInformationByHandle: an issued thread handle
 * (or the GetCurrentThread pseudo handle, phase257)
 * with only the 4-byte out unreadable reported
 * ERROR_INVALID_HANDLE(6). Bad handle stays 6 (checked
 * first, exact prior), bad out alone is
 * ERROR_INVALID_PARAMETER(87), both good 0; nothing is
 * written on either failure. */
static inline uint32_t ac4_metal_exit_code_thread_error(
        int handle_ok,int out_ok){
    if(!handle_ok) return 6u;
    if(!out_ok) return 87u;
    return 0u; }
/* Phase263: ReleaseSemaphore silently skipped a non-NULL
 * lpPreviousCount that does not fit guest memory, then
 * released and returned TRUE, so the caller never got the
 * previous count it asked for (same optional-out pattern
 * phase180 fixed in Get/SetFileTime). NULL (documented
 * optional) and a readable 4-byte out are exact prior;
 * a non-NULL unreadable out is not ok and the release
 * must not happen. */
static inline int ac4_metal_semaphore_prev_ok(
        uint32_t prev,int out_ok){
    return !prev||out_ok; }
/* Phase264: CreateThread silently skipped a non-NULL
 * lpThreadId that does not fit guest memory, then created
 * the thread and returned its handle, so the caller never
 * got the thread id it asked for (same optional-out
 * pattern phase263 fixed in ReleaseSemaphore). NULL
 * (documented optional) and a readable 4-byte out are
 * exact prior; a non-NULL unreadable out is not ok and
 * no thread must be created. */
static inline int ac4_metal_create_thread_id_ok(
        uint32_t tidp,int out_ok){
    return !tidp||out_ok; }
/* Phase265: GetFileSize silently skipped a non-NULL
 * lpFileSizeHigh that does not fit guest memory, then
 * returned the low size with ERROR_SUCCESS, so the
 * caller never got the high size it asked for (same
 * optional-out pattern phases263/264 fixed). NULL
 * (documented optional) and a readable 4-byte out are
 * exact prior; a non-NULL unreadable out is not ok. */
static inline int ac4_metal_file_size_high_ok(
        uint32_t highp,int out_ok){
    return !highp||out_ok; }
/* Phase266: SetFilePointer silently ignored a non-NULL
 * lpDistanceToMoveHigh that does not fit guest memory on
 * both sides: the input high dword was dropped so the
 * seek used the low dword only, and the resulting high
 * position was never written, yet ERROR_SUCCESS was
 * returned (same optional in/out pattern phase265 fixed
 * in GetFileSize, but here the seek itself went to the
 * wrong offset). NULL (documented optional) and a
 * readable 4-byte in/out are exact prior; a non-NULL
 * unreadable pointer is not ok and no seek must happen. */
static inline int ac4_metal_file_pointer_high_ok(
        uint32_t highp,int inout_ok){
    return !highp||inout_ok; }
/* Phase267: WideCharToMultiByte silently skipped a
 * non-NULL lpUsedDefaultChar that does not fit guest
 * memory, then returned the converted byte count as
 * success, so the caller never learned whether a default
 * character was substituted (same optional-out pattern
 * phases263-266 fixed). NULL (documented optional) and a
 * readable 4-byte out are exact prior; a non-NULL
 * unreadable out is not ok and no conversion must run. */
static inline int ac4_metal_used_default_char_ok(
        uint32_t usedp,int out_ok){
    return !usedp||out_ok; }
/* Phase268: VirtualProtect silently skipped a non-NULL
 * lpflOldProtect that does not fit guest memory, changed
 * the protection anyway and returned success, so the
 * caller never learned the previous protection it must
 * restore (same optional-out pattern phases263-267
 * fixed). NULL stays exact prior (counted, kept working
 * in the shim) and a readable 4-byte out is exact prior;
 * a non-NULL unreadable out is not ok and no protection
 * change must run. */
static inline int ac4_metal_old_protect_ok(
        uint32_t oldp,int out_ok){
    return !oldp||out_ok; }
/* Phase269: WriteConsoleW silently skipped a non-NULL
 * lpNumberOfCharsWritten that does not fit guest memory,
 * wrote the characters anyway and returned TRUE, so the
 * caller never learned how many were written (same
 * optional-out pattern phases263-268 fixed). NULL
 * (documented optional) and a readable 4-byte out are
 * exact prior; a non-NULL unreadable out is not ok and
 * no characters must be written. */
static inline int ac4_metal_chars_written_ok(
        uint32_t writtenp,int out_ok){
    return !writtenp||out_ok; }
/* Phase270: RegCreateKeyExA silently skipped a non-NULL
 * lpdwDisposition that does not fit guest memory, then
 * created the key, issued a handle and returned
 * ERROR_SUCCESS, so the caller never learned whether
 * the key was created or opened existing (same
 * optional-out pattern phases263-269 fixed). NULL
 * (documented optional) and a readable 4-byte out are
 * exact prior; a non-NULL unreadable out is not ok
 * and no key/handle must be created. */
static inline int ac4_metal_reg_disposition_ok(
        uint32_t dispp,int out_ok){
    return !dispp||out_ok; }
/* Phase271: ReadFile silently skipped a non-NULL
 * lpNumberOfBytesRead that does not fit guest memory,
 * transferred anyway and returned TRUE, so the caller
 * never learned how many bytes were read while the
 * file pointer still moved (same optional-out pattern
 * phases263-270 fixed). NULL and a readable 4-byte out
 * are exact prior; a non-NULL unreadable out is not
 * ok and no transfer must run. */
static inline int ac4_metal_bytes_read_ok(
        uint32_t outp,int out_ok){
    return !outp||out_ok; }
/* Phase272: WriteFile silently skipped a non-NULL
 * lpNumberOfBytesWritten that does not fit guest
 * memory, wrote anyway and returned TRUE, so caller
 * never learned bytes written while file pointer
 * moved (same optional-out pattern phases263-271).
 * NULL/readable exact prior; non-NULL unreadable
 * not ok, no write must run. */
static inline int ac4_metal_bytes_written_ok(
        uint32_t outp,int out_ok){
    return !outp||out_ok; }
/* Phase273: RegQueryValueExA silently skipped a
 * non-NULL lpType that does not fit guest memory on a
 * value hit, then returned ERROR_SUCCESS (or
 * ERROR_MORE_DATA) after writing size/data, so the
 * caller never learned the value type (same
 * optional-out pattern phases263-272 fixed). NULL
 * (documented optional) and a readable 4-byte out are
 * exact prior; a non-NULL unreadable out is not ok
 * and no size/data write must run on the hit path. */
static inline int ac4_metal_reg_type_ok(
        uint32_t typep,int out_ok){
    return !typep||out_ok; }
/* Phase274: RegQueryValueExA silently skipped a
 * non-NULL lpcbData that does not fit guest memory on
 * a value hit, treated capacity as 0, still wrote the
 * type and returned ERROR_SUCCESS on a size query
 * (lpData NULL) or a zero-length value, so the caller
 * never learned the value size (same optional-out
 * pattern phases263-273 fixed). NULL and a readable
 * 4-byte out are exact prior; a non-NULL unreadable
 * out is not ok and no type/size/data write must run
 * on the hit path. */
static inline int ac4_metal_reg_data_size_ok(
        uint32_t sizep,int out_ok){
    return !sizep||out_ok; }
/* Phase275: DirectInput GetDeviceData silently skipped
 * its required pdwInOut count when it did not fit guest
 * memory and still returned DI_OK, so the caller read
 * its own garbage as the event count (same out pattern
 * phases263-274 fixed, but this out is required, not
 * optional). A readable 4-byte count is exact prior
 * (0 events written); NULL/unreadable is not ok and
 * must fail DIERR_INVALIDPARAM with nothing written. */
static inline int ac4_metal_di_data_count_ok(
        uint32_t countp,int out_ok){
    return countp&&out_ok; }
/* Phase276: GetAdaptersAddresses silently skipped its
 * required SizePointer when it did not fit guest memory
 * and still returned ERROR_NO_DATA(232), so the caller
 * read its own garbage as the required size (same
 * required-out pattern phase275 fixed). A readable
 * 4-byte size is exact prior (0 written, 232 offline);
 * NULL/unreadable is not ok and must fail
 * ERROR_INVALID_PARAMETER(87) with nothing written. */
static inline int ac4_metal_adapters_size_ok(
        uint32_t sizep,int out_ok){
    return sizep&&out_ok; }
/* Phase277: WSAGetOverlappedResult(s,lpOverlapped,
 * lpcbTransfer,fWait,lpdwFlags) wrote its flags zero to
 * arg3 (the fWait BOOL input, silently skipped as 0/1)
 * and never wrote arg4 lpdwFlags at all, so the caller
 * read its own garbage as flags; both required outs
 * were also silently skipped when unreadable and
 * WSA_IO_INCOMPLETE(996) still returned. Both readable
 * 4-byte outs are exact prior (0/0 written, 996);
 * NULL/unreadable either is not ok and must fail
 * WSAEFAULT(10014) with nothing written. */
static inline int ac4_metal_wsa_overlapped_outs_ok(
        uint32_t cbp,int cb_ok,uint32_t flagsp,int flags_ok){
    return cbp&&cb_ok&&flagsp&&flags_ok; }
/* Phase302: WSAGetOverlappedResult(s,lpOverlapped,
 * lpcbTransfer,fWait,lpdwFlags) checked arg2/arg4 outs
 * (phase277) but arg1 lpOverlapped, a required pointer,
 * was never checked: NULL or a pointer whose first word
 * does not fit guest memory still wrote both outs and
 * returned WSA_IO_INCOMPLETE(996) instead of WSAEFAULT,
 * same required-pointer pattern phases275-301 fixed. A
 * readable lpOverlapped is exact prior (0/0 written,
 * 996); NULL/unreadable is not ok and must fail
 * WSAEFAULT(10014) with nothing written. */
static inline int ac4_metal_wsa_overlapped_ptr_ok(
        uint32_t ovp,int out_ok){
    return ovp&&out_ok; }
/* Phase278: WSASendTo(s,lpBuffers,dwBufferCount,
 * lpNumberOfBytesSent,dwFlags,...) wrote its bytes-sent
 * zero to arg4 (the dwFlags input value, silently skipped
 * for normal flag values) and never wrote arg3
 * lpNumberOfBytesSent at all, so the caller read its own
 * garbage as bytes sent; a non-NULL unreadable arg3 was
 * likewise skipped and WSAENETDOWN(10050) still returned.
 * NULL (overlapped) and a readable 4-byte out are exact
 * prior (0 written when readable); a non-NULL unreadable
 * out is not ok and must fail WSAEFAULT(10014) with
 * nothing written. */
static inline int ac4_metal_wsa_sendto_bytes_ok(
        uint32_t bytesp,int out_ok){
    return !bytesp||out_ok; }
/* Phase279: WSARecvFrom(s,lpBuffers,dwBufferCount,
 * lpNumberOfBytesRecvd,lpFlags,...) wrote its bytes-recvd
 * zero to arg4 (lpFlags, an in/out flags word, clobbering
 * caller flags) and never wrote arg3
 * lpNumberOfBytesRecvd at all, so the caller read its own
 * garbage as bytes received; a non-NULL unreadable arg3
 * was likewise skipped and WSAENETDOWN(10050) still
 * returned. NULL (overlapped) and a readable 4-byte out
 * are exact prior (0 written when readable, lpFlags now
 * untouched); a non-NULL unreadable out is not ok and
 * must fail WSAEFAULT(10014) with nothing written. */
static inline int ac4_metal_wsa_recvfrom_bytes_ok(
        uint32_t bytesp,int out_ok){
    return !bytesp||out_ok; }
/* Phase280: WSAIoctl(s,dwIoControlCode,lpvInBuffer,
 * cbInBuffer,lpvOutBuffer,cbOutBuffer,lpcbBytesReturned,
 * lpOverlapped,lpCompletionRoutine) silently skipped a
 * non-NULL unreadable arg6 lpcbBytesReturned and still
 * returned WSAENETDOWN(10050), so the caller read its own
 * garbage as bytes returned, same optional-out pattern
 * phases263-279 fixed. NULL and a readable 4-byte out are
 * exact prior (0 written when readable); a non-NULL
 * unreadable out is not ok and must fail WSAEFAULT(10014)
 * with nothing written. */
static inline int ac4_metal_wsa_ioctl_bytes_ok(
        uint32_t bytesp,int out_ok){
    return !bytesp||out_ok; }
/* Phase281: getsockopt(s,level,optname,optval,optlen)
 * was a generic WSA_FAIL: a non-NULL unreadable arg4
 * optlen was never checked and WSAENETDOWN(10050) still
 * returned, so the caller read its own garbage as the
 * option length, same optional-out pattern phases263-280
 * fixed. NULL and a readable 4-byte out are exact prior;
 * a non-NULL unreadable out is not ok and must fail
 * WSAEFAULT(10014) with nothing written. */
static inline int ac4_metal_getsockopt_len_ok(
        uint32_t lenp,int out_ok){
    return !lenp||out_ok; }
/* Phase282: getsockname(s,name,namelen) was a generic
 * WSA_FAIL (WS2_32 ordinal6 and WSOCK32 ordinal5): a
 * non-NULL unreadable arg2 namelen was never checked and
 * WSAENETDOWN(10050) still returned, so the caller read
 * its own garbage as the name length, same optional-out
 * pattern phases263-281 fixed. NULL and a readable 4-byte
 * out are exact prior; a non-NULL unreadable out is not
 * ok and must fail WSAEFAULT(10014), nothing written. */
static inline int ac4_metal_getsockname_len_ok(
        uint32_t lenp,int out_ok){
    return !lenp||out_ok; }
/* Phase283: getpeername(s,name,namelen) was a generic
 * WSA_FAIL (WS2_32 ordinal5): a non-NULL unreadable arg2
 * namelen was never checked and WSAENETDOWN(10050) still
 * returned, so the caller read its own garbage as the peer
 * name length, same optional-out pattern phases263-282
 * fixed. NULL and a readable 4-byte out are exact prior; a
 * non-NULL unreadable out is not ok and must fail
 * WSAEFAULT(10014), nothing written. */
static inline int ac4_metal_getpeername_len_ok(
        uint32_t lenp,int out_ok){
    return !lenp||out_ok; }
/* Phase284: accept(s,addr,addrlen) was a generic
 * WSA_FAIL (WS2_32 ordinal1): a non-NULL unreadable arg2
 * addrlen was never checked and WSAENETDOWN(10050) still
 * returned, so the caller read its own garbage as the
 * accepted-address length, same optional-out pattern
 * phases263-283 fixed. NULL and a readable 4-byte out are
 * exact prior; a non-NULL unreadable out is not ok and
 * must fail WSAEFAULT(10014), nothing written. */
static inline int ac4_metal_accept_len_ok(
        uint32_t lenp,int out_ok){
    return !lenp||out_ok; }
/* Phase285: recvfrom(s,buf,len,flags,from,fromlen) was a
 * generic WSA_FAIL (WS2_32 ordinal17): a non-NULL
 * unreadable arg5 fromlen was never checked and
 * WSAENETDOWN(10050) still returned, so the caller read
 * its own garbage as the sender-address length, same
 * optional-out pattern phases263-284 fixed. NULL and a
 * readable 4-byte out are exact prior; a non-NULL
 * unreadable out is not ok and must fail WSAEFAULT(10014),
 * nothing written. */
static inline int ac4_metal_recvfrom_len_ok(
        uint32_t lenp,int out_ok){
    return !lenp||out_ok; }
/* Phase286: WSARecvFrom(s,bufs,count,bytesRecvd,flags,
 * lpFrom,lpFromlen,...) bounded arg3 bytes-recvd in
 * phase279 but arg6 lpFromlen was never checked: a
 * non-NULL unreadable fromlen still returned
 * WSAENETDOWN(10050), caller garbage as sender-address
 * length, same optional-out pattern phases263-285 fixed.
 * NULL and a readable 4-byte out are exact prior; a
 * non-NULL unreadable out is not ok and must fail
 * WSAEFAULT(10014), nothing written. */
static inline int ac4_metal_wsa_recvfrom_fromlen_ok(
        uint32_t lenp,int out_ok){
    return !lenp||out_ok; }
/* Phase287: WSARecvFrom(s,bufs,count,bytesRecvd,lpFlags,
 * lpFrom,lpFromlen,...) bounded arg3 in phase279 and
 * arg6 in phase286 but arg4 lpFlags (in/out) was never
 * checked: a non-NULL unreadable lpFlags still returned
 * WSAENETDOWN(10050), caller garbage as receive flags,
 * same optional-out pattern phases263-286 fixed. NULL
 * and a readable 4-byte out are exact prior; a non-NULL
 * unreadable out is not ok and must fail
 * WSAEFAULT(10014), nothing written. */
static inline int ac4_metal_wsa_recvfrom_flags_ok(
        uint32_t flagsp,int out_ok){
    return !flagsp||out_ok; }
/* Phase288: select(nfds,read,write,except,timeval)
 * (WS2_32 ordinal18) read/wrote the 8-byte timeval only
 * if it fit guest memory; a non-NULL unreadable timeval
 * was silently ignored and timeout success (0) still
 * returned, so the caller read its own garbage as the
 * remaining time, same optional-out pattern phases
 * 263-287 fixed. NULL (block, capped exact prior) and a
 * readable 8-byte timeval are exact prior; a non-NULL
 * unreadable timeval is not ok and must fail
 * WSAEFAULT(10014), nothing written. */
static inline int ac4_metal_select_timeout_ok(
        uint32_t tvp,int out_ok){
    return !tvp||out_ok; }
/* Phase289: WSAIoctl(s,code,lpvInBuffer,cbInBuffer,
 * lpvOutBuffer,cbOutBuffer,lpcbBytesReturned,...)
 * bounded arg6 bytes-returned in phase280 but arg4/arg5
 * lpvOutBuffer/cbOutBuffer were never checked: a declared
 * output span that is NULL or does not fit guest memory
 * still returned WSAENETDOWN(10050), caller garbage as
 * the ioctl output, same optional-out pattern phases
 * 263-288 fixed. cbOutBuffer 0 (any pointer) and a fully
 * readable declared span are exact prior; a nonzero
 * declared span that does not fit is not ok and must
 * fail WSAEFAULT(10014), nothing written. */
static inline int ac4_metal_wsa_ioctl_outbuf_ok(
        uint32_t bufp,uint32_t cb,int out_ok){
    (void)bufp; return !cb||out_ok; }
/* Phase290: setsockopt(s,level,optname,optval,optlen)
 * was a generic WSA_FAIL: arg3/arg4 optval/optlen were
 * never checked, so a declared option span that is NULL
 * or does not fit guest memory still returned
 * WSAENETDOWN(10050) instead of WSAEFAULT, same span
 * pattern phase289 fixed in WSAIoctl. optlen 0 (any
 * pointer) and a fully readable declared span are exact
 * prior; a nonzero declared span that does not fit is
 * not ok and must fail WSAEFAULT(10014). */
static inline int ac4_metal_setsockopt_val_ok(
        uint32_t valp,uint32_t len,int out_ok){
    (void)valp; return !len||out_ok; }
/* Phase291: WSAIoctl(s,code,lpvInBuffer,cbInBuffer,
 * lpvOutBuffer,cbOutBuffer,lpcbBytesReturned,...)
 * bounded arg6 in phase280 and arg4/arg5 out span in
 * phase289, but arg2/arg3 lpvInBuffer/cbInBuffer were
 * never checked: a declared input span that is NULL or
 * does not fit guest memory still returned
 * WSAENETDOWN(10050) instead of WSAEFAULT, same span
 * pattern phases289-290 fixed. cbInBuffer 0 (any
 * pointer) and a fully readable declared span are exact
 * prior; a nonzero declared span that does not fit is
 * not ok and must fail WSAEFAULT(10014), nothing
 * written. */
static inline int ac4_metal_wsa_ioctl_inbuf_ok(
        uint32_t bufp,uint32_t cb,int out_ok){
    (void)bufp; return !cb||out_ok; }
/* Phase292: bind(s,addr,addrlen) was a generic WSA_FAIL
 * (WS2_32 ordinal2), so arg1/arg2 addr/addrlen were
 * never checked: a declared address span that is NULL
 * or does not fit guest memory still returned
 * WSAENETDOWN(10050) instead of WSAEFAULT, same span
 * pattern phases289-291 fixed. addrlen 0 (any pointer)
 * and a fully readable declared span are exact prior;
 * a nonzero declared span that does not fit is not ok
 * and must fail WSAEFAULT(10014), nothing written. */
static inline int ac4_metal_bind_addr_ok(
        uint32_t addrp,uint32_t len,int out_ok){
    (void)addrp; return !len||out_ok; }
/* Phase293: connect(s,addr,addrlen) was a generic
 * WSA_FAIL (WS2_32 ordinal4), so arg1/arg2 addr/addrlen
 * were never checked: a declared address span that is
 * NULL or does not fit guest memory still returned
 * WSAENETDOWN(10050) instead of WSAEFAULT, same span
 * pattern phases289-292 fixed. addrlen 0 (any pointer)
 * and a fully readable declared span are exact prior;
 * a nonzero declared span that does not fit is not ok
 * and must fail WSAEFAULT(10014), nothing written. */
static inline int ac4_metal_connect_addr_ok(
        uint32_t addrp,uint32_t len,int out_ok){
    (void)addrp; return !len||out_ok; }
/* Phase295: recv(s,buf,len,flags) was a generic
 * WSA_FAIL (WS2_32 ordinal16), so arg1/arg2 buf/len
 * were never checked: a declared buffer span that is
 * NULL or does not fit guest memory still returned
 * WSAENETDOWN(10050) instead of WSAEFAULT, same span
 * pattern phases289-294 fixed. len 0 (any pointer)
 * and a fully readable declared span are exact prior;
 * a nonzero declared span that does not fit is not ok
 * and must fail WSAEFAULT(10014), nothing written. */
static inline int ac4_metal_recv_buf_ok(
        uint32_t bufp,uint32_t len,int out_ok){
    (void)bufp; return !len||out_ok; }
/* Phase296: sendto(s,buf,len,flags,to,tolen) was a
 * generic WSA_FAIL (WS2_32 ordinal20), so arg1/arg2
 * buf/len were never checked: a declared buffer span
 * that is NULL or does not fit guest memory still
 * returned WSAENETDOWN(10050) instead of WSAEFAULT,
 * same span pattern phases289-295 fixed. len 0 (any
 * pointer) and a fully readable declared span are
 * exact prior; a nonzero declared span that does not
 * fit is not ok and must fail WSAEFAULT(10014),
 * nothing written. */
static inline int ac4_metal_sendto_buf_ok(
        uint32_t bufp,uint32_t len,int out_ok){
    (void)bufp; return !len||out_ok; }
/* Phase297: recvfrom(s,buf,len,flags,from,fromlen)
 * checked only arg5 fromlen (phase285), so arg1/arg2
 * buf/len were never checked: a declared buffer span
 * that is NULL or does not fit guest memory still
 * returned WSAENETDOWN(10050) instead of WSAEFAULT,
 * same span pattern phases289-296 fixed. len 0 (any
 * pointer) and a fully readable declared span are
 * exact prior; a nonzero declared span that does not
 * fit is not ok and must fail WSAEFAULT(10014),
 * nothing written. */
static inline int ac4_metal_recvfrom_buf_ok(
        uint32_t bufp,uint32_t len,int out_ok){
    (void)bufp; return !len||out_ok; }
/* Phase298: sendto(s,buf,len,flags,to,tolen) checked
 * only arg1/arg2 buf/len (phase296), so arg4/arg5
 * to/tolen were never checked: a declared destination
 * address span that is NULL or does not fit guest
 * memory still returned WSAENETDOWN(10050) instead of
 * WSAEFAULT, same span pattern phases289-297 fixed.
 * tolen 0 (any pointer, connected-socket form) and a
 * fully readable declared span are exact prior; a
 * nonzero declared span that does not fit is not ok
 * and must fail WSAEFAULT(10014), nothing written. */
static inline int ac4_metal_sendto_addr_ok(
        uint32_t addrp,uint32_t addrlen,int out_ok){
    (void)addrp; return !addrlen||out_ok; }
/* Phase299: WSASendTo(s,lpBuffers,dwBufferCount,
 * lpNumberOfBytesSent,dwFlags,lpTo,iToLen,...) checked
 * only arg3 lpNumberOfBytesSent (phase278), so arg5/arg6
 * lpTo/iToLen were never checked: a declared destination
 * address span that is NULL or does not fit guest memory
 * still returned WSAENETDOWN(10050) instead of WSAEFAULT,
 * same span pattern phases289-298 fixed. iToLen 0 (any
 * pointer) and a fully readable declared span are exact
 * prior; a nonzero declared span that does not fit is
 * not ok and must fail WSAEFAULT(10014), nothing written. */
static inline int ac4_metal_wsa_sendto_addr_ok(
        uint32_t addrp,uint32_t addrlen,int out_ok){
    (void)addrp; return !addrlen||out_ok; }
/* Phase300: WSASendTo(s,lpBuffers,dwBufferCount,...)
 * checked arg3 bytes-sent (phase278) and arg5/arg6 lpTo
 * span (phase299), but arg1/arg2 lpBuffers array (8-byte
 * WSABUF entries) was never checked: a declared array
 * that is NULL or does not fit guest memory still
 * returned WSAENETDOWN(10050) instead of WSAEFAULT, same
 * span pattern phases289-299 fixed. dwBufferCount 0 (any
 * pointer) and a fully readable declared array are exact
 * prior; a nonzero count whose array does not fit (incl
 * count*8 overflow, gated by caller) is not ok and must
 * fail WSAEFAULT(10014), nothing written. */
static inline int ac4_metal_wsa_sendto_buffers_ok(
        uint32_t count,int out_ok){
    return !count||out_ok; }
/* Phase301: WSARecvFrom(s,lpBuffers,dwBufferCount,
 * lpNumberOfBytesRecvd,lpFlags,lpFrom,lpFromlen,...)
 * checked arg3 (phase279), arg4 lpFlags (phase287) and
 * arg6 lpFromlen (phase286), but arg1/arg2 lpBuffers
 * array (8-byte WSABUF entries) was never checked: a
 * declared array that is NULL or does not fit guest
 * memory still returned WSAENETDOWN(10050) instead of
 * WSAEFAULT, same span pattern phases289-300 fixed.
 * dwBufferCount 0 (any pointer) and a fully readable
 * declared array are exact prior; a nonzero count whose
 * array does not fit (incl count*8 overflow, gated by
 * caller) is not ok and must fail WSAEFAULT(10014),
 * nothing written. */
static inline int ac4_metal_wsa_recvfrom_buffers_ok(
        uint32_t count,int out_ok){
    return !count||out_ok; }
/* Phase303: getsockopt(s,level,optname,optval,optlen)
 * checked arg4 optlen itself (phase281) but never the
 * declared arg3 optval span: when *optlen is nonzero, an
 * optval that is NULL or does not fit guest memory for
 * that many bytes still returned WSAENETDOWN(10050)
 * instead of WSAEFAULT, same span pattern phases289-302
 * fixed. NULL optlen (kept phase281), *optlen 0 (any
 * pointer) and a fully readable declared span are exact
 * prior; a nonzero declared span that does not fit is
 * not ok and must fail WSAEFAULT(10014), nothing
 * written. */
static inline int ac4_metal_getsockopt_val_ok(
        uint32_t lenp,uint32_t declared,int out_ok){
    return !lenp||!declared||out_ok; }
/* Phase304: accept(s,addr,addrlen) checked arg2 addrlen
 * itself (phase284) but never the declared arg1 addr
 * span: when *addrlen is nonzero, an addr that is NULL
 * or does not fit guest memory for that many bytes
 * still returned WSAENETDOWN(10050) instead of
 * WSAEFAULT, same span pattern phases289-303 fixed.
 * NULL addrlen (kept phase284), *addrlen 0 (any
 * pointer) and a fully readable declared span are exact
 * prior; a nonzero declared span that does not fit is
 * not ok and must fail WSAEFAULT(10014), nothing
 * written. */
static inline int ac4_metal_accept_addr_ok(
        uint32_t lenp,uint32_t declared,int out_ok){
    return !lenp||!declared||out_ok; }
/* Phase305: getpeername(s,name,namelen) checked arg2
 * namelen itself (phase283) but never the declared arg1
 * name span: when *namelen is nonzero, a name that is
 * NULL or does not fit guest memory for that many bytes
 * still returned WSAENETDOWN(10050) instead of
 * WSAEFAULT, same span pattern phases289-304 fixed.
 * NULL namelen (kept phase283), *namelen 0 (any
 * pointer) and a fully readable declared span are exact
 * prior; a nonzero declared span that does not fit is
 * not ok and must fail WSAEFAULT(10014), nothing
 * written. */
static inline int ac4_metal_getpeername_name_ok(
        uint32_t lenp,uint32_t declared,int out_ok){
    return !lenp||!declared||out_ok; }
/* Phase306: getsockname(s,name,namelen) checked arg2
 * namelen itself (phase282) but never the declared arg1
 * name span: when *namelen is nonzero, a name that is
 * NULL or does not fit guest memory for that many bytes
 * still returned WSAENETDOWN(10050) instead of
 * WSAEFAULT, same span pattern phases289-305 fixed.
 * NULL namelen (kept phase282), *namelen 0 (any
 * pointer) and a fully readable declared span are exact
 * prior; a nonzero declared span that does not fit is
 * not ok and must fail WSAEFAULT(10014), nothing
 * written. */
static inline int ac4_metal_getsockname_name_ok(
        uint32_t lenp,uint32_t declared,int out_ok){
    return !lenp||!declared||out_ok; }
/* Phase307: recvfrom(s,buf,len,flags,from,fromlen)
 * (WS2_32 ordinal17) and WSARecvFrom(...,lpFrom,
 * lpFromlen,...) checked the fromlen pointer itself
 * (phases285/286) but never the declared from span:
 * when *fromlen is nonzero, a from that is NULL or
 * does not fit guest memory for that many bytes still
 * returned WSAENETDOWN(10050) instead of WSAEFAULT,
 * same span pattern phases289-306 fixed. NULL fromlen
 * (kept phases285/286), *fromlen 0 (any pointer) and a
 * fully readable declared span are exact prior; a
 * nonzero declared span that does not fit is not ok
 * and must fail WSAEFAULT(10014), nothing written. */
static inline int ac4_metal_recvfrom_from_ok(
        uint32_t lenp,uint32_t declared,int out_ok){
    return !lenp||!declared||out_ok; }
/* Phase308: WSASendTo/WSARecvFrom checked the lpBuffers
 * array itself (phases300/301) but never each WSABUF
 * entry's declared buf span (len at +0, buf at +4): an
 * entry whose len is nonzero and whose buf is NULL or
 * does not fit guest memory for that many bytes still
 * returned WSAENETDOWN(10050) instead of WSAEFAULT,
 * same span pattern phases289-307 fixed. Entry len 0
 * (any pointer) and a fully readable declared span are
 * exact prior; a nonzero declared span that does not
 * fit is not ok and must fail WSAEFAULT(10014),
 * nothing written. */
static inline int ac4_metal_wsa_buf_entry_ok(
        uint32_t len,int out_ok){
    return !len||out_ok; }
/* Phase309: WSAIoctl/WSASendTo/WSARecvFrom never
 * checked arg7 lpOverlapped: a non-NULL overlapped
 * pointer whose first word does not fit guest memory
 * still returned WSAENETDOWN(10050) instead of
 * WSAEFAULT, same optional-pointer pattern phase302
 * fixed for WSAGetOverlappedResult arg1. NULL (exact
 * prior synchronous form) and a readable first word
 * are exact prior; non-NULL unreadable is not ok and
 * must fail WSAEFAULT(10014), nothing written. */
static inline int ac4_metal_wsa_overlapped_arg_ok(
        uint32_t ptr,int readable){
    return !ptr||readable; }
/* Phase310: WSASocketA(af,type,protocol,lpProtocolInfo,
 * g,dwFlags) never checked arg3 lpProtocolInfo: a
 * non-NULL protocol-info pointer whose first word does
 * not fit guest memory still returned WSAENETDOWN(10050)
 * instead of WSAEFAULT, same optional-pointer pattern
 * phase309 fixed for arg7 lpOverlapped. NULL (exact
 * prior create-from-af/type/protocol form) and a
 * readable first word are exact prior; non-NULL
 * unreadable is not ok and must fail WSAEFAULT(10014),
 * nothing written. */
static inline int ac4_metal_wsa_socket_protoinfo_ok(
        uint32_t ptr,int readable){
    return !ptr||readable; }
/* Phase311: gethostbyname (WS2_32 ordinal52) never
 * checked arg0 name: gstr fails on a non-NULL name
 * outside guest memory, leaving name empty, which the
 * local test then treated as localhost and returned a
 * hostent success instead of WSAEFAULT, same optional-
 * pointer pattern phase310 fixed. NULL (exact prior
 * local form) and a readable first byte are exact
 * prior; non-NULL unreadable is not ok and must fail
 * WSAEFAULT(10014) returning NULL, nothing written. */
static inline int ac4_metal_gethostbyname_name_ok(
        uint32_t ptr,int readable){
    return !ptr||readable; }
/* Phase354: gethostbyname never distinguished an
 * EMPTY name string from a NULL name: name stayed
 * empty, the local test (!name[0]) passed and a
 * hostent success returned, although the documented
 * name parameter is a host name or dotted-address
 * string and an empty string is neither, failing
 * WSAHOST_NOT_FOUND(11001), same class as the
 * phase349 empty getaddrinfo node. A NULL name
 * (exact prior local form) and any non-empty name
 * are exact prior; a present-but-empty name is
 * not ok and must fail 11001 returning NULL. */
static inline int ac4_metal_gethostbyname_name_value_ok(
        int has_name,int name_is_empty){
    return !has_name||!name_is_empty; }
/* Phase312: getaddrinfo(node,service,hints,res) never
 * checked arg0 node: gstr fails on a non-NULL node
 * outside guest memory, leaving node empty, which the
 * local test then treated as localhost and returned a
 * loopback addrinfo success instead of WSAEFAULT, same
 * optional-pointer pattern phase311 fixed. NULL (exact
 * prior local form) and a readable first byte are exact
 * prior; non-NULL unreadable is not ok and must fail
 * WSAEFAULT(10014), nothing written (not even *res). */
static inline int ac4_metal_getaddrinfo_node_ok(
        uint32_t ptr,int readable){
    return !ptr||readable; }
/* Phase313: getaddrinfo(node,service,hints,res) checked
 * arg0 node (phase312) but never arg1 service: gstr
 * fails on a non-NULL service outside guest memory,
 * leaving svc empty, atoi gives port 0, and a loopback
 * addrinfo success returned instead of WSAEFAULT, same
 * optional-pointer pattern phase312 fixed. NULL (exact
 * prior no-service form) and a readable first byte are
 * exact prior; non-NULL unreadable is not ok and must
 * fail WSAEFAULT(10014), nothing written (not *res). */
static inline int ac4_metal_getaddrinfo_service_ok(
        uint32_t ptr,int readable){
    return !ptr||readable; }
/* Phase314: getaddrinfo(node,service,hints,res) checked
 * arg0 node (phase312) and arg1 service (phase313) but
 * never arg2 hints: a non-NULL hints whose first word
 * (ai_flags) does not fit guest memory fell through the
 * per-field gok fallbacks to default flags/socktype/
 * protocol and a loopback addrinfo success returned
 * instead of WSAEFAULT, same optional-pointer pattern
 * phase313 fixed. NULL (exact prior no-hints form) and
 * a readable first word are exact prior (later fields
 * keep their per-field fallbacks); non-NULL unreadable
 * is not ok and must fail WSAEFAULT(10014), nothing
 * written (not even *res). */
static inline int ac4_metal_getaddrinfo_hints_ok(
        uint32_t ptr,int readable){
    return !ptr||readable; }
/* Phase315: getaddrinfo(node,service,hints,res) checked
 * arg0-arg2 (phases312-314) but never arg3 res, the
 * required result out-pointer: a NULL res or one whose
 * 4-byte slot does not fit guest memory fell through to
 * the phase164 fallback and returned 11001
 * (EAI_NONAME class) after allocating, instead of
 * WSAEFAULT for a bad required out, same required-out
 * pattern earlier phases fixed. A readable 4-byte slot
 * is exact prior (local success / remote 11001 with
 * *res written); NULL/unreadable is not ok and must
 * fail WSAEFAULT(10014) before any write or alloc. */
static inline int ac4_metal_getaddrinfo_res_ok(
        uint32_t ptr,int readable){
    return ptr&&readable; }
/* Phase316: getnameinfo(sa,salen,host,hostlen,serv,
 * servlen,flags) never distinguished a bad arg0 sa:
 * NULL or a 16-byte sockaddr not fitting guest memory
 * returned 11001 (EAI_NONAME class) after clearing
 * the host/serv buffers, instead of WSAEFAULT for a
 * bad required in-pointer, same required-pointer
 * pattern phase315 fixed. A readable 16-byte sa is
 * exact prior (AF_INET numeric success, other family
 * 11001 with buffers cleared); NULL/unreadable is
 * not ok and must fail WSAEFAULT(10014) before any
 * write. */
static inline int ac4_metal_getnameinfo_sa_ok(
        uint32_t ptr,int readable){
    return ptr&&readable; }
/* Phase317: getnameinfo(sa,salen,host,hostlen,serv,
 * servlen,flags) checked arg0 sa (phase316) and the
 * formatted host string fit (phase170), but never the
 * declared arg2/arg3 host span before clearing buffers:
 * a NULL host or a hostlen span not fitting guest memory
 * could clear serv first, write a partial host prefix at
 * the guest edge, then return 11001 for a non-AF_INET sa
 * or WSAEFAULT only after those writes. hostlen 0 (any
 * pointer) and a fully readable declared span are exact
 * prior; a nonzero declared span that does not fit is
 * not ok and must fail WSAEFAULT(10014) before any
 * write. */
static inline int ac4_metal_getnameinfo_host_ok(
        uint32_t ptr,uint32_t len,int readable){
    return !len||(ptr&&readable); }
/* Phase318: getnameinfo checked arg0 sa (phase316),
 * the declared arg2/arg3 host span (phase317) and
 * the formatted serv string fit (phase170), but
 * never the declared arg4/arg5 serv span before
 * clearing buffers: a NULL serv or a servlen span
 * not fitting guest memory could clear host first,
 * write a partial serv prefix at the guest edge,
 * then return 11001 for a non-AF_INET sa or
 * WSAEFAULT only after those writes. servlen 0
 * (any pointer) and a fully readable declared
 * span are exact prior; a nonzero declared span
 * that does not fit is not ok and must fail
 * WSAEFAULT(10014) before any write. */
static inline int ac4_metal_getnameinfo_serv_ok(
        uint32_t ptr,uint32_t len,int readable){
    return !len||(ptr&&readable); }
/* Phase319: getnameinfo checked arg0 sa (phase316)
 * and the declared arg2/arg3 host and arg4/arg5
 * serv spans (phases317-318), but never that at
 * least one output buffer was requested: with
 * hostlen 0 and servlen 0 it cleared nothing,
 * formatted the address and returned success 0,
 * although at least one of the node/service
 * buffers must be non-NULL. Either length nonzero
 * is exact prior; both zero is not ok and must
 * fail WSAEINVAL(10022) before any write. */
static inline int ac4_metal_getnameinfo_outs_ok(
        uint32_t hostlen,uint32_t servlen){
    return hostlen||servlen; }
/* Phase320: getnameinfo checked arg0 sa (phase316),
 * the declared host/serv spans (phases317-318) and
 * that an output was requested (phase319), but never
 * arg1 salen: it was ignored, so a declared length
 * below sizeof(sockaddr_in)=16 (even 0) still read
 * family/port/address from the 16-byte sa, cleared
 * and wrote host/serv and returned success 0 (or
 * 11001) from bytes beyond the declared sockaddr.
 * salen>=16 (sockaddr_in/in6/storage) is exact
 * prior; salen<16 is not ok and must fail
 * WSAEINVAL(10022) before any write. */
static inline int ac4_metal_getnameinfo_salen_ok(
        uint32_t salen){
    return salen>=16; }
/* Phase321: getnameinfo checked arg0 sa (phase316),
 * the declared host/serv spans (phases317-318), that
 * an output was requested (phase319) and arg1 salen
 * (phase320), but never arg6 flags: it was ignored,
 * so unknown flag bits still cleared/wrote host/serv
 * and returned success 0 (or 11001). Documented
 * NI_* flags are NOFQDN 0x01, NUMERICHOST 0x02,
 * NAMEREQD 0x04, NUMERICSERV 0x08 and DGRAM 0x10;
 * any subset (mask 0x1f) is exact prior, unknown
 * bits are not ok and must fail WSAEINVAL(10022)
 * before any write. */
static inline int ac4_metal_getnameinfo_flags_ok(
        uint32_t flags){
    return !(flags&~0x1fu); }
/* Phase322: getaddrinfo(node,service,hints,res)
 * checked each pointer (phases312-315) but never
 * that at least one of node/service was given:
 * with both NULL, node stayed empty, the local test
 * passed and a loopback success (port 0) returned,
 * although at least one of the two must be
 * non-NULL. Either pointer given is exact prior;
 * both NULL is not ok and must fail 11001
 * (EAI_NONAME class, same as the remote path)
 * with *res cleared, before any alloc. */
static inline int ac4_metal_getaddrinfo_node_service_ok(
        uint32_t node,uint32_t service){
    return node||service; }
/* Phase323: WSAStartup(wVersionRequested,lpWSAData)
 * (WS2_32 ordinal115) only rejected major>2 or
 * 2.minor>2, so version 0.x (and 1.2+) was accepted,
 * the refcount bumped and success returned, although
 * the documented requested versions are 1.0/1.1 and
 * 2.0/2.1/2.2 (MAKEWORD(minor,major)). A documented
 * version is exact prior; anything else is not ok
 * and must fail WSAVERNOTSUPPORTED(10092) with no
 * refcount bump (WSADATA wVersion already written
 * as the highest supported 2.2, exact prior). */
static inline int ac4_metal_wsa_version_ok(
        uint32_t want){
    uint32_t major=want&0xffu,minor=(want>>8)&0xffu;
    return (major==1u&&minor<=1u)||
           (major==2u&&minor<=2u); }
/* Phase324: closesocket(s) (WS2_32 ordinal3) never
 * checked Winsock initialisation, unlike socket and
 * the other socket ops (wsa_ready): before any
 * successful WSAStartup (or after the last
 * WSACleanup) it returned WSAENOTSOCK(10038),
 * although the documented error then is
 * WSANOTINITIALISED(10093). A positive startup
 * refcount is exact prior (still WSAENOTSOCK, no
 * socket ever created offline); zero/negative is
 * not ok and must fail WSANOTINITIALISED. */
static inline int ac4_metal_closesocket_ready_ok(
        int refcount){
    return refcount>0; }
/* Phase326: getaddrinfo(node,service,hints,res)
 * checked each pointer (phases312-315) and that at
 * least one of node/service was given (phase322),
 * but never Winsock initialisation, unlike
 * gethostbyname and the other socket ops
 * (wsa_ready): before any successful WSAStartup
 * (or after the last WSACleanup) it wrote *res,
 * allocated and returned a loopback success (or
 * 11001), although the documented error then is
 * WSANOTINITIALISED(10093). A positive startup
 * refcount is exact prior; zero/negative is not
 * ok and must fail WSANOTINITIALISED before any
 * write/alloc (pointer checks keep precedence). */
static inline int ac4_metal_getaddrinfo_ready_ok(
        int refcount){
    return refcount>0; }
/* Phase327: getnameinfo(sa,salen,host,hostlen,serv,
 * servlen,flags) checked sa/host/serv/outs/salen/
 * flags (phases316-321) but never Winsock
 * initialisation, unlike getaddrinfo (phase326) and
 * the other socket ops (wsa_ready): before any
 * successful WSAStartup (or after the last
 * WSACleanup) it cleared/wrote host/serv and
 * returned success 0 (or 11001), although the
 * documented error then is WSANOTINITIALISED(10093).
 * A positive startup refcount is exact prior;
 * zero/negative is not ok and must fail
 * WSANOTINITIALISED before any write (pointer and
 * argument checks keep precedence). */
static inline int ac4_metal_getnameinfo_ready_ok(
        int refcount){
    return refcount>0; }
/* Phase328: WSACloseEvent(hEvent) never checked
 * Winsock initialisation, unlike WSACreateEvent
 * (phase325) and the other socket ops (wsa_ready):
 * before any successful WSAStartup (or after the
 * last WSACleanup) it still closed a live event and
 * returned TRUE (or WSAEINVAL for a bad handle),
 * although the documented error then is
 * WSANOTINITIALISED(10093). A positive startup
 * refcount is exact prior; zero/negative is not ok
 * and must fail WSANOTINITIALISED closing nothing. */
static inline int ac4_metal_wsa_close_event_ready_ok(
        int refcount){
    return refcount>0; }
/* Phase330: WSAWaitForMultipleEvents never checked
 * Winsock initialisation, unlike WSACreateEvent
 * (phase325), WSACloseEvent (phase328),
 * WSAResetEvent (phase329) and the other socket
 * ops (wsa_ready): before any successful
 * WSAStartup (or after the last WSACleanup) it
 * still validated the event array and returned
 * WAIT_TIMEOUT (258) after sleeping, or
 * WSAEINVAL for a bad array/handle, although the
 * documented error then is WSANOTINITIALISED
 * (10093) with WSA_WAIT_FAILED. A positive
 * startup refcount is exact prior; zero/negative
 * is not ok and must fail WSANOTINITIALISED
 * without waiting. */
static inline int ac4_metal_wsa_wait_events_ready_ok(
        int refcount){
    return refcount>0; }
/* Phase331: WSAGetOverlappedResult never checked
 * Winsock initialisation, unlike WSAIoctl and the
 * other socket ops (wsa_ready): before any
 * successful WSAStartup (or after the last
 * WSACleanup) it still wrote both outs and
 * returned FALSE/WSA_IO_INCOMPLETE(996) (bad
 * pointers WSAEFAULT, phases277/302 keep
 * precedence), although the documented error
 * then is WSANOTINITIALISED(10093). A positive
 * startup refcount is exact prior; zero/negative
 * is not ok and must fail WSANOTINITIALISED
 * writing nothing. */
static inline int ac4_metal_wsa_overlapped_ready_ok(
        int refcount){
    return refcount>0; }
/* Phase332: WSASendTo/WSARecvFrom wrote the
 * bytes-sent/received zero BEFORE wsa_ready, so
 * before any successful WSAStartup (or after the
 * last WSACleanup) the out was still written and
 * only then WSANOTINITIALISED(10093) returned
 * (pointer checks phases278-309 keep precedence),
 * although nothing may be written then. A
 * positive startup refcount is exact prior;
 * zero/negative is not ok and must fail
 * WSANOTINITIALISED writing nothing. */
static inline int ac4_metal_wsa_sendrecv_ready_ok(
        int refcount){
    return refcount>0; }
/* Phase333: freeaddrinfo never checked Winsock
 * initialisation, unlike getaddrinfo (phase326)
 * and the other socket ops (wsa_ready): before
 * any successful WSAStartup (or after the last
 * WSACleanup) it silently succeeded with a stale
 * last-error, although the documented error then
 * is WSANOTINITIALISED(10093) via WSAGetLastError
 * (void return kept). A positive startup refcount
 * is exact prior; zero/negative is not ok and
 * must set WSANOTINITIALISED. */
static inline int ac4_metal_freeaddrinfo_ready_ok(
        int refcount){
    return refcount>0; }
/* Phase334: select never checked the sign of its
 * timeval: a negative tv_sec or tv_usec was treated
 * as an already-expired timeout, the timeval was
 * zeroed and success 0 returned, although the
 * documented error for a negative timeout value is
 * WSAEINVAL(10022). Non-negative sec/usec is exact
 * prior; either negative is not ok and must fail
 * WSAEINVAL before any write or sleep. */
static inline int ac4_metal_select_timeout_value_ok(
        int32_t sec,int32_t usec){
    return sec>=0&&usec>=0; }
/* Phase335: getaddrinfo never checked hints
 * ai_family: a hints family other than AF_UNSPEC(0)
 * or AF_INET(2) (e.g. AF_INET6) still returned an
 * AF_INET loopback success, although this offline
 * shim can only produce AF_INET results and the
 * documented error for an unsupported family is
 * EAI_FAMILY/WSAEAFNOSUPPORT(10047). No hints, an
 * unreadable ai_family word, AF_UNSPEC and AF_INET
 * are exact prior; any other readable family is
 * not ok and must fail 10047 before any alloc. */
static inline int ac4_metal_getaddrinfo_family_ok(
        int32_t family){
    return family==0||family==2; }
/* Phase336: getaddrinfo never checked hints
 * ai_socktype: a hints socktype outside the
 * documented set (0 unspecified, SOCK_STREAM 1,
 * SOCK_DGRAM 2, SOCK_RAW 3, SOCK_RDM 4,
 * SOCK_SEQPACKET 5) was copied into the result
 * and a loopback success returned, although the
 * documented error for an unsupported socket
 * type is EAI_SOCKTYPE/WSAESOCKTNOSUPPORT
 * (10044). No hints, an unreadable ai_socktype
 * word and documented socktypes are exact
 * prior; any other readable socktype is not ok
 * and must fail 10044 before any alloc. */
static inline int ac4_metal_getaddrinfo_socktype_ok(
        int32_t socktype){
    return socktype>=0&&socktype<=5; }
/* Phase337: shutdown(s,how) never checked how:
 * a how outside the documented SD_RECEIVE(0),
 * SD_SEND(1), SD_BOTH(2) still returned
 * WSAENETDOWN, although the documented error
 * for an invalid how is WSAEINVAL(10022).
 * Documented how values are exact prior; any
 * other how is not ok and must fail WSAEINVAL
 * (initialisation check keeps precedence). */
static inline int ac4_metal_shutdown_how_ok(
        int32_t how){
    return how>=0&&how<=2; }
/* Phase338: getaddrinfo never checked hints
 * ai_protocol: a hints protocol outside the IP
 * protocol-number range 0..255 (0 unspecified,
 * IPPROTO_TCP 6, IPPROTO_UDP 17, IPPROTO_RAW
 * 255) was copied into the result and a loopback
 * success returned, although the documented
 * error for an unsupported protocol is
 * WSAEPROTONOSUPPORT(10043). No hints, an
 * unreadable ai_protocol word and protocols
 * 0..255 are exact prior; any other readable
 * protocol is not ok and must fail 10043
 * before any alloc. */
static inline int ac4_metal_getaddrinfo_protocol_ok(
        int32_t protocol){
    return protocol>=0&&protocol<=255; }
/* Phase339: getaddrinfo never checked hints
 * ai_flags: unknown flag bits (outside the
 * documented AI_* mask 0xfcd0f: PASSIVE 0x01,
 * CANONNAME 0x02, NUMERICHOST 0x04,
 * NUMERICSERV 0x08 (phase347 added it: documented
 * but left out of the phase339/345 mask, so the
 * flags check rejected it 10022 before the
 * phase343 numeric-service handling could run,
 * making that handling unreachable), ALL 0x0100,
 * ADDRCONFIG 0x0400, V4MAPPED 0x0800,
 * NON_AUTHORITATIVE 0x4000, SECURE 0x8000,
 * RETURN_PREFERRED_NAMES 0x10000, FQDN
 * 0x20000, FILESERVER 0x40000,
 * DISABLE_IDN_ENCODING 0x80000; phase345 added
 * the last bit, documented in the Microsoft
 * ADDRINFO ai_flags table (Windows 8+) but left
 * out of the phase339 mask, so a documented flag
 * was rejected EAI_BADFLAGS instead of keeping
 * prior flow), and FQDN set
 * together with CANONNAME, were copied into the
 * result and a loopback success returned,
 * although the documented error is
 * EAI_BADFLAGS/WSAEINVAL(10022). No hints, an
 * unreadable ai_flags word and documented flag
 * combinations are exact prior; any other
 * readable flags are not ok and must fail 10022
 * before any alloc. */
static inline int ac4_metal_getaddrinfo_flags_ok(
        int32_t flags){
    return !(flags&~0xfcd0f)&&
           !((flags&0x20000)&&(flags&0x02)); }
/* Phase340: getaddrinfo never checked the hints
 * tail fields ai_addrlen/ai_canonname/ai_addr/
 * ai_next, which the documented hints contract
 * requires to be zero/NULL; nonzero values were
 * ignored and a loopback success returned,
 * although the documented error is
 * EAI_BADFLAGS/WSAEINVAL(10022). No hints, a
 * hints tail not fully readable and an all-zero
 * tail are exact prior; any other readable tail
 * is not ok and must fail 10022 before alloc. */
static inline int ac4_metal_getaddrinfo_tail_ok(
        uint32_t addrlen,uint32_t canonname,
        uint32_t addr,uint32_t next){
    return !addrlen&&!canonname&&!addr&&!next; }
/* Phase341: getaddrinfo never checked AI_CANONNAME
 * (0x02) / AI_FQDN (0x20000) against a NULL node:
 * with node NULL and a service given, node stayed
 * empty, the local test passed and loopback success
 * returned, although Microsoft getaddrinfo docs say
 * pNodeName cannot be NULL when either bit is set
 * and the call fails WSANO_RECOVERY(11003). A node
 * given, no hints, an unreadable ai_flags word and
 * flags without either bit are exact prior (both
 * node+service NULL keeps phase322 precedence); any
 * other readable flags are not ok and must fail
 * 11003 before any alloc. */
static inline int ac4_metal_getaddrinfo_canon_node_ok(
        int32_t flags,int has_node){
    return has_node||!(flags&0x20002); }
/* Phase342: getaddrinfo never checked AI_NUMERICHOST
 * (0x04) against the node: with the bit set and node
 * NULL, empty or a name like "localhost", the local
 * test passed and loopback success returned, although
 * Microsoft docs say pNodeName must contain a
 * non-NULL numeric host address string when the bit
 * is set, otherwise EAI_NONAME/WSAHOST_NOT_FOUND
 * (11001) is returned and no name resolution is
 * called. No hints, an unreadable ai_flags word,
 * flags without the bit and a numeric node are exact
 * prior; any other readable flags are not ok and
 * must fail 11001 before any alloc. */
static inline int ac4_metal_getaddrinfo_numeric_host_ok(
        int32_t flags,int has_node,int node_is_numeric){
    return !(flags&0x04)||(has_node&&node_is_numeric); }
/* Phase343: getaddrinfo never checked AI_NUMERICSERV
 * (0x08) against the service: with the bit set and
 * service NULL, empty or a name like "http", atoi
 * supplied port 0 and loopback success returned,
 * although Microsoft docs say pServiceName must
 * contain a non-NULL numeric port number when the
 * bit is set, otherwise EAI_NONAME/
 * WSAHOST_NOT_FOUND(11001) is returned and no name
 * resolution is called. No hints, an unreadable
 * ai_flags word, flags without the bit and a
 * numeric service are exact prior; any other
 * readable flags are not ok and must fail 11001
 * before any alloc. */
static inline int ac4_metal_getaddrinfo_numeric_serv_ok(
        int32_t flags,int has_service,
        int service_is_numeric){
    return !(flags&0x08)||
           (has_service&&service_is_numeric); }
/* Phase344: getaddrinfo never range-checked a numeric
 * service: an all-digits port above 65535 went through
 * atoi and the uint16_t cast wrapped it (65536 became
 * port 0, 99999 became 34463) and loopback success
 * returned, although a port number is 0..65535 and an
 * out-of-range numeric service is EAI_NONAME/
 * WSAHOST_NOT_FOUND(11001). A non-numeric service
 * (name lookup, exact prior) and a numeric value in
 * 0..65535 are exact prior; a numeric value above
 * 65535 is not ok and must fail 11001 before any
 * alloc. The caller caps accumulation above 65535 so
 * long digit strings cannot overflow. */
static inline int ac4_metal_getaddrinfo_port_ok(
        int service_is_numeric,int32_t port_value){
    return !service_is_numeric||
           (port_value>=0&&port_value<=65535); }
/* Phase346: getaddrinfo never honoured AI_PASSIVE
 * (0x01) with a NULL node: node stayed empty, the
 * local test passed and the loopback address
 * 127.0.0.1 was returned, although Microsoft docs
 * say a NULL pNodeName with AI_PASSIVE set returns
 * the wildcard address 0.0.0.0 (INADDR_ANY) for a
 * listening socket, while NULL without the bit
 * returns loopback. A node given (including empty),
 * no hints, an unreadable ai_flags word and flags
 * without the bit are exact prior; only readable
 * flags with the bit and a NULL node select the
 * wildcard address. */
static inline int ac4_metal_getaddrinfo_passive_wildcard(
        int32_t flags,int has_node){
    return !has_node&&(flags&0x01); }
/* Phase348: getaddrinfo never resolved a service
 * NAME: Microsoft docs say pServiceName may be a
 * service name alias for a port number (\"http\" is
 * an alias for port 80, values in the Windows
 * services file), but the shim ran atoi on every
 * service string, so \"http\"/\"https\"/\"domain\"
 * all returned loopback success with port 0.
 * Numeric and NULL services are exact prior; a
 * known documented alias now returns its port.
 * Unknown names return -1 here and keep the exact
 * prior flow in the caller (not rejected yet). */
static inline int ac4_metal_getaddrinfo_service_name_port(
        const char *name){
    static const struct { const char *name; int port; }
    services[]={
        {"echo",7},{"discard",9},{"daytime",13},
        {"ftp",21},{"ssh",22},{"telnet",23},
        {"smtp",25},{"domain",53},{"bootps",67},
        {"bootpc",68},{"tftp",69},{"gopher",70},
        {"finger",79},{"http",80},{"kerberos",88},
        {"pop3",110},{"ntp",123},{"imap",143},
        {"snmp",161},{"ldap",389},{"https",443},
        {"microsoft-ds",445},{"submission",587},
        {"ldaps",636},{"imaps",993},{"pop3s",995},
        {"socks",1080},{"mysql",3306},{"rdp",3389} };
    if(!name||!name[0]) return -1;
    for(size_t i=0;i<sizeof services/sizeof services[0];i++){
        const char *a=name,*b=services[i].name;
        while(*a&&*b){
            char ca=*a,cb=*b;
            if(ca>='A'&&ca<='Z') ca=(char)(ca-'A'+'a');
            if(cb>='A'&&cb<='Z') cb=(char)(cb-'A'+'a');
            if(ca!=cb) break;
            a++; b++; }
        if(!*a&&!*b) return services[i].port; }
    return -1; }
/* Phase349: getaddrinfo never distinguished an
 * EMPTY node string from a NULL node: node stayed
 * empty, the local test (!node[0]) passed and a
 * loopback success returned, although Microsoft
 * docs give the NULL pNodeName its special
 * loopback/wildcard meaning and an empty string
 * is a host name that does not resolve, failing
 * EAI_NONAME/WSAHOST_NOT_FOUND(11001). A NULL
 * node and any non-empty node are exact prior;
 * a present-but-empty node is not ok and must
 * fail 11001 before any alloc. */
static inline int ac4_metal_getaddrinfo_node_name_ok(
        int has_node,int node_is_empty){
    return !has_node||!node_is_empty; }
/* Phase350: getaddrinfo never distinguished an
 * EMPTY service string from a NULL service: svc
 * stayed empty, atoi supplied port 0 and a
 * loopback success returned, although Microsoft
 * docs make pServiceName either a service name
 * alias from the services file or a port number
 * string, with only a NULL meaning not provided;
 * an empty string is neither and does not
 * resolve, failing EAI_NONAME/WSAHOST_NOT_FOUND
 * (11001), same class as the phase349 empty node.
 * A NULL service and any non-empty service are
 * exact prior; a present-but-empty service is
 * not ok and must fail 11001 before any alloc. */
static inline int ac4_metal_getaddrinfo_service_name_ok(
        int has_service,int service_is_empty){
    return !has_service||!service_is_empty; }
/* Phase351: getaddrinfo never bounded a service
 * string starting with '-': it is not all-digits
 * so the phase344 range check passed it, no
 * documented alias begins with '-', atoi("-1")
 * gave -1 and the uint16_t cast wrapped it to
 * port 65535 with a loopback success returned,
 * although Microsoft docs make pServiceName
 * either a service name alias from the services
 * file or a (non-negative) port number string;
 * a leading '-' is neither and does not resolve,
 * failing EAI_NONAME/WSAHOST_NOT_FOUND(11001),
 * same class as the phase344/349/350 bounds.
 * A NULL service and any service not starting
 * with '-' are exact prior; a present service
 * starting with '-' is not ok and must fail
 * 11001 before any alloc. */
static inline int ac4_metal_getaddrinfo_service_sign_ok(
        int has_service,int service_starts_dash){
    return !has_service||!service_starts_dash; }
/* Phase352: getaddrinfo always published an
 * ai_canonname string in the result, although
 * Microsoft docs make ai_canonname valid only
 * when AI_CANONNAME(0x02) or AI_FQDN(0x20000)
 * is set in the hints ai_flags; without either
 * bit (including no hints at all) the member
 * is NULL. The canonical name is wanted only
 * with readable hints carrying one of those
 * bits; every other success keeps its exact
 * prior address/port/flags with ai_canonname
 * now NULL as documented.*/
static inline int ac4_metal_getaddrinfo_canonname_wanted(
        int has_hints,unsigned int flags){
    return has_hints&&((flags&0x20002u)!=0); }
/* Phase353: getnameinfo always formatted the
 * service as a numeric port string, although
 * Microsoft docs make NI_NUMERICSERV(0x08) the
 * bit that requests the numeric form; without
 * it the service name from the services file is
 * returned when the port has one (the reverse
 * of the phase348 alias table, e.g. 80="http"),
 * with NI_DGRAM(0x10) selecting the UDP entry
 * instead of the default TCP entry. With
 * NI_NUMERICSERV set, or for a port with no
 * documented name for that protocol, NULL here
 * keeps the exact prior numeric string. */
static inline const char *ac4_metal_getnameinfo_service_name(
        unsigned int port,unsigned int flags){
    static const struct { const char *name; int port;
        int tcp; int udp; } services[]={
        {"echo",7,1,1},{"discard",9,1,1},
        {"daytime",13,1,1},{"ftp",21,1,0},
        {"ssh",22,1,1},{"telnet",23,1,0},
        {"smtp",25,1,0},{"domain",53,1,1},
        {"bootps",67,0,1},{"bootpc",68,0,1},
        {"tftp",69,0,1},{"gopher",70,1,0},
        {"finger",79,1,0},{"http",80,1,1},
        {"kerberos",88,1,1},{"pop3",110,1,0},
        {"ntp",123,0,1},{"imap",143,1,0},
        {"snmp",161,0,1},{"ldap",389,1,1},
        {"https",443,1,1},{"microsoft-ds",445,1,1},
        {"submission",587,1,0},{"ldaps",636,1,1},
        {"imaps",993,1,0},{"pop3s",995,1,0},
        {"socks",1080,1,0},{"mysql",3306,1,0},
        {"rdp",3389,1,1} };
    if(flags&0x08u) return NULL; /* NI_NUMERICSERV */
    for(size_t i=0;i<sizeof services/sizeof services[0];i++)
        if((unsigned int)services[i].port==port&&
           ((flags&0x10u)?services[i].udp:services[i].tcp))
            return services[i].name;
    return NULL; }
/* Phase329: WSAResetEvent(hEvent) never checked
 * Winsock initialisation, unlike WSACreateEvent
 * (phase325), WSACloseEvent (phase328) and the
 * other socket ops (wsa_ready): before any
 * successful WSAStartup (or after the last
 * WSACleanup) it still reset a live event and
 * returned TRUE (or WSAEINVAL for a bad handle),
 * although the documented error then is
 * WSANOTINITIALISED(10093). A positive startup
 * refcount is exact prior; zero/negative is not ok
 * and must fail WSANOTINITIALISED resetting
 * nothing. */
static inline int ac4_metal_wsa_reset_event_ready_ok(
        int refcount){
    return refcount>0; }
/* Phase325: WSACreateEvent() never checked Winsock
 * initialisation, unlike socket/closesocket and the
 * other socket ops (wsa_ready): before any successful
 * WSAStartup (or after the last WSACleanup) it still
 * issued an event handle and returned success,
 * although the documented error then is
 * WSANOTINITIALISED(10093) with WSA_INVALID_EVENT.
 * A positive startup refcount is exact prior (event
 * issued offline); zero/negative is not ok and must
 * fail WSANOTINITIALISED issuing nothing. */
static inline int ac4_metal_wsa_create_event_ready_ok(
        int refcount){
    return refcount>0; }
/* Phase308: select(nfds,readfds,writefds,exceptfds,
 * timeout) (WS2_32 ordinal18) checked the arg4 timeval
 * (phase288) but never arg1-arg3 fd_set pointers: a
 * non-NULL fd_set whose fd_count word does not fit
 * guest memory was silently treated as an empty set,
 * then timeout 0 returned instead of WSAEFAULT, same
 * optional-pointer pattern phase288 fixed. NULL (any
 * set) and a readable fd_count word are exact prior
 * (nonempty readable sets still WSAENOTSOCK, checked
 * first in bootshims); a non-NULL unreadable set is
 * not ok and must fail WSAEFAULT(10014) before any
 * write/sleep. */
static inline int ac4_metal_select_fdset_ok(
        uint32_t setp,int out_ok){
    return !setp||out_ok; }
/* Phase294: send(s,buf,len,flags) was a generic WSA_FAIL
 * (WS2_32 ordinal19), so arg1/arg2 buf/len were never
 * checked: a declared buffer span that is NULL or does
 * not fit guest memory still returned WSAENETDOWN(10050)
 * instead of WSAEFAULT, same span pattern phases289-293
 * fixed. len 0 (any pointer) and a fully readable
 * declared span are exact prior; a nonzero declared span
 * that does not fit is not ok and must fail
 * WSAEFAULT(10014), nothing written. */
static inline int ac4_metal_send_buf_ok(
        uint32_t bufp,uint32_t len,int out_ok){
    (void)bufp; return !len||out_ok; }
/* Phase258: SetHandleCount echoed any requested count;
 * documented maximum file handles is 255, so requests
 * above that report 255 available. <=255 exact prior. */
static inline uint32_t ac4_metal_set_handle_count(
        uint32_t requested){
    return requested>255u?255u:requested; }
/* Phase244: HeapAlloc/Free/ReAlloc/Size likewise never
 * read the heap handle; same issued-heap set as phase243
 * (ac4_metal_heap_handle_ok below) now gates all four,
 * valid issued-heap calls exact prior. */
/* Phase243: HeapSet/QueryInformation never read the
 * heap handle, so NULL/garbage/unissued heaps succeeded.
 * Issued heaps are base+0x100*k for k<next_heap
 * (process heap k=0, HeapCreate k>=1); those exact
 * prior, everything else rejected. */
static inline int ac4_metal_heap_handle_ok(
        uint32_t handle,uint32_t base,uint32_t next_heap){
    uint32_t off=handle-base;
    return handle>=base&&(off%0x100u)==0u&&
           (off/0x100u)<next_heap; }
/* Phase242: GetStringTypeW never read dwInfoType, so
 * 0, 4 and any garbage value returned TRUE and wrote
 * CTYPE1-style results. Documented dwInfoType is
 * CT_CTYPE1(1), CT_CTYPE2(2) or CT_CTYPE3(3) only;
 * valid types exact prior. */
static inline int ac4_metal_string_type_info_ok(
        uint32_t info_type){
    return info_type>=1u&&info_type<=3u; }
static inline int ac4_metal_sample_mask_class(uint32_t mask){
    if(mask==0xffffffffu) return 0;
    return mask?2:1; }
/* Index-buffer cache: hit only on exact handle; stale when
 * the released handle is the cached handle or its resource
 * (view release / resource release both invalidate). */
static inline int ac4_metal_ib_cache_hit(uint32_t cached_h,
        uint32_t h){ return h&&cached_h==h; }
static inline int ac4_metal_ib_cache_stale(uint32_t cached_h,
        uint32_t cached_res,uint32_t released_h,
        uint32_t released_res){
    return cached_h&&(cached_h==released_h||
        (cached_res&&cached_res==released_res)); }
/* Round14 pure helpers (host-tested). D3D11_MAP: 1 READ,
 * 2 WRITE, 3 READ_WRITE, 4 WRITE_DISCARD, 5 WRITE_NO_OVERWRITE.
 * Ring renaming is content-exact only where the guest cannot
 * observe prior contents: CB maps (whole-buffer copy at
 * Unmap, exact prior path) except READ, and VB/IB
 * WRITE_DISCARD (prior contents discarded by definition).
 * WRITE/NO_OVERWRITE may partial-update, so they keep the
 * backing store. SRV/UAV-shared buffers (bind 0x88) never
 * rename: structured binds read the backing, a renamed
 * slice would split the resource in two. Cap 2MB so one
 * streaming geometry buffer cannot flush the CB ring. */
static inline int ac4_metal_map_read_only(uint32_t map_type){
    return map_type==1; }
static inline uint32_t ac4_metal_ring_align(uint32_t bytes){
    uint32_t a=(bytes+255u)&~255u; return a?a:256u; }
static inline int ac4_metal_map_rename(uint32_t bind_flags,
        uint32_t map_type,uint32_t bytes){
    if(bind_flags&0x88u) return 0;
    if(bind_flags&0x4u) return map_type!=1;
    if(!(bind_flags&0x3u)) return 0;
    return map_type==4&&bytes<=(2u<<20); }
/* UpdateSubresource forwards whole-buffer bytes (box not
 * forwarded), so renaming a CB/VB/IB is content-exact and
 * avoids overwriting slices in-flight draws still read. */
static inline int ac4_metal_update_rename(uint32_t bind_flags,
        uint32_t bytes){
    if(bind_flags&0x88u) return 0;
    if(bind_flags&0x4u) return 1;
    if(!(bind_flags&0x3u)) return 0;
    return bytes<=(2u<<20); }
/* Phase102: a ring slice allocated in frame N can be bound
 * (CB latest / renamed VB / IB) in a CB committed frames
 * later. Inflight accounting keyed only on alloc-time
 * touches, so rotate/alloc could reset+overwrite that
 * segment while the later CB was still GPU-reading the
 * slice: torn CBs / garbage indices = page-fault + blocks
 * class (0.99 log: first fault presents2624, then ~1 per
 * 10 presents, distinct ~100 keys). Every ring-buffer bind
 * into the live CB touches its segment for that CB. */
static inline uint32_t ac4_metal_ring_touch_mask(
        uint32_t mask,int seg){
    return (seg>=0&&seg<3)?(mask|(1u<<(uint32_t)seg)):mask; }
/* Phase102: VB/IB WRITE(2)/READ_WRITE(3)/NO_OVERWRITE(5)
 * partial Maps keep the backing store (exact prior) while
 * the GPU is caught up. The guest's no-overwrite promise
 * assumes prior draws finished; with 2 CBs inflight or a
 * >200ms last CB (the 0.99 skip gate) that assumption is
 * false here and the CPU overwrites geometry/index data
 * the GPU is still reading. Only then, rename into a ring
 * slice pre-copied with the latest contents (partial
 * update stays content-exact). Same 2MB cap and SRV/UAV
 * exclusion as ac4_metal_map_rename. */
static inline int ac4_metal_noov_rename_lag(
        uint32_t bind_flags,uint32_t map_type,uint32_t bytes,
        uint64_t cb_inflight,uint64_t gpu_ms_last){
    if(bind_flags&0x8cu) return 0; /* SRV/UAV/CB: prior paths */
    if(!(bind_flags&0x3u)) return 0;
    if(map_type!=2&&map_type!=3&&map_type!=5) return 0;
    if(bytes>(2u<<20)) return 0;
    return cb_inflight>=2||gpu_ms_last>200; }
/* Phase103: D3D11 OOB vertex fetch returns 0; Metal vertex
 * fetch past the bound buffer reads neighbour ring slices
 * (garbage verts = diagonal wedge/blocks) and page-faults
 * at a segment/allocation end (1.01 Video_47: fault every
 * ~5-10 scene presents, err44/tout196, top fault CB keys
 * geometry draws; phase102 ring accounting did not stop
 * it). Capacity of one VB slot in vertices; a draw whose
 * max index+baseVertex (or start+count, or instance span)
 * reaches capacity is skipped+counted, losing that object
 * instead of the whole CB to fault recovery. */
/* Phase105 1.04: 1.03 uncapped saturation skip fired only
 * 21 frames vs 295 discards: its gate (cb_inflight>=2 at
 * present) is rarely true when checked. Trigger instead on
 * discard evidence: a commit-bound timeout since the last
 * present plus a slow last GPU CB. Skipped frames produce
 * no new timeout, so encode resumes next present and only
 * re-skips if that frame is discarded too (adaptive half
 * rate under saturation). Menu gpu~15ms never triggers. */
static inline int ac4_metal_skip_on_discard(
        uint64_t timeout_delta,uint64_t gpu_ms_last){
    return timeout_delta>0&&gpu_ms_last>200; }
/* Phase109 1.08: 1.07 pic grey staircase Ubisoft Presents
 * ram1371 fps3 (pad trim worked: 2059->1371, padsaved483MB,
 * kept). Scene disc588 tout102 err5, disc_new24/10s vs
 * ~25 presents/10s: one skip frame per discard (1.04 shape)
 * still encodes into a GPU whose CBs take 2-5s (110 passes
 * 660 draws 2.9M indices attach260-342MB), so almost every
 * encoded scene frame is discarded at the 200ms bound and
 * the present blit shows the torn/stale swapchain (grey
 * staircase). Hold the skip until a CB slot actually frees
 * (inflight<2), cap 90 presents so logic/cutscene always
 * advances; menu gpu~15ms never triggers (needs discard
 * evidence + gpu>500 to enter). */
static inline int ac4_metal_skip_hold(
        int holding,uint64_t inflight,uint32_t held){
    return holding&&inflight>=2&&held<90; }
/* Phase111 1.10: Video54/1.09 scene CBs 3-8.8s GPU
 * (110 passes/850 draws/3.1M idx/259MB attach) yet
 * skip-hold entered only ~11x (hold97 rel11) vs
 * disc309 tout180: interleaved tiny 2-pass CBs
 * (gpu316-689ms, slow-cb seq2726/2735/2740) overwrote
 * gpu_ms_last, defeating the >500 entry gate. Gate on
 * the last big-frame CB (passes>=16; scene 97-127,
 * menu ~12) instead. Menu/small CBs never set it. */
static inline int ac4_metal_frame_cb(uint64_t passes){
    return passes>=16; }
static inline int ac4_metal_skip_hold_entry(
        uint64_t timeout_delta,uint64_t frame_gpu_ms){
    return timeout_delta>0&&frame_gpu_ms>500; }
/* Phase112 1.11: 1.10 logs holdin136 but hold9/rel9,
 * disc246 tout138 still rising: a skipped frame still
 * encoded clear-only passes + copies into a 2-pass/0-draw
 * CB (slow cb seq2353/2357/2361 gpu3-8.9s queued behind
 * the big frame), which timed out at the 200ms commit
 * bound, re-fired hold entry and reset skip_held, so the
 * hold never progressed and stale clears wiped RTs after
 * the real frame (blocks). Skipped frame must be inert:
 * clears pend (next real pass loadClears), its 0-draw/
 * 0-dispatch CB drops uncommitted, re-entry counts as a
 * held frame instead of resetting. Real frames (draws or
 * dispatch >0) and menu (never skip) are untouched. */
static inline int ac4_metal_skip_cb_drop(
        int skip_encode,uint64_t draws,uint64_t dispatches){
    return skip_encode&&draws==0&&dispatches==0; }
/* Phase106 1.05: Video_50/1.04 logs: IB cache worked
 * (ibsaved 1.20B, ibscan 38M) and skiptrig fired, but scene
 * fps stayed 1.5-3.5 and page faults returned (err15) in the
 * longer session; every faulting CB's most-repeated op key
 * was the same VS/PS pair (028ab900/24cb6659, ~124 of 1024
 * ops, 16 faults). Quarantine only ever fired when ALL ops
 * shared one key, impossible in a whole frame. Candidate:
 * same-key CB twice (old rule) OR top key repeated >=32 in
 * one faulting CB and top of 3 faulting CBs. Skipping that
 * draw class loses those objects, not seconds of fault
 * recovery per frame. */
static inline int ac4_metal_fault_q_candidate(
        int same_key,uint32_t top_repeat){
    /* phase107 1.06 UNDO top-key: 1.05 qkeys8 qskip114628
     * err74 (vs 1.04 err15) fps still 1.5-5: top-key
     * quarantine did not fix FPS, undo exactly, same-key
     * old rule only. */
    (void)top_repeat; return same_key; }
/* phase108 1.07: buffer OOB pad. 1.06 census pad475MB
 * (7608 live buffers x 64KB phase81 pad, memset-touched
 * resident) ram2059 over 2048 cap. Vertex-fetch OOB guard
 * (phase103) now skips far-OOB draws, pad only needs to
 * cover small overfetch (CB tail, few verts): 4KB. */
static inline uint32_t ac4_metal_buf_pad(uint32_t bind){
    return (bind&0x8fu)?4096u:0u; }
static inline uint32_t ac4_metal_fault_q_threshold(int same_key){
    return same_key?2u:3u; }
static inline uint64_t ac4_metal_vb_capacity(
        uint64_t guest_len,uint32_t vb_offset,
        uint32_t stride,uint32_t need){
    if(!stride||!need) return 0;
    if(guest_len<(uint64_t)vb_offset+need) return 0;
    return (guest_len-vb_offset-need)/stride+1; }
/* Unguarded slot sentinel: distinct from capacity 0, which
 * means a BOUND slot too small for even one vertex -- the
 * exact OOB case that must skip, not pass unguarded. */
#define AC4_VB_UNGUARDED UINT64_MAX
/* Phase121: a layout-used slot with no VB (or a failed VB
 * alloc) binds the 16MB zero placeholder, so its fetch
 * capacity is the placeholder's, not unguarded: an index
 * span past 16MB/stride page-faulted the whole queue
 * (1.17 scene err48 code3, gpu avg727-1697ms, fps3-5 at
 * 640x360; vbmiss0 that run, so this closes the class,
 * it is not claimed as that run's proven slot). In-bounds
 * missing-VB draws keep exact prior behaviour. */
#define AC4_PLACEHOLDER_BUF_BYTES (16ull<<20)
static inline uint64_t ac4_metal_placeholder_vb_capacity(
        uint32_t stride,uint32_t need){
    return ac4_metal_vb_capacity(
        AC4_PLACEHOLDER_BUF_BYTES,0,stride,need); }
/* phase363: cached VB owner Res serves non-ring VB;
 * ring VB keeps latest-slice path, no Res = fallback. */
static inline int ac4_metal_vb_use_cached_res(int has_res,
        int ring_valid){
    return has_res && !ring_valid; }
/* phase364: first-attachment pick, exact prior ternary:
 * nrtv>0 -> RT0 tex (even if nil, no DS fallthrough),
 * else DS tex (nil when no DSV). 0=RT0 1=DS. */
static inline int ac4_metal_eff_first_is_ds(uint32_t nrtv){
    return nrtv==0; }
/* phase365: sampler cache hit iff live handle matches
 * cached handle; 0 handle never hits (default sampler
 * path exact prior). */
static inline int ac4_metal_samp_cache_hit(uint64_t cached_h,
        uint64_t h){ return h && cached_h==h; }
/* phase375: GS/HS shader Res cache hit iff live handle
 * matches cached handle; 0 never hits (unbound stage
 * exact prior find_res miss). Slots cleared on release
 * and phase361 replace for all 6 stages. */
static inline int ac4_metal_stage_res_hit(uint64_t cached_h,
        uint64_t h){ return h && cached_h==h; }
/* phase366: cached SRV Res+owner usable iff handle live
 * and owner is not itself a view (tex_of/buf_of recurse
 * past a view owner; one-level derivation would differ). */
static inline int ac4_metal_srv_cache_usable(uint64_t h,
        int owner_is_view){ return h && !owner_is_view; }
/* phase368: same usable contract for cached CS UAV
 * Res+owner (owner view -> tex_of/buf_of recursion). */
static inline int ac4_metal_uav_cache_usable(uint64_t h,
        int owner_is_view){ return h && !owner_is_view; }
/* phase370: RT/DSV cache hit (live handle match,
 * Res present, no
 * view-without-owner entry). */
static inline int ac4_metal_rt_cache_hit(uint64_t cached_h,
        uint64_t h,int has_res,int view_no_owner){
    return h && cached_h==h && has_res && !view_no_owner; }
/* phase371: res_key from cached Res, 0 = miss (caller
 * falls back to exact prior res_key find). Hit view with
 * resource -> resource, else the handle itself, exactly
 * res_key's result for that Res. */
static inline uint64_t ac4_metal_clear_res_key(uint64_t cached_h,
        uint64_t h,int has_res,int is_view,uint64_t resource){
    if(!h||cached_h!=h||!has_res) return 0;
    return (is_view&&resource)?resource:h; }
/* phase372: derived-value cache in Res hit iff the
 * lazy fill already ran on this Res object. */
static inline int ac4_metal_derived_cache_hit(int valid){
    return valid!=0; }
/* phase372: one layout elem's need contribution,
 * exactly pipeline_for_ctx's prior per-draw update. */
static inline uint32_t ac4_metal_layout_need_update(
        uint32_t need,uint32_t offset,uint32_t fmt_bytes){
    uint32_t end=offset+fmt_bytes;
    return end>need?end:need; }
/* phase373: eff-hash cache hit iff filled and blend,
 * layout and all 16 strides identical to the fill. */
static inline int ac4_metal_eff_hash_hit(int valid,
        int same_blend,int same_layout,int strides_equal){
    return valid&&same_blend&&same_layout&&strides_equal; }
/* Phase122: fetch guard must mirror the vertex descriptor
 * it guards. Descriptor (render_desc) clamps elem slot to
 * 15 (buffer 30-15) and resolves append offsets
 * (ac4_metal_resolve_append); the guard skipped slot>=16
 * elems and treated append offset as 0, so need/stride
 * were undercounted and a fetch past the bound VB15 (or
 * past the append-resolved elem end) passed the guard =
 * page-fault class (1.17 scene err48 code3; layout
 * slot>=16/append occurrence in that run unproven, this
 * closes the proven code mismatch, not a claimed slot).
 * In-bounds draws exact prior. */
static inline uint32_t ac4_metal_guard_slot(uint32_t slot){
    return slot<15u?slot:15u; }
/* Phase124: lens-vs-VB15 collision PROVEN in code order:
 * ac4_buf_lens binds vertex buffer(15) (4 VS declare it,
 * dxbc2msl buffer(15), setVertexBytes atIndex:15 inside
 * the bind plan), then the VB loop bound stream slot15
 * (and clamped slot>=16) at 30-15=15 AFTER it, so a
 * lens VS with a slot15/clamped layout read VB bytes as
 * lens (wrong structured bounds = page-fault class) and
 * the descriptor fetched attributes from the lens bytes
 * when VB15 was missing/placeholder. Terrain fault VS
 * declares no lens (phase123), so this is NOT claimed
 * as the 1.17 fault; occurrence unproven, closes the
 * proven collision. Fix without touching guarded MSL:
 * buffer(14) is declared by zero of 14194 MSL shaders
 * (CB 0-13, lens 15, structured 16-30), so VB slot15
 * moves 15->14 in descriptor + binds only. Slots 0-14
 * exact prior (30-slot = 30..16). */
static inline uint32_t ac4_metal_vb_buffer_index(uint32_t slot){
    return slot>=15u?14u:30u-slot; }
/* Phase125: guard/bind guest length must not exceed the
 * actual allocation. create_buffer clamps allocation to
 * 256MB (bytes=min(max(16,byte_width),256MB)+pad), but
 * fetch_oob_guard used raw bdesc.byte_width, so a VB
 * declared >256MB capped fetch past the clamped
 * allocation = page-fault class (guest_buf_len already
 * mins for lens; guard/bind did not). Ring slices: cap
 * at bytes actually available from ring_offset to the
 * ring buffer end. Normal buffers exact prior:
 * byte_width <= allocation (pad only grows it), ring
 * slice avail >= byte_width. Occurrence >256MB VB in
 * 1.17 unproven; closes proven mismatch, not claimed
 * as that fault. */
static inline uint64_t ac4_metal_guest_len(
        uint64_t byte_width,uint64_t alloc_len){
    if(!byte_width) return alloc_len;
    return byte_width<alloc_len?byte_width:alloc_len; }
static inline uint64_t ac4_metal_ring_avail(
        uint64_t buf_len,uint64_t ring_offset){
    return buf_len>ring_offset?buf_len-ring_offset:0; }
static inline uint32_t ac4_metal_guard_elem_end(
        uint32_t offset,uint32_t bytes,uint32_t append_next){
    uint32_t off=offset==0xffffffffu?append_next:offset;
    return off+bytes; }
/* Phase123: descriptor stepFunction is per-SLOT, not per
 * elem: any per-instance elem makes the whole layout slot
 * per-instance (stepRate last instance elem wins), so a
 * mixed-class slot fetches its per-vertex elems per
 * instance too. Guard capped the instance span by
 * need_i only, with the MAX step rate (smallest
 * instance span): a mixed slot whose per-vertex elem
 * ends past need_i could fetch past the bound VB while
 * the guard passed = page-fault class (1.17 err48;
 * mixed occurrence unproven, closes the proven
 * mismatch). Guard now caps the instance span by
 * max(need_v, need_i) and uses the MIN step rate
 * (largest instance span). Consistent layouts exact
 * prior: pure per-instance need_v=0, pure per-vertex
 * has no instance fetch, min rate = the one rate. */
static inline uint32_t ac4_metal_guard_step(
        uint32_t cur,uint32_t rate){
    if(!rate) rate=1;
    return (!cur||rate<cur)?rate:cur; }
/* phase374: one elem's guard derivations, exactly
 * fetch_oob_guard/apply_render_state's prior per-draw
 * updates (need max, append-next, used-mask bit). */
static inline uint32_t ac4_metal_guard_need_update(
        uint32_t need,uint32_t end){
    return end>need?end:need; }
static inline uint32_t ac4_metal_guard_append_next(
        uint32_t offset,uint32_t abytes,uint32_t prev){
    return (offset==0xffffffffu?prev:offset)+abytes; }
static inline uint32_t ac4_metal_guard_used_update(
        uint32_t mask,uint32_t slot){
    return mask|(1u<<ac4_metal_guard_slot(slot)); }
/* phase376: shader class-slot mask add/has. Parse bounds
 * tex class slots to 0..30 and cmp sampler slots to
 * 0..15, restore copies parse output, so every vector
 * entry fits a uint32 mask bit; out-of-range add/query
 * is a no-op/0, exact for every reachable slot. */
static inline uint32_t ac4_metal_class_mask_add(
        uint32_t mask,int slot){
    return (slot>=0&&slot<32)?mask|(1u<<(uint32_t)slot):mask; }
static inline int ac4_metal_class_mask_has(
        uint32_t mask,int slot){
    return slot>=0&&slot<32&&((mask>>(uint32_t)slot)&1u); }
/* phase377: note_tex_read repeat cache. Within one
 * store_track generation (bumped at store_dc_attach,
 * the only entry creator/mutator, and at release tex
 * erase) a repeat note of the same texture is a no-op:
 * first note sets read / unlearns applied+learned, and
 * nothing else can change pending/applied/learned
 * until the next attach. Direct-mapped slot by ptr. */
static inline uint32_t ac4_metal_tex_read_cache_slot(
        uint64_t ptr){
    return (uint32_t)((ptr>>4)^(ptr>>13))&255u; }
static inline int ac4_metal_tex_read_cache_hit(
        uint64_t cached_ptr,uint64_t ptr,
        uint64_t cached_gen,uint64_t gen){
    return ptr&&cached_ptr==ptr&&cached_gen==gen; }
/* phase378: per-PS census slot cache hit. The cached
 * pointer names the unordered_map node for this fnv;
 * node pointers survive rehash, and the only erase is
 * the >8192 clear, which bumps the shared census gen
 * before clearing, so a gen match can never deref a
 * cleared node. Cached fnv must match too (fnv is set
 * at create, never mutated, grep-proven). */
/* phase379: PS UAV plan skip. Only on a bind-plan hit
 * (live encoder, res_gen unchanged) with identical PS
 * identity + all 15 OM UAV handles as the last encoded
 * UAV block: encoder desired state already holds exactly
 * those tex/buf/placeholder binds (bc-cache), and
 * note_tex_read repeats in one encoder are idempotent
 * (phase119). Any change = exact prior loop. */
/* phase380: VB plan skip, mirror phase379. Only on a
 * bind-plan hit (live encoder, SRV/CB block skipped so
 * nothing overwrote vertex buffer indices 14-30 since)
 * with identical layout identity, used-mask, and all 16
 * VB handle/offset/stride/Res/ring-offset inputs as the
 * last encoded VB block. Any change = exact prior loop
 * (incl. round19 placeholder binds). */
static inline int ac4_metal_vb_plan_hit(
        int bp_hit,int valid,int inputs_same,
        uint64_t cached_gen,uint64_t gen){
    return bp_hit&&valid&&inputs_same&&cached_gen==gen; }
/* phase381: CB plan skip. bind_cb ran both stages on
 * every draw (phase118: CB out of the bind-plan hash
 * because ring slices change most draws), re-resolving
 * cb_latest + bc_set_buf per declared
 * slot even when nothing changed. Snapshot compare of
 * exactly the inputs bind_cb reads (shader identity =
 * declared mask, per declared slot handle/
 * Res/ring slice/CbBind snapshot, placeholder identity)
 * in the live encoder: CB slots 0-13 are written by
 * nothing else in-encoder (SRV/UAV/VB/lens/placeholder
 * write 14-30), so identical inputs = encoder already
 * holds the exact desired binds. No bp_hit needed.
 * Ring-slice change (Map/Unmap between draws) changes
 * the snapshot and misses exact prior. Slots with a
 * handle but no cached Res never fill (find_res could
 * resolve differently later). Census deltas that would
 * repeat (res-cache/stale/redundant-bind) are
 * replayed on a hit; ring-note touches are idempotent
 * state already noted at fill (phase379/380 class). */
/* phase383: fixed-state plan skip. Depth/blend/raster
 * resolves + pass-used learning + stencil/cull/winding/
 * fill/depth-bias/blend-colour/viewport/scissor compares
 * ran every draw; bc_* fixed state is written nowhere
 * else in-encoder, so an exact input snapshot (state
 * handles + cached Res, stencil/blend-factor/vp/sc,
 * attachment identity+size) in the live encoder means
 * the encoder already holds the desired state. Cleared
 * in end_encoders; any input/res_gen change misses to
 * the exact prior block. Placeholder slots 14/15 stay
 * outside (VB15/lens overwrite vertex slot 15). */
static inline int ac4_metal_fx_plan_hit(
        int valid,int inputs_same,
        uint64_t cached_gen,uint64_t gen){
    return valid&&inputs_same&&cached_gen==gen; }
/* phase384: last-PSO plan skip. pipeline_for_ctx rebuilt
 * the pipeline key on every draw (layout/blend cached_res,
 * 8-RT format loop, eff-hash memcmp) then render_pipeline
 * hashed the 56B key + record_pipeline_key + pipelines
 * map find, although consecutive draws repeat the exact
 * pipeline inputs. Exact snapshot (ctx uid, VS/PS Res+fn,
 * layout/blend handle+Res slot, VB strides, eff tex/ds
 * identity+nrtv) + res_gen: hit returns the identical
 * PSO object the map would return. Filled only for a
 * non-nil PSO with VS/PS fn present and shader meta
 * already restored (ensure_shader_fn repeat is then a
 * no-op); any render/compute pipeline call (dispatch,
 * bake, compile, eviction insert) clears the plan, so
 * record_pipeline_key's last-key state and the map entry
 * are exactly as at fill. Repeat census (res-cache,
 * eff-hash + stride census, pipe-cache hit) replayed. */
static inline int ac4_metal_pso_plan_hit(
        int valid,int inputs_same,
        uint64_t cached_gen,uint64_t gen){
    return valid&&inputs_same&&cached_gen==gen; }
/* phase385: fetch-guard cap plan skip. fetch_oob_guard
 * recomputed all 16 slot caps on every draw (stride/
 * guest-len/ring-avail + a division per needed slot,
 * ObjC buffer lengths, ResPtr copies) although the caps
 * depend only on the layout guard arrays (or generic
 * stride from layout elem_count / VS fn attrs) and the
 * 16 VB binds, which repeat across consecutive draws.
 * Exact snapshot (layout handle+Res slot+ptr, VS Res+fn
 * in generic mode, per-slot VB handle/offset/stride/
 * Res/ring/buf/byte_width) + res_gen: hit re-checks
 * only lo/hi + instance spans against the identical
 * caps. Filled only on a full pass where every needed
 * bound slot resolves via its cached Res (no buf_of
 * hash path) and the layout came from the ctx cache
 * slot, so snapshot identity proves every input.
 * Repeat census replayed (guard-cache hit / generic
 * draw / vb-res hits, inst prefix per slot so an
 * early inst-OOB return counts exactly as prior). */
static inline int ac4_metal_guard_plan_hit(
        int valid,int inputs_same,
        uint64_t cached_gen,uint64_t gen){
    return valid&&inputs_same&&cached_gen==gen; }
/* phase386: set-time re-resolve skip. replay CT_CB/SRV/
 * SAMPLER/UAV/VB/IB/RT_UAV re-ran find_res (1-2 hash
 * finds + ResPtr copies) or buf_of (find + view
 * recursion) for every slot of every set, even when the
 * guest re-set the identical handle already resolved in
 * the per-ctx cache (guest state-cache applies max-size
 * arrays; phase382 already proves VS/PS SRV/sampler/OM
 * handles usually do not change). Skip only when the
 * handle is unchanged AND the cached resolution is
 * complete: resolved = Res present, or handle 0 with a
 * clean (null) cache; owner_ok = non-view Res, owner
 * present, or view with no resource handle. A handle
 * whose Res/owner did not exist at first set (null
 * cache) still re-resolves exact prior, so a later
 * create is picked up; release/phase361-replace sweeps
 * null the cached Res/owner, so a reused handle value
 * can never skip on the stale object. CB ring fields
 * still refresh from the held Res, VB stride/offset and
 * IB format/offset still write, bind_input_gen logic
 * unchanged: final ctx state identical. */
static inline int ac4_metal_set_res_skip(
        int same_handle,int resolved,int owner_ok){
    return same_handle&&resolved&&owner_ok; }
/* phase387: effective-RT plan skip. effective_rt ran on
 * every draw (1084 worst 1.19 CB): rt_tex_of per RTV/DSV
 * slot (ResPtr atomic copies) + an ObjC pixelFormat call
 * + format-class switch per bound target, although the
 * targets repeat across consecutive draws in a pass
 * (phase370: targets change per pass, not per draw).
 * Exact snapshot (ctx uid, rtv[8]/nrtv/dsv handles,
 * per-called-slot rt cache handle + Res/owner identity +
 * derived tex identity) + res_gen: hit returns the
 * identical EffRT and replays the repeat census
 * (rt-cache hits + eff-tex-reuse). Filled only when no
 * swapchain fallback was taken, some color/DS target
 * resolved (fallback verdict cannot flip under identical
 * inputs), and every called slot's resolution is
 * complete (slot_ok below): a null-Res / view-without-
 * owner / owner-is-view slot still re-resolves exact
 * prior, so a later create is picked up. Derived tex
 * identity in the snapshot catches Res->tex mutation
 * (wg adopt / view re-derive) under the same Res. */
static inline int ac4_metal_eff_plan_hit(
        int valid,int inputs_same,
        uint64_t cached_gen,uint64_t gen){
    return valid&&inputs_same&&cached_gen==gen; }
static inline int ac4_metal_eff_plan_slot_ok(
        uint64_t h,uint64_t cached_h,int has_res,
        int view_no_owner,int owner_is_view){
    return !h||(cached_h==h&&has_res&&!view_no_owner&&
                !owner_is_view); }
/* phase388: CS bind-plan skip. Render got a bind plan
 * (1.00) + CB plan (381); compute only got the cc_*
 * desired-state cache (360), so impl_dispatch still
 * re-ran all four main bind loops every dispatch
 * (CB14 cb_latest + SRV31 srv_tex_buf + sampler16 +
 * UAV15 cs_uav_tex_buf: ResPtr atomic copies, derived
 * tex/buf/offset, cc_set compares, note_tex_read)
 * although consecutive dispatches repeat the binds
 * and the live compute encoder already holds them.
 * Exact snapshot (ctx uid, CS Res,
 * placeholder/default-sampler identity, per-slot
 * handle + cached Res/owner identity + derived
 * tex/buf/sampler identity + view-offset inputs,
 * CB ring/bind fields) + res_gen, live encoder only
 * (cleared in end_encoders): hit skips the four
 * loops, reuses the stored bound masks for the
 * placeholder block (which still runs exact prior,
 * as do bufinfo/class/lens/hazard), replays the
 * repeat census + note_ring_bind/note_tex_read side
 * effects from the stored bound objects. Filled
 * only when every slot resolution is complete
 * (slot_ok below; CB handle needs its Res and a
 * field-derivable buffer): a null-Res / view-
 * without-owner / owner-is-view slot still
 * re-resolves exact prior, so a later create is
 * picked up. Derived identity catches Res->tex/buf
 * mutation under the same Res. cs_bind_encodes/
 * hits + placeholder counts stay actual-encode
 * counts, so they drop on a hit by construction. */
static inline int ac4_metal_cs_plan_hit(
        int valid,int inputs_same,
        uint64_t cached_gen,uint64_t gen){
    return valid&&inputs_same&&cached_gen==gen; }
/* phase389: CS tail-plan skip. Phase388 skipped the
 * four main bind loops on a repeat dispatch, but the
 * tail still re-ran every dispatch: missing-only
 * placeholder masks + cc_set compares, bufinfo count
 * re-derive, class-placeholder slot scans (srv/uav/
 * sampler re-resolve + tex class checks) and buf_lens
 * fill (15 SRV + 7 UAV view lengths), although on a
 * cs-plan hit the live compute encoder already holds
 * the exact tail state from the previous dispatch.
 * Hit requires that cs-plan hit (main inputs + bound
 * masks proven identical, live encoder only) plus an
 * exact tail snapshot (CS slot masks/parsed/bufinfo/
 * lens/placeholder flags, class masks, placeholder
 * identities, bound masks, view NumElements inputs
 * the cs-plan does not snapshot, sampler comparison
 * flags) + res_gen: skip the tail, replay the repeat
 * census. Filled only on a cs-plan-hit dispatch whose
 * tail was pure desired-state hits (zero encodes /
 * placeholder binds / cache misses, so a repeat's
 * census is identical), every class slot inside the
 * cs-plan-covered ranges (covered() below: tex class
 * slot <31 = SRV31/UAV15, cmp sampler <16), bufinfo
 * slot <15, and bufinfo/lens resolutions complete via
 * cached owner+buf (never the buf_of fallback): any
 * other shape re-runs the exact prior tail, so a
 * later create / wider slot is still picked up.
 * Throttled diagnostic log attempts drop on a hit
 * (phase388 precedent); encoder state identical. */
static inline int ac4_metal_cstail_plan_hit(
        int valid,int cs_plan_hit,int inputs_same,
        uint64_t cached_gen,uint64_t gen){
    return valid&&cs_plan_hit&&inputs_same&&
           cached_gen==gen; }
static inline int ac4_metal_cstail_covered(
        int slot,int limit){
    return slot>=0&&slot<limit; }
/* phase390: draw pending-clear scan skip. With any
 * clear pending, impl_draw scanned all 192 reader
 * slots (VS/PS SRV64 + OM UAV64), each any_clear_
 * for_res linear over both clear maps, on every
 * draw, although the scan inputs change only via
 * bind_input_gen (VS/PS SRV + OM UAV handle sets,
 * phase382), res_gen (release/replace slot clears)
 * and clear-map mutations (clear_gen, bumped at
 * every insert/erase site). A prior scan that found
 * no hit, with every bound slot resolution-complete
 * (slot_ok: cached Res present under its handle, so
 * no later create/lazy-fill can change its key),
 * proves a repeat scan finds no hit while those
 * three gens + ctx identity are unchanged: skip it,
 * replay the clear_res_cache_hits census. Any hit /
 * incomplete slot / gen change re-runs exact prior
 * scan + flush. Dispatch scan unchanged. */
static inline int ac4_metal_clr_scan_hit(
        int valid,int inputs_same,
        uint64_t cached_clear_gen,uint64_t clear_gen,
        uint64_t cached_res_gen,uint64_t res_gen){
    return valid&&inputs_same&&
           cached_clear_gen==clear_gen&&
           cached_res_gen==res_gen; }
static inline int ac4_metal_clr_slot_ok(
        uint64_t h,uint64_t res_h,int has_res){
    return !h||(res_h==h&&has_res); }
/* phase393: dispatch twin of phase390. impl_dispatch
 * still scanned all 128 CS reader slots (CS SRV64 +
 * CS UAV64), each any_clear_for_res linear over both
 * clear maps, on every dispatch with a clear pending,
 * although CS handles mutate only in replay CT_SRV
 * (stage CS) / CT_UAV (grep-proven sole assignment
 * sites). A prior complete no-hit scan (every bound
 * slot ac4_metal_clr_slot_ok, so no later create or
 * lazy fill can change its key) plus unchanged ctx
 * uid + cs_input_gen + clear_gen + res_gen proves a
 * repeat scan finds no hit: skip it, replay the
 * clear_res_cache_hits census. Any hit / incomplete
 * slot / gen change re-runs exact prior scan+flush. */
/* phase394: quarantine verdict cache. quarantined()
 * scanned all 8 atomic q_keys slots on every draw and
 * dispatch (~340k draws in 1.20, qkeys stayed 0 the
 * whole run) although q_keys mutate only by CAS
 * 0->cand in the completion handler (grep-proven sole
 * write site, never cleared). Direct-mapped verdict
 * cache keyed by the exact draw/dispatch key, tagged
 * with q_gen (bumped after a successful CAS): same
 * key+gen = identical verdict, skip the 8 atomic
 * loads. Miss scans exact prior and fills with the
 * gen read BEFORE the scan, so a CAS+bump landing
 * mid-scan leaves a stale gen and the next call
 * rescans; the CAS-before-bump window returning a
 * cached false is the same race the prior scan had
 * (slot passed before the CAS). */
static inline unsigned ac4_metal_q_plan_slot(uint64_t key){
    return (unsigned)((key^(key>>33))*0x9e3779b97f4a7c15ull>>56)&255u; }
static inline int ac4_metal_q_plan_hit(
        int valid,uint64_t cached_key,uint64_t key,
        uint64_t cached_gen,uint64_t gen){
    return valid&&cached_key==key&&cached_gen==gen; }
static inline int ac4_metal_cs_clr_scan_hit(
        int valid,int inputs_same,
        uint64_t cached_clear_gen,uint64_t clear_gen,
        uint64_t cached_res_gen,uint64_t res_gen){
    return valid&&inputs_same&&
           cached_clear_gen==clear_gen&&
           cached_res_gen==res_gen; }
/* phase395: VB-min scan skip. Tasked as phase394;
 * parallel phase394 quarantine cache landed first,
 * renumbered, none swept. Every encoded draw scanned
 * all 16 VB slots (handle + held Res +
 * bdesc.byte_width deref) for the phase121 note_op
 * vbmin fault-naming value, although VB h/res mutate
 * only in replay CT_VB (grep-proven sole assignment
 * site; phase386 skip = identical handle + held Res,
 * no change) and release/replace Res resets (both
 * bump res_gen; bdesc written only at buffer create).
 * Cached vbmin keyed ctx uid + vb_input_gen (bumped
 * on every CT_VB re-resolve) + res_gen: repeat skips
 * the 16-slot scan, any change re-runs exact prior
 * scan. Clear-state mints a fresh ctx uid. */
static inline int ac4_metal_vbmin_plan_hit(
        int valid,int inputs_same,
        uint64_t cached_res_gen,uint64_t res_gen){
    return valid&&inputs_same&&
           cached_res_gen==res_gen; }
/* phase402: cb_latest Res no-copy. cb_latest copied
 * the CbBind held ResPtr (shared_ptr atomic refcount
 * pair) on every call -- bind_cb VS/PS slots outside
 * the cb-plan hit, CS CB loop, rain/fog samples --
 * only to read ring_valid/ring_buf/ring_offset,
 * although the held Res is set at CT_CB bind and
 * reset on release/replace in every ctx, so a held
 * Res already names the exact resource and nothing
 * in cb_latest mutates it. Held Res reads in place
 * no copy; no held Res = exact prior find_res held
 * in a local. Identical slice/stale census. */
static inline int ac4_metal_cb_latest_cached(
        int has_held_res){
    return has_held_res; }
/* phase396: scene-census state no-copy. note_scene_draw
 * runs on every encoded draw and copied the raster/
 * depth/blend ResPtr slots (3 shared_ptr atomic
 * refcount pairs per draw, ~340k draws in 1.20) only
 * to read cull/depth-words/blend-enable, although the
 * cached slot already names the exact Res whenever its
 * handle matches (release/replace clear the slots, so
 * a matching handle can never be stale) and nothing
 * inside the census mutates those slots. Matching
 * handle = read the cached Res in place, no copy;
 * mismatch = exact prior find_res held in a local. */
static inline int ac4_metal_scene_state_cached(
        uint64_t cached_h,uint64_t h){
    return cached_h==h; }
/* phase417: scene-census verdict cache. note_scene_draw
 * re-resolved raster/depth/blend and re-derived the
 * cull/depth/blend-on census verdicts on every encoded
 * draw (~340k draws in 1.20), although those verdicts
 * read only Res fields written once at create_state
 * (words/raster/blend parsed there, grep-proven sole
 * writes) and the resolved Res identity is fully named
 * by handle + cached slot handle/ptr + res_gen
 * (release/replace reset the slots in every ctx and
 * bump res_gen; a create under a previously-unknown
 * handle also bumps it via note_res_replace). Identical
 * identity = identical verdicts, replayed with the exact
 * scene_state nocopy/miss census delta of the fill; any
 * mismatch runs the exact prior resolution. */
static inline int ac4_metal_scene_verdict_hit(
        int valid,int inputs_same,
        uint64_t cached_gen,uint64_t gen){
    return valid&&inputs_same&&cached_gen==gen; }
/* phase397: eff pending-clear verdict cache. Tasked as
 * phase396; parallel phase396 scene-census landed
 * mid-inspection, waited/renumbered, none swept.
 * ensure_render_encoder calls eff_has_pending_clear on
 * every draw (twice when the pass breaks); while any
 * clear was pending each call re-derived up to 9 clear
 * keys (clear_key_of did find_res + res_key re-find,
 * 2 hash finds/slot) + map counts, although the verdict
 * is fully named by the exact RTV[8]/nrtv/DSV handles,
 * clear_gen (bumped at every clear-map insert/erase,
 * grep-proven) and res_gen (release/replace; view
 * resource/vdesc/view_kind written only on a fresh Res
 * at create/alias). Cached verdict keyed by those:
 * repeat skips key derivation, any change re-runs the
 * exact prior scan. Fill only when every consulted
 * nonzero handle resolved to a Res, so a later create
 * under a previously-unknown handle is never masked
 * (phase390 completeness class). clear_key_of now
 * derives its key from the single find_res result
 * (res_key re-find removed, identical key). */
static inline int ac4_metal_eff_clr_plan_hit(
        int valid,int inputs_same,
        uint64_t cached_clear_gen,uint64_t clear_gen,
        uint64_t cached_res_gen,uint64_t res_gen){
    return valid&&inputs_same&&
           cached_clear_gen==clear_gen&&
           cached_res_gen==res_gen; }
/* phase398: scissor-empty verdict cache. impl_draw
 * copied the raster ResPtr (shared_ptr atomic pair)
 * every draw and, with scissor on, re-read the eff
 * tex ObjC width/height + clip math, although the
 * round19 skip verdict is fully named by ctx uid,
 * raster handle + cached-slot identity, nsc, sc[0]
 * rect, eff first-tex identity and res_gen (release/
 * replace bump it; raster.scissor is create-only).
 * Cached verdict keyed by those: repeat skips the
 * copy/reads, any change re-runs the exact prior
 * check. Fill only when the raster slot is current
 * (raster_res_h==raster, incl. h==0), so a later
 * create under an unresolved handle is never masked
 * (phase390 completeness class); eff tex identity
 * in the key catches a later-appearing target. */
static inline int ac4_metal_sc19_plan_hit(
        int valid,int inputs_same,
        uint64_t cached_res_gen,uint64_t res_gen){
    return valid&&inputs_same&&
           cached_res_gen==res_gen; }
/* phase399: layout state no-copy. apply_render_state
 * (vb-plan compare, every draw) and fetch_oob_guard
 * (every encoded draw) each copied the layout ResPtr
 * (shared_ptr atomic pair) only to read identity /
 * guard cache fields, although a matching cached
 * handle already names the exact Res (release/361
 * replace clear the slot, phase396 contract) and
 * neither site mutates anything but the Res's own
 * lazy guard cache, which ensure_layout_guard_cache
 * now fills through the raw pointer. Matching handle
 * reads/fills in place, mismatch exact prior
 * find_res held in a local. Identical used-mask,
 * caps and census. */
static inline int ac4_metal_layout_state_cached(
        uint64_t cached_h,uint64_t h){
    return cached_h==h; }
/* phase400: placeholder 14/15 plan. The declared
 * slot 14/15 placeholder loop sits outside every
 * plan (383 fx-plan comment) and ran up to 4
 * bc_set_buf per draw, each note_ring_bind (3 ring
 * compares + ovf verdict lookup) + bc slot compare,
 * although in steady state the live encoder already
 * holds the placeholder at those slots. Per-slot
 * skip only when the bc cache still holds exactly
 * placeholder/0 (lens/VB15 overwrites of slot 15
 * fail this and re-bind exact prior), the
 * placeholder is proven non-ring with a negative
 * ovf verdict still resident at the current
 * membership gen, and ring identities are unchanged:
 * then bc_set_buf would only replay red_bind_buf +
 * ovf_bind_cache_hits, which the skip replays.
 * Anything else is the exact prior bc_set_buf. */
static inline int ac4_metal_ph1415_plan_hit(
        int valid,int inputs_same,
        uint64_t cached_ovf_gen,uint64_t ovf_gen){
    return valid&&inputs_same&&
           cached_ovf_gen==ovf_gen; }
/* phase401: CS hazard verdict cache. Tasked as
 * phase398; parallel 398/399/400 landed during
 * inspection, renumbered, none swept. Every encoded
 * dispatch rebuilt the round17 hazard inputs: up to
 * 80 cached_res_key derivations (CS SRV64 + UAV16,
 * hash find on any unresolved slot), the prev/cur
 * overlap scan (<=16x80) and the prev-UAV rebuild
 * (16 more derivations), although the verdict +
 * next prev set are fully named by ctx uid +
 * cs_input_gen (bumped on every actual CS SRV/UAV
 * handle change at the grep-proven sole replay
 * assignment sites; clear-state mints a fresh uid),
 * res_gen (release/replace bump it and clear the
 * cached slots) and the exact prev-UAV key set
 * (compared element-wise, <=16). Cached verdict
 * keyed by those: repeat skips derivation/overlap
 * and replays barrier/none + clear_res_cache_hits
 * census and the identical next prev set. Fill
 * only when every consulted bound slot is
 * resolution-complete (ac4_metal_clr_slot_ok), so
 * a later create under a previously-unknown handle
 * is never masked (phase390 completeness class);
 * any mismatch/incomplete runs exact prior scan. */
static inline int ac4_metal_hz_plan_hit(
        int valid,int inputs_same,
        uint64_t cached_res_gen,uint64_t res_gen){
    return valid&&inputs_same&&
           cached_res_gen==res_gen; }
/* phase403: fx-plan generation shortcut (phase382
 * class). Tasked as phase402; parallel phase402
 * landed during inspection, renumbered, none swept.
 * Every draw re-compared the whole phase383 snapshot
 * (~15 identity compares + bf/vp/sc memcmps) although
 * those inputs are fully named by ctx uid +
 * fx_input_gen (bumped only on an actual depth/
 * blend/raster handle, stencil, blend-factor, nvp/
 * vp[0] or nsc/sc[0] change at the grep-proven sole
 * replay CT_BLEND/CT_DEPTH/CT_RASTER/CT_VP/CT_SC
 * assignment sites; clear-state mints a fresh uid),
 * res_gen (release/replace bump it and clear the
 * cached Res slots) and the attachment/default-depth
 * identities still compared directly. Fill records
 * the gen only when every bound state handle
 * resolved at fill, so a later create under a
 * previously-unknown handle is never masked
 * (phase390 completeness class); any mismatch runs
 * the exact prior full compare. */
static inline int ac4_metal_fx_gen_hit(
        int valid,int complete,int uid_same,int gen_same,
        int att_same,uint64_t cached_res_gen,
        uint64_t res_gen){
    return valid&&complete&&uid_same&&gen_same&&
           att_same&&cached_res_gen==res_gen; }
/* phase404: shader Res no-copy at draw entry.
 * impl_draw resolved VS+PS via cached_res every draw,
 * which returns the per-ctx shader_res slot BY VALUE:
 * two shared_ptr atomic refcount inc/dec pairs per
 * draw even on a cache hit, although every downstream
 * consumer (pipeline_for_ctx, apply_render_state,
 * fetch_oob_guard, note_scene_draw) already takes
 * const ResPtr&, the draw runs under g_mu (sole
 * replay entry), and no downstream path reassigns the
 * VS/PS shader_res slots (grep: only release/replace
 * clear_slot and stage_res_of GS/HS lazy fill touch
 * shader_res; pipeline/apply cached_res layout/blend/
 * depth/raster only). Hit = exact cached_res hit
 * condition (h && slot_h == h, incl. a cached null
 * for an unknown handle): reference the slot in
 * place, replay res_cache_hits exact. Miss = exact
 * prior cached_res (find_res + slot fill, h==0
 * clears the slot) held in a local. Identical Res
 * identity/fnv/fn downstream either way. */
static inline int ac4_metal_shader_res_cached(
        uint64_t slot_h,uint64_t h){
    return h&&slot_h==h; }
/* phase405: UAV-plan generation shortcut. The phase379
 * plan re-compared all 15 OM UAV handles on every draw
 * although om_uav mutates only in replay CT_RT_UAV
 * (grep-proven sole assignment site), where every actual
 * handle change bumps bind_input_gen (phase382), and
 * clear-state mints a fresh ctx uid. Same ctx uid +
 * bind_input_gen + PS identity + res_gen on a bind-plan
 * hit = handles identical to the filled plan, compare
 * skipped, phase379 hit exact. Any mismatch (incl. an
 * SRV/sampler-only gen bump) runs the exact prior
 * 15-handle compare, and an exact hit refreshes the
 * recorded identity. */
static inline int ac4_metal_uav_gen_hit(
        int bp_hit,int valid,int uid_same,int gen_same,
        int ps_same,uint64_t cached_res_gen,
        uint64_t res_gen){
    return bp_hit&&valid&&uid_same&&gen_same&&ps_same&&
           cached_res_gen==res_gen; }
/* phase407: eff-plan generation shortcut. The
 * phase387 plan re-compared 8 RTV handles + 9 rt-cache
 * slots (handle/Res/owner/derived-tex identity) on
 * every draw although rtv/nrtv/dsv mutate only in
 * replay CT_RT (deduped identical = no write) and
 * CT_RT_UAV non-KEEP (grep-proven sole assignment
 * sites), where every actual change now bumps
 * rt_input_gen, and clear-state mints a fresh ctx
 * uid. The rt Res/owner cache fills only in
 * rt_tex_of for the bound handle and clears only on
 * release/replace, both res_gen bumps; Res->tex is
 * written only on a fresh Res in a create fn before
 * registration, and replacing a registered handle
 * bumps res_gen (note_res_replace). Same ctx uid +
 * rt_input_gen + res_gen = identical snapshot inputs,
 * compare skipped, phase387 hit exact. Any mismatch
 * runs the exact prior compare, and an exact hit or
 * fill refreshes the recorded identity. */
static inline int ac4_metal_eff_gen_hit(
        int valid,int uid_same,int gen_same,
        uint64_t cached_res_gen,uint64_t res_gen){
    return valid&&uid_same&&gen_same&&
           cached_res_gen==res_gen; }
/* phase409: PSO-plan generation shortcut. The
 * phase384 plan re-compared 16 VB strides + 8 eff
 * tex pointers on every draw after the head identity
 * (ctx uid, VS/PS Res+fn+meta, layout/blend handle+
 * Res, nrtv, ds tex) already matched. VB stride is
 * written only in replay CT_VB (grep-proven sole
 * assignment site), where an actual stride change
 * now bumps vb_input_gen (handle re-resolve already
 * did, phase395; extra bumps only force exact-prior
 * vbmin/plan compares). Eff tex[8] derives from
 * rtv/dsv + rt cache exactly as phase407 proved:
 * same ctx uid + rt_input_gen + res_gen = identical
 * tex. Gen hit (head same + vb/rt gen same +
 * res_gen) skips both loops, phase384 hit exact;
 * any mismatch runs the exact prior compare, and an
 * exact hit or fill refreshes the recorded gens. */
/* phase410: VB Res no-copy. apply_render_state copied
 * c.vb[slot].res (shared_ptr atomic refcount pair) for
 * every bound slot on every draw, and fetch guard
 * slot_cap copied it again per needed slot on guard
 * miss, although both only read ring_valid/ring_buf/
 * ring_offset/buf/bdesc, the draw runs under g_mu,
 * and vb[].res is written only in replay CT_VB and
 * reset on release/replace in every ctx. Referencing
 * the slot in place is identical; a null slot takes
 * the exact prior buf_of path. vbres engaged 578700
 * in 1.20, so this path is proven hot on device. */
static inline int ac4_metal_vb_res_nocopy(int has_res){
    return has_res!=0; }
/* phase412: sampler Res no-copy. sampler_res_of
 * returned the per-ctx sampler_res slot by value
 * (shared_ptr atomic refcount pair) on every call:
 * bind_srv_sampler per declared sampler slot and the
 * comparison-sampler loop per draw on bind-plan miss,
 * plus the CS loops per dispatch, although every
 * caller only reads sampler_state/sampler_comparison,
 * the draw/dispatch runs under g_mu, and the slot is
 * written only at set time, lazy fill here, and reset
 * on release/replace in every ctx. Referencing the
 * slot in place on the exact phase365 hit is
 * identical (incl. a cached null Res); any miss runs
 * the exact prior find_res fill and then references
 * the filled slot. samp engaged 1870622 in 1.20, so
 * this path is proven hot on device. */
/* phase415 swap-write census class bits:
 * 1 blit after DontCare-load swap pass, 2 blit with no
 * swap write this frame, 4 blit near a faulted CB,
 * 8 tornskip frame whose last swap pass loaded
 * DontCare. Logging only. */
static inline uint32_t ac4_metal_swap415_class(
        uint64_t swap_passes,int last_dc,int blit,
        int torn,int fault_near){
    uint32_t m=0;
    if(blit&&swap_passes&&last_dc) m|=1u;
    if(blit&&!swap_passes) m|=2u;
    if(blit&&fault_near) m|=4u;
    if(torn&&swap_passes&&last_dc) m|=8u;
    return m; }
static inline int ac4_metal_samp_res_nocopy(
        uint64_t cached_h,uint64_t h){
    return h && cached_h==h; }
/* phase419: SRV Res+owner no-copy. srv_res_of copied
 * the per-ctx srv_res/srv_owner ResPtr slots (two
 * shared_ptr atomic refcount pairs) into caller
 * locals on every call -- per declared tex/buf slot
 * in bind_srv_sampler on bind-plan miss, the class
 * loops and fill_buf_lens; srv cache hits engaged
 * 995162 times in 1.20, proving the path hot --
 * although callers only read Res fields, the draw
 * runs under g_mu, and the slots are written only
 * at CT_SRV set, this lazy fill, and release/replace
 * reset in every ctx (grep-proven), so no caller use
 * can race a slot reset, exactly as phase412's
 * sampler slot reference. Hit = the exact phase366
 * condition (bound handle, slot handle matches,
 * slot Res non-null, not a view with resource but
 * no owner); raw pointers into the slots are
 * returned with srv_res_cache_hits replayed exact.
 * Any miss runs the exact prior find_res fill into
 * the slots and points at the filled slots, with
 * identical Res/owner identity and usable verdict. */
static inline int ac4_metal_srv_res_nocopy(
        uint64_t h,uint64_t cached_h,int slot_nonnull,
        int view_no_owner){
    return h && cached_h==h && slot_nonnull &&
           !view_no_owner; }
/* phase422: CS UAV Res+owner no-copy, phase419 twin.
 * cs_uav_res_of copied the per-ctx cs_uav_res/
 * cs_uav_owner ResPtr slots (two shared_ptr atomic
 * refcount pairs) into caller locals on every call
 * (cs_uav_tex_of/cs_uav_tex_buf per declared CS UAV
 * slot per dispatch, fill_buf_lens, bufinfo count),
 * although callers only read Res fields, dispatch
 * runs under g_mu, and the slots are written only
 * at CT_UAV set, this lazy fill, and release/replace
 * reset in every ctx (grep-proven sites), so no
 * caller use can race a slot reset. Hit = the exact
 * phase368 condition (bound handle, slot handle
 * matches, slot Res non-null, not a view with
 * resource but no owner); raw pointers into the
 * slots returned, cs_uav_cache_hits replayed exact.
 * Any miss runs the exact prior find_res fill into
 * the slots and points at the filled slots, with
 * identical Res/owner identity and usable verdict. */
static inline int ac4_metal_cs_uav_res_nocopy(
        uint64_t h,uint64_t cached_h,int slot_nonnull,
        int view_no_owner){
    return h && cached_h==h && slot_nonnull &&
           !view_no_owner; }
/* phase423: fixed-state depth/raster Res no-copy.
 * apply_render_state fx-plan miss copied the per-ctx
 * depth_res/raster_res slots via cached_res (two
 * shared_ptr atomic refcount pairs) only to read
 * words/depth_state/raster, although the draw runs
 * under g_mu and the slots are written only by the
 * cached_res fill there and release/replace clear_slot
 * in every ctx (grep-proven sites), so no use can race
 * a slot reset. Hit = exact cached_res condition
 * (h && slot_h==h, incl. cached null): reference the
 * slot in place, replay res_cache_hits exact (the
 * fx-plan replay delta reads it). Miss = exact prior
 * cached_res held in a local. Identical Res identity,
 * stencil/depth-used verdicts and raster parse. */
static inline int ac4_metal_fx_res_cached(
        uint64_t slot_h,uint64_t h){
    return h&&slot_h==h; }
/* phase424: CS shader Res no-copy at dispatch,
 * phase404 VS/PS twin. impl_dispatch resolved the CS
 * shader via cached_res every dispatch, returning the
 * per-ctx shader_res[CS] slot BY VALUE (shared_ptr
 * atomic refcount pair per dispatch even on a hit),
 * although downstream consumers take const ResPtr&
 * (cs_plan_inputs_same/fill, ensure_class_masks) or
 * only read fields, dispatch runs under g_mu, and
 * shader_res slots are written only by cached_res
 * fills, stage_res_of GS/HS lazy fill, and release/
 * replace clear_slot in every ctx (grep-proven), so
 * no use can race a slot reset. Hit = exact
 * cached_res hit condition (h && slot_h==h, incl.
 * cached null): reference the slot in place, replay
 * res_cache_hits exact. Miss = exact prior
 * cached_res held in a local. Identical Res
 * identity/fnv/fn downstream either way. */
static inline int ac4_metal_cs_shader_res_cached(
        uint64_t slot_h,uint64_t h){
    return h&&slot_h==h; }
/* phase425: GS/HS stage Res no-copy at draw.
 * stage_res_of returned the per-ctx shader_res[stage]
 * slot BY VALUE (shared_ptr atomic refcount pair per
 * GS/HS-bound draw even on a hit; gshs engaged 2460
 * in 1.20), although both callers only read fnv, the
 * draw runs under g_mu, and shader_res slots are
 * written only by cached_res fills, this lazy fill,
 * and release/replace clear_slot in every ctx
 * (grep-proven), so no use can race a slot reset.
 * Hit = exact phase375 stage_res_hit condition
 * (h && cached_h==h, incl. cached null): reference
 * the slot in place, gshs_cache_hits exact. Miss =
 * exact prior find_res fill into the slot, then
 * reference the filled slot. Identical Res identity/
 * fnv downstream either way. */
static inline int ac4_metal_stage_res_nocopy(
        uint64_t cached_h,uint64_t h){
    return h&&cached_h==h; }
/* phase426: pass-first Res no-copy in note_pass_draw.
 * First encoded draw of each pass copied raster_res,
 * blend_res, shader_res[PS] and (with DS) depth_res
 * ResPtr slots BY VALUE (up to 4 shared_ptr atomic
 * refcount pairs per pass) only to read
 * scissor/blend/class_flags/fnv/words, under g_mu;
 * slots written only by cached_res fills (fx/PSO/
 * VS-PS paths), stage_res_of, and release/replace
 * clear_slot in every ctx (grep-proven), so no use
 * can race a slot reset. Hit = exact prior ternary
 * condition slot_h==h (incl. 0==0, whose slot value
 * is referenced as-is): reference slot in place.
 * Miss = exact prior find_res held in a local.
 * Identical Res identity and DontCare-learn verdicts
 * either way; no other counter touched. */
static inline int ac4_metal_pass_first_res_cached(
        uint64_t slot_h,uint64_t h){
    return slot_h==h; }
/* phase427: dc-sig PS Res no-copy in
 * ensure_render_encoder. Every new pass (pass break,
 * not encoder reuse) copied shader_res[PS] ResPtr
 * slot BY VALUE (shared_ptr atomic refcount pair per
 * pass) only to read fnv for the phase229 dc_sig,
 * under g_mu; shader_res slots are written only by
 * cached_res fills (VS/PS/CS paths), stage_res_of
 * lazy fill, and release/replace clear_slot in every
 * ctx (grep-proven), so no use can race a slot
 * reset. Hit = exact prior ternary condition
 * slot_h==h (incl. 0==0, whose slot value is
 * referenced as-is): reference slot in place. Miss =
 * exact prior find_res held in a local. Identical
 * Res identity, fnv and dc_sig either way, so the
 * phase229 DontCare-learn verdict is unchanged; no
 * other counter touched. */
static inline int ac4_metal_dc_sig_res_cached(
        uint64_t slot_h,uint64_t h){
    return slot_h==h; }
/* phase428: RT/DSV Res+owner no-copy in rt_tex_of.
 * Every eff-plan-miss target slot copied rt_res/
 * rt_owner ResPtr slots BY VALUE (two shared_ptr
 * atomic refcount pairs per slot, rt749856 in 1.20)
 * only to read kind/tex, under g_mu; slots are
 * written only by this lazy fill and release/replace
 * reset in every ctx (grep-proven), so no use can
 * race a slot reset. Hit = exact phase370
 * rt_cache_hit condition: raw Res* into the slots,
 * rt_res_cache_hits exact. Miss = exact prior
 * find_res fill, then point at the filled slots.
 * Identical Res/owner identity and tex either way;
 * owner-itself-a-view still falls back to tex_of. */
static inline int ac4_metal_rt_res_nocopy(
        uint64_t cached_h,uint64_t h,int has_res,
        int view_no_owner){
    return h && cached_h==h && has_res &&
           !view_no_owner; }
/* phase429: tex_of/buf_of (and buf_view_offset/
 * view_num_stride/guest_buf_len via find_res_raw)
 * copied the ResPtr out of G.res on every call
 * (shared_ptr atomic pair, plus owner copy) only
 * to read kind/tex/buf/format/view fields, under
 * g_mu; G.res entries are erased/replaced only
 * under the same lock, so a raw Res* read inside
 * the call cannot race a reset. No-owner calls
 * now read raw; owner-wanted calls assign the
 * exact prior ResPtr from the same map iterator
 * (one find, identical identity). Identical
 * tex/buf/format/owner either way. */
static inline int ac4_metal_res_raw_nocopy(
        int has_res,int owner_wanted){
    return has_res && !owner_wanted; }
/* phase430: ensure-fn Res no-copy.
 * ensure_shader_fn took the shader ResPtr BY VALUE
 * (shared_ptr atomic refcount pair) on every CS
 * dispatch and every PSO-plan-miss draw (VS+PS),
 * and forwarded copies to restore_shader_meta /
 * load_shader_function, only to read/mutate pointee
 * fields. Every caller holds its ResPtr for the
 * whole call (grep-proven: vs/ps/cs const refs in
 * pipeline_for_ctx/impl_dispatch, locals r in
 * function_for_fnv/create_shader; no temporary is
 * ever passed), so const ResPtr& keeps the exact
 * same Res alive with identical identity, fn/meta
 * mutation and compile behaviour. Null Res still
 * returns false exact prior (counted miss). */
static inline int ac4_metal_ensure_fn_nocopy(
        int has_res){
    return has_res != 0; }
/* phase431: clear-key Res raw read.
 * res_key/clear_key_of copied the ResPtr out of
 * G.res (shared_ptr atomic refcount pair) on every
 * call -- per pass attach (eff RT/DSV clear lookup),
 * per guest clear, and per handle in the hazard
 * clear scans -- only to read kind/resource/view
 * subset fields, and eff_has_pending_clear copied
 * per RTV/DSV on its plan miss. All callers run
 * under g_mu (same lock phase429 raw reads rely
 * on; G.res mutated only under it) and read the
 * fields in-call only, so find_res_raw gives the
 * identical Res/key with no copy. Null Res keeps
 * the exact prior handle-as-key result (miss). */
static inline int ac4_metal_clear_key_nocopy(
        int has_res){
    return has_res != 0; }
/* phase432: sub-mip owner Res no-copy.
 * sub_mip_slice took the owner ResPtr BY VALUE
 * (shared_ptr atomic refcount pair) on every
 * copyRegion/resolve/updateSubresource/readback
 * subresource decode (up to 2x per copy/resolve),
 * only to read kind/tdesc.mip_levels. It was the
 * last by-value ResPtr parameter in the backend
 * (grep-proven). Every caller holds its owner in
 * a local for the whole call (downer/sowner in
 * impl_copy_region_inner/impl_resolve, owner in
 * update/readback; no temporary ever passed), so
 * const ResPtr& keeps the exact same Res alive
 * with identical mip/slice decode. Null owner
 * keeps exact prior mips=1 (counted miss). */
static inline int ac4_metal_sub_mip_nocopy(
        int has_owner){
    return has_owner != 0; }
/* phase433: ctx raw read, no shared_ptr copy.
 * find_ctx returned shared_ptr<Ctx> BY VALUE
 * (atomic refcount pair) on every D3D call through
 * apply_and_record (~10k calls/frame scene, its own
 * round3 comment), although every caller only uses
 * the Ctx in-call under AC4_LOCK and G.ctxs plus the
 * single-entry cache hold the shared_ptr for the
 * whole call (ctxs entries written only by find_ctx
 * create + alias_context, which clears the cache;
 * shutdown clears both). Cache hit returns the raw
 * Ctx* with no copy; miss runs the exact prior map
 * find/create + cache fill. h=0 keeps the exact
 * prior cache-clear + dummy-entry path (miss). */
static inline int ac4_metal_ctx_raw_nocopy(
        int cache_hit){
    return cache_hit != 0; }
/* phase434: set-time Res fill direct to slot.
 * replay CT_CB/CT_SRV/CT_UAV set-miss fills copied
 * the ResPtr through a local (find_res return copy
 * + slot copy-assign + local dtor; CT_CB also via
 * a CbBind copy-assign) on every actual bind change
 * per slot, although the slot/owner identity and
 * ring snapshot only need the one held copy each.
 * Assign find_res straight into the slot (move-
 * assign), read kind/resource/ring from the slot,
 * owner copy/find_res exact prior; CT_CB moves the
 * filled CbBind into cur. Identical Res/owner/ring
 * values in every slot. Null Res (unbound/unknown
 * handle) keeps exact prior null slots (miss). */
static inline int ac4_metal_set_fill_nocopy(
        int has_res){
    return has_res != 0; }
/* phase435: lazy-fill Res direct to slot.
 * rt_tex_of/srv_res_of/cs_uav_res_of cache-miss
 * lazy fills copied Res+owner ResPtr through
 * locals (find_res return copy + owner copy/
 * find_res + two slot copy-assigns + two local
 * dtors) on every miss, although the slots only
 * need the one held copy each - the phase434
 * set-time twin those fills missed. Assign
 * find_res straight into the Res slot (move-
 * assign), owner slot = find_res(resource) for
 * a view else the one necessary copy of the Res
 * slot. Identical Res/owner identity in every
 * slot. Null Res keeps exact prior null slots
 * (miss). */
static inline int ac4_metal_lazy_fill_nocopy(
        int has_res){
    return has_res != 0; }
/* phase436: VB/IB Res fill direct to slot.
 * replay CT_VB/CT_IB set-miss fills copied the
 * owner ResPtr through a local (buf_of copy-assign
 * into the local + slot copy-assign + local dtor)
 * on every actual VB/IB bind change, although the
 * slot only needs the one held copy (phase434 did
 * CB/SRV/UAV, phase435 the lazy fills; VB/IB were
 * the remaining set fills). Reset the slot, then
 * buf_of writes the owner straight into it: the
 * reset is load-bearing, buf_of leaves *owner
 * untouched on unknown/null/view-resource-miss,
 * and the exact prior fresh local was null there,
 * so the slot ended null. Identical owner identity
 * in the slot either way; buf_of return still
 * ignored, exact prior. */
static inline int ac4_metal_vb_ib_fill_nocopy(
        int has_owner){
    return has_owner != 0; }
/* phase437: OM UAV Res raw read, no ResPtr copy.
 * om_uav_res_of was the last Res+owner resolver
 * still copying both ResPtrs (find_res copy +
 * owner copy, uo=ur copy when not a view) on every
 * fill_buf_lens / om_uav_tex_of call, although both
 * callers only read fields in-call (view_len_from_res
 * already takes const Res*, tex return is ObjC),
 * exactly the srv/cs_uav raw contract of phases
 * 419/422. Fresh resolve stays fresh: the phase391
 * OM UAV cache undo is NOT revived, no slot/cache
 * added. find_res_raw returns the identical Res
 * identity find_res copied; null stays null, owner-
 * is-view fallback contract unchanged. */
static inline int ac4_metal_om_uav_res_nocopy(
        int has_res){
    return has_res != 0; }
/* phase438: clear-scan OM Res raw read, no ResPtr
 * copy. scan_om (clr-scan miss path, up to 64 OM UAV
 * slots per draw) copied a ResPtr via find_res only
 * to read null/kind/resource in-call, exactly the
 * raw contract of phases 419/422/437. Fresh resolve
 * stays fresh: phase391 OM UAV cache undo NOT
 * revived, no slot/cache added; find_res_raw returns
 * identical Res identity, null stays null, so
 * clr_complete and the clear key are exact prior. */
static inline int ac4_metal_clr_om_res_nocopy(
        int has_res){
    return has_res != 0; }
/* phase439: sc19 raster Res raw read, no ResPtr
 * copy. The phase398 sc19 plan-miss path copied
 * the raster ResPtr (slot copy on cache match,
 * find_res copy otherwise) only to read
 * raster.scissor in-call, draw under g_mu - the
 * raw contract of phases 419/422/437/438. Slot
 * match reads c.raster_res.get() in place,
 * mismatch find_res_raw; identical Res identity,
 * null stays null, sc19 verdict/plan fill exact
 * prior, phase398 plan itself untouched. */
static inline int ac4_metal_sc19_res_nocopy(
        int has_res){
    return has_res != 0; }
/* phase440: OM UAV bind single resolve, no
 * ResPtr copy. The PS OM-UAV bind loop (uav-plan
 * miss, per declared slot) ran tex_of + buf_of +
 * buf_view_offset: up to 4 G.res hash finds/slot
 * (view recursion in each), although phase437
 * om_uav_res_of resolves Res+owner raw in <=2
 * finds and t/b/boff derive from those fields
 * in-call under g_mu exactly as cs_uav_tex_buf
 * (phase422) does for CS. Usable (owner not a
 * view): t = view tex else owner tex, b = owner
 * buf, boff = phase127 view offset vs guest len
 * from owner byte_width. Unusable (owner itself
 * a view): exact prior tex_of/buf_of/
 * buf_view_offset recursion. Fresh resolve every
 * call, phase391 OM UAV cache undo NOT revived,
 * binds/placeholders exact prior. */
static inline int ac4_metal_om_uav_bind_nocopy(
        int has_res){
    return has_res != 0; }
/* phase441: content_gen bump Res raw read, no
 * ResPtr copy. impl_copy_inner/copy_region_inner/
 * clear_uav_inner each did buf_of(dst,&o) (owner
 * ResPtr copy out of G.res) only to bump
 * o->content_gen when buf_of returned a buffer,
 * under g_mu - raw contract of 419/422/437-440.
 * Raw walk mirrors buf_of exactly: follow RK_VIEW
 * resource links via find_res_raw to the leaf
 * owner (missing/null link = no owner, exact prior
 * untouched *owner), bump iff leaf exists and
 * leaf->buf non-nil (exact prior buf_of return).
 * Following buf_of/tex_of calls untouched. */
static inline int ac4_metal_cgen_bump_nocopy(
        int has_owner,int has_buf){
    return has_owner != 0 && has_buf != 0; }
/* phase442: copy/copyRegion tex+buf single resolve.
 * impl_copy_inner ran buf_of+tex_of per handle and
 * impl_copy_region_inner tex_of(owner copy)+buf_of
 * per handle: 2 G.res hash finds + view recursion
 * twice (+ owner ResPtr copy in copyRegion) to get
 * tex/buf/owner of the same Res, under g_mu.
 * One raw walk mirrors tex_of/buf_of exactly: tex
 * stops at an RK_VIEW with its own tex (ASTC view,
 * owner = its resource Res) else leaf tex/owner;
 * buf always walks RK_VIEW links to the leaf buf;
 * missing/null link = nil tex/buf, null owner
 * (exact prior untouched owner). res_raw census
 * replayed exact per tex/buf walk level. */
static inline int ac4_metal_copy_res_nocopy(
        int has_res){
    return has_res != 0; }
/* phase443: generateMips Res raw read, no ResPtr
 * copies. impl_generate_mips_inner did
 * tex_of(srv,nullptr,&owner) (owner ResPtr copy)
 * plus find_res(srv) (view ResPtr copy) per call,
 * only to read vr/owner tex for the round18
 * view-subset census, under g_mu. One raw walk
 * mirrors tex_of exactly: stop at first RK_VIEW
 * with its own tex (t = view tex, owner = its
 * resource Res) else leaf tex/owner; missing/null
 * link = nil t, null owner (exact prior untouched
 * owner); vr = start Res identity. res_raw owner
 * census replayed exact per visited level. */
static inline int ac4_metal_genmip_res_nocopy(
        int has_res){
    return has_res != 0; }
/* phase445: updateSubresource Res raw read, no
 * owner ResPtr copy. impl_update_inner ran
 * buf_of(dst,&owner) (owner ResPtr copy) per call
 * and, on the texture path, tex_of(dst,nullptr,
 * &owner) re-walking the same RK_VIEW chain with
 * a second owner copy, under g_mu. One raw walk
 * mirrors both exactly: buf/owner from the leaf
 * Res, tex stops at first RK_VIEW with its own
 * tex (owner = its resource Res) else leaf
 * tex/owner; owner = buf owner iff buf non-nil
 * (exact prior early return) else tex owner;
 * missing/null link = nil buf/tex, null owner.
 * res_raw owner census replayed exact: buf walk
 * levels always, tex walk levels only when buf
 * nil (exact prior conditional tex_of call). */
static inline int ac4_metal_upd_res_nocopy(
        int has_res){
    return has_res != 0; }
/* phase444: clearRTV/clearUAV tex+key single raw
 * resolve, no second hash find. Both did
 * tex_of(h) then clear_key_of(h) for the same
 * handle under g_mu: two G.res finds (plus view
 * recursion in tex_of) only to read tex + view
 * subset. One find_res_raw gives both: tex walk
 * mirrors tex_of exactly (stop at first RK_VIEW
 * with its own tex, else leaf tex; missing/null
 * link = nil), key = clear_key_of_res(h, r)
 * identical; res_raw + clear_key census replayed
 * exact per level/call. Fallback-swapchain RTV
 * keeps exact prior clear_key_of(new handle). */
static inline int ac4_metal_clear_res_nocopy(
        int has_res){
    return has_res != 0; }
/* phase446 HARDER batch: every remaining draw/
 * dispatch miss-path ResPtr store copy in one
 * phase. cached_res returned the slot ResPtr by
 * value (atomic pair + store copy-assign + temp
 * dtor) at its 7 miss callers (fx depth/raster,
 * PSO layout/blend, VS/PS/CS shader); it now
 * returns the slot by const& and callers point
 * at the slot, identical identity (slot held by
 * ctx under g_mu, refilled only on handle change
 * at those same entry sites, never mid-use).
 * The 13 find_res miss stores (dc-sig PS,
 * cb_latest, VB-plan layout x2, pass-first
 * raster/blend/PS/depth, scene raster/depth/
 * blend, fetch-guard layout, IB-span owner via
 * buf_of) copied ResPtr only to read fields
 * in-call under g_mu; find_res_raw / raw view
 * walk gives identical Res, null exact, IB
 * res_raw owner census replayed per walk level.
 * Per-site counters unchanged; miss_raw counts
 * each converted raw read. */
static inline int ac4_metal_miss_raw_nocopy(
        int has_res){
    return has_res != 0; }
/* phase447 HARDER batch: remaining multi-walk
 * tex_of+buf_of+buf_view_offset / buf_of(&owner) /
 * tex_of(&owner) / buf_of+view_len_clamped sites
 * (~15: SRV/CS/OM tex_buf fallbacks, fill_buf_lens
 * x3, bufinfo, clearUAV buf, VB x2, IB, resolve x2,
 * dispatch log x2) each re-walked the RK_VIEW chain
 * 2-4x with hash finds + owner ResPtr copies.
 * Single raw walks mirror tex_of/buf_of/
 * buf_view_offset/view_len_clamped exactly (ASTC
 * view tex stop, leaf buf/owner even when buf nil,
 * stride from resource Res, guest from leaf,
 * oob offset 0 + throttled log, clamp census),
 * res_raw census replayed per prior walk level,
 * null/missing exact. */
static inline int ac4_metal_tb_raw_nocopy(
        int has_res){
    return has_res != 0; }
/* phase448 HARDER pass-begin batch: ensure_render_
 * encoder ran up to 5 unordered_set counts on
 * dc_sig (color/stencil/depth DontCare + blacklists,
 * phase229/356/1.00) + clear_key_of hash find per
 * RTV + clear_key_of(dsv) and clear_dsv.find twice
 * per pass. Verdicts cached direct-mapped by sig,
 * gen bumped on every learn mutation (sole mutation
 * site end_encoders learn block, grep-proven; streak
 * clears bump explicitly), identical apply/stencil/
 * depth verdicts. DSV clear key+find once, RTV/DSV
 * key from held rt_res slot when handle matches
 * (clear_key census replayed), else exact prior. */
static inline int ac4_metal_dc_vcache_hit(
        int valid, uint64_t cached_sig, uint64_t sig,
        uint64_t cached_gen, uint64_t gen){
    return valid && cached_sig == sig &&
           cached_gen == gen; }
static inline uint32_t ac4_metal_dc_vcache_slot(
        uint64_t sig){
    return (uint32_t)((sig ^ (sig >> 33)) & 255u); }
/* phase449: clear_key_of/res_key direct cache.
 * Both re-found Res in G.res per call (clear in-pass
 * scan per RTV, flush view scan over all G.res,
 * hazard/release paths); view subset/resource are
 * immutable in a Res and every handle replacement/
 * release bumps res_gen (note_res_replace/release,
 * grep-proven sole sites), so handle+res_gen hit
 * returns identical key/res, clear_key census
 * replayed from stored has_res. */
static inline int ac4_metal_clr_key_cache_hit(
        int valid, uint64_t cached_h, uint64_t h,
        uint64_t cached_gen, uint64_t gen){
    return valid && cached_h == h &&
           cached_gen == gen; }
static inline uint32_t ac4_metal_clr_key_slot(
        uint64_t h){
    return (uint32_t)(((h >> 4) ^ h) & 511u); }
/* phase450: attach loop read t.pixelFormat/width/
 * height/sampleCount + bpp_for_mtl up to ~20x per
 * RTV and ~25x for DS per pass (ObjC property calls
 * + switch). Read once into locals per attachment,
 * identical values/bytes/verdicts. */
static inline int ac4_metal_attach_local_nocopy(
        int has_tex){
    return has_tex != 0; }
/* phase451 HARDER map-family batch: Map/Unmap/
 * UnmapData/Readback (host census Map/Unmap x883k)
 * each buf_of(&owner)/tex_of(&owner) copied the
 * owner ResPtr (atomic pair + assign + dtor) only
 * to read/mutate fields in-call under g_mu; no
 * called path releases/replaces the handle mid-
 * call (alloc_ring/find_ctx/impl_update grep-
 * checked, AC4_LOCK held), so G.res ownership
 * keeps the raw Res live exactly. Single raw
 * walks mirror buf_of/tex_of exactly (leaf buf
 * owner even buf nil, ASTC view tex stop with
 * resource-Res owner, broken chain nil tex +
 * null owner -- every caller short-circuits on
 * nil tex/buf first), res_raw owner census
 * replayed per prior walk level; readback guest
 * len from the same leaf owner instead of a
 * second guest_buf_len walk, identical value. */
static inline int ac4_metal_map_raw_nocopy(
        int has_res){
    return has_res != 0; }
/* phase452 HARDER fx attachment locals: the fixed-
 * state plan block in apply_render_state read the
 * attachment tex width/height (ObjC property calls)
 * up to 7x per draw -- fx_att_same compare, fx_same
 * compare, plan fill, viewport fallback, scissor-off
 * rect (sv + MTLScissorRect), scissor-on clip +
 * partial check -- all on eff_first_tex(eff_in),
 * the identical tex (att0/rt0 are the same call).
 * Read once into locals at block entry, identical
 * values/verdicts/rects; nil tex = exact prior 0s
 * and every use stays behind its prior nil guard. */
static inline int ac4_metal_fx_att_local_nocopy(
        int has_tex){
    return has_tex != 0; }
/* phase453 HARDER class property locals batch:
 * bind_srv_sampler wrong-class chain read
 * t.textureType up to 4x per declared SRV slot
 * (else-if per class mask) + t.pixelFormat; the
 * render+CS depth loops read t.pixelFormat 2x
 * (verdict + log arg) and tex3d loops
 * t.textureType 2x per class slot per draw/
 * dispatch; store_dc_attach read width/height/
 * pixelFormat in the shape compare and again in
 * the shape assign per pass attach. Read each
 * property once into a local (bind_srv reads only
 * the properties its masks need, never adding a
 * read), identical verdicts/logs/shape. */
static inline int ac4_metal_cls_prop_local_nocopy(
        int has_tex){
    return has_tex != 0; }
/* phase454 HARDER pipeline-key + VB/IB property
 * locals: pipeline_for_ctx RT loop read pixelFormat
 * 2x and sampleCount up to 3x per RTV on every PSO
 * plan miss, DS branch pixelFormat/sampleCount 2x;
 * VB bind loop read b.length for guest_len and
 * again in the bind guard per slot per draw; IB
 * path read ib.length for guest_len and again in
 * the offset guard per indexed draw. Read each
 * once into locals with the exact prior short-
 * circuit order (no read added), identical key/
 * guest_len/verdicts. */
static inline int ac4_metal_key_prop_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase455 HARDER CS fill counts: the phase388
 * plan fill re-scanned all 14 CB + 31 SRV + 16
 * sampler + 15 UAV slots counting bound handles
 * the bind loops directly above had just walked
 * (76 slot re-reads per CS plan miss). Accumulate
 * the four counts inside those bind loops (CB
 * h&&res, SRV/sampler/UAV handle non-zero -- the
 * exact fill predicates; no bind-loop callee
 * mutates c.cb/srv/sampler/cs_uav handles, only
 * Res caches), identical replay388 values. */
static inline int ac4_metal_cs_fill_nocopy(
        int plan_miss){
    return plan_miss != 0; }
/* phase456 HARDER DS attachment locals: pass_desc_
 * template reset + ensure_render_encoder DS branch
 * + depth resolve re-read pd.depthAttachment /
 * pd.stencilAttachment ObjC property getters 45x
 * total, ~20x per pass at ~127 passes/frame, for
 * the same two attachment objects. Cache da/sa
 * locals once per scope; identical fields/order/
 * verdicts, phase229 DontCare untouched. */
static inline int ac4_metal_ds_att_local_nocopy(
        int has_pd){
    return has_pd != 0; }
/* phase457 HARDER render_desc descriptor locals:
 * att.pixelFormat was re-read 19x per RT in the
 * integer-format blend chain (value just assigned
 * from sanitize_rt_fmt), d.rasterSampleCount
 * re-read after assign, vd.attributes[i]/
 * vd.layouts[idx] ObjC subscripts 3-4x per elem/
 * slot (exact + generic), vs.vertexAttributes
 * array+count re-read per generic elem. Locals
 * once, identical descriptor/verdicts; generic
 * count read only where prior read it (no read
 * added on layout_elems path). */
static inline int ac4_metal_desc_prop_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase458 HARDER copy/resolve fmt locals:
 * tex_reinterpret re-read t.pixelFormat 4x,
 * impl_copy_inner re-read dt.pixelFormat +
 * st/dt width/height getters per slice x mip
 * iteration, impl_resolve_tex re-read dt/st
 * pixelFormat 6x. Locals/hoist once; identical
 * verdicts, copy extents and byte counts. */
static inline int ac4_metal_copy_fmt_local_nocopy(
        int has_tex){
    return has_tex != 0; }
/* phase459 HARDER copyRegion fmt locals: tex->tex
 * branch re-read dt.pixelFormat 4x (reinterpret,
 * ASTC verdict, depth census, bpp), buf->tex
 * dt.pixelFormat 3x, tex->buf st.pixelFormat 3x.
 * One fmt local per branch; identical verdicts,
 * extents, pitch and byte counts. */
static inline int ac4_metal_region_fmt_local_nocopy(
        int has_tex){
    return has_tex != 0; }
/* phase460 HARDER tex prop locals remainder:
 * tex_slice_count textureType/arrayLength 2x each,
 * copy dt.sampleCount 2x, copyRegion dt/st
 * sampleCount 3x, genmips t.pixelFormat 5x +
 * vr/owner tex getters 3x each, clear_uav
 * t.pixelFormat 2x, update bpp_for_mtl 3x,
 * tex->buf st.textureType 2x. Locals once,
 * identical verdicts/extents/counts. */
static inline int ac4_metal_tex_prop_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase461 HARDER buffer contents/storage locals:
 * indexed draw ib.storageMode+contents read in
 * span block and again in strip block, contents
 * again per src, strip_top expr recomputed,
 * ib.length in first-draw marker; rain/fog buf2
 * contents 2x + length 2x; Map read/rename/noov/
 * backing ring+sb contents/length 2-3x each
 * (Map ~883k host); readback b.length 2x, ring
 * contents 2x, t.pixelFormat 3x. Locals once,
 * identical verdicts/bytes/pointers. */
static inline int ac4_metal_buf_prop_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase462 HARDER texture-create descriptor
 * locals: td.textureType re-read ~10x, arrayLength
 * 7x, storageMode 4x, mipmapLevelCount 2x,
 * is_depth_fmt(r->mtl_format) 4x per create
 * (incl wg adopt, fallback retry, slices18, grey
 * fill, upload loop). Locals updated at the exact
 * fallback reassigns, identical descriptor/verdicts. */
static inline int ac4_metal_tex_create_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase463 HARDER view-create owner locals: o->tex chain
 * re-walked ~15x per SRV/RTV/UAV/DSV create,
 * o->tex.pixelFormat 6x, textureType 7x,
 * mipmapLevelCount 2x (subset + A8 swizzle).
 * ot/ofmt/otype locals once, identical subset
 * verdicts/view type/format/slices. */
static inline int ac4_metal_view_create_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase464 HARDER present swap/drawable locals:
 * swap_tex width/height 4x each, pixelFormat
 * 4x, layer drawableSize 2x + pixelFormat 2x,
 * drawable.texture chain 5x + dt width/height
 * 2x each per present, although pres391 already
 * read drawable w/h/fmt. Locals once, identical
 * layer size/format, crop verdict, blit extent. */
static inline int ac4_metal_present_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase465 HARDER buffer/1D/3D create locals:
 * buffer r->buf.contents 2x + byte_width 3x +
 * bind_flags 2x; tex1d td.width/textureType/
 * mipmap/arrayLength readbacks, tex3d td.width/
 * height/depth 2x each + mipmap readback;
 * count_tex_format18 d->format 3x. Locals first,
 * identical descriptor/bytes/resident count. */
static inline int ac4_metal_create_rest_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase466 HARDER map/unmap/readback staging locals:
 * Map backing return re-read b.contents, tex
 * Map map_row_pitch 3x + staging.size 3x,
 * Unmap staging.size 2x, UnmapData staging
 * size 4x/pitch 3x/data 2x (data per repack
 * row), readback pitch*h 3x. Locals once,
 * identical pointers/bytes/pitch/verdicts. */
static inline int ac4_metal_map_rest_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase467 HARDER replay command locals:
 * cmd.type/stage/slot per bind slot, cmd.hs[i] ~12x/slot, hs/words size per loop/element in replay
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_replay_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase468 HARDER end_encoders pass locals:
 * G.pass_sig ~23x + G.pass_draws 6x + dc-learn 6-field sum twice + encoder check/message in end_encoders
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_endenc_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase469 HARDER commit_cb command-buffer locals:
 * G.cb checked/messaged 6x, G.op_head per op copy, handler GPU start/end 3x + error 6x, op kind/a/b/n per fault element
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_commitcb_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase470 HARDER ensure/note_op/recover locals:
 * note_op op_n/op_head 2-3x, ensure_cb G.cb/G.queue re-reads, ensure_blit G.benc 5x, recover G.device 2x
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_ensure_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase471 HARDER swapchain/alias locals:
 * create_swapchain d->width/height 3x each, r->mtl_format 4x, G.layer 3x; resize/resize2 r->kind 3x; set_drawable_source G.layer 6x.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_swap_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase472 HARDER shader/layout/state create locals:
 * cached->second 2x, elems data/size, e.slot 4x/slot_class 3x/step_rate 3x per elem, words data/size 2x each, blend re-read.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_statecre_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase473 HARDER release locals:
 * r shared_ptr truthiness/kind/tex re-reads, tex_resident_bytes 2x, per-ctx cb/vb/sampler/srv/uav/rt slot shared_ptr == per slot (~700/ctx).
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_release_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase474 HARDER command-record wrapper locals:
 * VB strides/offsets null per slot, RT hs.size per pad, VP words size, copy-region box6 7x, RT-UAV keep/rtvs/cmd.a[2] per slot, finish log size 3x, execute it->second 2x.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_cmdrec_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase475 HARDER ctx/note wrapper locals:
 * note20/note21/unforwarded G.stats address per case (~70 sites); scissors words.assign iterator walk; blend/clear-rtv factor loop x4; clear-uav words.assign; update bytes.assign iterator walk; minlod set/get ResPtr copy per call.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_ctxnote_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase476 HARDER prebuild recipe locals:
 * prebuild seed/exact/seeded vectors grow realloc per push; dedupe keep realloc; compaction fwrite per record + exact+seeded size 2x; exact loop vs/ps_fnv + sample_count re-reads; seeded loop cs/vs/ps_fnv re-reads x2 each.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_prebuild_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase477 HARDER bake/build-all-shaders locals:
 * bake loop k.vs/ps/cs/state_fnv re-reads per key + archive empty per serialize; build-all ident loop hasSuffix x3 + NSFileManager defaultManager + strlen walk per file (14194); batch/final ok/fail/cs atomic load() x4 each repeated in log/progress/stats/return after workers joined.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_bakeall_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase478 HARDER whole-game/pressure/stats locals:
 * trim fn/pipe size + cap x2; whole-game e.fnv/blob_bytes/w/h/block re-reads per slice/mip (10279 entries) + td.textureType readback; recorded/dump rec_keys.size x2/x3; pressure/evict cap x2 + map_staging.capacity x2/res; stats r.kind/tex_bytes/alloc/byte_width re-reads + swap ResPtr copy per stats call.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_wgstats_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase479 HARDER sampler/state-cache/MSL-compile/archive locals:
 * aniso word x2, state_cache[key] hash x2/create, depth read/write mask x2 in side loop, sampler lodMin readback, compile device/entry.c_str/functionNames x2, archive x2/add + defaultManager x3/serialize.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_statearch_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase480 HARDER init/background/command-list locals:
 * cfg max_live/cb_ring re-reads, G.device x12 in init placeholders/archive, defaultManager x3 + archive_bytes x3, background ternary x3, flush/finish/execute G.stats + deferred re-reads, execute cmds shared_ptr copy.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_initcmd_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase481 HARDER clear/flush-pending locals:
 * rgba[0..2] re-reads in census+store, ct.pixelFormat x3, swapchain_h x2, pass_nrtv/renc/pass_draws re-reads, clear-key r kind/resource x2, flush hs[i] x3 + rv.second fields + t.pixelFormat per entry.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_clearflush_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase482 HARDER store-track/pass-match locals:
 * note_tex_read G.stats/store_track/it->second re-walks per SRV/UAV tex, store_dc_attach tr pending/read/learned/streak/bytes re-reads, pass_matches e.tex/G.pass_tex array re-index per slot.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_storetrack_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase482 HARDER note-pass/scene census locals:
 * verts*instances x2 in note_pass_draw, G.stats walks per census counter in both note fns, pass_w/h x2, vsh/psh shared_ptr field walks + psh->fnv x6 in scene census
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_notescene_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase484 HARDER ring/overflow allocator locals:
 * alloc_ring_slice G.ring_seg/cursor/seg_bytes/commit_seq_next/presents/ovf fields re-read per Map/update rename, chunk cursor/cap/gen re-walks in both overflow scans.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_ringalloc_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase483 HARDER dispatch head/plan locals:
 * G.stats walks throughout impl_dispatch, cs shared_ptr fnv x5 + effects_quality x2 + cs slot/mask fields x10 in tail compare
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_dispatch_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase484 HARDER ring-alloc/update locals:
 * aligned+65536 x7 in alloc_ring_slice, commit_seq_next x4, G.stats walks in ring/update, w*bpp x3 + t width/height getters in update
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_ringupd_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase485 HARDER resolve/genmips/clear-uav + ring need fix locals:
 * phase484 need484 self-init (UB, intended aligned+65536 x7) fixed exact + ringalloc counter wired; genmips t.mipmapLevelCount/sampleCount re-reads, clear_uav v/pat/chunk re-walks, resolve hs locals.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_resolveclear_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase486 HARDER bind-cache/ring-bind locals:
 * note_ring_bind G.ring/ring_touched_mask/ovf_chunks/commit_seq_next/presents/stats re-walks per bind (13018 binds worst CB), bc_set_buf/tex/samp G.stats walks per bind.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_bindcache_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase487 HARDER srv/cb bind-loop locals: locals once,
 * identical verdicts/bytes/order. */
static inline int ac4_metal_srvbind_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase488 HARDER buf-lens fill locals: locals once,
 * identical verdicts/bytes/order. */
static inline int ac4_metal_lensfill_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase489 HARDER class-mask/class-bind locals: locals once,
 * identical verdicts/bytes/order. */
static inline int ac4_metal_classbind_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase490 HARDER res-cache/tex-buf walk locals: sampler/stage res row+slot refs, clr-key res_gen, ctx/tex_of/buf_of/tex_buf_of stats+field re-walks per slot/walk
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_rescache_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase491 HARDER shader-meta/fnv publish locals: function_for_fnv/restore/ensure r->fnv x13 + r field re-walks per publish/restore, operator[] insertion semantics kept
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_shmeta_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase492 HARDER cb-latest/bc-set/rotate locals: cb_latest b/r ring fields + stats per CB slot/draw, bc_set_* stats, bc_reset array bases, rotate_ring seg/inflight re-walks
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_cblatest_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase493 HARDER pipeline-evict/archive locals: evict_pipelines_to G.pipelines/size/end + oldest->second.last_use per element per eviction, archive stats/path re-walks
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_evictarch_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase494 HARDER present-source census locals: note_present_src G.stats x23/present + log113_first_err_present x4 re-walks, logging-only verdicts/order kept
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_pressrc_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase495 HARDER map/unmap hot locals: Map rename verdict x3 + skip_encode x3 + G.stats x29 across Map/Unmap/UnmapData (Map/Unmap x883k host) per call
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_maphot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase496 HARDER whole-game cache/pressure locals: whole-game wg_cache/lru/bytes/size re-walks per texture (10279) + pressure ovf/wg re-walks per eviction, bytes write-back once
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_wgcache_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase497 HARDER copy/resolve hot locals: impl_copy/copy_region/resolve/sub_mip G.stats re-walks per copy + pitch*h x3/branch + textureType re-reads
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_copyhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase498 HARDER pipeline-cache hot locals: render/compute pipeline G.stats re-walks + key vs/ps/ds/rt0 field re-reads per pipeline lookup/compile
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_psohot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase499 HARDER present hot locals: present_ex G.stats re-walks per present + G.layer x5 + presents re-reads, completion-handler G.stats kept (no captured ref)
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_preshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase500 HARDER draw hot locals: impl_draw G.stats x98 lines + c.topology x14 re-walks per draw, topology read-only in draw
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_drawhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase501 HARDER record/note-draw hot locals: record c.log/G.stats per command, note_pass/scene remaining G.stats re-walks per encoded draw (st482 in scope)
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_recordhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase502 HARDER fetch-oob guard hot locals: fetch_oob_guard G.stats x25 + c.vb[slot] re-index per draw guard, lambdas capture stats ref by reference in scope
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_guardhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase503 HARDER apply-render-state hot locals: apply_render_state G.stats x128 re-walks per encoded draw, in-scope lambda captures by reference, no completion handler
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_applystate_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase504 HARDER ensure-render-encoder hot locals: ensure_render_encoder G.stats x67 re-walks per pass restart, no completion handler in scope
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_renderenc_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase505 HARDER pipeline-for-ctx hot locals: pipeline_for_ctx G.stats x38 re-walks per draw pipeline lookup, no completion handler in scope
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_pipectx_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase506 HARDER replay hot locals: replay G.stats x28 re-walks per replayed command, no completion handler in scope
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_replayhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase507 HARDER end-encoders remaining hot locals: end_encoders remaining G.stats x25 re-walks per pass end outside phase468 scope, no completion handler in scope
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_endenchot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase508 HARDER census part2e split: part2e reached 140 format
 * args, approaching the 159 that returned FORMAT-NIL in 1.21
 * (phase414); split at cmdrecnc into 2e70/2f70, identical
 * counters/order, logging only, new counters land in 2f. */
static inline int ac4_metal_census2e_split_needed(
        int fmt_args){
    return fmt_args > 100; }
/* phase509 HARDER commit-cb remaining hot locals: commit_cb remaining G.stats re-walks per commit outside phase469 scope, completion handler keeps G.stats exact (no captured ref)
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_commithot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase510 HARDER tex-format18 census hot locals: count_tex_format18 G.stats x13 re-walks per texture create census, no handler/lambda in scope
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_fmt18hot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase511 HARDER ensure-cb snapshot hot locals: ensure_cb G.stats x13 re-walks per command-buffer snapshot/ensure outside phase470 scope, no handler in scope
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_ensurecbhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase512 HARDER clear-flush hot locals: flush_pending_clears_for G.stats x9 re-walks per clear flush
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_clearflushhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase513 HARDER genmips/sampler/state-cache hot locals: note_sampler_create+cached_depth/sampler_state+impl_generate_mips_inner G.stats re-walks per create/genmips
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_genmipshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase514 HARDER prebuild-recipes remaining hot locals: prebuild_recipes remaining G.stats re-walks per whole-game recipe prebuild outside phase476 scope, in-scope lambdas capture by reference
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_prebuildhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase515 HARDER create-view hot locals: create_view G.stats x12 re-walks per view create outside phase463 scope, no handler/lambda in scope
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_viewcreatehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase516 HARDER create-texture2d-subs/buffer hot locals: G.stats x36 re-walks -> st516 ref once per fn, no handler capture.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_texcreatehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase517 HARDER create-layout hot locals: create_input_layout_elems G.stats x10 re-walks per layout create incl per-elem loop outside phase472 scope, no handler/lambda in scope
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_layouthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase518 HARDER create-state remaining hot locals: create_state remaining G.stats x12 re-walks per state create outside phase472 scope, no handler/lambda in scope
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_statehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase519 HARDER rt-tex-of hot locals: rt_tex_of G.stats x6 re-walks per draw-target resolve outside phase370/428 scope, no handler/lambda in scope
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_rthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase520 HARDER effective-rt hot locals: effective_rt G.stats x7 re-walks per pass target resolve outside phase364/387/407 scope, no handler/lambda in scope
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_effrthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase521 HARDER render-desc hot locals: render_desc G.stats x7 re-walks per pipeline descriptor build outside phase457 scope, no handler/lambda in scope
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_renderdeschot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase522 HARDER srv/cs-uav/om-uav res + bind/pass-desc hot locals: G.stats x31 re-walks -> st522 ref once per fn, no handler capture.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_srvreshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase523 HARDER clear-rtv/uav + swapchain/init hot locals: G.stats x19 re-walks -> st523 ref once per fn, no handler capture.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_clearhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase524 HARDER build-all/trim/bake/whole-game/pressure hot locals: G.stats x19 re-walks -> st524 ref once per fn, no handler capture.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_buildallhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase525 HARDER res-walk/cache/quarantine hot locals: G.stats x28 re-walks -> st525 ref once per fn, no handler capture.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_reswalkhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase526 HARDER shader compile/function/archive hot locals: G.stats x12 re-walks -> st526 ref once per fn, no handler capture.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_shaderhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase527 HARDER ctx draw/setter/flush + create-tex/shader hot locals: G.stats x26 re-walks -> st527 ref once per fn, no handler capture.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_ctxhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase528 HARDER upd/tex-buf/buf-len walk + encode-timer hot locals: G.stats x8 re-walks -> st528 ref once per fn, no handler capture.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_updwalkhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase529 HARDER any-clear verdict cache: any_clear_for_res
 * linearly scanned BOTH pending-clear maps per bound slot
 * (draw scan up to 192 slots, dispatch + flush twins), same
 * res repeated across slots/draws. clear_gen bumps at EVERY
 * clear-map insert/erase (phase390 audit), so (res,clear_gen)
 * proves the identical verdict; direct-mapped 128 entries,
 * miss runs the exact prior double scan and refills. */
static inline int ac4_metal_anyclr_cache_hit(
        int valid,int res_same,int gen_same){
    return valid&&res_same&&gen_same; }
static inline unsigned ac4_metal_anyclr_cache_slot(
        uint32_t res){
    return (unsigned)(((uint64_t)res*2654435761ull)>>57)&127u; }
/* phase530 HARDER cb/present completion-handler + any-clear stats hot locals: G.stats x37 re-walks -> st530 ref once per fn/handler, declared inside handler, no outer capture.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_cbhandhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase531 HARDER apply-render fx-plan/placeholder/res-gen hot locals: G.* x71 re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_fxplanhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase532 HARDER dispatch cs-tail/cs-plan/prev-uav/res-gen hot locals: G.* x70 re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_cstailhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase533 HARDER pipeline-ctx pso-plan/gen/res-gen hot locals: G.* x37 re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_psoplanhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase534 HARDER present skip-held/encode/hold/frame-state hot locals: G.* x26 re-walks -> local refs once per fn, handler fields untouched.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_preskiphot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase535 HARDER draw clr-scan/ib-span/sc19/res-gen hot locals: G.* x34 re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_drawscanhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase536 HARDER effective-rt eff-plan/gen/res-gen hot locals: G.* x34 re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_effplanhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase537 HARDER note-scene verdict/ps-census hot locals: G.* x39 re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_scenehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase538 HARDER fetch-guard guard-plan/gen hot locals: G.* x31 re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_guardplanhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase539 HARDER render-encoder renc/pass-dc/clear-map hot locals: G.* x27 re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_rencpasshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase543 HARDER end-encoders pass/dc-learn/plan-valid hot locals: locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_endencpasshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase544 HARDER commit-cb + completion-handler hot locals + duplicate st530 decl removed: locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_cbcommithot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase545 HARDER ensure-cb snapshot + flush-pending-clears hot locals: locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_ensureflushhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase540 HARDER apply-render bc/ph1415/ring hot locals: G.* x32 re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_applybchot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase541 HARDER dispatch placeholder/cenc/default-sampler hot locals: G.* x34 re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_csphhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase542 HARDER draw clr-scan/sc19/vbmin/ib plan hot locals: G.* x42 re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_drawplanhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase546 HARDER census part2f split: part2f reached 144 format
 * args, approaching the 159 that returned FORMAT-NIL in 1.21
 * (phase414); split into 2f72/2g72, identical counters/order,
 * logging only, new counters land in 2g. */
static inline int ac4_metal_census2f_split_needed(
        int fmt_args){
    return fmt_args > 100; }
/* phase547 HARDER present dirty/inflight/rec/frame hot locals: G.* x33 re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_presdirtyhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase548 HARDER ring-alloc + bc-reset hot locals: G.* re-walks -> local ref once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_ringalloc2hot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase549 HARDER eff-pending-clear + effective-rt remaining hot locals: G.* re-walks -> local ref once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_effclrhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase548 HARDER cc bind-cache buf/tex/samp/pso/lens/bufinfo hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_ccbindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase550 HARDER cs-plan inputs-same + fill hot locals: G.* re-walks -> local ref once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_csplanhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase551 HARDER impl-dispatch remaining hot locals: G.* re-walks -> local ref once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_dispatchhot2_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase552 HARDER apply-render-state remaining hot locals: G.* re-walks -> local ref once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_applyhot2_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase553 HARDER recipe load/record hash-set + layout-elems hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_recipehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase554 HARDER shader fn/meta-map publish+restore+ensure hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_shmetahot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase555 HARDER stats snapshot wg/res/frame/ps/device hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_statshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase556 HARDER pipeline-for-ctx remaining pso-plan/key/cache hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_pipectx2hot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase557 HARDER fetch-oob-guard remaining guard-plan/cap hot hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_guard2hot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase558 HARDER create-texture2d-subs remaining cfg/budget/astc hot hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_texcreate2hot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase559 HARDER end-encoders + commit-cb remaining + gpu-end decl repair hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_endcommit2hot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase560 HARDER impl-draw + note-pass/scene-draw remaining hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_drawnotehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase561 HARDER ensure-render-encoder + pass-matches remaining hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_renc2hot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase562 HARDER render-desc/render+compute-pipeline remaining cache/device/archive hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_pipecreatehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase563 HARDER note-present-src remaining pres-src hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_pressrc2hot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase564 HARDER build-whole-game + memory-pressure remaining archive/pressure hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_wholegamehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase565 HARDER release + map remaining res/ctx hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_relmaphot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase566 HARDER ensure-cb/recover-queue/note-op remaining cb/op hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_ensurecb2hot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase567 HARDER present-ex + create-buffer remaining present/buffer hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_pres2hot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase567 HARDER res/ctx lookup + clear-key/any-clear remaining hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_reslookuphot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase568 HARDER init + shutdown remaining cfg/res/plan hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_initshuthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase569 HARDER note-ring-bind + bc-set buf/tex/samp remaining bind hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_ringbind2hot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase570 HARDER prebuild-recipes + build-all-shaders remaining first-launch hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_prebuild2hot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase571 HARDER record-pipeline-key + quarantine + cb-done/blit remaining hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_reckeyhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase572 HARDER depth/sampler state make+cache remaining hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_statecachehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase573 HARDER shader compile/load + pipeline evict + archive remaining hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_pipearchivehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase574 HARDER clear-rtv/dsv + flush-pending-clears-for + clear-uav-inner remaining hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_clear2hot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase575 HARDER pass-desc/note-tex-read/store-dc/class-tex/bind-srv-sampler/class-placeholder remaining hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_passphhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase578 HARDER cc-reset/cc-set-buf/update-inner/create-swapchain/alias-res/alias-ctx/rotate-ring + passphhot census wiring repair remaining hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_ccupdhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase579 HARDER recipes/bind-cb/cc-set-tex-samp/set-drawable/ctx-finish-restore/trim/recorded-dump-keys/stats-dump remaining hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_tailbindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase580 HARDER census part2g split 2g/2h: 144 args approaching 159 FORMAT-NIL (1.21/phase414)
 * -> split identical counters/order logging only, new counters in 2h. */
static inline int ac4_metal_census2gsplit_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase575 HARDER create-tex1d/3d + state/view/shader/layout remaining hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_tex13dstatehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase576 HARDER unmap + unmap-data remaining hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_unmaphot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase577 HARDER note-tex-read + store-dc-attach + pass-desc-template remaining hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_texreadhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase581 HARDER copy/resolve/sub-mip/gen-mips inner remaining hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_copyreshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase582 HARDER note20/21 + ctx draw/dispatch/copy wrappers remaining hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_ctxwraphot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase583 HARDER sampler/stage/res-key/tex-buf/upd lookup helpers remaining hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_lookup2hot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase584 HARDER tb/map/owner/buf-len raw helpers remaining hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_rawownhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase585 HARDER rt-tex/cb-latest/class-masks/srv+cs+om-uav res helpers remaining hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_srvuavhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase586 HARDER class-placeholder/count + view-len/fill-lens/layout-guard remaining hot locals: G.* re-walks -> local refs once per fn.
 * Locals once, identical verdicts/bytes/order. */
static inline int ac4_metal_classlenshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase587 HARDER remaining direct-G cached-res/record/encode-timer/tex-reinterpret/ring-slice/apply/set-bg/present-handler/fmt18/uav-counts/scissors/instanced/minlod/rt-uav/flush/live-pipelines hot locals: remaining hot locals, identical verdicts/bytes/order. */
static inline int ac4_metal_lastghot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase588 HARDER ctx set-vertex-buffers/render-targets/render-targets-uavs Cmd vector reserve hot locals: remaining hot locals, identical verdicts/bytes/order. */
static inline int ac4_metal_cmdreservehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase589 HARDER remaining ctx setter/clear/update/copy-region/resolve wrappers hot locals: remaining hot locals, identical verdicts/bytes/order. */
static inline int ac4_metal_ctxsethot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase590 HARDER commit-cb completion-handler remaining direct-G field aliases hot locals: remaining hot locals, identical verdicts/bytes/order. */
static inline int ac4_metal_cbhandlerhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase591 HARDER dispatch cs-prev assign + clear-flush keys reserve vector realloc avoidance: identical verdicts/bytes/order. */
static inline int ac4_metal_vecassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase592 HARDER state-cache entry move + whole-game wg-cache insert-or-assign move: identical verdicts/bytes/order. */
static inline int ac4_metal_statemvhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase593 HARDER recipe dedupe seen-set reserve + seed/keep move push: identical verdicts/bytes/order. */
static inline int ac4_metal_recipemvhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase594 HARDER shader-load sized read_file + lazy MSL candidate paths (swept into parallel 592, wiring landed here): identical verdicts/bytes/order. */
static inline int ac4_metal_shaderloadhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase595 HARDER shader-meta publish insert-or-assign/move + find-only restore: identical verdicts/bytes/order. */
static inline int ac4_metal_shmetapubhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase596 HARDER parse-slot-masks single-pass scan: identical verdicts/bytes/order. */
static inline int ac4_metal_shparsehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase597 HARDER build-all-shaders ident stat + msl capacity: identical verdicts/bytes/order. */
static inline int ac4_metal_buildidenthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase598 HARDER: identical verdicts/bytes/order. */
static inline int ac4_metal_archstathot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase599 HARDER: identical verdicts/bytes/order. */
static inline int ac4_metal_classscanboundhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase600 HARDER: identical verdicts/bytes/order. */
static inline int ac4_metal_progwritehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase601 HARDER build-all ident path reuse: identical verdicts/bytes/order. */
static inline int ac4_metal_buildpathhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase602: canonical <fnv8>_<vs|ps|cs>.msl fast parse.
 * Returns 1 only for that exact shape (8 hex digits, known
 * stage, .msl end); anything else returns 0 and the caller
 * runs the exact prior sscanf verdict, so no name changes
 * meaning. */
static inline int ac4_metal_parse_msl_name_fast(
        const char *s, unsigned *fnv_out, int *stage_out){
    if(!s) return 0;
    unsigned v=0;
    for(int i=0;i<8;i++){ char c=s[i]; unsigned d;
        if(c>='0'&&c<='9') d=(unsigned)(c-'0');
        else if(c>='a'&&c<='f') d=(unsigned)(c-'a'+10);
        else if(c>='A'&&c<='F') d=(unsigned)(c-'A'+10);
        else return 0;
        v=(v<<4)|d; }
    if(s[8]!='_') return 0;
    int st;
    if(s[9]=='v'&&s[10]=='s') st=AC4_STAGE_VS;
    else if(s[9]=='p'&&s[10]=='s') st=AC4_STAGE_PS;
    else if(s[9]=='c'&&s[10]=='s') st=AC4_STAGE_CS;
    else return 0;
    if(s[11]!='.'||s[12]!='m'||s[13]!='s'||s[14]!='l'||s[15])
        return 0;
    *fnv_out=v; *stage_out=st; return 1; }
/* phase602 HARDER shader-build filename fast parse: identical verdicts/bytes/order. */
static inline int ac4_metal_shnamehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase603: whole-game index line, byte-identical to the
 * prior chained ofstream << formatting (hex fnv/checksum
 * lowercase, no leading zeros, same labels/newline).
 * phase637: manual digits (was snprintf, 9 conversions per
 * texture, 10279 whole-game writes); snprintf cap verdict
 * kept exactly: return would-be length, copy cap-1 bytes
 * + NUL when cap>0, write nothing when cap<=0. */
static inline char *ac4_metal_idx_dec(char *o, uint64_t v){
    char rev[20]; int n=0;
    if(!v) rev[n++]='0';
    while(v){ rev[n++]=(char)('0'+v%10u); v/=10u; }
    while(n) *o++=rev[--n];
    return o; }
static inline char *ac4_metal_idx_hex(char *o, uint64_t v){
    char rev[16]; int n=0;
    if(!v) rev[n++]='0';
    while(v){ rev[n++]="0123456789abcdef"[v&0xfu]; v>>=4; }
    while(n) *o++=rev[--n];
    return o; }
static inline int ac4_metal_wg_index_line(
        char *buf, int cap, uint32_t i, uint64_t fnv,
        uint64_t h, uint32_t w, uint32_t ht, uint32_t mips,
        uint32_t slices, uint32_t fmt, uint64_t kept){
    char tmp[192]; char *o=tmp;
    o=ac4_metal_idx_dec(o,i); *o++=' ';
    o=ac4_metal_idx_hex(o,fnv); *o++=' ';
    o=ac4_metal_idx_hex(o,h); *o++=' ';
    o=ac4_metal_idx_dec(o,w); *o++='x';
    o=ac4_metal_idx_dec(o,ht);
    { const char *s=" mips="; while(*s) *o++=*s++; }
    o=ac4_metal_idx_dec(o,mips);
    { const char *s=" slices="; while(*s) *o++=*s++; }
    o=ac4_metal_idx_dec(o,slices);
    { const char *s=" fmt="; while(*s) *o++=*s++; }
    o=ac4_metal_idx_dec(o,fmt);
    { const char *s=" bytes="; while(*s) *o++=*s++; }
    o=ac4_metal_idx_dec(o,kept); *o++='\n';
    int len=(int)(o-tmp);
    if(cap>0){ int c=len<cap-1?len:cap-1;
        for(int k=0;k<c;k++) buf[k]=tmp[k];
        buf[c]=0; }
    return len; }
/* phase637 HARDER wgidxfmthot: identical verdicts/bytes/order. */
static inline int ac4_metal_wgidxfmthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase603 HARDER whole-game index line snprintf: identical verdicts/bytes/order. */
static inline int ac4_metal_wgindexhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase604 HARDER shader-load candidate path reuse: identical verdicts/bytes/order. */
static inline int ac4_metal_shpathhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase605: whole records in a bulk-read file image;
 * partial tail record ignored, exactly as a per-record
 * fread(...)==1 loop ignored it. */
static inline size_t ac4_metal_record_count(
        size_t bytes, size_t rec_size){
    return rec_size ? bytes / rec_size : 0; }
/* phase605 HARDER recipe files bulk read: identical verdicts/bytes/order. */
static inline int ac4_metal_recipebulkhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase606 HARDER bake-log cached append handle: identical verdicts/bytes/order. */
static inline int ac4_metal_bakeloghot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase607 HARDER recipes-load-hashes bulk read: identical verdicts/bytes/order. */
static inline int ac4_metal_recloadbulkhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase608 HARDER recipe seed/dedupe single-hash insert: identical verdicts/bytes/order. */
static inline int ac4_metal_dedupehashhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase609 HARDER archive-serialize skip before NSString path: identical verdicts/bytes/order. */
static inline int ac4_metal_archskiphot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase610 HARDER build-all suffix direct chars + worker UTF8 cache: identical verdicts/bytes/order. */
static inline int ac4_metal_buildnamehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase611 HARDER progress tmp path precompute: identical verdicts/bytes/order. */
static inline int ac4_metal_progtmphot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase612 HARDER recipe split emplace-in-place + seed key-only read: identical verdicts/bytes/order. */
static inline int ac4_metal_recipeemplacehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase613 HARDER shader RDEF class single-pass scan: identical verdicts/bytes/order. */
static inline int ac4_metal_rdefhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase615: slot-number parse with atoi verdicts for the
 * 0<=slot<31 / <16 callers: skips leading spaces/tabs,
 * optional sign, digits; no digits = 0 (atoi), magnitude
 * capped at 1000 so huge digit runs stay out of range
 * instead of atoi overflow. Exact value for every
 * in-range and negative slot. */
static inline int ac4_metal_parse_slot_num(const char *p){
    if(!p) return 0;
    while(*p==' '||*p=='\t') p++;
    int neg=0;
    if(*p=='-'||*p=='+'){ neg=(*p=='-'); p++; }
    int v=0, any=0;
    while(*p>='0'&&*p<='9'){ any=1;
        if(v<1000) v=v*10+(*p-'0'); p++; }
    if(!any) return 0;
    return neg?-v:v; }
/* phase614 HARDER parse-slot-masks known name lengths + memcmp: identical verdicts/bytes/order. */
static inline int ac4_metal_slotnamehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase615 HARDER shader class-slot number fast parse: identical verdicts/bytes/order. */
static inline int ac4_metal_slotparsehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase616 HARDER read_file fopen/fread instead of ifstream: identical verdicts/bytes/order. */
static inline int ac4_metal_readfilehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase625 HARDER identstagehot: identical verdicts/bytes/order. */
static inline int ac4_metal_identstagehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase626 HARDER fnvhexhot: identical verdicts/bytes/order. */
static inline int ac4_metal_fnvhexhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase627 HARDER fnvdechot: identical verdicts/bytes/order. */
static inline int ac4_metal_fnvdechot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase628 HARDER vdkeyhot: identical verdicts/bytes/order. */
static inline int ac4_metal_vdkeyhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase629 HARDER findlenhot: identical verdicts/bytes/order. */
static inline int ac4_metal_findlenhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase630 HARDER withinnhot: identical verdicts/bytes/order. */
static inline int ac4_metal_withinnhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase631 HARDER slotdispatchhot: identical verdicts/bytes/order. */
static inline int ac4_metal_slotdispatchhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase632 HARDER coloroutshot: identical verdicts/bytes/order. */
static inline int ac4_metal_coloroutshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase633 HARDER manpathhot: identical verdicts/bytes/order. */
static inline int ac4_metal_manpathhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase634 HARDER sidecarhot helper: "%u\n" manual
 * digits, byte-identical for every uint32 (buf>=12). */
static inline int ac4_metal_format_u32_nl(char *buf,
        uint32_t v){
    char rev[10]; int n=0;
    if(!v) rev[n++]='0';
    while(v){ rev[n++]=(char)('0'+v%10u); v/=10u; }
    int o=0; while(n) buf[o++]=rev[--n];
    buf[o++]='\n'; buf[o]=0; return o; }
/* phase634 HARDER sidecarhot: identical verdicts/bytes/order. */
static inline int ac4_metal_sidecarhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase635 HARDER shprogfmthot helpers: manual
 * dec/hex appends, byte-identical to %u/%llx. */
static inline char *ac4_metal_fmt_str(char *o,
        const char *s){ while(*s) *o++=*s++; return o; }
static inline char *ac4_metal_fmt_u64dec(char *o,
        uint64_t v){
    char rev[20]; int n=0;
    if(!v) rev[n++]='0';
    while(v){ rev[n++]=(char)('0'+v%10u); v/=10u; }
    while(n) *o++=rev[--n];
    return o; }
static inline char *ac4_metal_fmt_u64hex(char *o,
        uint64_t v){
    char rev[16]; int n=0;
    if(!v) rev[n++]='0';
    while(v){ rev[n++]="0123456789abcdef"[v&0xfu]; v>>=4; }
    while(n) *o++=rev[--n];
    return o; }
/* "v82 ident=%llx n=%u done=%u ok=%u fail=%u
 * cs_ok=%u cs_fail=%u\n" manual, buf>=192. */
static inline int ac4_metal_format_shader_progress(
        char *buf, uint64_t ident, uint32_t n,
        uint32_t done, uint32_t ok, uint32_t fail,
        uint32_t cs_ok, uint32_t cs_fail){
    char *o=buf;
    o=ac4_metal_fmt_str(o,"v82 ident=");
    o=ac4_metal_fmt_u64hex(o,ident);
    o=ac4_metal_fmt_str(o," n=");
    o=ac4_metal_fmt_u64dec(o,n);
    o=ac4_metal_fmt_str(o," done=");
    o=ac4_metal_fmt_u64dec(o,done);
    o=ac4_metal_fmt_str(o," ok=");
    o=ac4_metal_fmt_u64dec(o,ok);
    o=ac4_metal_fmt_str(o," fail=");
    o=ac4_metal_fmt_u64dec(o,fail);
    o=ac4_metal_fmt_str(o," cs_ok=");
    o=ac4_metal_fmt_u64dec(o,cs_ok);
    o=ac4_metal_fmt_str(o," cs_fail=");
    o=ac4_metal_fmt_u64dec(o,cs_fail);
    *o++='\n'; *o=0; return (int)(o-buf); }
/* phase635 HARDER shprogfmthot: identical verdicts/bytes/order. */
static inline int ac4_metal_shprogfmthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase636 HARDER wgprogfmthot helper:
 * "v116 tex_done=%u tex_total=%u\n" manual
 * digits (phase-shprogfmt appends), buf>=96. */
static inline int ac4_metal_format_wg_progress(
        char *buf, uint32_t done, uint32_t total){
    char *o=buf;
    o=ac4_metal_fmt_str(o,"v116 tex_done=");
    o=ac4_metal_fmt_u64dec(o,done);
    o=ac4_metal_fmt_str(o," tex_total=");
    o=ac4_metal_fmt_u64dec(o,total);
    *o++='\n'; *o=0; return (int)(o-buf); }
/* phase636 HARDER wgprogfmthot: identical verdicts/bytes/order. */
static inline int ac4_metal_wgprogfmthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase638 HARDER entrynamehot helper: entry name
 * "ac4_<stage2>_<fnv8>" 15 chars manual copy (stage is
 * always 2 chars from stage_name, fnv8 always 8), buf>=16,
 * byte-identical; caller string SSO, no reserve alloc. */
static inline int ac4_metal_format_entry_name(
        char *buf, const char *stage, const char *fnv8){
    char *o=buf;
    *o++='a'; *o++='c'; *o++='4'; *o++='_';
    *o++=stage[0]; *o++=stage[1]; *o++='_';
    for(int i=0;i<8;i++) *o++=fnv8[i];
    *o=0; return 15; }
/* phase638 HARDER entrynamehot: identical verdicts/bytes/order. */
static inline int ac4_metal_entrynamehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase639 HARDER candpathhot helper: candidate suffix
 * after "<msl_dir>/" manual known-length copy, buf>=32:
 * 0:<fnv8>_<st>.msl 1:<fnvdec>_<st>.msl
 * 2:<st>_<fnv8>.msl 3:<fnv8>.msl, byte-identical. */
static inline int ac4_metal_candidate_suffix(
        char *buf, int ci, const char *fnv8,
        const char *fnvdec, int declen, const char *stage){
    char *o=buf;
    if(ci==0){ for(int i=0;i<8;i++) *o++=fnv8[i];
        *o++='_'; *o++=stage[0]; *o++=stage[1]; }
    else if(ci==1){ for(int i=0;i<declen;i++) *o++=fnvdec[i];
        *o++='_'; *o++=stage[0]; *o++=stage[1]; }
    else if(ci==2){ *o++=stage[0]; *o++=stage[1]; *o++='_';
        for(int i=0;i<8;i++) *o++=fnv8[i]; }
    else { for(int i=0;i<8;i++) *o++=fnv8[i]; }
    *o++='.'; *o++='m'; *o++='s'; *o++='l'; *o=0;
    return (int)(o-buf); }
/* phase639 HARDER candpathhot: identical verdicts/bytes/order. */
static inline int ac4_metal_candpathhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase640 HARDER readstat hot helper: regular-file
 * size verdict for read_file: >0 bytes to read, 0 empty
 * (exact prior n<=0 empty), -1 non-regular/fstat-fail
 * caller runs exact prior fseek/ftell verdict. */
static inline long ac4_metal_readfile_size_verdict(
        int is_reg, long size){
    if(!is_reg) return -1;
    return size > 0 ? size : 0; }
/* phase640 HARDER readstathot: identical verdicts/bytes/order. */
static inline int ac4_metal_readstathot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase641 HARDER wgprogparsehot helpers: manual
 * sscanf-equivalent scan (literal exact, %u ws/sign/
 * digits/wrap, format-space ws skip), count returned. */
static inline const char *ac4_metal_scan_lit(
        const char *p, const char *lit){
    while(*lit){ if(*p!=*lit) return 0; p++; lit++; }
    return p; }
static inline const char *ac4_metal_scan_ws(const char *p){
    while(*p==' '||*p=='\t'||*p=='\n'||*p=='\v'||
          *p=='\f'||*p=='\r') p++;
    return p; }
static inline const char *ac4_metal_scan_u32(
        const char *p, uint32_t *out){
    p=ac4_metal_scan_ws(p);
    int neg=0;
    if(*p=='+'||*p=='-'){ neg=(*p=='-'); p++; }
    if(*p<'0'||*p>'9') return 0;
    uint32_t v=0;
    while(*p>='0'&&*p<='9'){
        v=v*10u+(uint32_t)(*p-'0'); p++; }
    *out=neg?0u-v:v; return p; }
/* "v116 tex_done=%u tex_total=%u" manual, count 0/1/2. */
static inline int ac4_metal_parse_wg_progress(
        const char *s, uint32_t *done, uint32_t *total){
    const char *p=ac4_metal_scan_lit(s,"v116 tex_done=");
    if(!p) return 0;
    p=ac4_metal_scan_u32(p,done);
    if(!p) return 0;
    p=ac4_metal_scan_ws(p);
    p=ac4_metal_scan_lit(p,"tex_total=");
    if(!p) return 1;
    p=ac4_metal_scan_u32(p,total);
    if(!p) return 1;
    return 2; }
/* phase641 HARDER wgprogparsehot: identical verdicts/bytes/order. */
static inline int ac4_metal_wgprogparsehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase642 HARDER shprogparsehot helper: %llx scan
 * (ws/sign/optional 0x only before hex digit, as
 * strtoull base16; hex digits required, wrap). */
static inline const char *ac4_metal_scan_u64hex(
        const char *p, unsigned long long *out){
    p=ac4_metal_scan_ws(p);
    int neg=0;
    if(*p=='+'||*p=='-'){ neg=(*p=='-'); p++; }
    if(p[0]=='0'&&(p[1]=='x'||p[1]=='X')&&
       ((p[2]>='0'&&p[2]<='9')||(p[2]>='a'&&p[2]<='f')||
        (p[2]>='A'&&p[2]<='F'))) p+=2;
    unsigned long long v=0; int any=0;
    for(;;){ char c=*p; unsigned d;
        if(c>='0'&&c<='9') d=(unsigned)(c-'0');
        else if(c>='a'&&c<='f') d=(unsigned)(c-'a'+10);
        else if(c>='A'&&c<='F') d=(unsigned)(c-'A'+10);
        else break;
        v=(v<<4)|d; any=1; p++; }
    if(!any) return 0;
    *out=neg?0ull-v:v; return p; }
/* "v82 ident=%llx n=%u done=%u ok=%u fail=%u
 * cs_ok=%u cs_fail=%u" manual, count 0..7. */
static inline int ac4_metal_parse_shader_progress(
        const char *s, unsigned long long *ident,
        uint32_t *n, uint32_t *done, uint32_t *ok,
        uint32_t *fail, uint32_t *cs_ok, uint32_t *cs_fail){
    const char *p=ac4_metal_scan_lit(s,"v82 ident=");
    if(!p) return 0;
    p=ac4_metal_scan_u64hex(p,ident);
    if(!p) return 0;
    uint32_t *dst[6]={n,done,ok,fail,cs_ok,cs_fail};
    static const char *lab[6]={"n=","done=","ok=",
        "fail=","cs_ok=","cs_fail="};
    for(int k=0;k<6;k++){
        p=ac4_metal_scan_ws(p);
        p=ac4_metal_scan_lit(p,lab[k]);
        if(!p) return k+1;
        p=ac4_metal_scan_u32(p,dst[k]);
        if(!p) return k+1; }
    return 7; }
/* phase642 HARDER shprogparsehot: identical verdicts/bytes/order. */
static inline int ac4_metal_shprogparsehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase643 HARDER srclocalshot: identical verdicts/bytes/order. */
static inline int ac4_metal_srclocalshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase644 HARDER entrycstrhot: identical verdicts/bytes/order. */
static inline int ac4_metal_entrycstrhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase645 HARDER phmslhot: identical verdicts/bytes/order. */
static inline int ac4_metal_phmslhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase646: stage from 2-char name, exact strcmp verdicts
 * for vs/ps/cs (anything else -1, incl longer names). */
static inline int ac4_metal_stage_from_2name(const char *s){
    if(!s || !s[0] || !s[1] || s[2]) return -1;
    if(s[1]!='s') return -1;
    return s[0]=='v' ? AC4_STAGE_VS :
           s[0]=='p' ? AC4_STAGE_PS :
           s[0]=='c' ? AC4_STAGE_CS : -1; }
/* phase646 HARDER stagenamehot: identical verdicts/bytes/order. */
static inline int ac4_metal_stagenamehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase647: fold name bytes into ident FNV in one pass,
 * returning length (was strlen pass + fold pass). */
static inline uint64_t ac4_metal_ident_fold_name(
        uint64_t ident, const char *name, size_t *len){
    const uint8_t *p=(const uint8_t *)name; size_t n=0;
    while(p[n]){ ident ^= p[n++]; ident *= 1099511628211ull; }
    if(len) *len=n;
    return ident; }
/* phase647 HARDER identlenhot: identical verdicts/bytes/order. */
static inline int ac4_metal_identlenhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase648 HARDER entrynshot: identical verdicts/bytes/order. */
static inline int ac4_metal_entrynshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase649 HARDER pipekeyhot: identical verdicts/bytes/order. */
static inline int ac4_metal_pipekeyhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase650 HARDER evictbatchhot: identical verdicts/bytes/order. */
static inline int ac4_metal_evictbatchhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase651 HARDER recloadkeyhot: identical verdicts/bytes/order. */
static inline int ac4_metal_recloadkeyhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase652 HARDER statstop4hot: identical verdicts/bytes/order. */
static inline int ac4_metal_statstop4hot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase653 HARDER census2isplit: identical verdicts/bytes/order. */
static inline int ac4_metal_census2isplit_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase654 HARDER census2jarghot: identical verdicts/bytes/order. */
static inline int ac4_metal_census2jarghot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase655 HARDER ovfcompacthot: keep iff not (gen<csn && gen<=done). */
static inline int ac4_metal_ovf_chunk_keep(
        uint64_t gen, uint64_t csn, uint64_t done){
    return !(gen < csn && gen <= done); }
static inline int ac4_metal_ovfcompacthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase656 HARDER framepcthot: sorted-order indices. */
static inline void ac4_metal_frame_order_idx(
        uint32_t n, uint32_t *i50, uint32_t *i95){
    *i50 = n / 2;
    uint32_t x = (n * 95) / 100;
    *i95 = x < n - 1 ? x : n - 1; }
static inline int ac4_metal_framepcthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase657 HARDER metavecskiphot: assign unless miss+empty. */
static inline int ac4_metal_meta_vec_assign_needed(
        int found, int cur_empty){
    return found || !cur_empty; }
static inline int ac4_metal_metavecskiphot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase658 HARDER clearkeyvechot: reuse keys capacity. */
static inline size_t ac4_metal_clear_keys_cap(size_t a,size_t b){
    return a>b?a:b; }
static inline int ac4_metal_clearkeyvechot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase659 HARDER faultkeyfillhot: same-key verdict. */
static inline int ac4_metal_fault_same_key(uint64_t k0,uint64_t ki,int same){
    return same && k0!=0 && ki==k0; }
static inline int ac4_metal_faultkeyfillhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase660 HARDER prestexhot: swapchain authoritative. */
static inline int ac4_metal_pres_swap_authoritative(int has_h,int has_tex){
    return has_h && has_tex; }
static inline int ac4_metal_prestexhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase661 HARDER presspendhot: staging free verdict. */
static inline int ac4_metal_press_staging_free(int pend_empty,int is_pending){
    return pend_empty || !is_pending; }
static inline int ac4_metal_presspendhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase662 HARDER vbwordsbulkhot: identical verdicts/order. */
static inline int ac4_metal_vb_words_bulk(uint32_t n){
    return n > 1; }
static inline int ac4_metal_vbwordsbulkhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase663 HARDER rtpadresizehot: identical verdicts/order. */
static inline uint32_t ac4_metal_rt_pad_count(uint32_t cur){
    return cur < 8 ? 8 - cur : 0; }
static inline int ac4_metal_rtpadresizehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase664 HARDER rtuavbulkhot: identical verdicts/order. */
static inline uint32_t ac4_metal_rtuav_hs_total(uint32_t nuav){
    return 9u + (nuav < 64u ? nuav : 64u); }
static inline int ac4_metal_rtuavbulkhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase665 HARDER framepctskiphot: identical verdicts/order. */
static inline int ac4_metal_frame_p50_nth_needed(uint32_t i50, uint32_t i95){
    return i50 < i95; }
static inline int ac4_metal_framepctskiphot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase666 HARDER dclearnorderhot: identical verdicts/order. */
static inline int ac4_metal_dc_learn_new(int already, int blacklisted){
    return !already && !blacklisted; }
static inline int ac4_metal_dclearnorderhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase667 HARDER frameheadhot: identical verdicts/order. */
static inline uint32_t ac4_metal_frame_head_next(uint32_t h){
    return h + 1 < 120 ? h + 1 : 0; }
static inline int ac4_metal_frameheadhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase668 HARDER submipmodhot: identical verdicts/order. */
static inline int ac4_metal_sub_mip_kept(uint32_t sub_mip, uint32_t drop){
    return sub_mip >= drop; }
static inline int ac4_metal_submipmodhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase669 HARDER framep95maxhot: identical verdicts/order. */
static inline int ac4_metal_frame_p95_is_max(uint32_t i95, uint32_t n){
    return i95 + 1 >= n; }
static inline int ac4_metal_framep95maxhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase670 HARDER clearanybreakhot: identical verdicts/order. */
static inline int ac4_metal_clear_any_scan_needed(int any_so_far, uint32_t i, uint32_t n){
    return !any_so_far && i < n; }
static inline int ac4_metal_clearanybreakhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase671 HARDER ibscanhot: identical verdicts/order. */
static inline int ac4_metal_ib_scan_is16(uint32_t isz){
    return isz == 2; }
static inline int ac4_metal_ibscanhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase672 HARDER greyfillhot: identical verdicts/order. */
static inline uint32_t ac4_metal_grey_fill_total(uint32_t n){
    return n & ~15u; }
static inline int ac4_metal_greyfillhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase673 HARDER effclrcounthot: identical verdicts/order. */
static inline int ac4_metal_eff_clear_count_needed(int hit_so_far){
    return !hit_so_far; }
static inline int ac4_metal_effclrcounthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase674 HARDER pipefailhot: identical verdicts/order. */
static inline int ac4_metal_pipe_failed_maybe(int set_empty){
    return !set_empty; }
static inline int ac4_metal_pipefailhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase675 HARDER fncachehot: identical verdicts/order. */
static inline int ac4_metal_fn_cache_maybe(int cache_empty){
    return !cache_empty; }
static inline int ac4_metal_fncachehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase676 HARDER dcvhot: identical verdicts/order. */
static inline int ac4_metal_dc_set_maybe(int set_empty){
    return !set_empty; }
static inline int ac4_metal_dcvhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase677 HARDER reccounthot: identical verdicts/order. */
static inline int ac4_metal_recipe_hash_maybe(int set_empty){
    return !set_empty; }
static inline int ac4_metal_reccounthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase678 HARDER vdinststephot: identical verdicts/order. */
static inline uint32_t ac4_metal_vd_inst_step_rate(uint32_t r){
    return r < 1u ? 1u : r; }
static inline int ac4_metal_vdinststephot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase679 HARDER stripscanhot: identical verdicts/order. */
static inline uint32_t ac4_metal_strip_cut_value(uint32_t isz){
    return isz == 2u ? 0xffffu : 0xffffffffu; }
static inline int ac4_metal_stripscanhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase680 HARDER vdkeymovehot: identical verdicts/order. */
static inline int ac4_metal_vd_cache_insert_ok(uint64_t n){
    return n < 8192u; }
static inline int ac4_metal_vdkeymovehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase681 HARDER ibspaninserthot: identical verdicts/order. */
static inline int ac4_metal_ib_span_cache_clear(uint64_t n){
    return n > 16384u; }
static inline int ac4_metal_ibspaninserthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase682 HARDER ctxinserthot: identical verdicts/order. */
static inline int ac4_metal_ctx_found(int found){
    return found != 0; }
static inline int ac4_metal_ctxinserthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase683 HARDER listinserthot: identical verdicts/order. */
static inline int ac4_metal_def_finish_immediate(int deferred){
    return deferred == 0; }
static inline int ac4_metal_listinserthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase684 HARDER progmodhot: identical verdicts/order. */
static inline int ac4_metal_counter_due_pow2(uint32_t v,
        uint32_t mask){
    return (v & mask) == 0; }
static inline int ac4_metal_progmodhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase685 HARDER identpathhot: identical bytes/order. */
static inline uint32_t ac4_metal_manifest_suffix_len(void){
    return 20u; }
static inline int ac4_metal_identpathhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase686 HARDER pipeinserthot: identical verdicts/order. */
static inline uint32_t ac4_metal_pipe_live_cap(uint32_t cap){
    return cap ? cap : 4096u; }
static inline int ac4_metal_pipeinserthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase687 HARDER pendmapinserthot: identical verdicts/order. */
static inline int ac4_metal_map_stage_too_large(uint64_t n){
    return n > (256ull << 20); }
static inline int ac4_metal_pendmapinserthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase688 HARDER aliasinserthot: identical verdicts/order. */
static inline int ac4_metal_alias_ok(uint64_t alias,
        uint64_t target){
    return alias != 0 && alias != target; }
static inline int ac4_metal_aliasinserthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase689 HARDER streakresethot: identical verdicts/order. */
static inline int ac4_metal_dc_sig_ok(uint64_t sig){
    return sig != 0; }
static inline int ac4_metal_streakresethot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase694 HARDER clrrtvinserthot: identical verdicts/order. */
static inline int ac4_metal_clear_rtv_key_present(uint64_t key){
    return key != 0; }
static inline int ac4_metal_clrrtvinserthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase691 HARDER clrdsvinserthot: identical verdicts/order. */
static inline int ac4_metal_clear_dsv_key_present(uint64_t key){
    return key != 0; }
static inline int ac4_metal_clrdsvinserthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase692 HARDER blendinserthot: identical verdicts/order. */
static inline int ac4_metal_blend_state_kind_ok(int kind){
    return kind == 0; }
static inline int ac4_metal_blendinserthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase693 HARDER storeemplacehot: identical verdicts/order. */
static inline int ac4_metal_store_track_key_ok(uint64_t tptr,
        uint64_t kind){
    return tptr != 0 && kind < 2; }
static inline int ac4_metal_storeemplacehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase694 HARDER census2jsplit: identical verdicts/order. */
static inline int ac4_metal_census2jsplit_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase695 HARDER dclearncounthot: identical verdicts/order. */
static inline int ac4_metal_dc_learn_count_needed(int set_empty){
    return !set_empty; }
static inline int ac4_metal_dclearncounthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase696 HARDER ovfmovehot: identical verdicts/order. */
static inline int ac4_metal_ovf_chunk_ok(uint64_t cap){
    return cap != 0; }
static inline int ac4_metal_ovfmovehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase697 HARDER cbdonehot: identical verdicts/order. */
static inline int ac4_metal_cb_done_ahead_maybe(int set_empty){
    return !set_empty; }
static inline int ac4_metal_cbdonehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase698 HARDER streakinchot: identical verdicts/order. */
static inline uint32_t ac4_metal_streak_next(uint32_t cur){
    return cur + 1; }
static inline int ac4_metal_streakinchot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase703 HARDER dcerasefixhot: identical verdicts/order. */
static inline int ac4_metal_dc_erase_fix_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_dcerasefixhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase704 HARDER pipefindhot: identical verdicts/order. */
static inline int ac4_metal_pipe_find_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_pipefindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase705 HARDER metafindhot: identical verdicts/order. */
static inline int ac4_metal_meta_find_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_metafindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase706 HARDER resfindhot: identical verdicts/order. */
static inline int ac4_metal_res_find_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_resfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase702 HARDER vtxfindhot: identical verdicts/order. */
static inline int ac4_metal_vtx_find_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_vtxfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase707 HARDER wgfindhot: identical verdicts/order. */
static inline int ac4_metal_wg_find_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_wgfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase708 HARDER pendfindhot: identical verdicts/order. */
static inline int ac4_metal_pend_find_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_pendfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase709 HARDER ibspanfindhot: identical verdicts/order. */
static inline int ac4_metal_ibspan_find_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_ibspanfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase711 HARDER fnbyfnvfindhot: identical verdicts/order. */
static inline int ac4_metal_fn_by_fnv_find_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_fnbyfnvfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase712 HARDER blendfindhot: identical verdicts/order. */
static inline int ac4_metal_blend_find_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_blendfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase713 HARDER placefindhot: identical verdicts/order. */
static inline int ac4_metal_place_find_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_placefindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase714 HARDER wgfind2hot: identical verdicts/order. */
static inline int ac4_metal_wg2_find_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_wgfind2hot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase715 HARDER relerasehot: identical verdicts/order. */
static inline int ac4_metal_rel_erase_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_relerasehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase716 HARDER clrflusherasehot: identical verdicts/order. */
static inline int ac4_metal_clrflush_erase_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_clrflusherasehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase717 HARDER slotclearhot: identical verdicts/order. */
static inline int ac4_metal_slot_clear_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_slotclearhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase718 HARDER census2ksplit: identical verdicts/order. */
static inline int ac4_metal_census2ksplit_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase719 HARDER trackfindhot: identical verdicts/order. */
static inline int ac4_metal_track_find_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_trackfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase720 HARDER clrkeyclearhot: identical verdicts/order. */
static inline int ac4_metal_clrkey_clear_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_clrkeyclearhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase718 HARDER csprevclearhot: identical verdicts/order. */
static inline int ac4_metal_csprevclearhot_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_csprevclearhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase721 HARDER ctxlogclearhot: identical verdicts/order. */
static inline int ac4_metal_ctxlog_clear_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_ctxlogclearhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase722 HARDER tgfindhot: identical verdicts/order. */
static inline int ac4_metal_tgfindhot_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_tgfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase723 HARDER identpclearhot: identical verdicts/order. */
static inline int ac4_metal_identpclearhot_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_identpclearhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase724 HARDER candpclearhot: identical verdicts/order. */
static inline int ac4_metal_candpclearhot_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_candpclearhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase725 HARDER shutclearhot: identical verdicts/order. */
static inline int ac4_metal_shutclearhot_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_shutclearhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase728 HARDER bakedirclrhot: identical verdicts/order. */
static inline int ac4_metal_bakedirclrhot_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_bakedirclrhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase729 HARDER readresizehot: identical verdicts/order. */
static inline int ac4_metal_readresizehot_maybe(long cur, long target){
    return cur != target; }
static inline int ac4_metal_readresizehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase730 HARDER clruavwordshot: identical verdicts/order. */
static inline int ac4_metal_clruavwordshot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_clruavwordshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase731 HARDER mapstagehot: identical verdicts/order. */
static inline int ac4_metal_mapstagehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_mapstagehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase732 HARDER statewordshot: identical verdicts/order. */
static inline int ac4_metal_statewordshot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_statewordshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase733 HARDER elemshot: identical verdicts/order. */
static inline int ac4_metal_elemshot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_elemshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase734 HARDER cmdhshot: identical verdicts/order. */
static inline int ac4_metal_cmdhshot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_cmdhshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase735 HARDER csprevcpyhot: identical verdicts/order. */
static inline int ac4_metal_csprevcpyhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_csprevcpyhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase736 HARDER recipereadhot: identical verdicts/order. */
static inline int ac4_metal_recipereadhot_maybe(long cur, long target){
    return cur != target; }
static inline int ac4_metal_recipereadhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase737 HARDER vbwordshot: identical verdicts/order. */
static inline int ac4_metal_vbwordshot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_vbwordshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase738 HARDER rtuavhshot: identical verdicts/order. */
static inline int ac4_metal_rtuavhshot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_rtuavhshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase739 HARDER ovfresizehot: identical verdicts/order. */
static inline int ac4_metal_ovfresizehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_ovfresizehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase740 HARDER elemcopyhot: identical verdicts/order. */
static inline int ac4_metal_elemcopyhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_elemcopyhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase741 HARDER vdkeyapphot: identical verdicts/order. */
static inline int ac4_metal_vdkeyapphot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_vdkeyapphot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase742 HARDER scwordshot: identical verdicts/order. */
static inline int ac4_metal_scwordshot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_scwordshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase743 HARDER updbyteshot: identical verdicts/order. */
static inline int ac4_metal_updbyteshot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_updbyteshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase744 HARDER clruavvalhot: identical verdicts/order. */
static inline int ac4_metal_clruavvalhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_clruavvalhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase745 HARDER cpyregwordshot: identical verdicts/order. */
static inline int ac4_metal_cpyregwordshot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_cpyregwordshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase746 HARDER resolvewordshot: identical verdicts/order. */
static inline int ac4_metal_resolvewordshot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_resolvewordshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase747 HARDER wgdepthwordshot: identical verdicts/order. */
static inline int ac4_metal_wgdepthwordshot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_wgdepthwordshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase748 HARDER wgsamplerwordshot: identical verdicts/order. */
static inline int ac4_metal_wgsamplerwordshot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_wgsamplerwordshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase749 HARDER metaslotcopyhot: identical verdicts/order. */
static inline int ac4_metal_metaslotcopyhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_metaslotcopyhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase750 HARDER defstatewordshot: identical verdicts/order. */
static inline int ac4_metal_defstatewordshot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_defstatewordshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase751 HARDER recipeelemshot: identical verdicts/order. */
static inline int ac4_metal_recipeelemshot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_recipeelemshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase752 HARDER vpwordshot: identical verdicts/order. */
static inline int ac4_metal_vpwordshot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_vpwordshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase753 HARDER uavstage2hot: identical verdicts/order. */
static inline int ac4_metal_uavstage2hot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_uavstage2hot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase754 HARDER greybufhot: identical verdicts/order. */
static inline int ac4_metal_greybufhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_greybufhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase755 HARDER downsamplehot: identical verdicts/order. */
static inline int ac4_metal_downsamplehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_downsamplehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase756 HARDER striprangehot: identical verdicts/order. */
static inline int ac4_metal_striprangehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_striprangehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase757 HARDER census2lsplit: identical verdicts/order. */
static inline int ac4_metal_census2lsplit_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase757 HARDER rawrecipehot: identical verdicts/order. */
static inline int ac4_metal_rawrecipehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_rawrecipehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase758 HARDER vdkeylenhot: identical verdicts/order. */
static inline int ac4_metal_vdkeylenhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_vdkeylenhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase759 HARDER recemplacehot: identical verdicts/order. */
static inline int ac4_metal_recemplacehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_recemplacehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase760 HARDER progpathhot: identical verdicts/order. */
static inline int ac4_metal_progpathhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_progpathhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase761 HARDER faultsorthot: identical verdicts/order. */
static inline int ac4_metal_faultsorthot_maybe(int trivial){
    return trivial == 0; }
static inline int ac4_metal_faultsorthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase762 HARDER frametrivhot: identical verdicts/order. */
static inline int ac4_metal_frametrivhot_maybe(int trivial){
    return trivial == 0; }
static inline int ac4_metal_frametrivhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase763 HARDER recipededuphot: identical verdicts/order. */
static inline int ac4_metal_recipededuphot_maybe(int need_move){
    return need_move != 0; }
static inline int ac4_metal_recipededuphot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase764 HARDER stateenthot: identical verdicts/order. */
static inline int ac4_metal_stateenthot_maybe(int need_move){
    return need_move != 0; }
static inline int ac4_metal_stateenthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase765 HARDER seedrecipehot: identical verdicts/order. */
static inline int ac4_metal_seedrecipehot_maybe(int need_move){
    return need_move != 0; }
static inline int ac4_metal_seedrecipehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase766 HARDER evictcandhot: identical verdicts/order. */
static inline int ac4_metal_evictcandhot_maybe(int need_move){
    return need_move != 0; }
static inline int ac4_metal_evictcandhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase767 HARDER logemplacehot: identical verdicts/order. */
static inline int ac4_metal_logemplacehot_maybe(int need_move){
    return need_move != 0; }
static inline int ac4_metal_logemplacehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase768 HARDER recpathhot: identical verdicts/order. */
static inline int ac4_metal_recpathhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_recpathhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase769 HARDER keyspathhot: identical verdicts/order. */
static inline int ac4_metal_keyspathhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_keyspathhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase770 HARDER rectmppathhot: identical verdicts/order. */
static inline int ac4_metal_rectmppathhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_rectmppathhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase771 HARDER sidecarpathhot: identical verdicts/order. */
static inline int ac4_metal_sidecarpathhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_sidecarpathhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase772 HARDER bakelogpathhot: identical verdicts/order. */
static inline int ac4_metal_bakelogpathhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_bakelogpathhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase773 HARDER seedkeyspathhot: identical verdicts/order. */
static inline int ac4_metal_seedkeyspathhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_seedkeyspathhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase774 HARDER wgpathshot: identical verdicts/order. */
static inline int ac4_metal_wgpathshot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_wgpathshot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase775 HARDER wgtmppathhot: identical verdicts/order. */
static inline int ac4_metal_wgtmppathhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_wgtmppathhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase776 HARDER slotemplacehot: identical verdicts/order. */
static inline int ac4_metal_slotemplacehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_slotemplacehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase777 HARDER clrkeyemplacehot: identical verdicts/order. */
static inline int ac4_metal_clrkeyemplacehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_clrkeyemplacehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase778 HARDER wglruemplacehot: identical verdicts/order. */
static inline int ac4_metal_wglruemplacehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_wglruemplacehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase779 HARDER rtdsvemplacehot: identical verdicts/order. */
static inline int ac4_metal_rtdsvemplacehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_rtdsvemplacehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase780 HARDER ovfchunkemplacehot: identical verdicts/order. */
static inline int ac4_metal_ovfchunkemplacehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_ovfchunkemplacehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase781 HARDER candpathappendhot: identical verdicts/order. */
static inline int ac4_metal_candpathappendhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_candpathappendhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase782 HARDER identpathappendhot: identical verdicts/order. */
static inline int ac4_metal_identpathappendhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_identpathappendhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase783 HARDER vdkeyappendhot: identical verdicts/order. */
static inline int ac4_metal_vdkeyappendhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_vdkeyappendhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase784 HARDER dcemplacehot: identical verdicts/order. */
static inline int ac4_metal_dcemplacehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_dcemplacehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase785 HARDER stdepdcemplacehot: identical verdicts/order. */
static inline int ac4_metal_stdepdcemplacehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_stdepdcemplacehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase786 HARDER recipehashemplacehot: identical verdicts/order. */
static inline int ac4_metal_recipehashemplacehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_recipehashemplacehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase787 HARDER pipefailemplacehot: identical verdicts/order. */
static inline int ac4_metal_pipefailemplacehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_pipefailemplacehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase788 HARDER cbdonefixhot: identical verdicts/order. */
static inline int ac4_metal_cbdonefixhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_cbdonefixhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase789 HARDER reckeysetemplacehot: identical verdicts/order. */
static inline int ac4_metal_reckeysetemplacehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_reckeysetemplacehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase790 HARDER seedhashemplacehot: identical verdicts/order. */
static inline int ac4_metal_seedhashemplacehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_seedhashemplacehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase791 HARDER seenemplacehot: identical verdicts/order. */
static inline int ac4_metal_seenemplacehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_seenemplacehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase792 HARDER fncounthot: identical verdicts/order. */
static inline int ac4_metal_fncounthot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_fncounthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase793 HARDER clrcounthot: identical verdicts/order. */
static inline int ac4_metal_clrcounthot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_clrcounthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase794 HARDER dccounthot: identical verdicts/order. */
static inline int ac4_metal_dccounthot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_dccounthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase795 HARDER pendcounthot: identical verdicts/order. */
static inline int ac4_metal_pendcounthot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_pendcounthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase796 HARDER census2msplit: identical verdicts/order. */
static inline int ac4_metal_census2msplit_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase797 HARDER resassignhot: identical verdicts/order. */
static inline int ac4_metal_resassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_resassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase798 HARDER readfilebufhot: identical verdicts/order. */
static inline int ac4_metal_readfilebufhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_readfilebufhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase799 HARDER manpathappendhot: identical verdicts/order. */
static inline int ac4_metal_manpathappendhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_manpathappendhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase800 HARDER dclearnfindhot: identical verdicts/order. */
static inline int ac4_metal_dclearnfindhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_dclearnfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase801 HARDER recfindhot: identical verdicts/order. */
static inline int ac4_metal_recfindhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_recfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase802 HARDER pipefailfindhot: identical verdicts/order. */
static inline int ac4_metal_pipefailfindhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_pipefailfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase803 HARDER proglinehot: identical verdicts/order. */
static inline int ac4_metal_proglinehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_proglinehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase804 HARDER recpathappendhot: identical verdicts/order. */
static inline int ac4_metal_recpathappendhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_recpathappendhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase805 HARDER keyspathappendhot: identical verdicts/order. */
static inline int ac4_metal_keyspathappendhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_keyspathappendhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase806 HARDER rectmpappendhot: identical verdicts/order. */
static inline int ac4_metal_rectmpappendhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_rectmpappendhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase807 HARDER sidecarappendhot: identical verdicts/order. */
static inline int ac4_metal_sidecarappendhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_sidecarappendhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase808 HARDER bakelogappendhot: identical verdicts/order. */
static inline int ac4_metal_bakelogappendhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_bakelogappendhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase809 HARDER keystmpappendhot: identical verdicts/order. */
static inline int ac4_metal_keystmpappendhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_keystmpappendhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase810 HARDER seedkeysappendhot: identical verdicts/order. */
static inline int ac4_metal_seedkeysappendhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_seedkeysappendhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase811 HARDER progappendhot: identical verdicts/order. */
static inline int ac4_metal_progappendhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_progappendhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase812 HARDER wgpathsappendhot: identical verdicts/order. */
static inline int ac4_metal_wgpathsappendhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_wgpathsappendhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase813 HARDER wgtmpappendhot: identical verdicts/order. */
static inline int ac4_metal_wgtmpappendhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_wgtmpappendhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase814 HARDER buflensfindhot: identical verdicts/order. */
static inline int ac4_metal_buflensfindhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_buflensfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase815 HARDER discardfindhot: identical verdicts/order. */
static inline int ac4_metal_discardfindhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_discardfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase816 HARDER countfindhot: identical verdicts/order. */
static inline int ac4_metal_countfindhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_countfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase817 HARDER depthfindhot: identical verdicts/order. */
static inline int ac4_metal_depthfindhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_depthfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase818 HARDER cmpfindhot: identical verdicts/order. */
static inline int ac4_metal_cmpfindhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_cmpfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase819 HARDER tex3dfindhot: identical verdicts/order. */
static inline int ac4_metal_tex3dfindhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_tex3dfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase820 HARDER msfindhot: identical verdicts/order. */
static inline int ac4_metal_msfindhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_msfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase821 HARDER cubefindhot: identical verdicts/order. */
static inline int ac4_metal_cubefindhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_cubefindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase822 HARDER arrayfindhot: identical verdicts/order. */
static inline int ac4_metal_arrayfindhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_arrayfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase823 HARDER tgstrfindhot: identical verdicts/order. */
static inline int ac4_metal_tgstrfindhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_tgstrfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase824 HARDER cmpslotemplacehot: identical verdicts/order. */
static inline int ac4_metal_cmpslotemplacehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_cmpslotemplacehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase825 HARDER tex3dslotemplacehot: identical verdicts/order. */
static inline int ac4_metal_tex3dslotemplacehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_tex3dslotemplacehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase826 HARDER msslotemplacehot: identical verdicts/order. */
static inline int ac4_metal_msslotemplacehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_msslotemplacehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase827 HARDER cubeslotemplacehot: identical verdicts/order. */
static inline int ac4_metal_cubeslotemplacehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_cubeslotemplacehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase828 HARDER seedrecfindhot: identical verdicts/order. */
static inline int ac4_metal_seedrecfindhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_seedrecfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase829 HARDER hsresizehot: identical verdicts/order. */
static inline int ac4_metal_hsresizehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_hsresizehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase830 HARDER archpathstrhot: identical verdicts/order. */
static inline int ac4_metal_archpathstrhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_archpathstrhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase831 HARDER dirpathstrhot: identical verdicts/order. */
static inline int ac4_metal_dirpathstrhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_dirpathstrhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase832 HARDER archloadpathstrhot: identical verdicts/order. */
static inline int ac4_metal_archloadpathstrhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_archloadpathstrhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase833 HARDER mslsorthot: identical verdicts/order. */
static inline int ac4_metal_mslsorthot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_mslsorthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase834 HARDER msllenhot: identical verdicts/order. */
static inline int ac4_metal_msllenhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_msllenhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase835 HARDER fnfirsthot: identical verdicts/order. */
static inline int ac4_metal_fnfirsthot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_fnfirsthot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase836 HARDER arrayslotemplacehot: identical verdicts/order. */
static inline int ac4_metal_arrayslotemplacehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_arrayslotemplacehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase837 HARDER clrdsvkeyemplacehot: identical verdicts/order. */
static inline int ac4_metal_clrdsvkeyemplacehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_clrdsvkeyemplacehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase838 HARDER recipedstemplacehot: identical verdicts/order. */
static inline int ac4_metal_recipedstemplacehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_recipedstemplacehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase839 HARDER countassignhot: identical verdicts/order. */
static inline int ac4_metal_countassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_countassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase840 HARDER lensassignhot: identical verdicts/order. */
static inline int ac4_metal_lensassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_lensassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase841 HARDER placeassignhot: identical verdicts/order. */
static inline int ac4_metal_placeassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_placeassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase842 HARDER classassignhot: identical verdicts/order. */
static inline int ac4_metal_classassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_classassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase843 HARDER fnassignhot: identical verdicts/order. */
static inline int ac4_metal_fnassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_fnassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase844 HARDER census2nsplit: identical verdicts/order. */
static inline int ac4_metal_census2nsplit_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase845 HARDER tgassignhot: identical verdicts/order. */
static inline int ac4_metal_tgassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_tgassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase846 HARDER maskassignhot: identical verdicts/order. */
static inline int ac4_metal_maskassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_maskassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase847 HARDER depthassignhot: identical verdicts/order. */
static inline int ac4_metal_depthassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_depthassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase848 HARDER cmpassignhot: identical verdicts/order. */
static inline int ac4_metal_cmpassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_cmpassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase849 HARDER tex3dassignhot: identical verdicts/order. */
static inline int ac4_metal_tex3dassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_tex3dassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase850 HARDER msassignhot: identical verdicts/order. */
static inline int ac4_metal_msassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_msassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase851 HARDER cubeassignhot: identical verdicts/order. */
static inline int ac4_metal_cubeassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_cubeassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase852 HARDER arrayassignhot: identical verdicts/order. */
static inline int ac4_metal_arrayassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_arrayassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase853 HARDER ensfnassignhot: identical verdicts/order. */
static inline int ac4_metal_ensfnassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_ensfnassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase854 HARDER ensplaceassignhot: identical verdicts/order. */
static inline int ac4_metal_ensplaceassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_ensplaceassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase855 HARDER ensdepthassignhot: identical verdicts/order. */
static inline int ac4_metal_ensdepthassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_ensdepthassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase856 HARDER enscmpassignhot: identical verdicts/order. */
static inline int ac4_metal_enscmpassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_enscmpassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase857 HARDER enstex3dassignhot: identical verdicts/order. */
static inline int ac4_metal_enstex3dassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_enstex3dassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase858 HARDER ensmsassignhot: identical verdicts/order. */
static inline int ac4_metal_ensmsassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_ensmsassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase859 HARDER enscubeassignhot: identical verdicts/order. */
static inline int ac4_metal_enscubeassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_enscubeassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase860 HARDER ensarrayassignhot: identical verdicts/order. */
static inline int ac4_metal_ensarrayassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_ensarrayassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase861 HARDER enslensassignhot: identical verdicts/order. */
static inline int ac4_metal_enslensassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_enslensassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase862 HARDER enscountassignhot: identical verdicts/order. */
static inline int ac4_metal_enscountassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_enscountassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase863 HARDER ensmaskassignhot: identical verdicts/order. */
static inline int ac4_metal_ensmaskassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_ensmaskassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase864 HARDER ensclassassignhot: identical verdicts/order. */
static inline int ac4_metal_ensclassassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_ensclassassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase865 HARDER enstgassignhot: identical verdicts/order. */
static inline int ac4_metal_enstgassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_enstgassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase866 HARDER vdcacheassignhot: identical verdicts/order. */
static inline int ac4_metal_vdcacheassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_vdcacheassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase867 HARDER wgcacheassignhot: identical verdicts/order. */
static inline int ac4_metal_wgcacheassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_wgcacheassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase868 HARDER pipeassignhot: identical verdicts/order. */
static inline int ac4_metal_pipeassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_pipeassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase869 HARDER cpipeassignhot: identical verdicts/order. */
static inline int ac4_metal_cpipeassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_cpipeassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase870 HARDER ibspanassignhot: identical verdicts/order. */
static inline int ac4_metal_ibspanassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_ibspanassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase871 HARDER ctxaliasassignhot: identical verdicts/order. */
static inline int ac4_metal_ctxaliasassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_ctxaliasassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase872 HARDER ctxstoreassignhot: identical verdicts/order. */
static inline int ac4_metal_ctxstoreassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_ctxstoreassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase873 HARDER ststreakassignhot: identical verdicts/order. */
static inline int ac4_metal_ststreakassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_ststreakassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase874 HARDER depstreakassignhot: identical verdicts/order. */
static inline int ac4_metal_depstreakassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_depstreakassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase875 HARDER resaliasassignhot: identical verdicts/order. */
static inline int ac4_metal_resaliasassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_resaliasassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase876 HARDER census2osplit: identical verdicts/order. */
static inline int ac4_metal_census2osplit_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase877 HARDER clrrtvassignhot: identical verdicts/order. */
static inline int ac4_metal_clrrtvassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_clrrtvassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase878 HARDER clrdsvassignhot: identical verdicts/order. */
static inline int ac4_metal_clrdsvassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_clrdsvassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase879 HARDER pendmapassignhot: identical verdicts/order. */
static inline int ac4_metal_pendmapassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_pendmapassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase880 HARDER blendassignhot: identical verdicts/order. */
static inline int ac4_metal_blendassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_blendassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase881 HARDER listassignhot: identical verdicts/order. */
static inline int ac4_metal_listassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_listassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase882 HARDER resstoreassignhot: identical verdicts/order. */
static inline int ac4_metal_resstoreassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_resstoreassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase883 HARDER metaslotresizehot: identical verdicts/order. */
static inline int ac4_metal_metaslotresizehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_metaslotresizehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase884 HARDER csprevresizehot: identical verdicts/order. */
static inline int ac4_metal_csprevresizehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_csprevresizehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase885 HARDER mapstageresizehot: identical verdicts/order. */
static inline int ac4_metal_mapstageresizehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_mapstageresizehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase886 HARDER layoutelemsresizehot: identical verdicts/order. */
static inline int ac4_metal_layoutelemsresizehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_layoutelemsresizehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase887 HARDER statewordsresizehot: identical verdicts/order. */
static inline int ac4_metal_statewordsresizehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_statewordsresizehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase888 HARDER cmdhsresizehot: identical verdicts/order. */
static inline int ac4_metal_cmdhsresizehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_cmdhsresizehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase889 HARDER vbwordsresizehot: identical verdicts/order. */
static inline int ac4_metal_vbwordsresizehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_vbwordsresizehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase890 HARDER cpyregwordsresizehot: identical verdicts/order. */
static inline int ac4_metal_cpyregwordsresizehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_cpyregwordsresizehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase891 HARDER resolvewordsresizehot: identical verdicts/order. */
static inline int ac4_metal_resolvewordsresizehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_resolvewordsresizehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase892 HARDER elemcopyresizehot: identical verdicts/order. */
static inline int ac4_metal_elemcopyresizehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_elemcopyresizehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase893 HARDER defdwresizehot: identical verdicts/order. */
static inline int ac4_metal_defdwresizehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_defdwresizehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase894 HARDER defswresizehot: identical verdicts/order. */
static inline int ac4_metal_defswresizehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_defswresizehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase895 HARDER clruavwordsresizehot: identical verdicts/order. */
static inline int ac4_metal_clruavwordsresizehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_clruavwordsresizehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase896 HARDER rtuavhsresizehot: identical verdicts/order. */
static inline int ac4_metal_rtuavhsresizehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_rtuavhsresizehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase897 HARDER recipeelemsresizehot: identical verdicts/order. */
static inline int ac4_metal_recipeelemsresizehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_recipeelemsresizehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase898 HARDER wgdepthwordsresizehot: identical verdicts/order. */
static inline int ac4_metal_wgdepthwordsresizehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_wgdepthwordsresizehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase899 HARDER wgsamplerwordsresizehot: identical verdicts/order. */
static inline int ac4_metal_wgsamplerwordsresizehot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_wgsamplerwordsresizehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase900 HARDER vpwordsassignhot: identical verdicts/order. */
static inline int ac4_metal_vpwordsassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_vpwordsassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase901 HARDER scwordsassignhot: identical verdicts/order. */
static inline int ac4_metal_scwordsassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_scwordsassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase902 HARDER updbytesassignhot: identical verdicts/order. */
static inline int ac4_metal_updbytesassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_updbytesassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase903 HARDER clruavvalassignhot: identical verdicts/order. */
static inline int ac4_metal_clruavvalassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_clruavvalassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase904 HARDER statedepwordsassignhot: identical verdicts/order. */
static inline int ac4_metal_statedepwordsassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_statedepwordsassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase905 HARDER statesampwordsassignhot: identical verdicts/order. */
static inline int ac4_metal_statesampwordsassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_statesampwordsassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase906 HARDER blendfactorassignhot: identical verdicts/order. */
static inline int ac4_metal_blendfactorassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_blendfactorassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase907 HARDER clrrtvrgbaassignhot: identical verdicts/order. */
static inline int ac4_metal_clrrtvrgbaassignhot_maybe(int fresh){
    return fresh != 0; }
static inline int ac4_metal_clrrtvrgbaassignhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase910: 1.24 swap415 load1504/clear827/dc0,
 * blitdc0/torndc0 (DontCare ruled out), nowrite13,
 * faultnear6. A faulted CB can partially write the
 * swap; later load-only composite passes keep the
 * partial contents. Hold the blit (last drawable
 * stays) while tainted and this committed frame has
 * swap passes but no clear-pass full rewrite,
 * bounded to 3 holds so it can never freeze. */
static inline int ac4_metal_swap910_hold(int tainted,
        uint64_t frame_passes,uint64_t frame_clears,
        int commit_state,uint64_t holds){
    return tainted && commit_state==1 &&
           frame_passes>0 && frame_clears==0 &&
           holds<3; }
static inline int ac4_metal_swap910_recover(int tainted,
        uint64_t frame_clears,int commit_state){
    return tainted && commit_state==1 &&
           frame_clears>0; }
/* phase911: 1.24 swap415 nowrite13 = blit with no
 * swap-attached pass this frame. Committed
 * offscreen-only frame (state1, passes0): swap is
 * stale/unwritten, re-blitting it can only show
 * stale/magenta contents; hold (screen identical,
 * less traffic). Skip/none frame (state0) keeps the
 * proven last-good blit exactly. */
static inline int ac4_metal_swap911_hold(
        uint64_t frame_passes,int commit_state){
    return commit_state==1 && frame_passes==0; }
/* phase912 logging only: blit class 1 clear-frame
 * full rewrite, 2 load-only composite, 0 other. */
static inline uint32_t ac4_metal_swap912_class(int blit,
        uint64_t frame_passes,uint64_t frame_clears){
    if(!blit || !frame_passes) return 0;
    return frame_clears ? 1u : 2u; }
/* phase913 HARDER attach913: attachment traffic sink,
 * per-color-attachment byte product computed once and
 * reused at all 7 accounting sites, identical bytes. */
static inline uint64_t ac4_metal_attach913_bytes(
        uint64_t w,uint64_t h,uint64_t bpp){ return w*h*bpp; }
static inline int ac4_metal_attach913_local_nocopy(int v){ return v!=0; }
/* phase914 HARDER dattach914: depth attachment byte
 * product once, reused at all accounting sites. */
static inline uint64_t ac4_metal_dattach914_bytes(
        uint64_t w,uint64_t h,uint64_t bpp){ return w*h*bpp; }
static inline int ac4_metal_dattach914_local_nocopy(int v){ return v!=0; }
/* phase915 HARDER bindreset915: binds sink (~13k/pass),
 * bc_reset_if_needed call skipped when cache already
 * valid, identical reset/bind verdicts. */
static inline int ac4_metal_bindreset915_skip(int valid){ return valid!=0; }
/* phase916 HARDER swapfold916: swap415 second attach
 * loop folded into color loop, identical census and
 * swap910 frame-clear counts, holds untouched. */
static inline int ac4_metal_swapfold916_is_swap(int by_h,int by_tex){
    return (by_h||by_tex)!=0; }
static inline int ac4_metal_swapfold916_local_nocopy(int v){ return v!=0; }
/* phase917 HARDER pendclr917: eff_has_pending_clear ran
 * twice on pass-match+pending path (~111 passes/worst
 * CB, maybe_commit_segment is proven no-op undo), lazy
 * verdict reused exact, no extra eval when no match. */
static inline int ac4_metal_pendclr917_reuse(int valid){ return valid!=0; }
/* phase918 HARDER passdesc918: template reset wrote 8
 * fields x10 attachments every pass (~111/worst CB).
 * Nil-texture slot is already reset by induction:
 * fresh descriptor defaults = reset values, every
 * setter sets texture first, reset nils it last-used.
 * Skip nil slots exact, reset used slots exact. */
static inline int ac4_metal_passdesc918_skip(int tex_nil){ return tex_nil!=0; }
/* phase919 HARDER attachla919: attached_la read back
 * att.loadAction ObjC property after writing it, per
 * color attachment per pass; store known enum exact
 * (0=Clear 1=Load 2=DontCare in header model). */
static inline int ac4_metal_attachla919_known(int la){ return la>=0&&la<=2; }
/* phase924 HARDER attachdead924: attached locals
 * ARC-retained per pass, only (void) at return; dead. */
static inline int ac4_metal_attachdead924_dead(int v){ return v!=0; }
/* phase928 HARDER dsvslot928 */
static inline int ac4_metal_dsvslot928_known(int v){ return v==0||v==1; }
/* phase933 HARDER nrtv933 */
static inline int ac4_metal_nrtv933_known(int v){ return v>=0&&v<=8; }
/* phase934 HARDER hasrenc934 */
static inline int ac4_metal_hasrenc934_known(int v){ return v==0||v==1; }
/* phase935 HARDER rtv935 */
static inline int ac4_metal_rtv935_known(int v){ return v==0||v==1; }
/* phase936 HARDER hasclr936 */
static inline int ac4_metal_hasclr936_known(int v){ return v==0||v==1; }
/* phase937 HARDER csingle937 */
static inline int ac4_metal_csingle937_known(int v){ return v==0||v==1; }
/* phase938 HARDER fallback938 */
static inline int ac4_metal_fallback938_known(int v){ return v==0||v==1; }
/* phase939 HARDER hascolor939 */
static inline int ac4_metal_hascolor939_known(int v){ return v==0||v==1; }
/* phase940 HARDER dsv940 */
static inline int ac4_metal_dsv940_known(int v){ return v==0||v==1; }
/* phase945 HARDER rtvlim945 */
static inline int ac4_metal_rtvlim945_known(int v){ return v==0||v==1; }
/* phase946 HARDER passpix946 */
static inline int ac4_metal_passpix946_known(int v){ return v==0||v==1; }
/* phase947 HARDER passmrt947 */
static inline int ac4_metal_passmrt947_known(int v){ return v==0||v==1; }
/* phase948 HARDER passmsaa948 */
static inline int ac4_metal_passmsaa948_known(int v){ return v==0||v==1; }
/* phase949 HARDER dsonly949 */
static inline int ac4_metal_dsonly949_known(int v){ return v==0||v==1; }
/* phase950 HARDER colords950 */
static inline int ac4_metal_colords950_known(int v){ return v==0||v==1; }
/* phase951 HARDER depthdcbytes951 */
static inline int ac4_metal_depthdcbytes951_known(int v){ return v==0||v==1; }
/* phase952 HARDER depthflag952 */
static inline int ac4_metal_depthflag952_known(int v){ return v==0||v==1; }
/* phase953 HARDER stencilflag953 */
static inline int ac4_metal_stencilflag953_known(int v){ return v==0||v==1; }
/* phase954 HARDER stencildcbytes954 */
static inline int ac4_metal_stencildcbytes954_known(int v){ return v==0||v==1; }
/* phase955 HARDER nocolor955 */
static inline int ac4_metal_nocolor955_known(int v){ return v==0||v==1; }
/* phase956 HARDER passatlas956 */
static inline int ac4_metal_passatlas956_known(int v){ return v==0||v==1; }
/* phase957 HARDER stclear957 */
static inline int ac4_metal_stclear957_known(int v){ return v==0||v==1; }
/* phase958 HARDER depthclear958 */
static inline int ac4_metal_depthclear958_known(int v){ return v==0||v==1; }
/* phase959 HARDER colnods959 */
static inline int ac4_metal_colnods959_known(int v){ return v==0||v==1; }
/* phase960 HARDER dssmall960 */
static inline int ac4_metal_dssmall960_known(int v){ return v==0||v==1; }
/* phase961 HARDER attachbytes961 */
static inline int ac4_metal_attachbytes961_known(int v){ return v==0||v==1; }
/* phase962 HARDER dattachbytes962 */
static inline int ac4_metal_dattachbytes962_known(int v){ return v==0||v==1; }
/* phase963 HARDER dcsigstate963 */
static inline int ac4_metal_dcsigstate963_known(int v){ return v==0||v==1; }
/* phase964 HARDER passsnap964 */
static inline int ac4_metal_passsnap964_known(int v){ return v==0||v==1; }
/* phase966 HARDER clrrgba966 */
static inline int ac4_metal_clrrgba966_known(int v){ return v==0||v==1; }
/* phase967 HARDER depthclr967 */
static inline int ac4_metal_depthclr967_known(int v){ return v==0||v==1; }
/* phase968 HARDER passload968 */
static inline int ac4_metal_passload968_known(int v){ return v==0||v==1; }
/* phase977 HARDER effrtv977 */
static inline int ac4_metal_effrtv977_known(int v){ return v==0||v==1; }
/* phase978 HARDER catt978 */
static inline int ac4_metal_catt978_known(int v){ return v==0||v==1; }
/* phase979 HARDER dcvpsc979 */
static inline int ac4_metal_dcvpsc979_known(int v){ return v==0||v==1; }
/* phase980 HARDER dcsets980 */
static inline int ac4_metal_dcsets980_known(int v){ return v==0||v==1; }
/* phase981 HARDER rtres981 */
static inline int ac4_metal_rtres981_known(int v){ return v==0||v==1; }
/* phase982 HARDER swaptex982 */
static inline int ac4_metal_swaptex982_known(int v){ return v==0||v==1; }
/* phase983 HARDER dclrarr983 */
static inline int ac4_metal_dclrarr983_known(int v){ return v==0||v==1; }
/* phase984 HARDER psres984 */
static inline int ac4_metal_psres984_known(int v){ return v==0||v==1; }
/* phase985 HARDER swaph985 */
static inline int ac4_metal_swaph985_known(int v){ return v==0||v==1; }
/* phase986 HARDER clrend986 */
static inline int ac4_metal_clrend986_known(int v){ return v==0||v==1; }
/* phase988 HARDER cldend988 */
static inline int ac4_metal_cldend988_known(int v){ return v==0||v==1; }
/* phase989 HARDER snapbase989 */
static inline int ac4_metal_snapbase989_known(int v){ return v==0||v==1; }
/* phase990 HARDER clrempty990 */
static inline int ac4_metal_clrempty990_known(int v){ return v==0||v==1; }
/* phase991 HARDER swtex991 */
static inline int ac4_metal_swtex991_known(int v){ return v==0||v==1; }
/* phase992 HARDER cldempty992 */
static inline int ac4_metal_cldempty992_known(int v){ return v==0||v==1; }
/* phase993 HARDER attachla993 */
static inline int ac4_metal_attachla993_known(int v){ return v==0||v==1; }
/* phase994 HARDER hasaw994 */
static inline int ac4_metal_hasaw994_known(int v){ return v==0||v==1; }
/* phase995 HARDER catt995 */
static inline int ac4_metal_catt995_known(int v){ return v==0||v==1; }
/* phase996 HARDER hasstencil996 */
static inline int ac4_metal_hasstencil996_known(int v){ return v==0||v==1; }
/* phase997 HARDER depthdc997 */
static inline int ac4_metal_depthdc997_known(int v){ return v==0||v==1; }
/* phase998 HARDER streset998 */
static inline int ac4_metal_streset998_known(int v){ return v==0||v==1; }
/* phase999 HARDER hast999 */
static inline int ac4_metal_hast999_known(int v){ return v==0||v==1; }
/* phase1000 HARDER dattachlocal1000 */
static inline int ac4_metal_dattachlocal1000_known(int v){ return v==0||v==1; }
/* phase1001 HARDER cattachlocal1001 */
static inline int ac4_metal_cattachlocal1001_known(int v){ return v==0||v==1; }
/* phase1002 HARDER snapalias1002 */
static inline int ac4_metal_snapalias1002_known(int v){ return v==0||v==1; }
/* phase1003 HARDER dtexguard1003 */
static inline int ac4_metal_dtexguard1003_known(int v){ return v==0||v==1; }
/* phase1004 HARDER dccount1004 */
static inline int ac4_metal_dccount1004_known(int v){ return v==0||v==1; }
/* phase1005 HARDER clalias1005 */
static inline int ac4_metal_clalias1005_known(int v){ return v==0||v==1; }
/* phase1006 HARDER dbsalias1006 */
static inline int ac4_metal_dbsalias1006_known(int v){ return v==0||v==1; }
/* phase1007 HARDER swtexalias1007 */
static inline int ac4_metal_swtexalias1007_known(int v){ return v==0||v==1; }
/* phase1008 HARDER sbfix1008 */
static inline int ac4_metal_sbfix1008_known(int v){ return v==0||v==1; }
/* phase1009 HARDER laalias1009 */
static inline int ac4_metal_laalias1009_known(int v){ return v==0||v==1; }
/* phase1010 HARDER sbalias1010 */
static inline int ac4_metal_sbalias1010_known(int v){ return v==0||v==1; }
/* phase1015 HARDER dbsalias1015 */
static inline int ac4_metal_dbsalias1015_known(int v){ return v==0||v==1; }
/* phase1016 HARDER sb954alias1016 */
static inline int ac4_metal_sb954alias1016_known(int v){ return v==0||v==1; }
/* phase1017 HARDER sb951alias1017 */
static inline int ac4_metal_sb951alias1017_known(int v){ return v==0||v==1; }
/* phase1018 HARDER hastalias1018 */
static inline int ac4_metal_hastalias1018_known(int v){ return v==0||v==1; }
/* phase1019 HARDER hasdsalias1019 */
static inline int ac4_metal_hasdsalias1019_known(int v){ return v==0||v==1; }
/* phase1020 HARDER hasstencilalias1020 */
static inline int ac4_metal_hasstencilalias1020_known(int v){ return v==0||v==1; }
/* phase1021 HARDER passanyalias1021 */
static inline int ac4_metal_passanyalias1021_known(int v){ return v==0||v==1; }
/* phase1022 HARDER dcstatealias1022 */
static inline int ac4_metal_dcstatealias1022_known(int v){ return v==0||v==1; }
/* phase1023 HARDER dcrasteralias1023 */
static inline int ac4_metal_dcrasteralias1023_known(int v){ return v==0||v==1; }
/* phase1024 HARDER dcvpscalias1024 */
static inline int ac4_metal_dcvpscalias1024_known(int v){ return v==0||v==1; }
/* phase1025 HARDER snapptralias1025 */
static inline int ac4_metal_snapptralias1025_known(int v){ return v==0||v==1; }
/* phase1026 HARDER nocoloralias1026 */
static inline int ac4_metal_nocoloralias1026_known(int v){ return v==0||v==1; }
/* phase1027 HARDER passmrtalias1027 */
static inline int ac4_metal_passmrtalias1027_known(int v){ return v==0||v==1; }
/* phase1028 HARDER colordsalias1028 */
static inline int ac4_metal_colordsalias1028_known(int v){ return v==0||v==1; }
/* phase1029 HARDER colnodsalias1029 */
static inline int ac4_metal_colnodsalias1029_known(int v){ return v==0||v==1; }
/* phase1030 HARDER passmsaaalias1030 */
static inline int ac4_metal_passmsaaalias1030_known(int v){ return v==0||v==1; }
/* phase1031 HARDER dsonlyalias1031 */
static inline int ac4_metal_dsonlyalias1031_known(int v){ return v==0||v==1; }
/* phase1032 HARDER census2p7split1032 */
static inline int ac4_metal_census2p7split1032_known(int v){ return v==0||v==1; }
/* phase1033 HARDER dssmallalias1033 */
static inline int ac4_metal_dssmallalias1033_known(int v){ return v==0||v==1; }
/* phase1034 HARDER stclearalias1034 */
static inline int ac4_metal_stclearalias1034_known(int v){ return v==0||v==1; }
/* phase1035 HARDER depthclearalias1035 */
static inline int ac4_metal_depthclearalias1035_known(int v){ return v==0||v==1; }
/* phase1036 HARDER isswapalias1036 */
static inline int ac4_metal_isswapalias1036_known(int v){ return v==0||v==1; }
/* phase1037 HARDER csinglealias1037 */
static inline int ac4_metal_csinglealias1037_known(int v){ return v==0||v==1; }
/* phase1038 HARDER loadlaalias1038 */
static inline int ac4_metal_loadlaalias1038_known(int v){ return v==0||v==1; }
/* phase1039 HARDER hasawalias1039 */
static inline int ac4_metal_hasawalias1039_known(int v){ return v==0||v==1; }
/* phase1040 HARDER hasrencalias1040 */
static inline int ac4_metal_hasrencalias1040_known(int v){ return v==0||v==1; }
/* phase1041 HARDER dcgenalias1041 */
static inline int ac4_metal_dcgenalias1041_known(int v){ return v==0||v==1; }
/* phase1042 HARDER fallbackalias1042 */
static inline int ac4_metal_fallbackalias1042_known(int v){ return v==0||v==1; }
/* phase1043 HARDER nrtvalias1043 */
static inline int ac4_metal_nrtvalias1043_known(int v){ return v==0||v==1; }
/* phase1044 HARDER dstexalias1044 */
static inline int ac4_metal_dstexalias1044_known(int v){ return v==0||v==1; }
/* phase1045 HARDER etexalias1045 */
static inline int ac4_metal_etexalias1045_known(int v){ return v==0||v==1; }
/* phase1046 HARDER ertvalias1046 */
static inline int ac4_metal_ertvalias1046_known(int v){ return v==0||v==1; }
/* phase1047 HARDER swaphalias1047 */
static inline int ac4_metal_swaphalias1047_known(int v){ return v==0||v==1; }
/* phase1048 HARDER cattalias1048 */
static inline int ac4_metal_cattalias1048_known(int v){ return v==0||v==1; }
/* phase1049 HARDER rtvlimalias1049 */
static inline int ac4_metal_rtvlimalias1049_known(int v){ return v==0||v==1; }
/* phase1050 HARDER pshalias1050 */
static inline int ac4_metal_pshalias1050_known(int v){ return v==0||v==1; }
/* phase1051 HARDER swtexalias1051 */
static inline int ac4_metal_swtexalias1051_known(int v){ return v==0||v==1; }
/* census2p8split1052 */
static inline int ac4_metal_census2p8split1052_known(int v){ return v==0||v==1; }
/* clrendalias1053 */
static inline int ac4_metal_clrendalias1053_known(int v){ return v==0||v==1; }
/* cldemptyalias1054 */
static inline int ac4_metal_cldemptyalias1054_known(int v){ return v==0||v==1; }
/* laalias1055 */
static inline int ac4_metal_laalias1055_known(int v){ return v==0||v==1; }
/* psresalias1056 */
static inline int ac4_metal_psresalias1056_known(int v){ return v==0||v==1; }
/* dcsetsalias1057 */
static inline int ac4_metal_dcsetsalias1057_known(int v){ return v==0||v==1; }
/* rtresalias1058 */
static inline int ac4_metal_rtresalias1058_known(int v){ return v==0||v==1; }
/* clremptyalias1059 */
static inline int ac4_metal_clremptyalias1059_known(int v){ return v==0||v==1; }
/* rtvlimfix1060 */
static inline int ac4_metal_rtvlimfix1060_known(int v){ return v==0||v==1; }
/* hascoloralias1061 */
static inline int ac4_metal_hascoloralias1061_known(int v){ return v==0||v==1; }
/* passwhalias1062 */
static inline int ac4_metal_passwhalias1062_known(int v){ return v==0||v==1; }
/* passatlasalias1063 */
static inline int ac4_metal_passatlasalias1063_known(int v){ return v==0||v==1; }
/* singlealias1064 */
static inline int ac4_metal_singlealias1064_known(int v){ return v==0||v==1; }
/* dsvslotalias1065 */
static inline int ac4_metal_dsvslotalias1065_known(int v){ return v==0||v==1; }
/* stencilflagalias1066 */
static inline int ac4_metal_stencilflagalias1066_known(int v){ return v==0||v==1; }
/* depthflagalias1067 */
static inline int ac4_metal_depthflagalias1067_known(int v){ return v==0||v==1; }
/* eligalias1068 */
static inline int ac4_metal_eligalias1068_known(int v){ return v==0||v==1; }
/* hasclralias1069 */
static inline int ac4_metal_hasclralias1069_known(int v){ return v==0||v==1; }
/* cflagsalias1070 */
static inline int ac4_metal_cflagsalias1070_known(int v){ return v==0||v==1; }
/* dclalias1071 */
static inline int ac4_metal_dclalias1071_known(int v){ return v==0||v==1; }
/* clr966alias1072 */
static inline int ac4_metal_clr966alias1072_known(int v){ return v==0||v==1; }
/* rtv935alias1073 */
static inline int ac4_metal_rtv935alias1073_known(int v){ return v==0||v==1; }
/* dsv940alias1074 */
static inline int ac4_metal_dsv940alias1074_known(int v){ return v==0||v==1; }
/* attalias1075 */
static inline int ac4_metal_attalias1075_known(int v){ return v==0||v==1; }
/* census2p9split1076 */
static inline int ac4_metal_census2p9split1076_known(int v){ return v==0||v==1; }
/* sbalias1077 */
static inline int ac4_metal_sbalias1077_known(int v){ return v==0||v==1; }
/* dsvresalias1078 */
static inline int ac4_metal_dsvresalias1078_known(int v){ return v==0||v==1; }
/* depthdcalias1079 */
static inline int ac4_metal_depthdcalias1079_known(int v){ return v==0||v==1; }
/* da456alias1080 */
static inline int ac4_metal_da456alias1080_known(int v){ return v==0||v==1; }
/* dt1003alias1081 */
static inline int ac4_metal_dt1003alias1081_known(int v){ return v==0||v==1; }
/* dccountalias1082 */
static inline int ac4_metal_dccountalias1082_known(int v){ return v==0||v==1; }
/* fmt450alias1083 */
static inline int ac4_metal_fmt450alias1083_known(int v){ return v==0||v==1; }
/* dt1003fix1084 */
static inline int ac4_metal_dt1003fix1084_known(int v){ return v==0||v==1; }
/* da456dead1085 */
static inline int ac4_metal_da456dead1085_known(int v){ return v==0||v==1; }
/* dfmt450alias1086 */
static inline int ac4_metal_dfmt450alias1086_known(int v){ return v==0||v==1; }
/* cbpp450alias1087 */
static inline int ac4_metal_cbpp450alias1087_known(int v){ return v==0||v==1; }
/* fmt450fix1088 */
static inline int ac4_metal_fmt450fix1088_known(int v){ return v==0||v==1; }
/* dbpp450alias1089 */
static inline int ac4_metal_dbpp450alias1089_known(int v){ return v==0||v==1; }
/* crr448alias1090 */
static inline int ac4_metal_crr448alias1090_known(int v){ return v==0||v==1; }
/* drr448alias1091 */
static inline int ac4_metal_drr448alias1091_known(int v){ return v==0||v==1; }
/* abs925alias1092 */
static inline int ac4_metal_abs925alias1092_known(int v){ return v==0||v==1; }
/* dbs926alias1093 */
static inline int ac4_metal_dbs926alias1093_known(int v){ return v==0||v==1; }
/* ctwthalias1094 */
static inline int ac4_metal_ctwthalias1094_known(int v){ return v==0||v==1; }
/* ctscalias1095 */
static inline int ac4_metal_ctscalias1095_known(int v){ return v==0||v==1; }
/* cldendalias1099 */
static inline int ac4_metal_cldendalias1099_known(int v){ return v==0||v==1; }
/* gen482alias1100 */
static inline int ac4_metal_gen482alias1100_known(int v){ return v==0||v==1; }
/* tshape453alias1101 */
static inline int ac4_metal_tshape453alias1101_known(int v){ return v==0||v==1; }
/* cbring492alias1102 */
static inline int ac4_metal_cbring492alias1102_known(int v){ return v==0||v==1; }
/* rring492alias1103 */
static inline int ac4_metal_rring492alias1103_known(int v){ return v==0||v==1; }
/* pendread482alias1104 */
static inline int ac4_metal_pendread482alias1104_known(int v){ return v==0||v==1; }
/* etpt482alias1105 */
static inline int ac4_metal_etpt482alias1105_known(int v){ return v==0||v==1; }
/* ovfgen486alias1106 */
static inline int ac4_metal_ovfgen486alias1106_known(int v){ return v==0||v==1; }
/* cbrow487alias1107 */
static inline int ac4_metal_cbrow487alias1107_known(int v){ return v==0||v==1; }
/* texmask487alias1108 */
static inline int ac4_metal_texmask487alias1108_known(int v){ return v==0||v==1; }
/* bufmask487alias1109 */
static inline int ac4_metal_bufmask487alias1109_known(int v){ return v==0||v==1; }
/* sampmask487alias1110 */
static inline int ac4_metal_sampmask487alias1110_known(int v){ return v==0||v==1; }
/* shph487alias1111 */
static inline int ac4_metal_shph487alias1111_known(int v){ return v==0||v==1; }
/* phtex487alias1112 */
static inline int ac4_metal_phtex487alias1112_known(int v){ return v==0||v==1; }
/* phbuf487alias1113 */
static inline int ac4_metal_phbuf487alias1113_known(int v){ return v==0||v==1; }
/* phcmp487alias1114 */
static inline int ac4_metal_phcmp487alias1114_known(int v){ return v==0||v==1; }
/* defsamp487alias1115 */
static inline int ac4_metal_defsamp487alias1115_known(int v){ return v==0||v==1; }
/* census2p11split1116 */
static inline int ac4_metal_census2p11split1116_known(int v){ return v==0||v==1; }
/* tfmt453alias1117 */
static inline int ac4_metal_tfmt453alias1117_known(int v){ return v==0||v==1; }
/* cmpownedalias1118 */
static inline int ac4_metal_cmpownedalias1118_known(int v){ return v==0||v==1; }
/* ssalias1119 */
static inline int ac4_metal_ssalias1119_known(int v){ return v==0||v==1; }
/* parsedalias1120 */
static inline int ac4_metal_parsedalias1120_known(int v){ return v==0||v==1; }
/* wanttexalias1121 */
static inline int ac4_metal_wanttexalias1121_known(int v){ return v==0||v==1; }
/* wantbufalias1122 */
static inline int ac4_metal_wantbufalias1122_known(int v){ return v==0||v==1; }
/* tty453alias1123 */
static inline int ac4_metal_tty453alias1123_known(int v){ return v==0||v==1; }
/* srvlensmask488alias1124 */
static inline int ac4_metal_srvlensmask488alias1124_known(int v){ return v==0||v==1; }
/* uavlensmask488alias1125 */
static inline int ac4_metal_uavlensmask488alias1125_known(int v){ return v==0||v==1; }
/* srvrow488alias1126 */
static inline int ac4_metal_srvrow488alias1126_known(int v){ return v==0||v==1; }
/* guardrawalias1127 */
static inline int ac4_metal_guardrawalias1127_known(int v){ return v==0||v==1; }
/* vdesc488alias1128 */
static inline int ac4_metal_vdesc488alias1128_known(int v){ return v==0||v==1; }
/* stride488alias1129 */
static inline int ac4_metal_stride488alias1129_known(int v){ return v==0||v==1; }
/* lenshalias1130 */
static inline int ac4_metal_lenshalias1130_known(int v){ return v==0||v==1; }
/* guardslotalias1131 */
static inline int ac4_metal_guardslotalias1131_known(int v){ return v==0||v==1; }
/* tyalias1132 */
static inline int ac4_metal_tyalias1132_known(int v){ return v==0||v==1; }
/* guardbytesalias1133 */
static inline int ac4_metal_guardbytesalias1133_known(int v){ return v==0||v==1; }
/* guardabytesalias1134 */
static inline int ac4_metal_guardabytesalias1134_known(int v){ return v==0||v==1; }
/* viewlenalias1135 */
static inline int ac4_metal_viewlenalias1135_known(int v){ return v==0||v==1; }
/* viewlenclampalias1136 */
static inline int ac4_metal_viewlenclampalias1136_known(int v){ return v==0||v==1; }
/* fxattwalias1137 */
static inline int ac4_metal_fxattwalias1137_known(int v){ return v==0||v==1; }
/* fxatthalias1138 */
static inline int ac4_metal_fxatthalias1138_known(int v){ return v==0||v==1; }
/* smcalias1139 */
static inline int ac4_metal_smcalias1139_known(int v){ return v==0||v==1; }
/* census2p12split1140 */
static inline int ac4_metal_census2p12split1140_known(int v){ return v==0||v==1; }
/* ph400samealias1141 */
static inline int ac4_metal_ph400samealias1141_known(int v){ return v==0||v==1; }
/* fxattsamealias1142 */
static inline int ac4_metal_fxattsamealias1142_known(int v){ return v==0||v==1; }
/* fxgenhitalias1143 */
static inline int ac4_metal_fxgenhitalias1143_known(int v){ return v==0||v==1; }
/* fxsamealias1144 */
static inline int ac4_metal_fxsamealias1144_known(int v){ return v==0||v==1; }
/* dsalias1145 */
static inline int ac4_metal_dsalias1145_known(int v){ return v==0||v==1; }
/* cullalias1146 */
static inline int ac4_metal_cullalias1146_known(int v){ return v==0||v==1; }
/* windalias1147 */
static inline int ac4_metal_windalias1147_known(int v){ return v==0||v==1; }
/* fillalias1148 */
static inline int ac4_metal_fillalias1148_known(int v){ return v==0||v==1; }
/* dbiasalias1149 */
static inline int ac4_metal_dbiasalias1149_known(int v){ return v==0||v==1; }
/* att0alias1150 */
static inline int ac4_metal_att0alias1150_known(int v){ return v==0||v==1; }
/* rt0alias1151 */
static inline int ac4_metal_rt0alias1151_known(int v){ return v==0||v==1; }
/* effalias1152 */
static inline int ac4_metal_effalias1152_known(int v){ return v==0||v==1; }
/* depthalias1153 */
static inline int ac4_metal_depthalias1153_known(int v){ return v==0||v==1; }
/* rasteralias1154 */
static inline int ac4_metal_rasteralias1154_known(int v){ return v==0||v==1; }
/* rpalias1155 */
static inline int ac4_metal_rpalias1155_known(int v){ return v==0||v==1; }
/* stagesalias1156 */
static inline int ac4_metal_stagesalias1156_known(int v){ return v==0||v==1; }
/* cbstagesalias1157 */
static inline int ac4_metal_cbstagesalias1157_known(int v){ return v==0||v==1; }
/* vshpshalias1158 */
static inline int ac4_metal_vshpshalias1158_known(int v){ return v==0||v==1; }
/* vertexalias1159 */
static inline int ac4_metal_vertexalias1159_known(int v){ return v==0||v==1; }
/* census2p13split1160 */
static inline int ac4_metal_census2p13split1160_known(int v){ return v==0||v==1; }
/* stagealias1161 */
static inline int ac4_metal_stagealias1161_known(int v){ return v==0||v==1; }
/* dtfmt453alias1162 */
static inline int ac4_metal_dtfmt453alias1162_known(int v){ return v==0||v==1; }
/* tty453alias1163 */
static inline int ac4_metal_tty453alias1163_known(int v){ return v==0||v==1; }
/* shalias1164 */
static inline int ac4_metal_shalias1164_known(int v){ return v==0||v==1; }
/* lialias1165 */
static inline int ac4_metal_lialias1165_known(int v){ return v==0||v==1; }
/* pshalias1166 */
static inline int ac4_metal_pshalias1166_known(int v){ return v==0||v==1; }
/* parsedalias1167 */
static inline int ac4_metal_parsedalias1167_known(int v){ return v==0||v==1; }
/* uavshalias1168 */
static inline int ac4_metal_uavshalias1168_known(int v){ return v==0||v==1; }
/* used380alias1169 */
static inline int ac4_metal_used380alias1169_known(int v){ return v==0||v==1; }
/* vbgenhitalias1170 */
static inline int ac4_metal_vbgenhitalias1170_known(int v){ return v==0||v==1; }
/* vr380alias1171 */
static inline int ac4_metal_vr380alias1171_known(int v){ return v==0||v==1; }
/* vbgenhitfix1172 */
static inline int ac4_metal_vbgenhitfix1172_known(int v){ return v==0||v==1; }
/* vralias1173 */
static inline int ac4_metal_vralias1173_known(int v){ return v==0||v==1; }
/* vsalias1174 */
static inline int ac4_metal_vsalias1174_known(int v){ return v==0||v==1; }
/* psalias1175 */
static inline int ac4_metal_psalias1175_known(int v){ return v==0||v==1; }
/* layoutalias1176 */
static inline int ac4_metal_layoutalias1176_known(int v){ return v==0||v==1; }
/* layoutfix1177 */
static inline int ac4_metal_layoutfix1177_known(int v){ return v==0||v==1; }
/* effalias1178 */
static inline int ac4_metal_effalias1178_known(int v){ return v==0||v==1; }
/* blendalias1179 */
static inline int ac4_metal_blendalias1179_known(int v){ return v==0||v==1; }
/* needalias1180 */
static inline int ac4_metal_needalias1180_known(int v){ return v==0||v==1; }
/* pipetexalias1181 */
static inline int ac4_metal_pipetexalias1181_known(int v){ return v==0||v==1; }
/* census2p14split1182 */
static inline int ac4_metal_census2p14split1182_known(int v){ return v==0||v==1; }
/* pipedtscalias1183 */
static inline int ac4_metal_pipedtscalias1183_known(int v){ return v==0||v==1; }
/* pipefmtalias1184 */
static inline int ac4_metal_pipefmtalias1184_known(int v){ return v==0||v==1; }
/* pipedfmtalias1185 */
static inline int ac4_metal_pipedfmtalias1185_known(int v){ return v==0||v==1; }
/* pipestalias1186 */
static inline int ac4_metal_pipestalias1186_known(int v){ return v==0||v==1; }
/* pipeslotalias1187 */
static inline int ac4_metal_pipeslotalias1187_known(int v){ return v==0||v==1; }
/* pipecolortexalias1188 */
static inline int ac4_metal_pipecolortexalias1188_known(int v){ return v==0||v==1; }
/* pipedepthtexalias1189 */
static inline int ac4_metal_pipedepthtexalias1189_known(int v){ return v==0||v==1; }
/* logalias1190 */
static inline int ac4_metal_logalias1190_known(int v){ return v==0||v==1; }
/* idx482alias1191 */
static inline int ac4_metal_idx482alias1191_known(int v){ return v==0||v==1; }
/* passwhalias1192 */
static inline int ac4_metal_passwhalias1192_known(int v){ return v==0||v==1; }
/* scissoralias1193 */
static inline int ac4_metal_scissoralias1193_known(int v){ return v==0||v==1; }
/* sceneidxalias1194 */
static inline int ac4_metal_sceneidxalias1194_known(int v){ return v==0||v==1; }
/* dtscalias1098 */
/* outsalias1195 */
static inline int ac4_metal_outsalias1195_known(int v){ return v==0||v==1; }
/* dtscalias1098 */
/* pfnvalias1196 */
static inline int ac4_metal_pfnvalias1196_known(int v){ return v==0||v==1; }
/* dtscalias1098 */
/* pixalias1197 */
static inline int ac4_metal_pixalias1197_known(int v){ return v==0||v==1; }
/* dendwralias1198 */
static inline int ac4_metal_dendwralias1198_known(int v){ return v==0||v==1; }
/* qtalias1199 */
static inline int ac4_metal_qtalias1199_known(int v){ return v==0||v==1; }
/* cap385alias1200 */
static inline int ac4_metal_cap385alias1200_known(int v){ return v==0||v==1; }
/* sc385alias1201 */
static inline int ac4_metal_sc385alias1201_known(int v){ return v==0||v==1; }
/* census2p16split1206 */
static inline int ac4_metal_census2p16split1206_known(int v){ return v==0||v==1; }
/* pre1207: preceding-frame class, logging only */
static inline int ac4_metal_pre1207_class(int nw,uint64_t prev_passes,uint64_t prev_clears){ if(!nw) return 0; if(!prev_passes) return 1; return prev_clears?2:3; }
/* epi1208: taint-episode class, logging only */
static inline int ac4_metal_epi1208_class(int cap,uint64_t age){ if(!cap) return 0; return age<=2?1:2; }
/* seq1209: outcome-sequence class, logging only */
static inline int ac4_metal_seq1209_class(int nw,int prev_nw){ if(!nw) return 0; return prev_nw?1:2; }
/* fmtmissframe1246_class: Fmtmismatch-frame composition diagnostic logging class, logging only */
static inline int ac4_metal_fmtmissframe1246_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* tornframe1247_class: Tornskip-frame composition diagnostic logging class, logging only */
static inline int ac4_metal_tornframe1247_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nwholdframe1248_class: Nowritehold-frame composition diagnostic logging class, logging only */
static inline int ac4_metal_nwholdframe1248_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p26split1249 */
static inline int ac4_metal_census2p26split1249_known(int v){ return v==0||v==1; }
/* noencframe1250_class: Noenc-frame composition diagnostic logging class, logging only */
static inline int ac4_metal_noencframe1250_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* blitload1251_class: Blit-load composition diagnostic logging class, logging only */
static inline int ac4_metal_blitload1251_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* faultholdload1252_class: Faulthold-load composition diagnostic logging class, logging only */
static inline int ac4_metal_faultholdload1252_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* tornload1253_class: Tornskip-load composition diagnostic logging class, logging only */
static inline int ac4_metal_tornload1253_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nwholdload1255: Nowritehold-load composition diagnostic logging class, logging only */
static inline int ac4_metal_nwholdload1255_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* noencload1256: Noenc-load composition diagnostic logging class, logging only */
static inline int ac4_metal_noencload1256_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* retryload1257: Retry-load composition diagnostic logging class, logging only */
static inline int ac4_metal_retryload1257_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p28split1258 */
static inline int ac4_metal_census2p28split1258_known(int v){ return v==0||v==1; }
/* nodrawload1259: Nodrawable-load composition diagnostic logging class, logging only */
static inline int ac4_metal_nodrawload1259_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* fmtload1260: Fmtmismatch-load composition diagnostic logging class, logging only */
static inline int ac4_metal_fmtload1260_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* notexload1261: Notex-load composition diagnostic logging class, logging only */
static inline int ac4_metal_notexload1261_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* blitpass1263: Blit-passbucket composition diagnostic logging class, logging only */
static inline int ac4_metal_blitpass1263_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* faultholdpass1264: Faulthold-passbucket composition diagnostic logging class, logging only */
static inline int ac4_metal_faultholdpass1264_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* tornpass1265: Tornskip-passbucket composition diagnostic logging class, logging only */
static inline int ac4_metal_tornpass1265_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p30split1266 */
static inline int ac4_metal_census2p30split1266_known(int v){ return v==0||v==1; }
/* nwholdpass1267: Nowritehold-passbucket composition diagnostic logging class, logging only */
static inline int ac4_metal_nwholdpass1267_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* noencpass1268: Noenc-passbucket composition diagnostic logging class, logging only */
static inline int ac4_metal_noencpass1268_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* retrypass1269: Retry-passbucket composition diagnostic logging class, logging only */
static inline int ac4_metal_retrypass1269_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nodrawpass1270: Nodrawable-passbucket composition diagnostic logging class, logging only */
static inline int ac4_metal_nodrawpass1270_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nonblitpass1274: Nonblit-passbucket composition diagnostic logging class, logging only */
static inline int ac4_metal_nonblitpass1274_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p32split1275 */
static inline int ac4_metal_census2p32split1275_known(int v){ return v==0||v==1; }
/* blitprev1276: Blit-prevoutcome composition diagnostic logging class, logging only */
static inline int ac4_metal_blitprev1276_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* fholdprev1277: Faulthold-prevoutcome composition diagnostic logging class, logging only */
static inline int ac4_metal_fholdprev1277_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* tornprev1278: Tornskip-prevoutcome composition diagnostic logging class, logging only */
static inline int ac4_metal_tornprev1278_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nwholdprev1279: Nowritehold-prevoutcome composition diagnostic logging class, logging only */
static inline int ac4_metal_nwholdprev1279_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p33split1280 */
static inline int ac4_metal_census2p33split1280_known(int v){ return v==0||v==1; }
/* noencprev1281: Noenc-prevoutcome composition diagnostic logging class, logging only */
static inline int ac4_metal_noencprev1281_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* retryprev1282: Retry-prevoutcome composition diagnostic logging class, logging only */
static inline int ac4_metal_retryprev1282_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nodrawprev1283: Nodrawable-prevoutcome composition diagnostic logging class, logging only */
static inline int ac4_metal_nodrawprev1283_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p34split1284 */
static inline int ac4_metal_census2p34split1284_known(int v){ return v==0||v==1; }
/* fmtprev1285: Fmtmismatch-prevoutcome composition diagnostic logging class, logging only */
static inline int ac4_metal_fmtprev1285_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* notexprev1286: Notex-prevoutcome composition diagnostic logging class, logging only */
static inline int ac4_metal_notexprev1286_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nonblitprev1287: Nonblit-prevoutcome composition diagnostic logging class, logging only */
static inline int ac4_metal_nonblitprev1287_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p35split1288 */
static inline int ac4_metal_census2p35split1288_known(int v){ return v==0||v==1; }
/* blitfault1289: Blit-faultage composition diagnostic logging class, logging only */
static inline int ac4_metal_blitfault1289_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* fholdfault1290: Faulthold-faultage composition diagnostic logging class, logging only */
static inline int ac4_metal_fholdfault1290_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* tornfault1291: Tornskip-faultage composition diagnostic logging class, logging only */
static inline int ac4_metal_tornfault1291_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nwholdfault1292: Nowritehold-faultage composition diagnostic logging class, logging only */
static inline int ac4_metal_nwholdfault1292_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p36split1293: census split known, logging only */
static inline int ac4_metal_census2p36split1293_known(int v){ return v==0||v==1; }
/* noencfault1294: Noenc-faultage composition diagnostic logging class, logging only */
static inline int ac4_metal_noencfault1294_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* retryfault1295: Retry-faultage composition diagnostic logging class, logging only */
static inline int ac4_metal_retryfault1295_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nodrawfault1296: Nodrawable-faultage composition diagnostic logging class, logging only */
static inline int ac4_metal_nodrawfault1296_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p37split1297: census split known, logging only */
static inline int ac4_metal_census2p37split1297_known(int v){ return v==0||v==1; }
/* fmtfault1298: Fmtmismatch-faultage composition diagnostic logging class, logging only */
static inline int ac4_metal_fmtfault1298_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* notexfault1299: Notex-faultage composition diagnostic logging class, logging only */
static inline int ac4_metal_notexfault1299_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nonblitfault1300: Nonblit-faultage composition diagnostic logging class, logging only */
static inline int ac4_metal_nonblitfault1300_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p38split1301: census split known, logging only */
static inline int ac4_metal_census2p38split1301_known(int v){ return v==0||v==1; }
/* blitholds1302: Blit-holdsbucket composition diagnostic logging class, logging only */
static inline int ac4_metal_blitholds1302_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* fholdholds1303: Faulthold-holdsbucket composition diagnostic logging class, logging only */
static inline int ac4_metal_fholdholds1303_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* tornholds1304: Tornskip-holdsbucket composition diagnostic logging class, logging only */
static inline int ac4_metal_tornholds1304_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nwholdholds1305: Nowritehold-holdsbucket composition diagnostic logging class, logging only */
static inline int ac4_metal_nwholdholds1305_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p39split1306 */
static inline int ac4_metal_census2p39split1306_known(int v){ return v==0||v==1; }
/* noenholds1307: Noenc-holdsbucket composition diagnostic logging class, logging only */
static inline int ac4_metal_noenholds1307_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* retryholds1308: Retry-holdsbucket composition diagnostic logging class, logging only */
static inline int ac4_metal_retryholds1308_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nodrawholds1309: Nodrawable-holdsbucket composition diagnostic logging class, logging only */
static inline int ac4_metal_nodrawholds1309_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p40split1310 */
static inline int ac4_metal_census2p40split1310_known(int v){ return v==0||v==1; }
/* fmtholds1311: Fmtmismatch-holdsbucket composition diagnostic logging class, logging only */
static inline int ac4_metal_fmtholds1311_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* notexholds1312: Notex-holdsbucket composition diagnostic logging class, logging only */
static inline int ac4_metal_notexholds1312_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nonblitholds1313: Nonblit-holdsbucket composition diagnostic logging class, logging only */
static inline int ac4_metal_nonblitholds1313_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p41split1314 */
static inline int ac4_metal_census2p41split1314_known(int v){ return v==0||v==1; }
/* blitstate1315: Blit-commitstate composition diagnostic logging class, logging only */
static inline int ac4_metal_blitstate1315_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* fholdstate1316: Faulthold-commitstate composition diagnostic logging class, logging only */
static inline int ac4_metal_fholdstate1316_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* tornstate1317: Tornskip-commitstate composition diagnostic logging class, logging only */
static inline int ac4_metal_tornstate1317_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nwholdstate1318: Nowritehold-commitstate composition diagnostic logging class, logging only */
static inline int ac4_metal_nwholdstate1318_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p42split1319 */
static inline int ac4_metal_census2p42split1319_known(int v){ return v==0||v==1; }
/* noencstate1320: Noenc-commitstate composition diagnostic logging class, logging only */
static inline int ac4_metal_noencstate1320_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* retrystate1321: Retry-commitstate composition diagnostic logging class, logging only */
static inline int ac4_metal_retrystate1321_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nodrawstate1322: Nodrawable-commitstate composition diagnostic logging class, logging only */
static inline int ac4_metal_nodrawstate1322_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p43split1323 */
static inline int ac4_metal_census2p43split1323_known(int v){ return v==0||v==1; }
/* fmtstate1324: Fmtmismatch-commitstate composition diagnostic logging class, logging only */
static inline int ac4_metal_fmtstate1324_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* notexstate1325: Notex-commitstate composition diagnostic logging class, logging only */
static inline int ac4_metal_notexstate1325_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nonblitstate1326: Nonblit-commitstate composition diagnostic logging class, logging only */
static inline int ac4_metal_nonblitstate1326_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p44split1327 */
static inline int ac4_metal_census2p44split1327_known(int v){ return v==0||v==1; }
/* blitpd1328: Blit-pdclear composition diagnostic logging class, logging only */
static inline int ac4_metal_blitpd1328_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* fholdpd1329: Faulthold-pdclear composition diagnostic logging class, logging only */
static inline int ac4_metal_fholdpd1329_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* tornpd1330: Tornskip-pdclear composition diagnostic logging class, logging only */
static inline int ac4_metal_tornpd1330_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nwholdpd1331: Nowritehold-pdclear composition diagnostic logging class, logging only */
static inline int ac4_metal_nwholdpd1331_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p45split1332 */
static inline int ac4_metal_census2p45split1332_known(int v){ return v==0||v==1; }
/* noencpd1333: Noenc-pdclear composition diagnostic logging class, logging only */
static inline int ac4_metal_noencpd1333_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* retrypd1334: Retry-pdclear composition diagnostic logging class, logging only */
static inline int ac4_metal_retrypd1334_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nodrawpd1335: Nodrawable-pdclear composition diagnostic logging class, logging only */
static inline int ac4_metal_nodrawpd1335_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p46split1336 */
static inline int ac4_metal_census2p46split1336_known(int v){ return v==0||v==1; }
/* fmtpd1337: Fmtmismatch-pdclear composition diagnostic logging class, logging only */
static inline int ac4_metal_fmtpd1337_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* notexpd1338: Notex-pdclear composition diagnostic logging class, logging only */
static inline int ac4_metal_notexpd1338_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nonblitpd1339: Nonblit-pdclear composition diagnostic logging class, logging only */
static inline int ac4_metal_nonblitpd1339_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p47split1340 */
static inline int ac4_metal_census2p47split1340_known(int v){ return v==0||v==1; }
/* bliterr1341: Blit-errstate composition diagnostic logging class, logging only */
static inline int ac4_metal_bliterr1341_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* fholderr1342: Faulthold-errstate composition diagnostic logging class, logging only */
static inline int ac4_metal_fholderr1342_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* tornerr1343: Tornskip-errstate composition diagnostic logging class, logging only */
static inline int ac4_metal_tornerr1343_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nwholderr1344: Nowritehold-errstate composition diagnostic logging class, logging only */
static inline int ac4_metal_nwholderr1344_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p65split1418: census split known, logging only */
static inline int ac4_metal_census2p65split1418_known(int v){ return v==0||v==1; }
/* blitgap1419: Blit-gapstate composition diagnostic logging class, logging only */
static inline int ac4_metal_blitgap1419_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* fholdgap1420: Faulthold-gapstate composition diagnostic logging class, logging only */
static inline int ac4_metal_fholdgap1420_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* torngap1421: Tornskip-gapstate composition diagnostic logging class, logging only */
static inline int ac4_metal_torngap1421_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nwholdgap1422: Nowritehold-gapstate composition diagnostic logging class, logging only */
static inline int ac4_metal_nwholdgap1422_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* fholdgapage1433: Faulthold-gapage composition diagnostic logging class, logging only */
static inline int ac4_metal_fholdgapage1433_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* torngapage1434: Tornskip-gapage composition diagnostic logging class, logging only */
static inline int ac4_metal_torngapage1434_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nwholdgapage1435: Nowritehold-gapage composition diagnostic logging class, logging only */
static inline int ac4_metal_nwholdgapage1435_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p69split1436: census split known, logging only */
static inline int ac4_metal_census2p69split1436_known(int v){ return v==0||v==1; }
/* noencgapage1437: Noenc-gapage composition diagnostic logging class, logging only */
static inline int ac4_metal_noencgapage1437_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* retrygapage1438: Retry-gapage composition diagnostic logging class, logging only */
static inline int ac4_metal_retrygapage1438_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nodrawgapage1439: Nodrawable-gapage composition diagnostic logging class, logging only */
static inline int ac4_metal_nodrawgapage1439_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p70split1440: census split known, logging only */
static inline int ac4_metal_census2p70split1440_known(int v){ return v==0||v==1; }
/* fmtgapage1441: Fmtmismatch-gapage composition diagnostic logging class, logging only */
static inline int ac4_metal_fmtgapage1441_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* notexgapage1442: Notex-gapage composition diagnostic logging class, logging only */
static inline int ac4_metal_notexgapage1442_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* notexpass1273: Notex-passbucket composition diagnostic logging class, logging only */
static inline int ac4_metal_notexpass1273_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* fmtmisspass1272: Fmtmismatch-passbucket composition diagnostic logging class, logging only */
static inline int ac4_metal_fmtmisspass1272_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p31split1271 */
static inline int ac4_metal_census2p31split1271_known(int v){ return v==0||v==1; }
/* census2p29split1262 */
static inline int ac4_metal_census2p29split1262_known(int v){ return v==0||v==1; }
/* census2p27split1254 */
static inline int ac4_metal_census2p27split1254_known(int v){ return v==0||v==1; }
/* census2p25split1245 */
static inline int ac4_metal_census2p25split1245_known(int v){ return v==0||v==1; }
/* faultholdframe1244_class: Faulthold-frame composition diagnostic logging class, logging only */
static inline int ac4_metal_faultholdframe1244_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* blitframe1243_class: Blit-frame composition diagnostic logging class, logging only */
static inline int ac4_metal_blitframe1243_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* noencskip1234: Noenc-skip composition class, logging only */
static inline int ac4_metal_noencskip1234_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* notexskip1235: Notex-skip composition diagnostic logging class, logging only */
static inline int ac4_metal_notexskip1235_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p23split1236 */
static inline int ac4_metal_census2p23split1236_known(int v){ return v==0||v==1; }
/* fmtmissskip1237: Fmtmismatch-skip composition diagnostic logging class, logging only */
static inline int ac4_metal_fmtmissskip1237_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nonblitskip1238: Nonblit-skip composition diagnostic logging class, logging only */
static inline int ac4_metal_nonblitskip1238_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nodrawskip1233: Nodrawable-skip composition class, logging only */
static inline int ac4_metal_nodrawskip1233_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p22split1232 */
static inline int ac4_metal_census2p22split1232_known(int v){ return v==0||v==1; }
/* retryskip1231: Retry-skip composition class, logging only */
static inline int ac4_metal_retryskip1231_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* blitskip1230: Blit-skip composition class, logging only */
static inline int ac4_metal_blitskip1230_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* tornskip1226: Torn-skip composition class, logging only */
static inline int ac4_metal_tornskip1226_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* faultholdskip1227: Fault-hold-skip composition class, logging only */
static inline int ac4_metal_faultholdskip1227_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p21split1228 */
static inline int ac4_metal_census2p21split1228_known(int v){ return v==0||v==1; }
/* nwholdskip1229: Nowrite-hold-skip composition class, logging only */
static inline int ac4_metal_nwholdskip1229_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* taintskip1225: Taint-skip composition class, logging only */
static inline int ac4_metal_taintskip1225_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* capskip1224: Cap-skip composition class, logging only */
static inline int ac4_metal_capskip1224_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p20split1223 */
static inline int ac4_metal_census2p20split1223_known(int v){ return v==0||v==1; }
/* nwskip1222: Nowrite-skip composition class, logging only */
static inline int ac4_metal_nwskip1222_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p48split1345: Census part2p48 split before 91 diagnostic logging class, logging only */
static inline int ac4_metal_census2p48split1345_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* noencerr1346: Noenc-errstate composition diagnostic logging class, logging only */
static inline int ac4_metal_noencerr1346_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* retryerr1347: Retry-errstate composition diagnostic logging class, logging only */
static inline int ac4_metal_retryerr1347_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nodrawerr1348: Nodrawable-errstate composition diagnostic logging class, logging only */
static inline int ac4_metal_nodrawerr1348_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p49split1349: Census part2p49 split before 91 diagnostic logging class, logging only */
static inline int ac4_metal_census2p49split1349_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* fmterr1350: Fmtmismatch-errstate composition diagnostic logging class, logging only */
static inline int ac4_metal_fmterr1350_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* notexerr1351: Notex-errstate composition diagnostic logging class, logging only */
static inline int ac4_metal_notexerr1351_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nonbliterr1352: Nonblit-errstate composition diagnostic logging class, logging only */
static inline int ac4_metal_nonbliterr1352_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p50split1353: Census part2p50 split before 91 diagnostic logging class, logging only */
static inline int ac4_metal_census2p50split1353_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* blitq1354: Blit-qstate composition diagnostic logging class, logging only */
static inline int ac4_metal_blitq1354_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* fholdq1355: Faulthold-qstate composition diagnostic logging class, logging only */
static inline int ac4_metal_fholdq1355_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* tornq1356: Tornskip-qstate composition diagnostic logging class, logging only */
static inline int ac4_metal_tornq1356_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nwholdq1357: Nowritehold-qstate composition diagnostic logging class, logging only */
static inline int ac4_metal_nwholdq1357_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p51split1358: Census part2p51 split before 91 diagnostic logging class, logging only */
static inline int ac4_metal_census2p51split1358_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* noencq1359: Noenc-qstate composition diagnostic logging class, logging only */
static inline int ac4_metal_noencq1359_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* retryq1360: Retry-qstate composition diagnostic logging class, logging only */
static inline int ac4_metal_retryq1360_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nodrawq1361: Nodrawable-qstate composition diagnostic logging class, logging only */
static inline int ac4_metal_nodrawq1361_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p52split1362: Census part2p52 split before 91 diagnostic logging class, logging only */
static inline int ac4_metal_census2p52split1362_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* fmtq1363: Fmtmismatch-qstate composition diagnostic logging class, logging only */
static inline int ac4_metal_fmtq1363_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* notexq1364: Notex-qstate composition diagnostic logging class, logging only */
static inline int ac4_metal_notexq1364_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nonblitq1365: Nonblit-qstate composition diagnostic logging class, logging only */
static inline int ac4_metal_nonblitq1365_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p53split1366: Census part2p53 split before 91 diagnostic logging class, logging only */
static inline int ac4_metal_census2p53split1366_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* blitmix1367: Blit-mixstate composition diagnostic logging class, logging only */
static inline int ac4_metal_blitmix1367_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* fholdmix1368: Faulthold-mixstate composition diagnostic logging class, logging only */
static inline int ac4_metal_fholdmix1368_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* tornmix1369: Tornskip-mixstate composition diagnostic logging class, logging only */
static inline int ac4_metal_tornmix1369_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nwholdmix1370: Nowritehold-mixstate composition diagnostic logging class, logging only */
static inline int ac4_metal_nwholdmix1370_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p54split1371: Census 2p54 split before 91 diagnostic logging class, logging only */
static inline int ac4_metal_census2p54split1371_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* noencmix1372: Noenc-mixstate composition diagnostic logging class, logging only */
static inline int ac4_metal_noencmix1372_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* retrymix1373: Retry-mixstate diagnostic logging class, logging only */
static inline int ac4_metal_retrymix1373_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nodrawmix1374: Nodrawable-mixstate diagnostic logging class, logging only */
static inline int ac4_metal_nodrawmix1374_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p55split1375: Census 2p55 split before 91 diagnostic logging class, logging only */
static inline int ac4_metal_census2p55split1375_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* fmtmix1376: Fmtmismatch-mixstate diagnostic logging class, logging only */
static inline int ac4_metal_fmtmix1376_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* notexmix1377: Notex-mixstate diagnostic logging class, logging only */
static inline int ac4_metal_notexmix1377_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nonblitmix1378: Nonblit-mixstate diagnostic logging class, logging only */
static inline int ac4_metal_nonblitmix1378_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p56split1379: Census 2p56 split before 91 diagnostic logging class, logging only */
static inline int ac4_metal_census2p56split1379_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* blitprevf1380: Blit-prevframe diagnostic logging class, logging only */
static inline int ac4_metal_blitprevf1380_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* fholdprevf1381: Faulthold-prevframe diagnostic logging class, logging only */
static inline int ac4_metal_fholdprevf1381_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* tornprevf1382: Tornskip-prevframe diagnostic logging class, logging only */
static inline int ac4_metal_tornprevf1382_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nwholdprevf1383: Nowritehold-prevframe diagnostic logging class, logging only */
static inline int ac4_metal_nwholdprevf1383_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* noencprevf1385: Noenc-prevframe diagnostic logging class, logging only */
static inline int ac4_metal_noencprevf1385_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* retryprevf1386: Retry-prevframe diagnostic logging class, logging only */
static inline int ac4_metal_retryprevf1386_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nodrawprevf1387: Nodrawable-prevframe diagnostic logging class, logging only */
static inline int ac4_metal_nodrawprevf1387_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p58split1388: Census 2p58 split before 91 diagnostic logging class, logging only */
static inline int ac4_metal_census2p58split1388_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* fmtprevf1389: Fmtmismatch-prevframe diagnostic logging class, logging only */
static inline int ac4_metal_fmtprevf1389_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* notexprevf1390: Notex-prevframe diagnostic logging class, logging only */
static inline int ac4_metal_notexprevf1390_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nonblitprevf1391: Nonblit-prevframe diagnostic logging class, logging only */
static inline int ac4_metal_nonblitprevf1391_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p59split1392: Census 2p59 split before 91 diagnostic logging class, logging only */
static inline int ac4_metal_census2p59split1392_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* blitseq1393: Blit-seqstate diagnostic logging class, logging only */
static inline int ac4_metal_blitseq1393_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* fholdseq1394: Faulthold-seqstate diagnostic logging class, logging only */
static inline int ac4_metal_fholdseq1394_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* tornseq1395: Tornskip-seqstate diagnostic logging class, logging only */
static inline int ac4_metal_tornseq1395_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nwholdseq1396: Nowritehold-seqstate diagnostic logging class, logging only */
static inline int ac4_metal_nwholdseq1396_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p60split1397: Census 2p60 split before 91 diagnostic logging class, logging only */
static inline int ac4_metal_census2p60split1397_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* noencseq1398: Noenc-seqstate diagnostic logging class, logging only */
static inline int ac4_metal_noencseq1398_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* retryseq1399: Retry-seqstate diagnostic logging class, logging only */
static inline int ac4_metal_retryseq1399_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nodrawseq1400: Nodrawable-seqstate diagnostic logging class, logging only */
static inline int ac4_metal_nodrawseq1400_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p61split1401: Census 2p61 split before 91 diagnostic logging class, logging only */
static inline int ac4_metal_census2p61split1401_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* fmtseq1402: Fmtmismatch-seqstate diagnostic logging class, logging only */
static inline int ac4_metal_fmtseq1402_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* notexseq1403: Notex-seqstate diagnostic logging class, logging only */
static inline int ac4_metal_notexseq1403_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nonblitseq1404: Nonblit-seqstate diagnostic logging class, logging only */
static inline int ac4_metal_nonblitseq1404_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p62split1405: Census 2p62 split before 91 diagnostic logging class, logging only */
static inline int ac4_metal_census2p62split1405_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* blitage1406: Blit-agestate diagnostic logging class, logging only */
static inline int ac4_metal_blitage1406_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* fholdage1407: Faulthold-agestate diagnostic logging class, logging only */
static inline int ac4_metal_fholdage1407_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* tornage1408: Tornskip-agestate diagnostic logging class, logging only */
static inline int ac4_metal_tornage1408_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nwholdage1409: Nowritehold-agestate diagnostic logging class, logging only */
static inline int ac4_metal_nwholdage1409_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p63split1410: Census 2p63 split before 91 diagnostic logging class, logging only */
static inline int ac4_metal_census2p63split1410_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* noencage1411: Noenc-agestate diagnostic logging class, logging only */
static inline int ac4_metal_noencage1411_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* retryage1412: Retry-agestate diagnostic logging class, logging only */
static inline int ac4_metal_retryage1412_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nodrawage1413: Nodrawable-agestate diagnostic logging class, logging only */
static inline int ac4_metal_nodrawage1413_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p64split1414: Census 2p64 split before 91 diagnostic logging class, logging only */
static inline int ac4_metal_census2p64split1414_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* fmtage1415: Fmtmismatch-agestate diagnostic logging class, logging only */
static inline int ac4_metal_fmtage1415_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* notexage1416: Notex-agestate diagnostic logging class, logging only */
static inline int ac4_metal_notexage1416_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nonblitage1417: Nonblit-agestate diagnostic logging class, logging only */
static inline int ac4_metal_nonblitage1417_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p57split1384: Census 2p57 split before 91 diagnostic logging class, logging only */
static inline int ac4_metal_census2p57split1384_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p66split1423: Census part2p66 split before 91 diagnostic logging class, logging only */
static inline int ac4_metal_census2p66split1423_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* noencgap1424: Noenc-gapstate diagnostic logging class, logging only */
static inline int ac4_metal_noencgap1424_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* retrygap1425: Retry-gapstate diagnostic logging class, logging only */
static inline int ac4_metal_retrygap1425_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nodrawgap1426: Nodrawable-gapstate diagnostic logging class, logging only */
static inline int ac4_metal_nodrawgap1426_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p67split1427: Census part2p67 split before 91 diagnostic logging class, logging only */
static inline int ac4_metal_census2p67split1427_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* fmtgap1428: Fmtmismatch-gapstate diagnostic logging class, logging only */
static inline int ac4_metal_fmtgap1428_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* notexgap1429: Notex-gapstate diagnostic logging class, logging only */
static inline int ac4_metal_notexgap1429_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* nonblitgap1430: Nonblit-gapstate diagnostic logging class, logging only */
static inline int ac4_metal_nonblitgap1430_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* census2p68split1431: Census part2p68 split before 91 diagnostic logging class, logging only */
static inline int ac4_metal_census2p68split1431_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* blitgapage1432: Blit-gapage diagnostic logging class, logging only */
static inline int ac4_metal_blitgapage1432_class(int ev,int skip,int hold){ if(!ev) return 0; if(skip) return 1; return hold?2:3; }
/* blit1213: blit-composition class, logging only */
static inline int ac4_metal_blit1213_class(int blit,uint64_t passes,uint64_t clears){ if(!blit) return 0; if(!passes) return 1; return clears?2:3; }
/* pdf1217: present-dirty retry class, logging only */
static inline int ac4_metal_pdf1217_class(int pd,int taint,int fcs){ if(!pd) return 0; if(fcs==2) return 1; return taint?2:3; }
/* rec1216: recover-miss class, logging only */
static inline int ac4_metal_rec1216_class(int taint,uint64_t clears,int fcs){ if(!taint) return 0; if(clears&&fcs==1) return 1; return clears?2:3; }
/* capload1218: Cap-load composition class, logging only */
static inline int ac4_metal_capload1218_class(int cap,uint64_t loads,uint64_t passes){ if(!cap) return 0; if(loads&&loads==passes) return 1; return loads?2:3; }
/* census2p19split1219 */
static inline int ac4_metal_census2p19split1219_known(int v){ return v==0||v==1; }
/* nwload1220: Nowrite-load composition class, logging only */
static inline int ac4_metal_nwload1220_class(int nw,int prev_fcs,uint64_t prev_loads){ if(!nw) return 0; if(prev_fcs==1) return 1; return prev_loads?2:3; }
/* recframe1221: Recover-frame composition class, logging only */
static inline int ac4_metal_recframe1221_class(int taint,uint64_t clears,uint64_t loads){ if(!taint) return 0; if(clears) return 1; return loads?2:3; }
/* census2p18split1215 */
static inline int ac4_metal_census2p18split1215_known(int v){ return v==0||v==1; }
/* nonblit1214: non-blit outcome class, logging only */
static inline int ac4_metal_nonblit1214_class(int blit,int fcs,uint64_t passes){ if(blit) return 0; if(fcs==2) return 1; return passes?2:3; }
/* hold1212: hold-outcome class, logging only */
static inline int ac4_metal_hold1212_class(int outcome){ return outcome=='f'?1:outcome=='n'?2:outcome=='t'?3:0; }
/* gap1211: event-gap class, logging only */
static inline int ac4_metal_gap1211_class(int ev,uint64_t gap){ if(!ev) return 0; return gap<=2?1:2; }
/* census2p17split1210 */
static inline int ac4_metal_census2p17split1210_known(int v){ return v==0||v==1; }
/* fol1205: following-frame class, logging only */
static inline int ac4_metal_fol1205_class(int after,uint64_t passes,uint64_t clears){ if(after<=0) return 0; if(!passes) return 1; return clears?2:3; }
/* cap1204: tainted-present class, logging only */
static inline int ac4_metal_cap1204_class(int tainted,int fcs,uint64_t clears){ if(!tainted) return 0; if(fcs==1&&clears) return 1; if(fcs==1) return 2; return 3; }
/* nw1203: nowrite blit class by commit_state, logging only */
static inline int ac4_metal_nw1203_class(int fcs,uint64_t passes,int blit){ if(!blit||passes) return 0; return fcs==0?1:fcs==1?2:fcs==2?3:4; }
/* census2p15split1202 */
static inline int ac4_metal_census2p15split1202_known(int v){ return v==0||v==1; }
/* dtscalias1098 */
static inline int ac4_metal_dtscalias1098_known(int v){ return v==0||v==1; }
/* dtwthalias1097 */
static inline int ac4_metal_dtwthalias1097_known(int v){ return v==0||v==1; }
/* census2p10split1096 */
static inline int ac4_metal_census2p10split1096_known(int v){ return v==0||v==1; }
/* phase1014 HARDER absalias1014 */
static inline int ac4_metal_absalias1014_known(int v){ return v==0||v==1; }
/* phase1013 HARDER dclralias1013 */
static inline int ac4_metal_dclralias1013_known(int v){ return v==0||v==1; }
/* phase1012 HARDER cflagsalias1012 */
static inline int ac4_metal_cflagsalias1012_known(int v){ return v==0||v==1; }
/* phase1011 HARDER census2p6split1011 */
static inline int ac4_metal_census2p6split1011_known(int v){ return v==0||v==1; }
/* phase975 HARDER passany975 */
static inline int ac4_metal_passany975_known(int v){ return v==0||v==1; }
/* phase974 HARDER dcgen974 */
static inline int ac4_metal_dcgen974_known(int v){ return v==0||v==1; }
/* phase973 HARDER psslot973 */
static inline int ac4_metal_psslot973_known(int v){ return v==0||v==1; }
/* phase972 HARDER efftex972 */
static inline int ac4_metal_efftex972_known(int v){ return v==0||v==1; }
/* phase944 HARDER passwh944 */
static inline int ac4_metal_passwh944_known(int v){ return v==0||v==1; }
/* phase943 HARDER hasds943 */
static inline int ac4_metal_hasds943_known(int v){ return v==0||v==1; }
/* phase942 HARDER dstex942 */
static inline int ac4_metal_dstex942_known(int v){ return v==0||v==1; }
/* phase932 HARDER singlesample932 */
static inline int ac4_metal_singlesample932_known(int v){ return v==0||v==1; }
/* phase931 HARDER clrflags931 */
static inline int ac4_metal_clrflags931_known(int v){ return v==0||v==1; }
/* phase930 HARDER loadla930 */
static inline int ac4_metal_loadla930_known(int v){ return v==0||v==1; }
/* phase929 HARDER swap929 */
static inline int ac4_metal_swap929_known(int v){ return v==0||v==1; }
/* phase927 HARDER stencilfmt927 */
static inline int ac4_metal_stencilfmt927_known(int v){ return v==0||v==1; }
/* phase926 HARDER dattachmsaa926 */
static inline uint64_t ac4_metal_dattachmsaa926_bytes(uint64_t db,uint64_t sc){ return db*sc; }
/* phase925 HARDER attachmsaa925 */
static inline uint64_t ac4_metal_attachmsaa925_bytes(uint64_t ab,uint64_t sc){ return ab*sc; }
/* phase923 HARDER swapla923: swap415 census read
 * attached_la 4x per swap pass; once exact. */
static inline int ac4_metal_swapla923_known(int is_load){ return is_load==0||is_load==1; }
/* phase922 HARDER depthla922: depth store-dc read
 * da456.loadAction ObjC property; branch-known exact. */
static inline int ac4_metal_depthla922_known(int is_load){ return is_load==0||is_load==1; }
/* phase921 HARDER storela921: store-dc read att.loadAction
 * ObjC property per attachment/pass; attached_la known exact. */
static inline int ac4_metal_storela921_known(int is_load){ return is_load==0||is_load==1; }
/* phase726 HARDER dcclearhot: identical verdicts/order. */
static inline int ac4_metal_dcclearhot_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_dcclearhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase727 HARDER pressfnclearhot: identical verdicts/order. */
static inline int ac4_metal_pressfnclearhot_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_pressfnclearhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase710 HARDER listfindhot: identical verdicts/order. */
static inline int ac4_metal_list_find_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_listfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase701 HARDER fnfindhot: identical verdicts/order. */
static inline int ac4_metal_fn_find_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_fnfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase700 HARDER clrfindhot: identical verdicts/order. */
static inline int ac4_metal_clear_find_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_clrfindhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase699 HARDER dcerasehot: identical verdicts/order. */
static inline int ac4_metal_dc_erase_maybe(int set_empty){
    return set_empty == 0; }
static inline int ac4_metal_dcerasehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase620 HARDER wgfilehot: identical verdicts/bytes/order. */
static inline int ac4_metal_wgfilehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase621 HARDER progreadhot: identical verdicts/bytes/order. */
static inline int ac4_metal_progreadhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase622 HARDER identfnvhot: identical verdicts/bytes/order. */
static inline int ac4_metal_identfnvhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase623 HARDER wgstatehot: identical verdicts/bytes/order. */
static inline int ac4_metal_wgstatehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase624 HARDER uavstagehot: identical verdicts/bytes/order. */
static inline int ac4_metal_uavstagehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase619 HARDER buildsuffixhot: identical verdicts/bytes/order. */
static inline int ac4_metal_buildsuffixhot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase618: dcl_thread_group parse with sscanf
 * ("dcl_thread_group %u, %u, %u") verdicts: literal head,
 * format-space skips any whitespace incl none, %u skips
 * whitespace, optional sign, digits required, value wraps
 * modulo 2^32, commas exact. Returns conversions 0..3. */
static inline int ac4_metal_parse_thread_group(
        const char *p, uint32_t *x, uint32_t *y, uint32_t *z){
    static const char head[]="dcl_thread_group";
    uint32_t *outs[3]={x,y,z};
    if(!p) return 0;
    for(int i=0;head[i];i++) if(p[i]!=head[i]) return 0;
    p+=sizeof(head)-1;
    for(int k=0;k<3;k++){
        if(k){ if(*p!=',') return k; p++; } /*618 comma exact, no ws skip before it as sscanf*/
        while(*p==' '||*p=='\t'||*p=='\n'||*p=='\r'||
              *p=='\v'||*p=='\f') p++;
        int neg=0;
        if(*p=='+'||*p=='-'){ neg=(*p=='-'); p++; }
        if(*p<'0'||*p>'9') return k;
        uint32_t v=0;
        while(*p>='0'&&*p<='9'){ v=v*10u+(uint32_t)(*p-'0'); p++; }
        *outs[k]=neg?(uint32_t)(0u-v):v; }
    return 3; }
/* phase618 HARDER tgparsehot: identical verdicts/bytes/order. */
static inline int ac4_metal_tgparsehot_local_nocopy(
        int has_obj){
    return has_obj != 0; }
/* phase617 HARDER census2hsplit: identical verdicts/bytes/order. */
static inline int ac4_metal_census2hsplit_local_nocopy(
        int has_obj){
    return has_obj != 0; }
static inline int ac4_metal_pso_gen_hit(
        int valid,int uid_same,int vb_gen_same,
        int rt_gen_same,uint64_t cached_res_gen,
        uint64_t res_gen){
    return valid&&uid_same&&vb_gen_same&&
           rt_gen_same&&cached_res_gen==res_gen; }
/* phase410: VB-plan generation shortcut. The
 * phase380 plan re-compared 16 VB slots (h/offset/
 * stride/Res/ring_offset) on every draw after the
 * head identity (layout Res + used-mask) matched.
 * VB h/Res are written only in replay CT_VB (sole
 * assignment site; re-resolve bumps vb_input_gen,
 * phase395; phase386 skip = no change), stride
 * change bumps it too (phase409) and an actual
 * offset change now does as well. Res ring_offset
 * mutates only at the grep-proven ring sites
 * (update rename/backing, map backing, unmap),
 * each now bumping G.ring_gen. Gen hit (head same
 * + ctx uid/vb_input_gen/ring_gen/res_gen) skips
 * the loop, phase380 hit exact; any mismatch runs
 * the exact prior compare, and an exact hit or
 * fill refreshes the recorded gens. Extra gen
 * bumps only force exact-prior compares. */
static inline int ac4_metal_vb_gen_hit(
        int valid,int uid_same,int vb_gen_same,
        uint64_t cached_ring_gen,uint64_t ring_gen,
        uint64_t cached_res_gen,uint64_t res_gen){
    return valid&&uid_same&&vb_gen_same&&
           cached_ring_gen==ring_gen&&
           cached_res_gen==res_gen; }
/* phase413: fetch-guard cap-plan generation
 * shortcut. The phase385 plan re-compared 16 VB
 * slots (h/offset/stride/Res/ring_buf/buf/
 * ring_offset/byte_width/ring_valid) on every draw
 * after the head identity (layout handle+Res, VS
 * when generic) matched. VB h/Res/stride/offset are
 * named by ctx uid + vb_input_gen exactly as
 * phase410 proved (CT_VB sole assignment site;
 * re-resolve/stride-change/offset-change bump it,
 * phase386 skip = no change); ring_buf/ring_offset/
 * ring_valid mutate only at the grep-proven ring
 * sites bumping G.ring_gen (phase410); Res buf and
 * bdesc are written only at buffer create before
 * publish (grep: sole r->buf/r->bdesc sites);
 * release/replace reset vb[].res in every ctx and
 * bump res_gen. Gen hit (head same + ctx uid/
 * vb_input_gen/ring_gen/res_gen) skips the loop,
 * phase385 hit exact; any mismatch runs the exact
 * prior compare, exact hit/fill refreshes gens. */
static inline int ac4_metal_guard_gen_hit(
        int valid,int uid_same,int vb_gen_same,
        uint64_t cached_ring_gen,uint64_t ring_gen,
        uint64_t cached_res_gen,uint64_t res_gen){
    return valid&&uid_same&&vb_gen_same&&
           cached_ring_gen==ring_gen&&
           cached_res_gen==res_gen; }
/* phase406: PSO layout/blend Res no-copy.
 * pipeline_for_ctx resolved layout+blend via
 * cached_res on every phase384 PSO-plan miss, which
 * returns the per-ctx layout_res/blend_res slot BY
 * VALUE: two shared_ptr atomic refcount inc/dec
 * pairs per miss even on a cache hit, although the
 * Res are only read (desc_fnv/elems/blend words;
 * eff identity hold copies from the reference the
 * same as from the local), the draw runs under
 * g_mu, and nothing in pipeline_for_ctx/render_
 * pipeline reassigns either slot (grep: slots
 * written only by cached_res fill here and
 * release/replace clear_slot in every ctx). Hit =
 * exact cached_res hit condition (h && slot_h==h,
 * incl. a cached null for an unknown handle):
 * reference the slot in place, replay
 * res_cache_hits exact. Miss = exact prior
 * cached_res (find_res + slot fill, h==0 clears
 * the slot) held in a local. Identical Res
 * identity/key/eff hold either way. */
static inline int ac4_metal_pso_res_cached(
        uint64_t slot_h,uint64_t h){
    return h&&slot_h==h; }
/* phase408: IB Res no-copy at indexed draw. Every
 * indexed draw copied the per-ctx ib_res slot into a
 * local ResPtr (shared_ptr atomic refcount pair),
 * and the phase103 span scan copied it again into
 * ib_owner, although both only read ring fields /
 * uid / content_gen, the draw runs under g_mu, and
 * nothing in the indexed block reassigns ib_res
 * (grep: written only in replay CT_IB and release/
 * replace clear_slot in every ctx; buf_of only
 * reads). Matching cached handle (incl. a cached
 * null, and 0==0) reads the slot in place via
 * .get(), identical Res identity; mismatch serves
 * the exact prior nullptr, and a null owner still
 * runs the exact prior buf_of fill in a local. */
static inline int ac4_metal_ib_res_cached(
        uint64_t slot_h,uint64_t h){
    return slot_h==h; }
/* phase392: IB span front cache. Every indexed draw did
 * an unordered_map find on the phase105 span cache
 * (1084 draws worst 1.19 CB) although the span verdict
 * is fully named by owner uid + content gen + guest
 * offset/count/index size/strip, all stored exact in
 * the entry. A direct-mapped 256-entry front cache
 * keyed by the same key serves the identical entry
 * only on exact field match + cache-gen match (bumped
 * when the backing map is cleared); any mismatch takes
 * the exact prior map find/scan/insert and refills. */
static inline uint32_t ac4_metal_ib_span_front_slot(
        uint64_t key){ return (uint32_t)((key>>8)&255u); }
static inline int ac4_metal_ib_span_front_hit(
        int valid,uint64_t cached_cache_gen,
        uint64_t cache_gen,uint64_t cached_key,
        uint64_t key,uint64_t cached_uid,uint64_t uid,
        uint64_t cached_gen,uint64_t gen,
        uint64_t cached_off,uint64_t off,
        uint32_t cached_indices,uint32_t indices,
        uint32_t cached_isz,uint32_t isz,
        int cached_strip,int strip){
    return valid&&cached_cache_gen==cache_gen&&
           cached_key==key&&cached_uid==uid&&
           cached_gen==gen&&cached_off==off&&
           cached_indices==indices&&cached_isz==isz&&
           cached_strip==strip; }
/* phase391: present-source log gate (logging only).
 * Reason mask: 1=sample (first 4 presents, then every
 * 128th), 2=source identity changed, 4=torn/discarded
 * frame, 8=first GPU error newly recorded. Change/torn
 * reasons are rate-limited by presents since the last
 * log line (32/16) so a rotating source or a torn-every-
 * frame scene cannot flood; the sampled line + census
 * last-source fields still name the source. First-error
 * always logs once, correlating present index with the
 * fault key / first-error present in the same line. */
static inline uint32_t ac4_metal_present_src_reason(
        uint64_t present,int changed,int torn_or_disc,
        int first_err_new,uint64_t since_log){
    uint32_t r=0;
    if(present<4||(present&127u)==0) r|=1u;
    if(changed&&since_log>=32) r|=2u;
    if(torn_or_disc&&since_log>=16) r|=4u;
    if(first_err_new) r|=8u;
    return r; }
static inline int ac4_metal_cs_plan_slot_ok(
        uint64_t h,uint64_t cached_h,int has_res,
        int view_no_owner,int owner_is_view){
    return !h||(cached_h==h&&has_res&&!view_no_owner&&
                !owner_is_view); }
static inline int ac4_metal_cb_plan_hit(
        int valid,int inputs_same,
        uint64_t cached_gen,uint64_t gen){
    return valid&&inputs_same&&cached_gen==gen; }
/* phase416: CB-plan generation shortcut. The phase381
 * CB plan re-compared every declared VS/PS CB slot
 * (h/Res/ring_buf/ring_off/ring_valid + bind ring
 * snapshot, up to 28 slots x 8 fields) on every draw
 * after the head matched, although VS/PS CbBind
 * fields mutate only in replay CT_CB (sole assignment
 * site; phase386 identical-handle skip rewrites only
 * the ring snapshot, and only an actual change bumps
 * cb_input_gen), Res ring fields mutate only at the
 * phase410 sites bumping ring_gen, and release/replace
 * reset cb[].res and bump res_gen. Same ctx uid +
 * cb_input_gen + ring_gen + res_gen + VS/PS shader
 * identity + declared masks + placeholder as the
 * filled plan = identical compare inputs, so the loop
 * is skipped and the identical phase381 hit path
 * (same census replay) is taken; any mismatch runs
 * the exact prior compare, and an exact hit or fill
 * refreshes the recorded gens. Extra gen bumps only
 * force exact-prior compares. */
static inline int ac4_metal_cb_gen_hit(
        int valid,int uid_same,int cb_gen_same,
        int head_same,uint64_t cached_ring_gen,
        uint64_t ring_gen,uint64_t cached_res_gen,
        uint64_t res_gen){
    return valid&&uid_same&&cb_gen_same&&head_same&&
           cached_ring_gen==ring_gen&&
           cached_res_gen==res_gen; }
/* phase418: CS-plan generation shortcut. The phase388
 * CS plan re-compared all 76 slots (CB14 + SRV31 +
 * UAV15 + sampler16, handle/Res/owner/derived tex/buf/
 * view inputs per slot) on every dispatch after the
 * head matched, although every Ctx field it reads is
 * written only in replay CT_CB/CT_SRV/CT_SAMPLER/
 * CT_UAV (grep-proven sole assignment sites; lazy
 * srv/cs-uav/sampler fills are no-ops on a filled
 * plan's complete slots, phase388 slot_ok), where
 * every actual CS write now bumps cs_input_gen
 * (handle change phase393, plus any CS re-resolve
 * write and any CS CB ring-snapshot change, so a
 * same-handle re-set after a later create is named),
 * Res tex/buf/desc/format/kind/sampler_state fields
 * are written only on a fresh Res before registration
 * (grep-proven), Res ring fields only at the phase410
 * ring_gen sites, and release/replace reset the ctx
 * Res caches and bump res_gen. Same ctx uid + CS Res
 * + placeholder/default-sampler head + cs_input_gen
 * + ring_gen + res_gen as the filled plan = identical
 * compare inputs, so the 76-slot loop is skipped and
 * the identical phase388 hit path (same census replay
 * + note side effects) is taken; any mismatch runs
 * the exact prior compare, and an exact hit or fill
 * refreshes the recorded gens. Extra gen bumps only
 * force exact-prior compares. */
static inline int ac4_metal_cs_gen_hit(
        int valid,int head_same,int cs_gen_same,
        uint64_t cached_ring_gen,uint64_t ring_gen,
        uint64_t cached_res_gen,uint64_t res_gen){
    return valid&&head_same&&cs_gen_same&&
           cached_ring_gen==ring_gen&&
           cached_res_gen==res_gen; }
/* phase382: bind-plan generation shortcut. The bind-plan
 * hash mixed every declared VS/PS SRV/sampler handle +
 * lens-feeding OM UAV handle on every draw (up to ~90
 * mixes/draw, 1084 draws worst 1.19 CB) although those
 * handles mutate only in replay CT_SRV/CT_SAMPLER (VS/PS)
 * and CT_RT_UAV, each actual change bumping the per-ctx
 * bind_input_gen, and shader slot masks are set once at
 * create. Same ctx uid + gen + VS/PS shader identity +
 * res_gen as the filled plan = declared inputs identical,
 * hash skipped, bp_hit exact. Any change (incl. clear
 * state, which mints a fresh ctx uid) misses to the
 * exact prior hash path. */
static inline int ac4_metal_bp_gen_hit(
        int valid,int uid_same,int gen_same,int shaders_same,
        uint64_t cached_res_gen,uint64_t res_gen){
    return valid&&uid_same&&gen_same&&shaders_same&&
           cached_res_gen==res_gen; }
static inline int ac4_metal_uav_plan_hit(
        int bp_hit,int valid,int ps_same,int handles_same,
        uint64_t cached_gen,uint64_t gen){
    return bp_hit&&valid&&ps_same&&handles_same&&
           cached_gen==gen; }
static inline int ac4_metal_ps_census_cache_hit(
        int slot_nonnull,uint32_t cached_fnv,uint32_t fnv,
        uint64_t cached_gen,uint64_t gen){
    return slot_nonnull&&cached_fnv==fnv&&cached_gen==gen; }
/* phase379: recorded pipeline-key cache slot/hit.
 * Direct-mapped 256 entries keyed by the pipeline-key
 * hash the caller already computed for pipelines.find;
 * a slot is filled only after rec_key_set.insert
 * confirms the key recorded, and that set is never
 * erased/cleared (grep-proven: insert + reads only),
 * so a hit key is recorded forever and skipping the
 * insert (second hash + set probe per draw/dispatch)
 * is exact. Full-key memcmp guards hash collisions. */
static inline uint32_t ac4_metal_rec_key_cache_slot(
        uint64_t h){
    return (uint32_t)((h^(h>>16))&255u); }
static inline int ac4_metal_rec_key_cache_hit(
        int valid,uint64_t cached_hash,uint64_t hash,
        int key_eq){
    return valid&&cached_hash==hash&&key_eq; }
/* phase377: overflow-chunk bind verdict cache slot/hit.
 * Direct-mapped 256 entries keyed by buffer pointer;
 * membership gen bumps on chunk push/erase (the only
 * two membership sites), so a hit verdict (chunk index
 * or -1 not-a-chunk) is exact for the live chunk set
 * even if a freed pointer is reused. */
static inline uint32_t ac4_metal_ovf_bind_slot(
        uintptr_t p){
    return (uint32_t)(((p>>4)^(p>>12))&255u); }
static inline int ac4_metal_ovf_bind_hit(
        uintptr_t cached_ptr,uint64_t cached_gen,
        uintptr_t ptr,uint64_t gen){
    return ptr!=0&&cached_ptr==ptr&&cached_gen==gen; }
static inline int ac4_metal_fetch_oob(
        int64_t lo,int64_t hi,uint64_t capacity){
    /* hi exclusive */
    if(capacity==AC4_VB_UNGUARDED) return 0;
    return lo<0||hi>(int64_t)capacity; }
/* Topology census bucket: 0 point 1 line 2 strip 3 tri
 * 4 other (adjacency/patch/list variants). */
static inline int ac4_metal_topo_bucket(uint32_t topo){
    switch(topo){ case 1: return 0; case 2: case 3: return 1;
        case 5: return 2; case 4: return 3; default: return 4; } }

/* Round18 pure helpers (host-tested). BC family by DXGI:
 * 1 BC1 2 BC2 3 BC3 4 BC4 5 BC5 (normal-map class)
 * 6 BC6H 7 BC7, typeless/sRGB/SNORM variants included. */
static inline int ac4_metal_bc_family(uint32_t f){
    switch(f){
    case 70: case 71: case 72: return 1;
    case 73: case 74: case 75: return 2;
    case 76: case 77: case 78: return 3;
    case 79: case 80: case 81: return 4;
    case 82: case 83: case 84: return 5;
    case 94: case 95: case 96: return 6;
    case 97: case 98: case 99: return 7;
    default: return 0; } }
static inline int ac4_metal_dxgi_is_bc_typeless(uint32_t f){
    return f==70||f==73||f==76||f==79||f==82||f==94||f==97; }
static inline int ac4_metal_dxgi_is_srgb(uint32_t f){
    return f==29||f==72||f==75||f==78||f==91||f==93||f==99; }
/* Linear UNORM counterpart of a BC typeless/sRGB/SNORM
 * format (BC payload bytes are identical; the sidecar
 * manifest is keyed by the linear format). Non-BC: itself. */
static inline uint32_t ac4_metal_bc_linear_of(uint32_t f){
    switch(f){
    case 70: case 72: return 71;
    case 73: case 75: return 74;
    case 76: case 78: return 77;
    case 79: case 81: return 80;
    case 82: case 84: return 83;
    case 94: return 95;
    case 97: case 99: return 98;
    default: return f; } }
static inline uint32_t ac4_metal_astc_srgb_of(uint32_t mtl){
    switch(mtl){
    case AC4_MTL_ASTC_4x4: return AC4_MTL_ASTC_4x4_SRGB;
    case AC4_MTL_ASTC_5x5: return AC4_MTL_ASTC_5x5_SRGB;
    case AC4_MTL_ASTC_6x6: return AC4_MTL_ASTC_6x6_SRGB;
    case AC4_MTL_ASTC_8x8: return AC4_MTL_ASTC_8x8_SRGB;
    default: return mtl; } }
static inline uint32_t ac4_metal_astc_linear_of(uint32_t mtl){
    switch(mtl){
    case AC4_MTL_ASTC_4x4_SRGB: return AC4_MTL_ASTC_4x4;
    case AC4_MTL_ASTC_5x5_SRGB: return AC4_MTL_ASTC_5x5;
    case AC4_MTL_ASTC_6x6_SRGB: return AC4_MTL_ASTC_6x6;
    case AC4_MTL_ASTC_8x8_SRGB: return AC4_MTL_ASTC_8x8;
    default: return mtl; } }
static inline int ac4_metal_astc_is_srgb(uint32_t mtl){
    return mtl==AC4_MTL_ASTC_4x4_SRGB||mtl==AC4_MTL_ASTC_5x5_SRGB||
           mtl==AC4_MTL_ASTC_6x6_SRGB||mtl==AC4_MTL_ASTC_8x8_SRGB; }
static inline int ac4_metal_astc_is_any(uint32_t mtl){
    return mtl==AC4_MTL_ASTC_4x4||mtl==AC4_MTL_ASTC_5x5||
           mtl==AC4_MTL_ASTC_6x6||mtl==AC4_MTL_ASTC_8x8||
           ac4_metal_astc_is_srgb(mtl); }
/* D3D11 MaxAnisotropy is honoured ONLY for anisotropic
 * filters (bit 0x40: 0x55/0xd5/0x155/0x1d5); the default
 * sampler desc carries MaxAnisotropy=16 with a linear
 * filter. Metal maxAnisotropy>1 enables anisotropic
 * filtering, so passing the field through made every
 * linear sampler up to 16x aniso (bandwidth + wrong
 * min/mag). Non-aniso filter: exactly 1. */
static inline uint32_t ac4_metal_sampler_anisotropy(
        uint32_t filter,uint32_t max_aniso){
    if(!(filter&0x40u)) return 1;
    if(max_aniso<1) return 1;
    return max_aniso>16?16:max_aniso; }
/* Minimum/maximum reduction filters (0x100/0x180 in bits
 * 7-8 with comparison clear/set patterns): Metal has no
 * reduction sampler; counted, linear/point bits still map. */
static inline int ac4_metal_sampler_is_minmax(uint32_t filter){
    return (filter&0x180u)==0x100u||(filter&0x180u)==0x180u; }
/* Tight mip geometry for a DXGI format: row bytes + rows
 * at mw x mh. Shared by trace sub gathering (was a local
 * table missing BC typeless + BGRA sRGB family, so those
 * initial subs were silently dropped) and host tests.
 * 0 = unknown geometry (caller drops + counts). */
static inline int ac4_metal_dxgi_mip_geom(uint32_t fmt,
        uint32_t mw,uint32_t mh,uint32_t*row,uint32_t*rows){
    uint32_t block=0;
    switch(ac4_metal_bc_family(fmt)){
    case 1: case 4: block=8; break;
    case 2: case 3: case 5: case 6: case 7: block=16; break;
    default: break; }
    if(block){ *row=((mw+3)/4)*block; *rows=(mh+3)/4; return 1; }
    uint32_t bpp=0;
    switch(fmt){
    case 60: case 61: case 62: case 63: case 64: case 65:
        bpp=1; break;
    case 48: case 49: case 50: case 51: case 52: case 53:
    case 54: case 55: case 56: case 57: case 58: case 59:
    case 85: case 86: case 100: bpp=2; break;
    case 68: case 69: *row=mw*2; *rows=mh; return 1;
    case 19: case 20: case 21: case 22: case 23: case 24:
    case 25: case 26: case 27: case 28: case 29: case 30:
    case 31: case 32: case 33: case 34: case 35: case 36:
    case 37: case 38: case 39: case 40: case 41: case 42:
    case 43: case 44: case 45: case 46: case 47: case 67:
    case 87: case 88: case 89: case 90: case 91: case 92:
    case 93: bpp=4; break;
    case 9: case 10: case 11: case 12: case 13: case 14:
    case 15: case 16: case 17: case 18: bpp=8; break;
    case 1: case 2: case 3: case 4: bpp=16; break;
    default: break; }
    if(!bpp) return 0;
    *row=mw*bpp; *rows=mh; return 1; }
/* D3D11_FORMAT_SUPPORT class table for CheckFormatSupport
 * (was 0x000fffff for every format incl. BC render-target/
 * blend/depth/autogen and unknown formats). Bits: BUFFER1
 * IA_VB2 IA_IB4 SO8 TEX1D10 TEX2D20 TEX3D40 CUBE80
 * LOAD100 SAMPLE200 SAMPLE_CMP400 MONO800 MIP1000
 * AUTOGEN2000 RT4000 BLEND8000 DEPTH10000 CPU_LOCK20000
 * MS_RESOLVE40000 DISPLAY80000 CAST100000 MS_RT200000
 * MS_LOAD400000 GATHER800000. Class-accurate for FL11_0 +
 * this backend (BC sampled via ASTC: no RT/autogen). */
static inline uint32_t ac4_metal_dxgi_format_support(uint32_t f){
    const uint32_t TEX=0x10u|0x20u|0x40u|0x80u|0x100u|0x200u|
                       0x1000u|0x100000u;
    const uint32_t RTB=0x4000u|0x8000u|0x40000u|0x200000u|
                       0x400000u|0x800000u;
    if(ac4_metal_bc_family(f))
        return 0x20u|0x80u|0x100u|0x200u|0x1000u|0x800000u;
    switch(f){
    case 0: case 66: case 68: case 69: case 89: case 100:
        return 0;
    case 19: case 39: case 44: case 53: /* depth typeless */
        return 0x20u|0x80u|0x100u|0x400u|0x1000u|0x10000u|
               0x100000u|0x200000u;
    case 20: case 40: case 45: case 55: /* depth */
        return 0x20u|0x80u|0x400u|0x1000u|0x10000u|0x200000u;
    case 21: case 22: case 46: case 47: /* depth SRV halves */
        return 0x20u|0x80u|0x100u|0x200u|0x400u|0x1000u|
               0x100000u;
    case 67: /* RGB9E5: sampled HDR, no RT/blend/autogen */
        return TEX|0x800000u|0x20000u;
    case 65: /* A8: sample/autogen only, no RT */
        return TEX|0x2000u|0x800000u|0x20000u;
    case 3: case 4: case 12: case 14: case 17: case 18:
    case 25: case 30: case 32: case 36: case 38: case 42:
    case 43: case 50: case 52: case 57: case 58: case 62:
    case 64: /* integer: load + RT, no sample/blend/autogen */
        return 0x1u|0x2u|(f==42||f==57?0x4u:0u)|
               0x10u|0x20u|0x40u|0x80u|0x100u|0x1000u|
               0x4000u|0x20000u|0x100000u|0x200000u|0x400000u;
    case 1: case 9: case 15: case 23: case 27: case 33:
    case 48: case 60: case 90: case 92: /* typeless color */
        return TEX|0x20000u;
    case 2: case 16: /* 32F RGBA/RG: RT, no blend/autogen */
        return 0x1u|0x2u|0x8u|TEX|0x4000u|0x20000u|
               0x200000u|0x400000u|0x800000u;
    case 41: /* R32F */
        return 0x1u|0x2u|0x8u|TEX|RTB|0x2000u|0x20000u;
    case 29: case 91: case 93: /* sRGB 8: no vertex buffer */
        return TEX|RTB|0x2000u|0x20000u|0x80000u;
    case 85: case 86: /* 16-bit packed color */
        return 0x20u|0x80u|0x100u|0x200u|0x1000u|0x2000u|
               RTB|0x20000u|0x80000u;
    default: break; }
    if(f>=5&&f<=67) /* remaining float/unorm/snorm color */
        return 0x1u|0x2u|0x8u|TEX|RTB|0x2000u|0x20000u|
               (f==28||f==87||f==88?0x80000u:0u);
    if(f==87||f==88)
        return 0x1u|0x2u|TEX|RTB|0x2000u|0x20000u|0x80000u;
    return 0; }
/* Metal integer pixel formats: GenerateMips/blit mip
 * generation is invalid for these (validation exception
 * discarded the whole command buffer). */
static inline int ac4_metal_mtl_is_integer(uint32_t mtl){
    switch(mtl){
    case AC4_MTL_R8_UINT: case AC4_MTL_R8_SINT:
    case AC4_MTL_R16_UINT: case AC4_MTL_R16_SINT:
    case AC4_MTL_RG8_UINT: case AC4_MTL_RG8_SINT:
    case AC4_MTL_R32_UINT: case AC4_MTL_R32_SINT:
    case AC4_MTL_RGBA8_UINT: case AC4_MTL_RGBA8_SINT:
    case AC4_MTL_RGB10A2_UINT: case AC4_MTL_RG16_UINT:
    case AC4_MTL_RG16_SINT: case AC4_MTL_RG32_UINT:
    case AC4_MTL_RG32_SINT: case AC4_MTL_RGBA16_UINT:
    case AC4_MTL_RGBA16_SINT: case AC4_MTL_RGBA32_UINT:
    case AC4_MTL_RGBA32_SINT: return 1;
    default: return 0; } }
static inline uint64_t ac4_metal_tex3d_chain_bytes(
        uint32_t w,uint32_t h,uint32_t depth,uint32_t mips,
        uint32_t bpp){
    uint64_t total=0; if(!mips)mips=1; if(mips>32)mips=32;
    for(uint32_t m=0;m<mips;m++){
        uint32_t mw=w>>m?w>>m:1, mh=h>>m?h>>m:1,
                 md=depth>>m?depth>>m:1;
        total+=(uint64_t)mw*mh*md*bpp; }
    return total; }

/* Texture create class: 0 sampled 1 RT/DS 2 dynamic/staging
 * (usage DYNAMIC=2/STAGING=3 or CPU access). RT/DS wins:
 * pass geometry residency is judged apart from streaming. */
static inline int ac4_metal_tex_create_class(uint32_t bind_flags,
        uint32_t usage,uint32_t cpu_access){
    if(bind_flags&0x60u) return 1;
    if(usage==2||usage==3||cpu_access) return 2;
    return 0; }
/* Comparison filter is exactly 0x80 in bits 7-8; MAXIMUM
 * (0x180) also has bit7 set and was misclassified as
 * comparison in create_state (round8 fixed make_sampler
 * only), so a maximum sampler bound to a comparison slot
 * never got the class placeholder. */
static inline int ac4_metal_sampler_is_comparison(uint32_t filter){
    return (filter&0x180u)==0x80u; }
/* MipLODBias has no MTLSamplerDescriptor equivalent and
 * shifting lod clamps is not equivalent inside the range,
 * so nonzero bias is counted, never approximated. */
static inline int ac4_metal_lod_bias_nonzero(float bias){
    return bias!=0.0f&&(bias==bias); }

/* Round8 pure helpers (host-tested, used by Apple backend).
 * View subset: D3D11 view desc words a/b/c/d by dimension.
 * kind 0 SRV 1 UAV 2 RTV 3 DSV. Returns 1 when dim parsed.
 * SRV: 2=1D a/b mip/levels; 3=1DARRAY a/b/c/d mip/levels/
 * firstSlice/arraySize; 4=2D a/b; 5=2DARRAY a/b/c/d;
 * 6=2DMS; 7=2DMSARRAY a/b firstSlice/arraySize; 8=3D a/b;
 * 9=CUBE a/b; 10=CUBEARRAY a/b/c/d mip/levels/firstFace/numCubes.
 * RTV/UAV/DSV: a=mip, dim3/5 b=firstSlice c=arraySize,
 * dim8 (RTV/UAV 3D) a=mip b=firstWSlice c=wSize.
 * levels/slices 0 in desc = to end (caller clamps to texture). */
static inline int ac4_metal_view_subset(int kind,uint32_t dim,
        uint32_t a,uint32_t b,uint32_t c,uint32_t d,
        uint32_t *mip0,uint32_t *levels,uint32_t *slice0,
        uint32_t *slices){
    *mip0=0; *levels=0; *slice0=0; *slices=1;
    if(kind==0){
        switch(dim){
        case 2: case 4: case 8: case 9:
            *mip0=a; *levels=b; return 1;
        case 3: case 5:
            *mip0=a; *levels=b; *slice0=c; *slices=d; return 1;
        case 6: return 1;
        case 7: *slice0=a; *slices=b; return 1;
        case 10:
            *mip0=a; *levels=b; *slice0=c;
            *slices=d?d*6:0; return 1;
        default: return 0;
        }
    }
    switch(dim){
    case 2: case 4: case 6: *mip0=a; *levels=1; return 1;
    case 3: case 5: case 7:
        *mip0=a; *levels=1; *slice0=b; *slices=c?c:1; return 1;
    case 8: *mip0=a; *levels=1; *slice0=b; *slices=c?c:1; return 1;
    default: return 0;
    }
}
/* Sampler filter decode. D3D11_FILTER: mip linear 0x1, mag
 * linear 0x4, min linear 0x10, anisotropic 0x55, comparison
 * +0x80, minimum +0x100, maximum +0x180. Old code tested
 * filter&0x80 alone, so MAXIMUM filters (0x180+) were built
 * as comparison samplers. out: [min,mag,mip linear flags,
 * comparison, aniso]. */
static inline void ac4_metal_sampler_filter(uint32_t filter,
        uint32_t out[5]){
    out[0]=(filter&0x10)?1:0; out[1]=(filter&0x04)?1:0;
    out[2]=(filter&0x01)?1:0;
    out[3]=((filter&0x180)==0x80)?1:0;
    out[4]=((filter&0x55)==0x55)?1:0;
}
/* Border colour: Metal expresses only transparent black /
 * opaque black / opaque white. Pick nearest class; guest
 * shadow samplers use white border (outside = lit), old code
 * always opaque black (outside = occluded). 0 transp 1 black
 * 2 white. */
static inline int ac4_metal_border_choice(float r,float g,float b,
        float a){
    if(a<0.5f&&r<0.5f&&g<0.5f&&b<0.5f) return 0;
    if(r>=0.5f&&g>=0.5f&&b>=0.5f) return 2;
    return 1;
}
/* Pending-clear identity: resource + mip + slice. Round2 keyed
 * by resource alone, so clearing mip2 then binding mip0 of the
 * same resource consumed the clear on the wrong level (post
 * mip-chain stale-block class). */
static inline uint64_t ac4_metal_clear_key(uint32_t res,
        uint32_t mip,uint32_t slice){
    return ((uint64_t)res<<32)|((uint64_t)(mip&0xff)<<16)|
           (slice&0xffff);
}
static inline uint32_t ac4_metal_clear_key_res(uint64_t k){
    return (uint32_t)(k>>32); }
/* Round12 release sweep predicate: a pended clear belongs to a
 * resource iff its key's resource field matches, whatever the
 * mip/slice. Raw-handle erase can never match a composite key. */
static inline int ac4_metal_clear_key_for_res(uint64_t k,
        uint32_t res){
    return ac4_metal_clear_key_res(k)==res; }
/* Strip-cut split: Metal has no primitive restart. Given index
 * list and cut value, write [start,count] ranges of non-cut
 * runs with count>=min_count (3 tri strip, 2 line strip).
 * Returns total ranges (may exceed max_ranges; only first
 * max_ranges written). */
static inline uint32_t ac4_metal_strip_ranges(const uint32_t *idx,
        uint32_t n,uint32_t cut,uint32_t min_count,
        uint32_t *ranges,uint32_t max_ranges){
    uint32_t total=0,start=0;
    for(uint32_t i=0;i<=n;i++){
        if(i==n||idx[i]==cut){
            if(i-start>=min_count){
                if(total<max_ranges&&ranges){
                    ranges[total*2]=start;
                    ranges[total*2+1]=i-start; }
                total++;
            }
            start=i+1;
        }
    }
    return total;
}
/* phase420: 16-bit twin of ac4_metal_strip_ranges (cut
 * 0xffff), identical runs/min_count/truncation, so a
 * strip-cut draw ranges the IB contents in place instead
 * of allocating + widening-copying the whole index run
 * into a uint32 vector first (32-bit already in place:
 * the helper only reads idx). Host-asserted equal to
 * the widened 32-bit form. */
static inline uint32_t ac4_metal_strip_ranges16(
        const uint16_t *idx,uint32_t n,uint32_t min_count,
        uint32_t *ranges,uint32_t max_ranges){
    uint32_t total=0,start=0;
    for(uint32_t i=0;i<=n;i++){
        if(i==n||idx[i]==0xffffu){
            if(i-start>=min_count){
                if(total<max_ranges&&ranges){
                    ranges[total*2]=start;
                    ranges[total*2+1]=i-start; }
                total++;
            }
            start=i+1;
        }
    }
    return total;
}
/* phase421: stack-first strip ranges. The range helpers
 * write only the first max_ranges runs and return the
 * total, so filling a small stack buffer first is exact
 * when total<=cap (one scan, no heap); only total>cap
 * needs an exact-size heap refill. Prior code heap-
 * allocated + zero-filled 2*(indices/2+2) uint32 (about
 * 4 bytes/index) on every strip-cut draw. */
#define AC4_STRIP_RANGE_STACK_CAP 64u
static inline int ac4_metal_strip_ranges_fit(uint32_t total,
        uint32_t cap){ return total<=cap; }
/* Topology class: 0 normal, 1 adjacency (10-13), 2 patch
 * (33+). Adjacency/patch indices drawn as plain triangles in
 * the GS/HS fallback are garbage geometry, not content. */
static inline int ac4_metal_topology_class(uint32_t topo){
    if(topo>=33) return 2;
    if(topo>=10&&topo<=13) return 1;
    return 0;
}
/* Round16 pure scene-census helpers (host-tested). Shader
 * class bits parsed only from the dxbc2msl RDEF header line
 * (body identifiers never classify): census of 14223 DXBC
 * RDEF names -- WaterNormal PS283 + Ocean 42, ClutterParams
 * VS231 (vegetation/clutter instancing), particle/sprite
 * 145, reflection cubemap/SSR 340, G-buffer inputs 9 +
 * normal/depth MSAA resolve inputs ~350, terrain 18. */
enum { AC4_CLS_WATER=1, AC4_CLS_CLUTTER=2, AC4_CLS_PARTICLE=4,
       AC4_CLS_REFLECT=8, AC4_CLS_GBUFFER=16, AC4_CLS_TERRAIN=32 };
/* phase613: single pass over the RDEF line with a word/flag
 * table (known lengths, first-char gate + memcmp) instead of
 * 16 rdef_has scans, each re-walking the line with strncmp
 * at every position and re-measuring its word, per shader
 * of 14194 at first-launch load. Identical flags: a word
 * matches iff it occurs as a substring of [line,end),
 * exactly the old per-word verdict; early exit only once
 * every class bit is already set. */
static inline uint32_t ac4_metal_shader_class_flags(const char *src){
    if(!src) return 0;
    const char *line=strstr(src,"// RDEF bindings:");
    if(!line) return 0;
    const char *end=strchr(line,'\n');
    if(!end) end=line+strlen(line);
    static const struct { const char *w; uint8_t n; uint32_t f; }
    tab613[]={
        {"WaterNormal",sizeof("WaterNormal")-1,AC4_CLS_WATER},
        {"OceanConsts",sizeof("OceanConsts")-1,AC4_CLS_WATER},
        {"OceanComp",sizeof("OceanComp")-1,AC4_CLS_WATER},
        {"FlowMap",sizeof("FlowMap")-1,AC4_CLS_WATER},
        {"ClutterParams",sizeof("ClutterParams")-1,AC4_CLS_CLUTTER},
        {"Particle",sizeof("Particle")-1,AC4_CLS_PARTICLE},
        {"SpritesConsts",sizeof("SpritesConsts")-1,AC4_CLS_PARTICLE},
        {"ReflectionCubemap",sizeof("ReflectionCubemap")-1,AC4_CLS_REFLECT},
        {"WeatherReflection",sizeof("WeatherReflection")-1,AC4_CLS_REFLECT},
        {"ScreenSpaceReflection",sizeof("ScreenSpaceReflection")-1,AC4_CLS_REFLECT},
        {"Gbuffer",sizeof("Gbuffer")-1,AC4_CLS_GBUFFER},
        {"GBuffer",sizeof("GBuffer")-1,AC4_CLS_GBUFFER},
        {"TextureNormalDX11",sizeof("TextureNormalDX11")-1,AC4_CLS_GBUFFER},
        {"TextureDepthDX11",sizeof("TextureDepthDX11")-1,AC4_CLS_GBUFFER},
        {"TerrainDiffuse",sizeof("TerrainDiffuse")-1,AC4_CLS_TERRAIN},
        {"TerrainNormal",sizeof("TerrainNormal")-1,AC4_CLS_TERRAIN}};
    uint32_t f=0;
    for(const char *p=line;p<end;p++){
        for(size_t k=0;k<sizeof(tab613)/sizeof(tab613[0]);k++){
            if(f&tab613[k].f) continue;
            if(p[0]!=tab613[k].w[0]) continue;
            if((size_t)(end-p)<tab613[k].n) continue;
            if(!memcmp(p,tab613[k].w,tab613[k].n)) f|=tab613[k].f;
        }
        if(f==(AC4_CLS_WATER|AC4_CLS_CLUTTER|AC4_CLS_PARTICLE|
               AC4_CLS_REFLECT|AC4_CLS_GBUFFER|AC4_CLS_TERRAIN))
            break;
    }
    return f; }
/* PS color outputs declared in MSL: max [[color(n)]]+1.
 * Census: 1x2244 2x2365 3x13 4x964 (G-buffer MRT class). */
static inline uint32_t ac4_metal_color_outputs(const char *src){
    if(!src) return 0;
    uint32_t mx=0; const char *p=src;
    while((p=strstr(p,"[[color("))!=NULL){
        p+=8; uint32_t v=0; int any=0;
        while(*p>='0'&&*p<='9'){ v=v*10+(uint32_t)(*p-'0');
            p++; any=1; }
        if(any&&v+1>mx&&v<8) mx=v+1;
        if(mx==8) break; /*632 v<8 caps mx at 8: saturated, identical result*/ }
    return mx; }
static inline int ac4_metal_mrt_mismatch(uint32_t ps_outputs,
        uint32_t nrtv){ return ps_outputs>nrtv; }
/* Draw-size bucket (verts/indices per instance): LOD shape.
 * 0 quad <=6, 1 <=100, 2 <=1k, 3 <=10k, 4 above. */
static inline int ac4_metal_draw_size_bucket(uint32_t n){
    if(n<=6) return 0;
    if(n<=100) return 1;
    if(n<=1000) return 2;
    if(n<=10000) return 3;
    return 4; }
/* Instance bucket: 0 single, 1 2-16, 2 17-256, 3 above
 * (clutter/vegetation instancing judge). */
static inline int ac4_metal_instance_bucket(uint32_t n){
    if(n<=1) return 0;
    if(n<=16) return 1;
    if(n<=256) return 2;
    return 3; }
/* D3D11_CULL_MODE: 1 none, 2 front, 3 back. */
static inline int ac4_metal_cull_bucket(uint32_t cull){
    return cull==1?0:cull==2?1:cull==3?2:3; }
/* Depth class from desc words: 0 test+write, 1 test no-write
 * (transparent water/particles), 2 test off. */
static inline int ac4_metal_depth_class(uint32_t enable,
        uint32_t write_mask){
    if(!enable) return 2;
    return write_mask?0:1; }
static inline int ac4_metal_minlod_nonzero(float v){
    return v!=0.0f&&(v==v); }

/* Round19 pure helpers (host-tested). DXGI vertex-element
 * byte size; 0 = not a vertex format (BC/depth-stencil
 * packed/video/unknown). Typeless/depth sizes included so
 * a defensive size-correct mapping never over-reads. */
static inline uint32_t ac4_metal_dxgi_vertex_bytes(uint32_t f){
    if(f>=1&&f<=4) return 16;
    if(f>=5&&f<=8) return 12;
    if(f>=9&&f<=18) return 8;
    if(f>=19&&f<=47) return 4;
    if(f>=48&&f<=59) return 2;
    if(f>=60&&f<=65) return 1;
    if(f==67||f==68||f==69) return 4;
    if(f==85||f==86||f==115) return 2;
    if(f>=87&&f<=93) return 4;
    return 0; }
/* Vertex format mapping class: 0 exact Metal vertex
 * format, 1 size-correct approximation (packed B5G6R5/
 * B5G5R5A1/B4G4R4A4/YUV/A8 component placement, typeless
 * or depth format in a layout, sRGB with no sRGB decode,
 * R10G10B10A2_UINT packed bits), 2 unknown (Float4
 * fallback over-reads: counted, never silent). */
static inline int ac4_metal_vertex_format_class(uint32_t f){
    switch(f){
    case 2: case 3: case 4: case 6: case 7: case 8:
    case 10: case 11: case 12: case 13: case 14:
    case 16: case 17: case 18: case 24: case 26:
    case 28: case 30: case 31: case 32:
    case 34: case 35: case 36: case 37: case 38:
    case 41: case 42: case 43:
    case 49: case 50: case 51: case 52:
    case 54: case 56: case 57: case 58: case 59:
    case 61: case 62: case 63: case 64:
    case 67: case 87: case 88: return 0;
    default: break; }
    return ac4_metal_dxgi_vertex_bytes(f)?1:2; }
/* Resolve D3D11 APPEND_ALIGNED_ELEMENT (0xffffffff)
 * offsets in place: appended after the previous element
 * of the same slot (array order). Was: clamped to 2047
 * in the vertex descriptor and need=offset+bytes wrapped
 * small, so every appended attribute read wrong bytes.
 * Returns append count. Explicit offsets update the
 * per-slot cursor to their end. */
static inline uint32_t ac4_metal_resolve_append(
        Ac4InputElem *elems,uint32_t n){
    uint32_t next[32]={0},appended=0;
    if(!elems) return 0;
    for(uint32_t i=0;i<n;i++){
        uint32_t slot=elems[i].slot<32?elems[i].slot:31;
        uint32_t bytes=ac4_metal_dxgi_vertex_bytes(
            elems[i].format);
        if(!bytes) bytes=16; /* unknown: Float4 fallback */
        if(elems[i].offset==0xffffffffu){
            elems[i].offset=next[slot]; appended++; }
        next[slot]=elems[i].offset+bytes; }
    return appended; }
/* Scissor rect (left,top,right,bottom) intersected with
 * the render target. Was: x=max(0,left) but width=
 * right-left, so a negative left widened/shifted the
 * rect; empty/off-target rects left the stale scissor
 * bound and drew clipped content. Returns 1 + xywh
 * when the intersection is non-empty. */
static inline int ac4_metal_scissor_clip(int32_t l,int32_t t,
        int32_t r,int32_t b,uint32_t w,uint32_t h,
        uint32_t out[4]){
    int64_t x0=l<0?0:l,y0=t<0?0:t;
    int64_t x1=r>(int64_t)w?(int64_t)w:r;
    int64_t y1=b>(int64_t)h?(int64_t)h:b;
    if(x1<=x0||y1<=y0) return 0;
    out[0]=(uint32_t)x0; out[1]=(uint32_t)y0;
    out[2]=(uint32_t)(x1-x0); out[3]=(uint32_t)(y1-y0);
    return 1; }
/* Patch topology control points: 33..64 = 1..32 CPs. */
static inline uint32_t ac4_metal_patch_ctrl_pts(uint32_t topo){
    return (topo>=33&&topo<=64)?topo-32:0; }
/* State-create census mask (kind 0 blend 1 depth
 * 2 raster), shared portable/Apple parity. Bits:
 * blend 1 a2c 2 independent 4 dual-source factor;
 * depth 1 stencil-on 2 depth-off 4 write-off;
 * raster 1 depth-clip-off 2 wireframe 4 cull-none
 * 8 scissor-on 16 multisample/AA-line words. */
static inline uint32_t ac4_metal_state19_mask(int kind,
        const uint32_t *w,uint32_t n){
    uint32_t m=0;
    if(!w) return 0;
    if(kind==0){
        if(n>0&&w[0]) m|=1;
        if(n>1&&w[1]) m|=2;
        for(int i=0;i<8;i++){ uint32_t o=2+(uint32_t)i*8;
            for(int j=1;j<7;j+=3)
                if(o+j<n&&w[o+j]>=16&&w[o+j]<=19) m|=4; }
    } else if(kind==1){
        if(n>3&&w[3]) m|=1;
        if(n>0&&!w[0]) m|=2;
        if(n>1&&!w[1]) m|=4;
    } else if(kind==2){
        if(n>6&&!w[6]) m|=1;
        if(n>0&&w[0]==2) m|=2;
        if(n>1&&w[1]==1) m|=4;
        if(n>7&&w[7]) m|=8;
        if((n>8&&w[8])||(n>9&&w[9])) m|=16;
    }
    return m; }
void ac4_metal_stats(Ac4MetalStats *out);
void ac4_metal_stats_dump(void);
#ifdef __cplusplus
}
#endif

/* Round20 pure helpers (host-tested). D3D11_QUERY enum:
 * 0 EVENT,1 OCCLUSION,2 TIMESTAMP,3 TIMESTAMP_DISJOINT,
 * 4 PIPELINE_STATISTICS,5 OCCLUSION_PREDICATE,
 * 6 SO_STATISTICS,7 SO_OVERFLOW_PREDICATE,
 * 8..11 SO_STATISTICS_STREAMn,12..15 SO_OVERFLOW_STREAMn.
 * GetDataSize was generic S_OK=0 for every query. */
static inline uint32_t ac4_metal_query_data_size(uint32_t q){
    switch(q){
    case 0: case 5: case 7: case 12: case 13: case 14:
    case 15: return 4;              /* BOOL */
    case 1: case 2: return 8;       /* UINT64 */
    case 3: return 16;              /* {UINT64,BOOL} */
    case 4: return 88;              /* 11x UINT64 */
    case 6: case 8: case 9: case 10: case 11: return 16;
    default: return 0; } }
/* Query create census bucket 0 event 1 occ 2 ts 3 disjoint
 * 4 pipe 5 predicate-class 6 other. */
static inline int ac4_metal_query_bucket(uint32_t q){
    switch(q){ case 0:return 0; case 1:return 1; case 2:return 2;
    case 3:return 3; case 4:return 4;
    case 5: case 7: case 12: case 13: case 14: case 15:
        return 5; default:return 6; } }
/* Synthetic GetData BOOL: event finished + occlusion
 * predicate visible = TRUE; SO overflow = FALSE. -1 = not
 * a BOOL query. Zero-fill read event unfinished and every
 * occlusion fully occluded. */
static inline int ac4_metal_query_bool_value(uint32_t q){
    if(q==0||q==5) return 1;
    if(q==7||(q>=12&&q<=15)) return 0;
    return -1; }
/* Map flag census mask: 1 DO_NOT_WAIT (0x100000),
 * 2 unknown bits. Map never blocks here (ring fallback is
 * backing), so DO_NOT_WAIT needs no WAS_STILL_DRAWING. */
static inline uint32_t ac4_metal_map_flag_mask(uint32_t f){
    uint32_t m=0; if(f&0x100000u)m|=1;
    if(f&~0x100000u)m|=2;
    return m; }
static inline int ac4_metal_map_type_valid(uint32_t t){
    return t>=1&&t<=5; }
/* Deferred-context Map is only defined for WRITE_DISCARD /
 * WRITE_NO_OVERWRITE dynamic resources; other types there
 * are counted exposure. */
static inline int ac4_metal_map_deferred_ok(uint32_t t){
    return t==4||t==5; }
/* Subresource decode: sub = mip + slice*levels. Map used
 * mip=sub%levels and dropped slice, so array/cube slice
 * maps staged slice 0. */
static inline void ac4_metal_sub_decode(uint32_t sub,
        uint32_t levels,uint32_t*mip,uint32_t*slice){
    if(!levels)levels=1;
    *mip=sub%levels; *slice=sub/levels; }
/* State-cache key hash (exact words compared on hit in the
 * backends; hash only buckets). */
static inline uint64_t ac4_metal_state_key_hash(int kind,
        const uint32_t*w,uint32_t n){
    uint64_t h=1469598103934665603ull^(uint64_t)(kind+1)*1099511628211ull;
    for(uint32_t i=0;i<n;i++){ h^=w?w[i]:0; h*=1099511628211ull;
        h^=h>>29; }
    return h?h:1; }
#endif
