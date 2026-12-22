# Phase93 — six-hour fix round 14 (geometry/streaming, NO IPA)
Started 2026-12-22 ~00:03 UTC. No IPA before 03:25 UTC Dec 22;
no Drive/artifact download, device unproven. Storage
98.150GB/100GB. Base round13 6d2d775. Guarded paths untouched:
sound/menu/control/all-shader build, present bound2, clears,
guest-Low, archive identity, ring segment/overflow policy
(extracted verbatim into alloc_ring_slice).

## Proven defects fixed
1. Dynamic VB/IB WRITE_DISCARD mapped the shared backing and
   overwrote it under in-flight draws (only CB renamed).
   Now VB/IB discard (<=2MB, not SRV/UAV-shared) renames into
   ring/overflow; VB bind and IB draw resolve the latest
   slice + guest offset, IB clamp by guest length not ring
   segment length. WRITE/WRITE_NO_OVERWRITE keep backing
   (partial-update semantics). dyn_discard_vb/ib/big counters.
2. Map type was ignored: READ map allocated a fresh
   uninitialized ring slice and Unmap cleared ring_valid,
   losing CB contents; readback read stale backing. READ now
   preserves the latest slice (no alloc), unmap_data does not
   copy over it, readback copies from the ring slice.
   map_read/nooverwrite/write census.
3. UpdateSubresource on a buffer wrote backing while draws
   bound the stale ring slice (lost CB update), and overwrote
   VB/IB under in-flight draws. Whole-buffer forwarded bytes
   now rename CB/VB/IB (<=2MB VB/IB, not SRV/UAV-shared) into
   a fresh slice; fallback exact prior backing + ring_valid
   cleared. upd_buf/bytes/rename/backing + upd_tex/bytes.
4. Strip-cut scan allocated + copied the whole index run on
   every strip draw even with no cut. In-place scan first;
   clean strip = no alloc/copy, exact prior single draw;
   real cut builds ranges with the same round8 helper/splits.
   strip_scan_clean/indices/huge counters.
5. Texture Map unmap double-copied (guest -> staging ->
   replaceRegion). Pitch-matching full-span maps upload
   directly (identical bytes/pitch); partial/strided keep
   staging. tex_map/bytes/direct counters.
6. Sampler comparison flag in create_state still used
   filter&0x80 (MAXIMUM 0x180 misclassified; round8 fixed
   make_sampler only), so a maximum sampler on a comparison
   slot never got the class placeholder. Shared helper now.
7. Per-draw hash lookups: CB/VB/IB Res cached at bind,
   shader/layout/blend/depth/raster Res cached per ctx
   (handle-checked, release-swept incl. Res identity, so
   handle reuse cannot serve stale). res_cache_hits.

## Counters (verdict geo14=, 40 fields, cumulative)
Geometry: geo_verts (non-indexed verts x instances),
geo_instances/instanced/zero, topology point/line/strip/
tri/other. Texture residency/streaming: create class
sampled/RT-DS/dynamic + sampled/RT-DS resident-estimate
bytes, sampled mip-chain vs single-mip split. Sampler LOD:
lod_bias nonzero creates (no Metal equivalent, counted not
approximated), aniso>1, comparison creates. Ring:
ring_alloc_bytes, ring_seg_switches. Pure helpers in
metal_backend.h: map_read_only, ring_align, map_rename,
update_rename, topo_bucket, tex_create_class,
sampler_is_comparison, lod_bias_nonzero.

## Host tests
metal_backend_test PASS (round14 helper matrix + dynamic
rename/read-preserve/update-rename/strip/geometry models);
kernel32_test 607/0 (AC4_INI_PERSIST=1), 517/0 (=0);
input_state_test PASS; audio_backend_test PASS;
astc_sidecar_test PASS; dxbc2msl_test.py PASS;
pix45_raster --self-test PASS.
Shim (clang++-23, tools/metal-shim): metal_backend_apple.mm
syntax-clean, 0 errors. AC4Perf.m shim incomplete in headers
(pre-existing); geo14 format/args hand-counted 40/40, real
SDK = CI proof.

## CI / commit
Round14 commit 6ba030e pushed, run 50931842865 queued.
Batched run list showed round13 run 50930962578 failed in
43s: AC4Input.m switch cases on GCKeyCode* extern constants
are not integer constant expressions on Xcode 26.6 (round9
keyboard code, pre-existing). Fixed round14b: if-else chain,
exact same key mapping/default return, control guarded.
No artifact download. Results reported to parent.

## Open list (numbered)
1. CI results rounds 11-14 (compile proof).
2. Device judges geo14: dyn_discard rate (dynamic geometry
   pressure), ring_mb growth vs ring_full/backing, upd_rename
   vs backing, tex_map direct share, texcr sampled MB vs
   budget, mipchain share, samp bias exposure, strip_clean
   share, topo/verts/instances per frame (window deltas).
3. Final after 03:25 UTC only: version bump, phase93
   packaging from final CI objects, IPA, verify, Drive
   replace same file, numbered test matrix.
4. Still open unproven: shadow-PS skip, DontCare store/load
   semantics, UPLAY save persistence, Bink movie audio,
   sample_c_lz LOD, MipLODBias application, ftoi saturation,
   GS/HS/DS emulation, sample-mask application if nonfull>0,
   dynamic VB/IB discard >2MB (dyn_big) backing hazard.
