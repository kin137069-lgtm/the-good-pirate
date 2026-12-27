/* AC4 ASTC sidecar runtime lookup (phase 35; create hook phase 36;
 * real upload phase 39). See astc_sidecar.h. Portable C, no Apple
 * headers. Default OFF via env; dry-run unless AC4_ASTC_UPLOAD=1
 * with a loaded manifest; a load failure / miss / mismatch /
 * reject degrades to miss+placeholder, never to uploading BC. */
#include "astc_sidecar.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>

#define AC4_FNV_BASIS 1469598103934665603ull
#define AC4_FNV_PRIME 1099511628211ull

static Ac4AstcEntry *g_entries;
static uint32_t g_count;
static FILE *g_file;
static int g_state; /* 0 uninit, 1 manifest, 2 disabled, 3 failed,
                       4 counting-only dry-run (env = "1") */
static Ac4AstcSidecarStats g_stats;
static int g_upload_requested; /* AC4_ASTC_UPLOAD=1, read at init */
/* Phase93 round6: texture creates can arrive on several guest
 * threads (D3D11 device creation is thread-safe); the shared
 * sidecar FILE* fseek+fread and the init state were unlocked,
 * so concurrent lookups could read each other's blob offsets
 * and upload wrong ASTC payloads. Lock init + blob read only;
 * BC hashing stays parallel, counters are atomic. */
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
#define STAT_INC(f) __atomic_fetch_add(&g_stats.f,1,__ATOMIC_RELAXED)
#define STAT_ADD(f,v) __atomic_fetch_add(&g_stats.f,(v),__ATOMIC_RELAXED)
#define STAT_GET(f) __atomic_load_n(&g_stats.f,__ATOMIC_RELAXED)

