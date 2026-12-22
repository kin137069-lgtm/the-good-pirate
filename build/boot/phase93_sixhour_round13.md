# Phase93 — six-hour fix round 13 (§6 pass census, NO IPA)
Started 2026-12-21 ~23:59 UTC. No IPA before 03:25 UTC Dec 22;
no Drive/artifact download, device unproven. Storage
98.145GB/100GB, headroom 1.855GB. Base round12b 423cb75.
Counters only except IB resolution cache (same buffer encoded)
and sample-mask cache/census (no behaviour change). All
guarded paths untouched: sound/menu/control/all-shader build,
present bound2, ring, clears, guest-Low, archive identity.

## §6 implemented exactly
1. Pass census counters: live-pass state set in
   ensure_render_encoder, judged in end_encoders (only place
   draws-per-pass is known; G.renc nil guard = no double
   count). Histogram pass_empty/1draw/2_8/9_64/65p,
   pass_clear_only (empty + consumed clear), pass_color_ds/
   color_nods, pass_fallback (swapchain fallback), pass_msaa.
   Resolve encoders (impl_resolve_tex, local enc) excluded —
   same scope as render_passes.
2. DS-only/atlas: ds_only split ds_only_atlas (>=2048x2048px,
   4096x1024/2048x2048 CSM shape) vs ds_only_small, plus
   ds_only_atlas_draws/indices accumulated at pass end.
   DS-only pass size now recorded (aw/ah fallback from DS tex).
3. Post-quad: quad_draws (<=6 verts/idx, 1 instance, any
   pass) + post_quad_passes (1 color RT, exactly 1 draw,
   max<=6 verts, max 1 instance) judged at pass end.
4. RT size census: rt_le256/le512/le1024/le2048/gt2048 by
   attachment pixels at pass creation.
5. dontcare_cand: dontcare_cand_passes/bytes upper bound —
   Load pass whose first encoded draw is <=6 verts, full
   viewport (absent vp = full), unscissored/full scissor.
   Load bytes = color+DS Load attachment bytes of that pass.
   Candidate only: blend/discard/depth may still read loaded
   contents; load/store actions UNCHANGED (DontCare semantics
   still unproven, round12 open list).
6. Redundant state counters: red_pso/red_depth/red_raster
   (cull+winding+fill+depth-bias)/red_blend_vp_sc (blend
   factor+viewport+scissor+stencil ref) on bc-cache hits in
   apply_render_state; red_bind_buf/tex/samp on bc_set_* hits.
   These count re-applies the cache already absorbs.
7. Sample-mask + index-buffer cache:
   - Sample mask: guest mask was stored (Ctx.sample_mask) and
     never applied; Metal render encoders have no dynamic
     sample-mask state (fragment [[sample_mask]] only), so no
     guessed shader change. Per-encoder bc_sample_mask cache
     (validity dies with encoder) + sample_mask_changes/
     redundant/nonfull/zero counters = ignored-mask exposure.
     nonfull=0 on device proves mask moot; >0 sizes the fix.
   - IB cache: exact handle -> id<MTLBuffer> in impl_draw
     indexed path, ib_cache_hits/misses; invalidated on
     release of handle or its resource (view/resource),
     alias repoint, shutdown. Same buffer/offset encoded.
8. Verdict: pass13= group appended to AC4VERDICT (36 fields,
   format/args matched): e/1/2_8/9_64/65p, clear_only, cds,
   cnods, fb, msaa, ds_atlas passes/draws/indices, ds_small,
   quad, post_quad, rtsz x5, dontcare_cand passes/MB,
   red pso/depth/raster/bvs, bind buf/tex/samp,
   smask chg/red/nonfull/zero, ibcache hits/misses.
   Cumulative counters; window deltas judge per-frame rates.
9. Pure helpers in metal_backend.h (host-tested):
   ac4_metal_rt_size_bucket, pass_draw_bucket, is_ds_atlas,
   is_post_quad, dontcare_candidate, sample_mask_class,
   ib_cache_hit/stale. Stats appended to Ac4MetalStats.

## Host tests
metal_backend_test PASS (new round13 asserts + synthetic-frame
pass-census model + sample-mask/IB cache models);
kernel32_test 607/0 (AC4_INI_PERSIST=1), 517/0 (=0);
input_state_test PASS; audio_backend_test PASS;
astc_sidecar_test PASS; dxbc2msl_test.py PASS;
pix45_raster --self-test PASS.
Shim (clang++-23, tools/metal-shim): 132 errors = HEAD
baseline 132, message multiset identical (line numbers only),
0 new in round13 code. Real SDK = CI proof.

## CI / commit
Shell-safe push + workflow_dispatch of round13 commit;
batched gh run list check (queued runs incl. round11
50929494539 + round12b + round13). No artifact download.
Results appended below / reported to parent.

## Open list (numbered)
1. CI results rounds 11-13 (compile proof R8-13).
2. Device judges pass13: passes_pf split (empty/clear_only/
   1draw share), ds_atlas draws/indices (shadow cost),
   post_quad share, rtsz mix, dontcare_cand MB upper bound,
   red_* (CPU re-apply waste), smask nonfull (mask exposure),
   ibcache hit rate.
3. Final after 03:25 UTC only: version bump, phase93
   packaging from final CI objects, IPA, verify, Drive
   replace same file, numbered test matrix (round12 §5).
4. Still open unproven: shadow-PS skip, DontCare store/load
   semantics, UPLAY save persistence, Bink movie audio,
   sample_c_lz LOD, ftoi saturation, GS/HS/DS emulation,
   sample-mask application if smask nonfull > 0.
