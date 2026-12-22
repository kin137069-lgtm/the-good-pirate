# Phase93 — six-hour fix round 17 (compute/UAV/structured, fog/rain skip, volumetric, SSAO, post CS, NO IPA)
Started 2026-12-22 ~00:24 UTC. No IPA before 03:25 UTC Dec 22;
no Drive/artifact download, device unproven. Storage
98.18GB/100GB. Base round16 076a531.
Guarded paths untouched: sound/menu/control/all-shader build,
present bound2, clears, guest-Low values, archive identity,
ring, fx>=1 dispatch path. Derived data never public
(census aggregates + fnv class lists only, as phase85/92).

## Census (66 CS, local derived aggregates)
- Classes by RDEF: volumetric fog 8 (6 injection tg
  16x8x8/8x4x8 + 2 integration 16x16, ALL u0 tex3d volume
  writers), rain 19, SSR 5, blur 4, depth-downsample 3,
  shadowmap copy 6, other 21 (unnamed 8x8x16 x15 +
  LUT/buffer/misc). SSAO has NO compute shader (PS231
  input class); guest-Low has no SSAO knob (17 ini keys,
  round16) — nothing to skip, exposure stays scene16.
- Threadgroups: 16x16 x20, 8x8x16 x15, 256 x6, 512 x5,
  64 x4, 128 x4, 16x8x8 x3, 8x4x8 x3, 1024 x2, 32x16,
  32x32, 8x8, 1x1. UAV slots 0-3 only (tex3d x25 u0,
  tex2d u0/u1, structured u0-u3 strides 4/16/24/28/32);
  SRV structured t0-t2 stride4, tex t0-t15 (t15 shadow
  x8). Ops: ld_structured131 store_structured64
  store_uav_typed63 imm_atomic_iadd33 ld_ms32 sync21
  store_raw3 ld_raw1; append/consume 0, bufinfo 2
  (rain 6b5915ce/bd2d9a11), TGSM/barrier 12, atomic 9.
  Slot mapping (SRV buf 16+, UAV buf 24+, lens15,
  count30) covers every census slot (max SRV2/UAV3 buf).

## Proven defects fixed
1. Fog skip incomplete: fx0 skipped only 721a1299/
   34051fcf of 8 volumetric-fog CS; 6 injection variants
   still dispatched into the volume at Low. Now class-
   based skip of all 8 (rain likewise class-based, same
   19). fx>=1 exact prior path.
2. Zero-dimension Dispatch ran one threadgroup
   (max(1,x)); D3D11 zero is a no-op. Now skipped +
   counted, before fog/rain skip counters.
3. No UAV hazard barrier: dependent dispatches in one
   Metal compute encoder (fog inject->integrate, rain
   cluster, blur/depth chains) had no ordering for
   UAV->SRV/UAV access; D3D11 Dispatch is sequential.
   memoryBarrierWithScope(Buffers|Textures) now encoded
   only on proven resource overlap with the previous
   dispatch in the same encoder; independent dispatches
   pay nothing, encoder boundaries already order CS->
   render. Barrier/none counters judge frequency.
4. Structured/raw lens ignored view NumElements: OOB-
   vs-view loads read / stores wrote the neighbouring
   subrange instead of D3D11 zero/drop. fill_buf_lens
   now clamps to NumElements x stride (SRV+UAV, render
   + compute), clamp counter judges.
5. bufinfo count bound as zero placeholder: count-
   bounded loops ran zero times. Real count now bound
   via setBytes(30) (view NumElements, else clamped
   bytes/stride; slot parsed from uN_count, restored
   through fnv metadata like other slot data).
6. CSSetUnorderedAccessViews initial counts dropped at
   trace layer. Append/consume census 0, so non-(-1)
   counts are exposure-counted, never guessed into the
   hidden D3D11 counter buffer.

## Counters (verdict cs17=, 27 fields, cumulative)
Encoded dispatches + threads(k) fog/rain/other, ssr/
blur/depthdown/shadow dispatches, groups + threads(k)
totals, tg buckets <=64/256/512/big, zero-group no-ops,
group clamps, tg-shrink exposure (PSO max < declared:
coverage/TGSM shape changed, counted not hidden),
hazard barriers vs independent, UAV tex/buf + SRV buf
binds, lens view clamps, real bufinfo binds, UAV
initial-count exposure. Pure helpers in metal_backend.h:
cs_class (66-census lists), dispatch_zero, tg_bucket,
view_len_bytes, bufinfo_count, hazard_overlap.

## Host tests
metal_backend_test PASS (round17 helper matrix + init-
count stub); dxbc2msl_test.py PASS; d3d11trace syntax
clean; shim clang++-23 syntax-only metal_backend_apple.mm
rc0 0 errors (memoryBarrier selector is id-typed in shim;
real SDK = CI proof). AC4Perf cs17 format/args 27/27.

## CI / commit
Round17 commit pushed; CI run checked once (batched, no
artifact download). Results reported to parent.

## Open list (numbered)
1. CI result round17 (real-SDK memoryBarrierWithScope).
2. Device judges cs17: fog/rain disp=0 at fx0 with
   fog_skip/rain_skip >0 (skip completeness), barrier
   share (dependent-chain frequency), tg shrink=0,
   zero/clamp exposure, lensclamp/bufinfo/initcnt >0
   sizes those classes, class threads/frame = post-CS
   cost split (ssr/blur/dd vs other).
3. Final after 03:25 UTC only: version bump, phase93
   packaging from final CI objects, IPA, verify, Drive
   replace same file, numbered test matrix.
4. Still open unproven: SSAO PS cost at guest-Low (no
   knob/CS; needs scene16 + frame split), tg-shrink
   remedy shape if shrink>0, append/consume encoding
   if initcnt>0, MinLOD sampling, indirect/SO/
   predication encoding, MRT-mismatch fix shape,
   shadow-PS skip, DontCare semantics, GS/HS/DS.
