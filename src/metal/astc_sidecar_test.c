/* Phase35 ASTC sidecar lookup test + phase36 decide/hook test
 * (host, portable backend).
 * Build: cc -I src/metal src/metal/astc_sidecar_test.c \
 *   src/metal/astc_sidecar.c src/metal/metal_backend.c \
 *   src/metal/metal_format.c -lpthread -o /tmp/astc_sidecar_test */
#include "astc_sidecar.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void wr32(unsigned char *p, uint32_t v) {
    p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24;
}
static void wr64(unsigned char *p, uint64_t v) {
    wr32(p, (uint32_t)v); wr32(p + 4, (uint32_t)(v >> 32));
}

int main(void) {
    /* disabled by default: no env -> no load, lookup misses */
    unsetenv("AC4_ASTC_SIDECAR");
    ac4_astc_sidecar_shutdown();
    assert(ac4_astc_sidecar_init_from_env() == 0);
    assert(!ac4_astc_sidecar_enabled());

    /* synthetic BC1 chain 64x64 mips3: tight rows 128/64/32 */
    static unsigned char mip0[128 * 16], mip1[64 * 8], mip2[32 * 4];
    for (size_t i = 0; i < sizeof mip0; i++) mip0[i] = i * 7 + 1;
    for (size_t i = 0; i < sizeof mip1; i++) mip1[i] = i * 3 + 2;
    for (size_t i = 0; i < sizeof mip2; i++) mip2[i] = i + 9;
    Ac4TexSubInit tight[3] = {{mip0, sizeof mip0, 128, 0},
                              {mip1, sizeof mip1, 64, 0},
                              {mip2, sizeof mip2, 32, 0}};
    /* phase36: disabled decide = no counters, exact prior path */
    uint64_t dfnv = 9; uint32_t dmtl = 9;
    assert(ac4_astc_sidecar_decide_create(71, 64, 64, 3, 1, tight,
                                          3, &dfnv, &dmtl) ==
           AC4_ASTC_DECIDE_DISABLED);
    assert(dfnv == 0 && dmtl == 0);
    Ac4AstcSidecarStats ds; ac4_astc_sidecar_stats(&ds);
    assert(ds.bc_creates == 0 && ds.would_override == 0 &&
           ds.misses == 0 && ds.fallback == 0);
    ac4_astc_sidecar_stats_dump(); /* silent when disabled */
    uint64_t fnv_tight = 0;
    assert(ac4_astc_hash_bc_subs(71, 64, 64, 3, 1, tight, 3,
                                 &fnv_tight) == 0);
    /* padded pitch must hash identically (padding skipped) */
    static unsigned char pad0[160 * 16];
    memset(pad0, 0xEE, sizeof pad0);
    for (int r = 0; r < 16; r++) memcpy(pad0 + r * 160, mip0 + r * 128, 128);
    Ac4TexSubInit padded[3] = {{pad0, sizeof pad0, 160, 0},
                               {mip1, sizeof mip1, 64, 0},
                               {mip2, sizeof mip2, 32, 0}};
    uint64_t fnv_pad = 0;
    assert(ac4_astc_hash_bc_subs(71, 64, 64, 3, 1, padded, 3,
                                 &fnv_pad) == 0);
    assert(fnv_tight == fnv_pad);
    /* geometry mismatch rejected */
    assert(ac4_astc_hash_bc_subs(71, 64, 64, 3, 1, tight, 2,
                                 &fnv_pad) != 0);
    assert(ac4_astc_hash_bc_subs(28, 64, 64, 3, 1, tight, 3,
                                 &fnv_pad) != 0);

    /* ASTC 6x6 chain bytes: ceil(64/6)^2*16 + ceil(32/6)^2*16
     * + ceil(16/6)^2*16 = 1936 + 576 + 144 */
    assert(ac4_astc_chain_bytes(64, 64, 3, 1, 6, 6) == 2656);
    assert(ac4_metal_astc_format_for_block(6, 6) == AC4_MTL_ASTC_6x6);
    assert(ac4_metal_astc_format_for_block(4, 4) == AC4_MTL_ASTC_4x4);
    assert(ac4_metal_astc_format_for_block(5, 5) == 0); /* unverified */

    /* phase36 counting-only (env=1): hash + honest miss +
     * would-override counted, fallback always */
    setenv("AC4_ASTC_SIDECAR", "1", 1);
    ac4_astc_sidecar_shutdown();
    assert(ac4_astc_sidecar_init_from_env() == 1);
    assert(ac4_astc_sidecar_enabled() &&
           ac4_astc_sidecar_requested());
    assert(ac4_astc_sidecar_decide_create(71, 64, 64, 3, 1, tight,
                                          3, &dfnv, &dmtl) ==
           AC4_ASTC_DECIDE_MISS);
    assert(dfnv == fnv_tight && dmtl == AC4_MTL_ASTC_6x6);
    assert(ac4_astc_sidecar_decide_create(71, 64, 64, 3, 1, NULL,
                                          0, NULL, NULL) ==
           AC4_ASTC_DECIDE_NO_SUBS);
    assert(ac4_astc_sidecar_decide_create(71, 64, 64, 3, 1, tight,
                                          2, NULL, NULL) ==
           AC4_ASTC_DECIDE_INCOMPLETE);
    assert(ac4_astc_sidecar_decide_create(28, 64, 64, 3, 1, tight,
                                          3, NULL, NULL) ==
           AC4_ASTC_DECIDE_NOT_BC);
    static unsigned char bc3[256 * 16]; /* BC3 64x64 mip1 */
    memset(bc3, 0x5A, sizeof bc3);
    Ac4TexSubInit bc3sub[1] = {{bc3, sizeof bc3, 256, 0}};
    assert(ac4_astc_sidecar_decide_create(77, 64, 64, 1, 1, bc3sub,
                                          1, &dfnv, &dmtl) ==
           AC4_ASTC_DECIDE_MISS);
    assert(dmtl == AC4_MTL_ASTC_4x4); /* BC3 policy byte-neutral */
    ac4_astc_sidecar_stats(&ds);
    assert(ds.counting_only && ds.entries == 0);
    assert(ds.bc_creates == 4 && ds.hashed == 2 && ds.misses == 2 &&
           ds.hits == 0 && ds.no_subs == 1 && ds.incomplete == 1 &&
           ds.would_override == 2 && ds.would_bc1 == 1 &&
           ds.would_bc3 == 1 && ds.fallback == 4 &&
           ds.override_suppressed == 0);
    ac4_astc_sidecar_stats_dump();
    ac4_astc_sidecar_shutdown();

    /* write synthetic sidecar: 1 entry for the chain above */
    const char *path = "/tmp/ac4_astc_sidecar_test.bin";
    FILE *f = fopen(path, "wb"); assert(f);
    unsigned char hdr[32] = {0};
    memcpy(hdr, "AC4ASTC1", 8);
    wr32(hdr + 8, 1); wr32(hdr + 12, 1); wr32(hdr + 16, 32);
    wr64(hdr + 20, 64); /* blob_base */
    fwrite(hdr, 1, 32, f);
    unsigned char e[32] = {0};
    wr64(e, fnv_tight); wr64(e + 8, 64); wr32(e + 16, 2656);
    e[20] = 64; e[22] = 64; /* w,h u16 LE */
    e[24] = 3; e[25] = 1; e[26] = 6; e[27] = 6;
    e[28] = 71; /* dxgi u16 */
    fwrite(e, 1, 32, f);
    static unsigned char blob[2656];
    for (size_t i = 0; i < sizeof blob; i++) blob[i] = i * 5;
    fwrite(blob, 1, sizeof blob, f);
    fclose(f);

    setenv("AC4_ASTC_SIDECAR", path, 1);
    ac4_astc_sidecar_shutdown();
    assert(ac4_astc_sidecar_init_from_env() == 1);
    Ac4TexSubInit subs[8]; uint32_t nsubs = 0, mtl = 0; void *b = NULL;
    assert(ac4_astc_sidecar_lookup(fnv_tight, 71, 64, 64, 3, 1,
                                   subs, 8, &nsubs, &mtl, &b) == 1);
    assert(nsubs == 3 && mtl == AC4_MTL_ASTC_6x6 && b);
    assert(subs[0].bytes == 1936 && subs[0].row_pitch == 176);
    assert(subs[1].bytes == 576 && subs[2].bytes == 144);
    assert(memcmp(subs[0].data, blob, 1936) == 0);
    /* miss + dim mismatch never substitute */
    void *b2 = NULL;
    assert(ac4_astc_sidecar_lookup(fnv_tight ^ 1, 71, 64, 64, 3, 1,
                                   subs, 8, &nsubs, &mtl, &b2) == 0 && !b2);
    assert(ac4_astc_sidecar_lookup(fnv_tight, 71, 128, 64, 3, 1,
                                   subs, 8, &nsubs, &mtl, &b2) == 0 && !b2);

    /* phase36 manifest hit is DRY-RUN suppressed: counted, blob
     * freed inside decide, caller still creates with guest subs */
    assert(ac4_astc_sidecar_decide_create(71, 64, 64, 3, 1, tight,
                                          3, &dfnv, &dmtl) ==
           AC4_ASTC_DECIDE_HIT_DRYRUN);
    assert(dfnv == fnv_tight && dmtl == AC4_MTL_ASTC_6x6);

    /* portable backend: override create is NOT a placeholder;
     * plain BC create (the hook's fallback) still is */
    Ac4MetalConfig cfg = {0}; cfg.max_live_pipelines = 4; cfg.cb_ring_mb = 1;
    assert(ac4_metal_init(&cfg) == 0);
    Ac4Tex2DDesc td = {64, 64, 3, 1, 71, 1, 0, 1, 8, 0, 0, 0};
    ac4_metal_create_texture2d_subs(0x3000, &td, tight, 3);
    td.astc_mtl_format_override = mtl;
    ac4_metal_create_texture2d_subs(0x3100, &td, subs, nsubs);
    Ac4MetalStats s; ac4_metal_stats(&s);
    assert(s.astc_placeholders == 1);
    assert(s.tex_init_subs == 6);
    ac4_astc_sidecar_free_blob(b);
    Ac4AstcSidecarStats ss; ac4_astc_sidecar_stats(&ss);
    assert(ss.enabled && ss.entries == 1 && ss.hits == 2 &&
           ss.misses == 2 && ss.dim_mismatch == 1);
    assert(ss.bc_creates == 1 && ss.hashed == 1 &&
           ss.would_override == 1 && ss.would_bc1 == 1 &&
           ss.override_suppressed == 1 && ss.fallback == 1);
    ac4_metal_shutdown();
    ac4_astc_sidecar_shutdown();
    printf("astc_sidecar_test PASS\n");
    return 0;
}