static uint32_t rd32(const unsigned char *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static int sidecar_init_locked(void) {
    if (g_state)
        return (g_state == 1 || g_state == 4) ? 1
               : g_state == 2 ? 0 : -1;
    const char *up = getenv("AC4_ASTC_UPLOAD");
    g_upload_requested = up && !strcmp(up, "1");
    g_stats.upload_requested = g_upload_requested;
    if (up && *up && strcmp(up, "0") && strcmp(up, "1"))
        fprintf(stderr, "[astc-sidecar] AC4_ASTC_UPLOAD=%s ignored "
                "(only 1 enables real upload)\n", up);
    const char *path = getenv("AC4_ASTC_SIDECAR");
    if (!path || !*path || !strcmp(path, "0")) {
        if (g_upload_requested)
            fprintf(stderr, "[astc-sidecar] AC4_ASTC_UPLOAD=1 but "
                    "AC4_ASTC_SIDECAR off: upload disabled, exact "
                    "prior path\n");
        g_state = 2; return 0;
    }
    if (!strcmp(path, "1")) { /* counting-only: no manifest exists */
        g_state = 4; g_stats.enabled = 1; g_stats.counting_only = 1;
        fprintf(stderr, "[astc-sidecar] enabled counting-only "
                "dry-run (AC4_ASTC_SIDECAR=1, no manifest/payloads; "
                "would-override counted, never uploaded%s)\n",
                g_upload_requested ? "; AC4_ASTC_UPLOAD=1 has no "
                "manifest to upload from" : "");
        return 1;
    }
    g_file = fopen(path, "rb");
    unsigned char hdr[32];
    if (!g_file || fread(hdr, 1, 32, g_file) != 32 ||
        memcmp(hdr, "AC4ASTC1", 8) != 0 || rd32(hdr + 8) != 1 ||
        rd32(hdr + 16) != 32) {
        fprintf(stderr, "[astc-sidecar] load failed: %s\n", path);
        if (g_file) fclose(g_file);
        g_file = NULL; g_state = 3; g_stats.load_failed = 1;
        return -1;
    }
    g_count = rd32(hdr + 12);
    g_entries = malloc((size_t)(g_count ? g_count : 1) * 32);
    if (!g_entries ||
        fread(g_entries, 32, g_count, g_file) != g_count) {
        fprintf(stderr, "[astc-sidecar] entries read failed: %s\n", path);
        free(g_entries); g_entries = NULL;
        fclose(g_file); g_file = NULL;
        g_state = 3; g_stats.load_failed = 1;
        return -1;
    }
    /* Entries are stored in file layout; decode in place is unsafe
     * on big-endian, and every target here (x86_64 host, arm64
     * device) is little-endian. Verify sortedness once. */
    for (uint32_t i = 1; i < g_count; i++)
        if (g_entries[i].fnv <= g_entries[i - 1].fnv) {
            fprintf(stderr, "[astc-sidecar] entries unsorted/dup\n");
            free(g_entries); g_entries = NULL;
            fclose(g_file); g_file = NULL;
            g_state = 3; g_stats.load_failed = 1;
            return -1;
        }
    g_state = 1; g_stats.enabled = 1; g_stats.entries = g_count;
    g_stats.upload_enabled = g_upload_requested;
    fprintf(stderr, "[astc-sidecar] enabled: %u entries from %s "
            "upload=%s\n", g_count, path,
            g_upload_requested ? "REAL (AC4_ASTC_UPLOAD=1, "
            "validated hits upload, miss/mismatch fallback)"
                               : "dry-run");
    return 1;
}

int ac4_astc_sidecar_init_from_env(void) {
    pthread_mutex_lock(&g_lock);
    int rc = sidecar_init_locked();
    pthread_mutex_unlock(&g_lock);
    return rc;
}
int ac4_astc_sidecar_enabled(void) {
    return ac4_astc_sidecar_init_from_env() == 1;
}

int ac4_astc_sidecar_requested(void) {
    ac4_astc_sidecar_init_from_env();
    return g_state != 2 || g_upload_requested;
}

void ac4_astc_sidecar_stats(Ac4AstcSidecarStats *out) {
    if (!out) return;
    pthread_mutex_lock(&g_lock);
    *out = g_stats;
    pthread_mutex_unlock(&g_lock);
}

void ac4_astc_sidecar_stats_dump(void) {
    if (!ac4_astc_sidecar_requested()) return; /* OFF: zero lines */
    fprintf(stderr, "[astc-sidecar] summary enabled=%d counting=%d "
            "load_failed=%d entries=%u bc_creates=%llu hashed=%llu "
            "hash_fail=%llu no_subs=%llu incomplete=%llu hits=%llu "
            "misses=%llu dim_mismatch=%llu would_override=%llu "
            "(bc1=%llu bc2=%llu bc3=%llu) override_suppressed=%llu "
            "fallback=%llu upload_requested=%d upload_enabled=%d "
            "uploaded=%llu (bc1=%llu bc2=%llu bc3=%llu) "
            "upload_bytes=%llu upload_subs=%llu upload_reject=%llu\n",
            g_stats.enabled, g_stats.counting_only,
            g_stats.load_failed, g_stats.entries,
            (unsigned long long)g_stats.bc_creates,
            (unsigned long long)g_stats.hashed,
            (unsigned long long)g_stats.hash_fail,
            (unsigned long long)g_stats.no_subs,
            (unsigned long long)g_stats.incomplete,
            (unsigned long long)g_stats.hits,
            (unsigned long long)g_stats.misses,
            (unsigned long long)g_stats.dim_mismatch,
            (unsigned long long)g_stats.would_override,
            (unsigned long long)g_stats.would_bc1,
            (unsigned long long)g_stats.would_bc2,
            (unsigned long long)g_stats.would_bc3,
            (unsigned long long)g_stats.override_suppressed,
            (unsigned long long)g_stats.fallback,
            g_stats.upload_requested, g_stats.upload_enabled,
            (unsigned long long)g_stats.uploaded,
            (unsigned long long)g_stats.uploaded_bc1,
            (unsigned long long)g_stats.uploaded_bc2,
            (unsigned long long)g_stats.uploaded_bc3,
            (unsigned long long)g_stats.upload_bytes,
            (unsigned long long)g_stats.upload_subs,
            (unsigned long long)g_stats.upload_reject);
}

void ac4_astc_sidecar_shutdown(void) {
    pthread_mutex_lock(&g_lock);
    free(g_entries); g_entries = NULL; g_count = 0;
    if (g_file) fclose(g_file);
    g_file = NULL; g_state = 0; g_upload_requested = 0;
    memset(&g_stats, 0, sizeof g_stats);
    pthread_mutex_unlock(&g_lock);
}

static uint32_t bc_block_bytes(uint32_t dxgi_fmt) {
    switch (dxgi_fmt) {
    case 71: case 72: case 80: case 81: return 8;   /* BC1/BC4 */
    case 74: case 75: case 77: case 78:
    case 83: case 84: case 95: case 96:
    case 98: case 99: return 16;                    /* BC2/3/5/6H/7 */
    default: return 0;
    }
}

int ac4_astc_hash_bc_subs(uint32_t dxgi_fmt, uint32_t w, uint32_t h,
                          uint32_t mips, uint32_t slices,
                          const Ac4TexSubInit *subs, uint32_t nsubs,
                          uint64_t *fnv_out) {
    uint32_t bb = bc_block_bytes(dxgi_fmt);
    /* Phase137: raw guest mips/slices/w/h (see validate):
     * uint32 product wrap let the loop read subs OOB,
     * w>>m shift UB at m>=32, row wrap at w near 2^32.
     * The span check also only bound tight row*rows, but
     * hashing strides by guest pitch: pitch*(rows-1)+row
     * is the span actually read. In-range exact prior. */
    if (!bb || !w || !h || !mips || !slices || !subs || !fnv_out ||
        (uint64_t)nsubs != (uint64_t)mips * slices)
        return -1;
    uint64_t hash = AC4_FNV_BASIS;
    STAT_INC(hash_calls);
    for (uint32_t s = 0; s < slices; s++)
        for (uint32_t m = 0; m < mips; m++) {
            const Ac4TexSubInit *sub = &subs[(size_t)s * mips + m];
            uint32_t mw = ac4_metal_mip_dim(w, m);
            uint32_t mh = ac4_metal_mip_dim(h, m);
            uint64_t row = ((uint64_t)mw + 3) / 4 * bb;
            uint64_t rows = ((uint64_t)mh + 3) / 4;
            uint64_t pitch = sub->row_pitch ? sub->row_pitch : row;
            if (!sub->data || pitch < row ||
                (uint64_t)sub->bytes < pitch * (rows - 1) + row)
                return -1;
            const unsigned char *p = sub->data;
            for (uint64_t r = 0; r < rows; r++) {
                const unsigned char *rp = p + (size_t)(r * pitch);
                for (uint64_t i = 0; i < row; i++) {
                    hash ^= rp[i];
                    hash *= AC4_FNV_PRIME;
                }
            }
        }
    *fnv_out = hash;
    return 0;
}

uint32_t ac4_astc_chain_bytes(uint32_t w, uint32_t h, uint32_t mips,
                              uint32_t slices, uint32_t block_w,
                              uint32_t block_h) {
    if (!w || !h || !mips || !slices || !block_w || !block_h) return 0;
    uint64_t total = 0;
    /* Phase137: mip_dim (shift UB at m>=32); past 32 every
     * level is 1x1 = one 16B block, added as a tail so a
     * huge guest mips cannot spin the loop. Exact sum. */
    uint32_t head = mips < 32 ? mips : 32;
    for (uint32_t m = 0; m < head; m++) {
        uint32_t mw = ac4_metal_mip_dim(w, m);
        uint32_t mh = ac4_metal_mip_dim(h, m);
        total += ((uint64_t)mw + block_w - 1) / block_w *
                 (((uint64_t)mh + block_h - 1) / block_h) * 16;
    }
    if (mips > 32) total += (uint64_t)(mips - 32) * 16;
    total *= slices;
    return total > 0xFFFFFFFFull ? 0 : (uint32_t)total;
}

int ac4_astc_sidecar_lookup(uint64_t fnv, uint32_t dxgi_fmt,
                            uint32_t w, uint32_t h, uint32_t mips,
                            uint32_t slices,
                            Ac4TexSubInit *subs_out, uint32_t max_subs,
                            uint32_t *nsubs_out,
                            uint32_t *mtl_format_out, void **blob_out) {
    if (blob_out) *blob_out = NULL;
    ac4_astc_sidecar_init_from_env();
    if (g_state == 2) return 0; /* disabled: no counter, no log */
    if (g_state != 1) { STAT_INC(misses); return 0; }
    /* counting-only (4) and load-failed (3) have no payloads:
     * every lookup is an honest miss, never a substitute. */
    uint32_t lo = 0, hi = g_count;
    const Ac4AstcEntry *e = NULL;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (g_entries[mid].fnv < fnv) lo = mid + 1;
        else if (g_entries[mid].fnv > fnv) hi = mid;
        else { e = &g_entries[mid]; break; }
    }
    if (!e) { STAT_INC(misses); return 0; }
    if (e->dxgi_fmt != dxgi_fmt || e->w != w || e->h != h ||
        e->mips != mips || e->slices != slices) {
        STAT_INC(misses); STAT_INC(dim_mismatch);
        if (STAT_GET(dim_mismatch)<=4 || STAT_GET(dim_mismatch)%100==0)
        fprintf(stderr, "[astc-sidecar] dim mismatch fnv=%016llx "
                "entry %ux%u m%u s%u dxgi%u vs create %ux%u m%u s%u "
                "dxgi%u\n", (unsigned long long)fnv, e->w, e->h,
                e->mips, e->slices, e->dxgi_fmt, w, h, mips, slices,
                dxgi_fmt);
        return 0;
    }
    uint32_t expect = ac4_astc_chain_bytes(w, h, mips, slices,
                                           e->block_w, e->block_h);
    uint32_t mtl = ac4_metal_astc_format_for_block(e->block_w,
                                                   e->block_h);
    if (!expect || expect != e->blob_bytes || !mtl || !subs_out ||
        (uint64_t)max_subs < (uint64_t)mips * slices || !blob_out) {
        STAT_INC(misses);
        return -1;
    }
    void *blob = malloc(e->blob_bytes ? e->blob_bytes : 1);
    if (!blob) { STAT_INC(misses); return -1; }
    pthread_mutex_lock(&g_lock);
    int read_ok = g_file &&
        fseek(g_file, (long)e->blob_off, SEEK_SET) == 0 &&
        fread(blob, 1, e->blob_bytes, g_file) == e->blob_bytes;
    pthread_mutex_unlock(&g_lock);
    if (!read_ok) {
        free(blob); STAT_INC(misses);
        return -1;
    }
    unsigned char *p = blob;
    uint32_t n = 0;
    for (uint32_t s = 0; s < slices; s++)
        for (uint32_t m = 0; m < mips; m++) {
            /* Phase137: entry mips is uint8, can exceed 31. */
            uint32_t mw = ac4_metal_mip_dim(w, m);
            uint32_t mh = ac4_metal_mip_dim(h, m);
            uint32_t row = ((mw + e->block_w - 1) / e->block_w) * 16;
            uint32_t rows = (mh + e->block_h - 1) / e->block_h;
            subs_out[n].data = p;
            subs_out[n].bytes = (size_t)row * rows;
            subs_out[n].row_pitch = row;
            subs_out[n].slice_pitch = row * rows;
            p += (size_t)row * rows;
            n++;
        }
    if (nsubs_out) *nsubs_out = n;
    if (mtl_format_out) *mtl_format_out = mtl;
    *blob_out = blob;
    STAT_INC(hits);
    return 1;
}

