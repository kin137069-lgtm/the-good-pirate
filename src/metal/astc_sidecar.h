/* AC4 ASTC sidecar runtime lookup (phase 35 track C; hook wired
 * phase 36 track B; real upload phase 39 track B,
 * build/boot/phase39_astc.md).
 * Env-gated, DEFAULT OFF: AC4_ASTC_SIDECAR unset/empty/"0" loads
 * nothing, logs nothing, and the create path is exactly as before.
 * AC4_ASTC_SIDECAR=1 is counting-only dry-run (no manifest, every
 * lookup misses). AC4_ASTC_SIDECAR=<path> loads that manifest and
 * is STILL dry-run by itself: hits are counted
 * override_suppressed, blobs freed, exact prior fallback path.
 * REAL UPLOAD needs BOTH AC4_ASTC_SIDECAR=<path> (manifest loaded)
 * AND AC4_ASTC_UPLOAD=1. Then a validated hit hands the caller
 * real ASTC subs + MTL LDR format override to create with; every
 * miss / dim mismatch / validation reject / no-subs / incomplete
 * create falls back to the exact prior path (guest subs, override
 * 0, BC placeholder counted by the backend). AC4_ASTC_UPLOAD=1
 * without a loaded manifest uploads nothing and logs why.
 *
 * Sidecar file v1 (single file, little-endian):
 *   header 32 B: magic "AC4ASTC1", u32 version=1, u32 count,
 *                u32 entry_bytes=32, u64 blob_base, u32 flags=0
 *   entries[count] 32 B each, sorted by fnv ascending:
 *                u64 fnv, u64 blob_off (from file start),
 *                u32 blob_bytes, u16 w, u16 h, u8 mips, u8 slices,
 *                u8 block_w, u8 block_h, u16 dxgi_fmt, u16 reserved
 *   blobs at blob_base: ASTC mip chains, slice-major / mip-minor,
 *                tight (row = ceil(mw/block_w)*16).
 * Key: project FNV-1a-64 (basis 1469598103934665603, NOT standard
 * FNV basis; matches d3d11trace texcorr + tools/astc_sidecar.py)
 * over tight BC chain bytes in D3D subresource order.
 * Policy baked into the manifest by the offline transcoder:
 * enum2/enum3 BC1 -> ASTC 6x6, BC2/BC3 -> ASTC 4x4 (phase34/35);
 * raw enum0/7/8/9 are NOT in the sidecar (keep-raw, phase35). */
#ifndef AC4_ASTC_SIDECAR_H
#define AC4_ASTC_SIDECAR_H
#include <stdint.h>
#include <stddef.h>
#include "metal_backend.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint64_t fnv, blob_off;
    uint32_t blob_bytes;
    uint16_t w, h;
    uint8_t mips, slices, block_w, block_h;
    uint16_t dxgi_fmt, reserved;
} Ac4AstcEntry; /* 32 B, matches file layout on LE hosts */

typedef struct {
    int enabled, load_failed, counting_only;
    uint32_t entries;
    uint64_t hash_calls, hits, misses, dim_mismatch;
    /* Phase 36 create-hook decision counters. would_override =
     * hashed BC creates whose policy decision is an ASTC format
     * override once a payload exists (BC1->6x6, BC2/BC3->4x4);
     * hits is the subset with a manifest payload present today.
     * fallback counts every BC create the hook saw, because in
     * dry-run every one of them takes the exact prior path. */
    uint64_t bc_creates, hashed, hash_fail, no_subs, incomplete;
    uint64_t would_override, would_bc1, would_bc2, would_bc3;
    uint64_t override_suppressed, fallback;
    /* Phase 39 real upload. upload_requested = AC4_ASTC_UPLOAD=1;
     * upload_enabled = requested AND manifest loaded (effective).
     * uploaded/upload_bytes/upload_subs count validated hits handed
     * to the backend; upload_reject counts hits whose ASTC subs
     * failed exact geometry validation (fallback, never uploaded).
     * fallback = bc_creates - uploaded (== bc_creates in dry-run,
     * preserving the phase 36 counter meaning there). */
    int upload_requested, upload_enabled;
    uint64_t uploaded, uploaded_bc1, uploaded_bc2, uploaded_bc3;
    uint64_t upload_bytes, upload_subs, upload_reject;
} Ac4AstcSidecarStats;

/* Idempotent. Reads AC4_ASTC_SIDECAR once. Returns 1 enabled
 * (counting-only "1" or manifest loaded), 0 disabled (env
 * unset/empty/"0"), -1 load failed (lookups then miss). */
int ac4_astc_sidecar_init_from_env(void);
int ac4_astc_sidecar_enabled(void);
/* 1 when the env requested the sidecar at all (counting, manifest,
 * or load-failed); 0 when disabled. Census dump gates on this so
 * the OFF path prints zero sidecar lines. */
int ac4_astc_sidecar_requested(void);
void ac4_astc_sidecar_stats(Ac4AstcSidecarStats *out);
/* One summary line to stderr; silent when disabled. */
void ac4_astc_sidecar_stats_dump(void);
void ac4_astc_sidecar_shutdown(void); /* test / teardown */

