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
    unsetenv("AC4_ASTC_SIDECAR"); unsetenv("AC4_ASTC_UPLOAD");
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
    /* phase137 raw guest geometry: product wrap rejected
     * (was nsubs=2 passing for mips=2^31+1 x slices=2, loop
     * read subs OOB + shift UB), pitch span bound by the
     * bytes actually supplied, chain tail past mip32 exact
     * (2784 to mip8 + 25x16) and huge mips saturates to 0
     * without spinning. In-range asserts above exact. */
    assert(ac4_astc_hash_bc_subs(71, 64, 64, 0x80000001u, 2,
                                 tight, 2, &fnv_pad) != 0);
    { Ac4TexSubInit wide[1] = {{mip0, sizeof mip0, 100000, 0}};
      assert(ac4_astc_hash_bc_subs(71, 64, 64, 1, 1, wide, 1,
                                   &fnv_pad) != 0); }
    assert(ac4_astc_chain_bytes(64, 64, 33, 1, 6, 6) == 3184);
    assert(ac4_astc_chain_bytes(64, 64, 0xffffffffu, 1, 6, 6) == 0);
    assert(ac4_metal_astc_format_for_block(6, 6) == AC4_MTL_ASTC_6x6);
    assert(ac4_metal_astc_format_for_block(4, 4) == AC4_MTL_ASTC_4x4);
    /* phase39 verified LDR ids (not sRGB 186/188/190/194) */
    assert(AC4_MTL_ASTC_4x4 == 204 && AC4_MTL_ASTC_5x5 == 206 &&
           AC4_MTL_ASTC_6x6 == 208 && AC4_MTL_ASTC_8x8 == 212);
    assert(ac4_metal_astc_format_for_block(5, 5) == AC4_MTL_ASTC_5x5);
    assert(ac4_metal_astc_format_for_block(6, 5) == 0); /* unwired */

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
    /* phase39: manifest WITHOUT upload env stays dry-run even via
     * prepare_create (hit suppressed, out zeroed, fallback) */
    Ac4AstcUpload up;
    assert(ac4_astc_sidecar_prepare_create(71, 64, 64, 3, 1, tight,
                                           3, &up) ==
           AC4_ASTC_DECIDE_HIT_DRYRUN);
    assert(!up.subs && !up.blob && up.nsubs == 0);
    ac4_astc_sidecar_stats(&ss);
    assert(ss.uploaded == 0 && ss.upload_enabled == 0 &&
           ss.override_suppressed == 2 && ss.fallback == 2);
    ac4_astc_sidecar_shutdown();

    /* phase39: counting-only + UPLOAD=1 uploads nothing (no manifest) */
    setenv("AC4_ASTC_SIDECAR", "1", 1);
    setenv("AC4_ASTC_UPLOAD", "1", 1);
    assert(ac4_astc_sidecar_init_from_env() == 1);
    assert(ac4_astc_sidecar_prepare_create(71, 64, 64, 3, 1, tight,
                                           3, &up) ==
           AC4_ASTC_DECIDE_MISS);
    ac4_astc_sidecar_stats(&ss);
    assert(ss.upload_requested && !ss.upload_enabled &&
           ss.uploaded == 0 && ss.fallback == 1);
    ac4_astc_sidecar_shutdown();

    /* phase39: manifest + UPLOAD=1 = real upload handoff */
    setenv("AC4_ASTC_SIDECAR", path, 1);
    assert(ac4_astc_sidecar_init_from_env() == 1);
    ac4_astc_sidecar_stats(&ss);
    assert(ss.upload_requested && ss.upload_enabled);
    assert(ac4_astc_sidecar_prepare_create(71, 64, 64, 3, 1, tight,
                                           3, &up) ==
           AC4_ASTC_DECIDE_HIT_UPLOAD);
    assert(up.mtl_format == AC4_MTL_ASTC_6x6 && up.nsubs == 3 &&
           up.bytes == 2656 && up.fnv == fnv_tight && up.blob);
    assert(up.subs[0].bytes == 1936 && up.subs[0].row_pitch == 176 &&
           up.subs[1].bytes == 576 && up.subs[2].bytes == 144);
    assert(memcmp(up.subs[0].data, blob, 1936) == 0);
    /* portable backend consumes it: upload counted, no placeholder */
    Ac4MetalStats s0; ac4_metal_stats(&s0);
    td.astc_mtl_format_override = up.mtl_format;
    ac4_metal_create_texture2d_subs(0x3200, &td, up.subs, up.nsubs);
    ac4_metal_stats(&s);
    assert(s.astc_placeholders == s0.astc_placeholders);
    assert(s.astc_upload_textures == s0.astc_upload_textures + 1 &&
           s.astc_upload_subs == s0.astc_upload_subs + 3 &&
           s.astc_upload_bytes == s0.astc_upload_bytes + 2656 &&
           s.astc_upload_rejects == s0.astc_upload_rejects);
    ac4_astc_sidecar_free_upload(&up);
    assert(!up.subs && !up.blob);
    /* phase40: SRV of the uploaded texture carries ASTC 6x6,
     * not the BC-mapped placeholder label (same id here, so the
     * override counter is the proof); no-override SRV falls back */
    ac4_metal_stats(&s0);
    Ac4ViewDesc vd40 = {71, 4, 0, 3, 0, AC4_MTL_ASTC_6x6};
    ac4_metal_create_view(0x3250, 0x3200, &vd40, 0);
    assert(ac4_metal_view_mtl_format(0x3250) == AC4_MTL_ASTC_6x6);
    vd40.astc_mtl_format_override = 0;
    ac4_metal_create_view(0x3251, 0x3200, &vd40, 0);
    ac4_metal_stats(&s);
    assert(s.astc_view_overrides == s0.astc_view_overrides + 1 &&
           s.astc_view_override_srv == s0.astc_view_override_srv + 1 &&
           s.astc_view_fallback == s0.astc_view_fallback + 1 &&
           s.astc_view_override_rejects ==
               s0.astc_view_override_rejects);
    /* miss + dim mismatch + no-subs in upload mode: fallback exact */
    static unsigned char other[128 * 16];
    memset(other, 0x11, sizeof other);
    Ac4TexSubInit miss_subs[3] = {{other, sizeof other, 128, 0},
                                  {mip1, sizeof mip1, 64, 0},
                                  {mip2, sizeof mip2, 32, 0}};
    assert(ac4_astc_sidecar_prepare_create(71, 64, 64, 3, 1,
                                           miss_subs, 3, &up) ==
           AC4_ASTC_DECIDE_MISS && !up.blob);
    assert(ac4_astc_sidecar_prepare_create(71, 128, 64, 3, 1, tight,
                                           3, &up) ==
           AC4_ASTC_DECIDE_HASH_FAIL && !up.blob);
    assert(ac4_astc_sidecar_prepare_create(71, 64, 64, 3, 1, NULL,
                                           0, &up) ==
           AC4_ASTC_DECIDE_NO_SUBS && !up.blob);
    ac4_astc_sidecar_stats(&ss);
    assert(ss.uploaded == 1 && ss.uploaded_bc1 == 1 &&
           ss.upload_bytes == 2656 && ss.upload_subs == 3 &&
           ss.upload_reject == 0 && ss.bc_creates == 4 &&
           ss.fallback == 3); /* fallback = bc_creates - uploaded */
    /* decide_create stays dry even in upload mode */
    assert(ac4_astc_sidecar_decide_create(71, 64, 64, 3, 1, tight,
                                          3, &dfnv, &dmtl) ==
           AC4_ASTC_DECIDE_HIT_DRYRUN);
    /* backend rejects: truncated ASTC sub, old wrong id 198
     * (ASTC_10x10_sRGB), and BC subs under an ASTC override */
    ac4_metal_stats(&s0);
    Ac4TexSubInit trunc[3] = {{blob, 100, 176, 100},
                              {blob, 576, 96, 576},
                              {blob, 144, 48, 144}};
    td.astc_mtl_format_override = AC4_MTL_ASTC_6x6;
    ac4_metal_create_texture2d_subs(0x3300, &td, trunc, 3);
    td.astc_mtl_format_override = 198;
    ac4_metal_create_texture2d_subs(0x3400, &td, trunc, 3);
    td.astc_mtl_format_override = AC4_MTL_ASTC_6x6;
    ac4_metal_create_texture2d_subs(0x3500, &td, tight, 3);
    ac4_metal_stats(&s);
    assert(s.astc_upload_rejects == s0.astc_upload_rejects + 3 &&
           s.astc_placeholders == s0.astc_placeholders + 3 &&
           s.astc_upload_textures == s0.astc_upload_textures);
    ac4_astc_sidecar_stats_dump();
    unsetenv("AC4_ASTC_UPLOAD");
    ac4_metal_shutdown();
    ac4_astc_sidecar_shutdown();
    printf("astc_sidecar_test PASS\n");
    return 0;
}