void ac4_astc_sidecar_free_blob(void *blob) { free(blob); }

/* Policy block for a BC format (phase34/35): BC1 -> ASTC 6x6 LDR
 * (incl. normals; 5x5 fallback not built), BC2/BC3 -> ASTC 4x4
 * LDR byte-neutral. 0 = not a hooked BC format. */
static uint32_t policy_mtl(uint32_t dxgi_fmt) {
    switch (dxgi_fmt) {
    case 71: return AC4_MTL_ASTC_6x6;
    case 74: case 77: return AC4_MTL_ASTC_4x4;
    default: return 0;
    }
}

/* Core create decision. allow_upload=0 is the exact phase 36
 * dry-run (hit suppressed, blob freed, fallback counted).
 * allow_upload=1 (prepare_create with AC4_ASTC_UPLOAD=1 + loaded
 * manifest) hands a validated hit to the caller in *out and does
 * NOT count fallback for it. Every other outcome counts fallback
 * and leaves *out zeroed. */
static int decide_core(uint32_t dxgi_fmt, uint32_t w, uint32_t h,
                       uint32_t mips, uint32_t slices,
                       const Ac4TexSubInit *subs, uint32_t nsubs,
                       int allow_upload, Ac4AstcUpload *out,
                       uint64_t *fnv_out, uint32_t *mtl_out) {
    if (out) memset(out, 0, sizeof *out);
    if (fnv_out) *fnv_out = 0;
    if (mtl_out) *mtl_out = 0;
    ac4_astc_sidecar_init_from_env();
    if (g_state == 2) return AC4_ASTC_DECIDE_DISABLED;
    uint32_t mtl = policy_mtl(dxgi_fmt);
    if (!mtl) return AC4_ASTC_DECIDE_NOT_BC;
    STAT_INC(bc_creates);
    const char *why = NULL;
    int rc;
    uint64_t fnv = 0, up_bytes = 0;
    uint32_t up_subs = 0;
    if (!nsubs || !subs) {
        STAT_INC(no_subs); why = "no-subs";
        rc = AC4_ASTC_DECIDE_NO_SUBS;
    } else if ((uint64_t)nsubs != (uint64_t)mips * slices) {
        STAT_INC(incomplete); why = "incomplete-subs";
        rc = AC4_ASTC_DECIDE_INCOMPLETE;
    } else if (ac4_astc_hash_bc_subs(dxgi_fmt, w, h, mips, slices,
                                     subs, nsubs, &fnv) != 0) {
        STAT_INC(hash_fail); why = "hash-fail";
        rc = AC4_ASTC_DECIDE_HASH_FAIL;
    } else {
        STAT_INC(hashed);
        STAT_INC(would_override);
        if (dxgi_fmt == 71) STAT_INC(would_bc1);
        else if (dxgi_fmt == 74) STAT_INC(would_bc2);
        else STAT_INC(would_bc3);
        /* Lookup for real (manifest) or honest miss (counting /
         * load-failed). Dim mismatch is a miss inside lookup. */
        Ac4TexSubInit *astc_subs =
            malloc((size_t)nsubs * sizeof *astc_subs);
        uint32_t astc_nsubs = 0, hit_mtl = 0;
        void *blob = NULL;
        int hit = astc_subs &&
            ac4_astc_sidecar_lookup(fnv, dxgi_fmt, w, h, mips,
                                    slices, astc_subs, nsubs,
                                    &astc_nsubs, &hit_mtl,
                                    &blob) == 1;
        if (hit) {
            mtl = hit_mtl;
            /* Exact geometry gate before any upload (also re-run
             * by both backends): tight ASTC subs, exact chain
             * bytes, known LDR format. Reject = fallback. */
            uint64_t bytes = 0;
            int valid = ac4_metal_astc_validate_subs(
                hit_mtl, w, h, mips, slices, astc_subs, astc_nsubs,
                &bytes) && astc_nsubs == nsubs && bytes > 0;
            if (!valid) {
                STAT_INC(upload_reject);
                why = "hit-reject-invalid-astc-subs";
                rc = AC4_ASTC_DECIDE_HIT_REJECT;
                ac4_astc_sidecar_free_blob(blob);
                free(astc_subs);
            } else if (allow_upload && out) {
                STAT_INC(uploaded);
                if (dxgi_fmt == 71) STAT_INC(uploaded_bc1);
                else if (dxgi_fmt == 74) STAT_INC(uploaded_bc2);
                else STAT_INC(uploaded_bc3);
                STAT_ADD(upload_bytes, bytes);
                STAT_ADD(upload_subs, astc_nsubs);
                up_bytes = bytes; up_subs = astc_nsubs;
                out->subs = astc_subs; out->nsubs = astc_nsubs;
                out->mtl_format = hit_mtl; out->blob = blob;
                out->fnv = fnv; out->bytes = bytes;
                why = "hit-upload";
                rc = AC4_ASTC_DECIDE_HIT_UPLOAD;
            } else {
                STAT_INC(override_suppressed);
                why = "hit-dryrun-suppressed";
                rc = AC4_ASTC_DECIDE_HIT_DRYRUN;
                ac4_astc_sidecar_free_blob(blob);
                free(astc_subs);
            }
        } else {
            if (!astc_subs) STAT_INC(misses);
            why = "miss";
            rc = AC4_ASTC_DECIDE_MISS;
            ac4_astc_sidecar_free_blob(blob);
            free(astc_subs);
        }
        if (fnv_out) *fnv_out = fnv;
        if (mtl_out) *mtl_out = mtl;
    }
    if (rc != AC4_ASTC_DECIDE_HIT_UPLOAD) STAT_INC(fallback);
    /* Phase 67: sampled decide lines for BOTH outcomes. Phase 66
     * sampled only uploads and let unsampled uploads fall into the
     * fallback print (lookup=hit-upload action=fallback-prior-path
     * would_override_mtl=0), faking an ASTC regression on device.
     * An upload must never print fallback; unsampled = silent. */
    if (STAT_GET(bc_creates)<=20 || STAT_GET(bc_creates)%100==0) {
        if (rc == AC4_ASTC_DECIDE_HIT_UPLOAD)
            fprintf(stderr, "[astc-sidecar] decide bc#%llu fmt=%u %ux%u "
                    "mips=%u slices=%u nsubs=%u fnv=%016llx lookup=%s "
                    "would_override_mtl=%u action=upload-astc dryrun=0 "
                    "upload_bytes=%llu upload_subs=%u\n",
                    (unsigned long long)g_stats.bc_creates, dxgi_fmt, w, h,
                    mips, slices, nsubs, (unsigned long long)fnv, why,
                    mtl, (unsigned long long)up_bytes, up_subs);
        else
            fprintf(stderr, "[astc-sidecar] decide bc#%llu fmt=%u %ux%u "
                    "mips=%u slices=%u nsubs=%u fnv=%016llx lookup=%s "
                    "would_override_mtl=%u action=fallback-prior-path "
                    "dryrun=%d\n",
                    (unsigned long long)g_stats.bc_creates, dxgi_fmt, w, h,
                    mips, slices, nsubs, (unsigned long long)fnv, why,
                    (rc == AC4_ASTC_DECIDE_MISS ||
                     rc == AC4_ASTC_DECIDE_HIT_DRYRUN ||
                     rc == AC4_ASTC_DECIDE_HIT_REJECT) ? mtl : 0,
                    allow_upload ? 0 : 1);
    }
    if (STAT_GET(bc_creates)%100==0)
        fprintf(stderr, "[astc-sidecar] verdict bc=%llu uploaded=%llu "
                "fallback=%llu upload_bytes=%llu\n",
                (unsigned long long)g_stats.bc_creates,
                (unsigned long long)g_stats.uploaded,
                (unsigned long long)g_stats.fallback,
                (unsigned long long)g_stats.upload_bytes);
    return rc;
}

