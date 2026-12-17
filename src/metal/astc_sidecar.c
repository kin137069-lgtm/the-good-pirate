/* AC4 ASTC sidecar runtime lookup (phase 35; create hook phase 36).
 * See astc_sidecar.h. Portable C, no Apple headers. Default OFF via
 * env; a load failure degrades to miss+placeholder, never to
 * uploading BC on A13. Phase 36 is dry-run: decide_create counts
 * the would-override decision and never uploads anything. */
#include "astc_sidecar.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AC4_FNV_BASIS 1469598103934665603ull
#define AC4_FNV_PRIME 1099511628211ull

static Ac4AstcEntry *g_entries;
static uint32_t g_count;
static FILE *g_file;
static int g_state; /* 0 uninit, 1 manifest, 2 disabled, 3 failed,
                       4 counting-only dry-run (env = "1") */
static Ac4AstcSidecarStats g_stats;

static uint32_t rd32(const unsigned char *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

int ac4_astc_sidecar_init_from_env(void) {
    if (g_state)
        return (g_state == 1 || g_state == 4) ? 1
               : g_state == 2 ? 0 : -1;
    const char *path = getenv("AC4_ASTC_SIDECAR");
    if (!path || !*path || !strcmp(path, "0")) {
        g_state = 2; return 0;
    }
    if (!strcmp(path, "1")) { /* counting-only: no manifest exists */
        g_state = 4; g_stats.enabled = 1; g_stats.counting_only = 1;
        fprintf(stderr, "[astc-sidecar] enabled counting-only "
                "dry-run (AC4_ASTC_SIDECAR=1, no manifest/payloads; "
                "would-override counted, never uploaded)\n");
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
    fprintf(stderr, "[astc-sidecar] enabled: %u entries from %s\n",
            g_count, path);
    return 1;
}

int ac4_astc_sidecar_enabled(void) {
    return ac4_astc_sidecar_init_from_env() == 1;
}

int ac4_astc_sidecar_requested(void) {
    ac4_astc_sidecar_init_from_env();
    return g_state != 2;
}

void ac4_astc_sidecar_stats(Ac4AstcSidecarStats *out) {
    if (out) *out = g_stats;
}

void ac4_astc_sidecar_stats_dump(void) {
    if (!ac4_astc_sidecar_requested()) return; /* OFF: zero lines */
    fprintf(stderr, "[astc-sidecar] summary enabled=%d counting=%d "
            "load_failed=%d entries=%u bc_creates=%llu hashed=%llu "
            "hash_fail=%llu no_subs=%llu incomplete=%llu hits=%llu "
            "misses=%llu dim_mismatch=%llu would_override=%llu "
            "(bc1=%llu bc2=%llu bc3=%llu) override_suppressed=%llu "
            "fallback=%llu\n",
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
            (unsigned long long)g_stats.fallback);
}

void ac4_astc_sidecar_shutdown(void) {
    free(g_entries); g_entries = NULL; g_count = 0;
    if (g_file) fclose(g_file);
    g_file = NULL; g_state = 0;
    memset(&g_stats, 0, sizeof g_stats);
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
    if (!bb || !w || !h || !mips || !slices || !subs || !fnv_out ||
        nsubs != mips * slices)
        return -1;
    uint64_t hash = AC4_FNV_BASIS;
    g_stats.hash_calls++;
    for (uint32_t s = 0; s < slices; s++)
        for (uint32_t m = 0; m < mips; m++) {
            const Ac4TexSubInit *sub = &subs[s * mips + m];
            uint32_t mw = w >> m ? w >> m : 1;
            uint32_t mh = h >> m ? h >> m : 1;
            uint32_t row = ((mw + 3) / 4) * bb;
            uint32_t rows = (mh + 3) / 4;
            uint32_t pitch = sub->row_pitch ? sub->row_pitch : row;
            if (!sub->data || pitch < row ||
                sub->bytes < (size_t)row * rows)
                return -1;
            const unsigned char *p = sub->data;
            for (uint32_t r = 0; r < rows; r++) {
                const unsigned char *rp = p + (size_t)r * pitch;
                for (uint32_t i = 0; i < row; i++) {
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
    for (uint32_t m = 0; m < mips; m++) {
        uint32_t mw = w >> m ? w >> m : 1;
        uint32_t mh = h >> m ? h >> m : 1;
        total += (uint64_t)((mw + block_w - 1) / block_w) *
                 ((mh + block_h - 1) / block_h) * 16;
    }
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
    if (g_state != 1) { g_stats.misses++; return 0; }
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
    if (!e) { g_stats.misses++; return 0; }
    if (e->dxgi_fmt != dxgi_fmt || e->w != w || e->h != h ||
        e->mips != mips || e->slices != slices) {
        g_stats.misses++; g_stats.dim_mismatch++;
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
        max_subs < mips * slices || !blob_out) {
        g_stats.misses++;
        return -1;
    }
    void *blob = malloc(e->blob_bytes ? e->blob_bytes : 1);
    if (!blob) { g_stats.misses++; return -1; }
    if (fseek(g_file, (long)e->blob_off, SEEK_SET) != 0 ||
        fread(blob, 1, e->blob_bytes, g_file) != e->blob_bytes) {
        free(blob); g_stats.misses++;
        return -1;
    }
    unsigned char *p = blob;
    uint32_t n = 0;
    for (uint32_t s = 0; s < slices; s++)
        for (uint32_t m = 0; m < mips; m++) {
            uint32_t mw = w >> m ? w >> m : 1;
            uint32_t mh = h >> m ? h >> m : 1;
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
    g_stats.hits++;
    return 1;
}

void ac4_astc_sidecar_free_blob(void *blob) { free(blob); }

/* Policy block for a BC format (phase34/35): BC1 -> ASTC 6x6
 * (incl. normals; 5x5 fallback id unverified, not used), BC2/BC3
 * -> ASTC 4x4 byte-neutral. 0 = not a hooked BC format. */
static uint32_t policy_mtl(uint32_t dxgi_fmt) {
    switch (dxgi_fmt) {
    case 71: return AC4_MTL_ASTC_6x6;
    case 74: case 77: return AC4_MTL_ASTC_4x4;
    default: return 0;
    }
}

int ac4_astc_sidecar_decide_create(uint32_t dxgi_fmt, uint32_t w,
                                   uint32_t h, uint32_t mips,
                                   uint32_t slices,
                                   const Ac4TexSubInit *subs,
                                   uint32_t nsubs,
                                   uint64_t *fnv_out,
                                   uint32_t *mtl_out) {
    if (fnv_out) *fnv_out = 0;
    if (mtl_out) *mtl_out = 0;
    ac4_astc_sidecar_init_from_env();
    if (g_state == 2) return AC4_ASTC_DECIDE_DISABLED;
    uint32_t mtl = policy_mtl(dxgi_fmt);
    if (!mtl) return AC4_ASTC_DECIDE_NOT_BC;
    g_stats.bc_creates++;
    g_stats.fallback++; /* dry-run: every BC create falls back */
    const char *why = NULL;
    int rc;
    uint64_t fnv = 0;
    if (!nsubs || !subs) {
        g_stats.no_subs++; why = "no-subs";
        rc = AC4_ASTC_DECIDE_NO_SUBS;
    } else if (nsubs != mips * slices) {
        g_stats.incomplete++; why = "incomplete-subs";
        rc = AC4_ASTC_DECIDE_INCOMPLETE;
    } else if (ac4_astc_hash_bc_subs(dxgi_fmt, w, h, mips, slices,
                                     subs, nsubs, &fnv) != 0) {
        g_stats.hash_fail++; why = "hash-fail";
        rc = AC4_ASTC_DECIDE_HASH_FAIL;
    } else {
        g_stats.hashed++;
        g_stats.would_override++;
        if (dxgi_fmt == 71) g_stats.would_bc1++;
        else if (dxgi_fmt == 74) g_stats.would_bc2++;
        else g_stats.would_bc3++;
        /* Lookup for real (manifest) or honest miss (counting /
         * load-failed). A hit's blob is freed here, unuploaded:
         * phase 36 must not fake an ASTC upload. */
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
            g_stats.override_suppressed++;
            mtl = hit_mtl;
            why = "hit-dryrun-suppressed";
            rc = AC4_ASTC_DECIDE_HIT_DRYRUN;
        } else {
            if (!astc_subs) g_stats.misses++;
            why = "miss";
            rc = AC4_ASTC_DECIDE_MISS;
        }
        ac4_astc_sidecar_free_blob(blob);
        free(astc_subs);
        if (fnv_out) *fnv_out = fnv;
        if (mtl_out) *mtl_out = mtl;
    }
    fprintf(stderr, "[astc-sidecar] decide bc#%llu fmt=%u %ux%u "
            "mips=%u slices=%u nsubs=%u fnv=%016llx lookup=%s "
            "would_override_mtl=%u action=fallback-prior-path "
            "dryrun=1\n",
            (unsigned long long)g_stats.bc_creates, dxgi_fmt, w, h,
            mips, slices, nsubs, (unsigned long long)fnv, why,
            (rc == AC4_ASTC_DECIDE_MISS ||
             rc == AC4_ASTC_DECIDE_HIT_DRYRUN) ? mtl : 0);
    return rc;
}