/* Create-hook decision. Called from metal_forward_create for
 * BC1/BC2/BC3 creates (DXGI 71/74/77) after guest subs are
 * gathered. Hashes the tight BC chain, looks it up, logs + counts.
 * decide_create is the phase 36 dry-run form: it NEVER hands out
 * a payload, even with AC4_ASTC_UPLOAD=1 (hit = suppressed).
 * prepare_create is the phase 39 form the hook uses: on
 * AC4_ASTC_DECIDE_HIT_UPLOAD, out owns the ASTC subs/blob and the
 * caller creates with out->mtl_format as the override, then frees
 * with ac4_astc_sidecar_free_upload. In every other outcome out is
 * zeroed and the caller runs the exact prior create with guest
 * subs and astc_mtl_format_override still 0.
 * fnv_out/mtl_out (either may be NULL) get the chain hash and the
 * would-override MTL format (policy, or the manifest entry's on
 * a hit) when hashing succeeded, else 0. Disabled = no counters,
 * no log lines. */
enum {
    AC4_ASTC_DECIDE_DISABLED = 0, /* env off: exact prior path */
    AC4_ASTC_DECIDE_MISS = 1,     /* hashed, no payload: fallback */
    AC4_ASTC_DECIDE_HIT_DRYRUN = 2, /* payload present, suppressed */
    AC4_ASTC_DECIDE_NO_SUBS = 3,  /* BC create, no initial data */
    AC4_ASTC_DECIDE_INCOMPLETE = 4, /* nsubs != mips*slices */
    AC4_ASTC_DECIDE_HASH_FAIL = 5,  /* geometry/pitch rejected */
    AC4_ASTC_DECIDE_NOT_BC = 6,     /* fmt not 71/74/77 */
    AC4_ASTC_DECIDE_HIT_UPLOAD = 7, /* validated hit: upload out */
    AC4_ASTC_DECIDE_HIT_REJECT = 8  /* hit, subs invalid: fallback */
};
typedef struct {
    Ac4TexSubInit *subs; /* malloc'd array, points into blob */
    uint32_t nsubs;      /* == mips*slices on HIT_UPLOAD */
    uint32_t mtl_format; /* AC4_MTL_ASTC_* LDR override */
    void *blob;          /* malloc'd ASTC chain, caller frees via
                            ac4_astc_sidecar_free_upload after create */
    uint64_t fnv, bytes; /* chain hash / total ASTC bytes */
} Ac4AstcUpload;
int ac4_astc_sidecar_prepare_create(uint32_t dxgi_fmt, uint32_t w,
                                    uint32_t h, uint32_t mips,
                                    uint32_t slices,
                                    const Ac4TexSubInit *subs,
                                    uint32_t nsubs,
                                    Ac4AstcUpload *out);
void ac4_astc_sidecar_free_upload(Ac4AstcUpload *up);
int ac4_astc_sidecar_decide_create(uint32_t dxgi_fmt, uint32_t w,
                                   uint32_t h, uint32_t mips,
                                   uint32_t slices,
                                   const Ac4TexSubInit *subs,
                                   uint32_t nsubs,
                                   uint64_t *fnv_out,
                                   uint32_t *mtl_out);

/* Hash tight BC chain bytes from guest subresources. subs are D3D
 * order (slice-major, mip-minor); row_pitch may exceed tight row
 * bytes (padding is skipped, never hashed). Returns 0 ok,
 * -1 on geometry/nsubs mismatch (caller treats as miss + log). */
int ac4_astc_hash_bc_subs(uint32_t dxgi_fmt, uint32_t w, uint32_t h,
                          uint32_t mips, uint32_t slices,
                          const Ac4TexSubInit *subs, uint32_t nsubs,
                          uint64_t *fnv_out);

/* Exact ASTC chain bytes for dims/block, 0 on bad geometry. */
uint32_t ac4_astc_chain_bytes(uint32_t w, uint32_t h, uint32_t mips,
                              uint32_t slices, uint32_t block_w,
                              uint32_t block_h);

/* Lookup by hash; verifies dxgi/w/h/mips/slices against the entry
 * (mismatch = miss, never substitute). On hit: mallocs the blob,
 * fills subs_out[0..slices*mips) pointing into it (tight ASTC row
 * pitches), sets *mtl_format_out (AC4_MTL_ASTC_*) and *blob_out
 * (caller frees with ac4_astc_sidecar_free_blob after create).
 * Returns 1 hit, 0 miss/disabled, -1 error (also a miss). */
int ac4_astc_sidecar_lookup(uint64_t fnv, uint32_t dxgi_fmt,
                            uint32_t w, uint32_t h, uint32_t mips,
                            uint32_t slices,
                            Ac4TexSubInit *subs_out, uint32_t max_subs,
                            uint32_t *nsubs_out,
                            uint32_t *mtl_format_out, void **blob_out);
void ac4_astc_sidecar_free_blob(void *blob);
/* Phase115 whole-game first-launch texture build: validate
 * EVERY sidecar entry geometry and read every blob byte
 * (checksum, page-in from disk) in batches with progress,
 * resumable from start_idx. Returns entries validated from
 * start_idx, -1 if no manifest. bad/bytes totals out. */
int ac4_astc_sidecar_prewarm(uint32_t start_idx,
    void (*progress)(float, void *), void *ctx,
    uint32_t *total_out, uint64_t *bytes_out, uint32_t *bad_out);
/* Phase116: entry idx + full blob for real MTLTexture upload. */
int ac4_astc_sidecar_entry(uint32_t idx, Ac4AstcEntry *out,
                           void **blob_out, uint32_t *total_out);

/* MTL ASTC LDR format id for a block size, 0 if not wired.
 * 4x4/5x5/6x6/8x8 ids verified phase 39 (metal_backend.h);
 * the Apple TU static_asserts them against the SDK enum names. */
uint32_t ac4_metal_astc_format_for_block(uint32_t block_w,
                                         uint32_t block_h);

#ifdef __cplusplus
}
#endif
#endif