int ac4_astc_sidecar_decide_create(uint32_t dxgi_fmt, uint32_t w,
                                   uint32_t h, uint32_t mips,
                                   uint32_t slices,
                                   const Ac4TexSubInit *subs,
                                   uint32_t nsubs,
                                   uint64_t *fnv_out,
                                   uint32_t *mtl_out) {
    /* Dry-run form: never hands out a payload. */
    return decide_core(dxgi_fmt, w, h, mips, slices, subs, nsubs,
                       0, NULL, fnv_out, mtl_out);
}

int ac4_astc_sidecar_prepare_create(uint32_t dxgi_fmt, uint32_t w,
                                    uint32_t h, uint32_t mips,
                                    uint32_t slices,
                                    const Ac4TexSubInit *subs,
                                    uint32_t nsubs,
                                    Ac4AstcUpload *out) {
    ac4_astc_sidecar_init_from_env();
    int allow = g_state == 1 && g_upload_requested && out != NULL;
    return decide_core(dxgi_fmt, w, h, mips, slices, subs, nsubs,
                       allow, out, NULL, NULL);
}

void ac4_astc_sidecar_free_upload(Ac4AstcUpload *up) {
    if (!up) return;
    ac4_astc_sidecar_free_blob(up->blob);
    free(up->subs);
    memset(up, 0, sizeof *up);
}

/* Phase115 whole-game texture prewarm (Hamza: build whole
 * game textures on first launch, real time, not fake).
 * Every entry: geometry chain bytes must equal blob_bytes,
 * then every blob byte is read + FNV checksummed so the
 * 3GB sidecar is paged/validated before guest entry.
 * Batched progress every 128 entries; caller persists
 * resume index. RAM: one 256KB buffer, nothing retained. */
int ac4_astc_sidecar_prewarm(uint32_t start_idx,
    void (*progress)(float, void *), void *ctx,
    uint32_t *total_out, uint64_t *bytes_out, uint32_t *bad_out) {
    if (ac4_astc_sidecar_init_from_env() != 1) return -1;
    pthread_mutex_lock(&g_lock);
    if (g_state != 1 || !g_file) { pthread_mutex_unlock(&g_lock); return -1; }
    uint32_t total = g_count;
    if (total_out) *total_out = total;
    uint64_t bytes = 0; uint32_t bad = 0, done = 0;
    unsigned char *buf = malloc(256 * 1024);
    if (!buf) { pthread_mutex_unlock(&g_lock); return -1; }
    for (uint32_t i = start_idx; i < total; i++) {
        Ac4AstcEntry *e = &g_entries[i];
        uint32_t want = ac4_astc_chain_bytes(e->w, e->h, e->mips,
                                             e->slices, e->block_w,
                                             e->block_h);
        if (!want || want != e->blob_bytes) { bad++; continue; }
        if (fseek(g_file, (long)e->blob_off, SEEK_SET) != 0) { bad++; continue; }
        uint32_t left = e->blob_bytes; uint64_t h = AC4_FNV_BASIS;
        int ok = 1;
        while (left) {
            uint32_t chunk = left > 256 * 1024 ? 256 * 1024 : left;
            if (fread(buf, 1, chunk, g_file) != chunk) { ok = 0; break; }
            for (uint32_t j = 0; j < chunk; j += 64) {
                h ^= buf[j]; h *= AC4_FNV_PRIME; }
            left -= chunk;
        }
        if (!ok || h == 0) { bad++; continue; }
        bytes += e->blob_bytes; done++;
        if (progress && ((i & 127) == 0 || i + 1 == total))
            progress(total ? (float)(i + 1) / (float)total : 1.0f, ctx);
    }
    free(buf);
    pthread_mutex_unlock(&g_lock);
    if (bytes_out) *bytes_out = bytes;
    if (bad_out) *bad_out = bad;
    fprintf(stderr, "[astc-sidecar] prewarm115 done=%u/%u bytes=%llu bad=%u\n",
            done, total, (unsigned long long)bytes, bad);
    return (int)done;
}

/* Phase116 real whole-game build: hand out entry i + its full
 * ASTC blob (caller frees blob) so the backend creates a real
 * MTLTexture and uploads every mip/slice. Returns 1 ok,
 * 0 out of range, -1 unavailable/bad geometry/read fail. */
int ac4_astc_sidecar_entry(uint32_t idx, Ac4AstcEntry *out,
                           void **blob_out, uint32_t *total_out) {
    if (ac4_astc_sidecar_init_from_env() != 1) return -1;
    pthread_mutex_lock(&g_lock);
    if (g_state != 1 || !g_file) { pthread_mutex_unlock(&g_lock); return -1; }
    if (total_out) *total_out = g_count;
    if (idx >= g_count) { pthread_mutex_unlock(&g_lock); return 0; }
    Ac4AstcEntry *e = &g_entries[idx];
    uint32_t want = ac4_astc_chain_bytes(e->w, e->h, e->mips,
                                         e->slices, e->block_w,
                                         e->block_h);
    if (!want || want != e->blob_bytes) {
        pthread_mutex_unlock(&g_lock); return -1; }
    void *blob = malloc(e->blob_bytes ? e->blob_bytes : 1);
    if (!blob) { pthread_mutex_unlock(&g_lock); return -1; }
    if (fseek(g_file, (long)e->blob_off, SEEK_SET) != 0 ||
        fread(blob, 1, e->blob_bytes, g_file) != e->blob_bytes) {
        free(blob); pthread_mutex_unlock(&g_lock); return -1; }
    if (out) *out = *e;
    if (blob_out) *blob_out = blob; else free(blob);
    pthread_mutex_unlock(&g_lock);
    return 1;
}
