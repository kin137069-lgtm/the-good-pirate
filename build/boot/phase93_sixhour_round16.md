# Phase93 — six-hour fix round 16 (deferred/G-buffer, water/reflection, particles, vegetation, LOD/culling, draw distance, NO IPA)
Started 2026-12-22 ~00:14 UTC. No IPA before 03:25 UTC Dec 22;
no Drive/artifact download, device unproven. Storage
98.18GB/100GB. Base round15 5487807 (CI success per parent).
Guarded paths untouched: sound/menu/control/all-shader build,
present bound2, clears, guest-Low values, archive identity,
ring. Derived data never public (census aggregates only).

## Census (local derived, aggregates only)
- DXBC 14223 (VS8537 PS5591 CS66 GS9 HS7 DS13), RDEF names:
  water PS546 (WaterNormal PS283), ocean 42 (PS27 VS11 DS3
  HS1), particle/sprite 145 (PS133 VS12), reflection 340
  (PS335 CS5; SSR subset 16), G-buffer inputs PS9 +
  normal/depth MSAA resolve inputs PS348/351, terrain PS18,
  decal 17, skin VS3165, shadow PS2067, SSAO-input PS231,
  fog 30, rain 62. Vegetation has NO RDEF name: the class is
  ClutterParamscb VS231 (clutter instancing). No separate
  guest knobs exist: 17 ini keys total (round4), relevant =
  EnvironmentQuality (LOD/draw distance/vegetation),
  ReflectionQuality (water/reflection), ApexParticles
  (particles, already 0), TextureQuality (streaming LOD).
- PS color outputs (DXBC SV_Target = MSL [[color(n)]],
  exact match): 1x2244 2x2365 3x13 4x964 5x2 8x1. The
  2/4-target classes are the deferred G-buffer geometry
  writes; 1-target = lighting/post/transparent.
- Recipes seed 779: nRT 0x234 1x439 2x15 3x8 4x83
  (70,70,70,30)x83 MRT4; DS 260x345 0x294 255x140;
  distinct VS110 PS163 CS66. Recorded-class overlap:
  VS water4 particle6, PS water13 particle3 gbuffer1
  reflect1, CS reflect5 (SSR); NO clutter VS / terrain PS
  recorded yet = recorded paths never drew vegetation/
  terrain, scene census must come from device counters.

## Proven defects fixed
1. Set/GetResourceMinLOD never forwarded (default break):
   guest LOD floor dropped, Get returned generic 0 with no
   x87 st(0) float push (caller stack imbalance). Now
   stored truthfully (d3d Obj + backend Res, both traced
   and Metal paths), Get pushes st(0) + eax bits. Sampling
   application counted not approximated (no per-resource
   min-LOD in Metal; view base-level would split SRV
   identity) -- minlod set/nonzero/get counters judge.
2. DrawAuto/SOSetTargets/Draw+DispatchIndirect/
   CopyStructureCount/SetPredication never forwarded and
   uncounted (stream-output particles, GPU-driven
   vegetation/particles, occlusion culling exposure was
   invisible). Now forwarded as exposure counters only;
   encoding guessed would break guarded draws, and no
   census yet proves the guest calls them.
3. Guest-Low counting only fired on IntW+ini-persist-on:
   StringW and ini-off overrides were uncounted, per-knob
   proof was stderr-only. One note_read path now counts
   every override + per-key array; verdict glow_env/tex/
   shadow/refl/apex proves Env/Refl/Apex actually read.

## Counters (verdict scene16=, 44 fields, cumulative)
Encoded draws + indices(k) by RDEF class parsed from the
MSL header line at shader load (water/clutter/particle/
reflect/gbuffer/terrain; VS|PS flags, fnv-cached/restored
like slot masks), PS outputs 1/2/3-4, MRT mismatch
(PS writes color(n) beyond bound RTs; D3D11 discards,
Metal pipeline/pass may reject -- exposure first) +
fallback split, draw-size buckets <=100/1k/10k/big,
instance buckets 2-16/17-256/big, cull none/front/back,
depth no-write/off, blend-on (transparent class),
minlod set/nonzero/get, unfwd auto/indirect/dispatch-ind/
SO/copy-structure/predication, guest-low per-knob reads.
Pure helpers in metal_backend.h: shader_class_flags
(RDEF line only, body never classifies), color_outputs,
mrt_mismatch, draw_size/instance/cull/depth buckets,
minlod_nonzero.

## Host tests
metal_backend_test PASS (round16 helper matrix + MinLOD
store/unforwarded stub counters); kernel32_test 674/0
(ini1), 584/0 (ini0), 674/0 (ini1+fx0) incl per-key sum;
input_state_test PASS; audio_backend_test PASS;
astc_sidecar_test PASS; dxbc2msl_test.py PASS;
pix45_raster --self-test PASS. Shim (clang++-23,
tools/metal-shim): 132 errors = HEAD baseline 132, error
set identical except line numbers, 0 in round16 code.
AC4Perf scene16 format/args hand-counted 44/44; real SDK
= CI proof.

## CI / commit
Round16 commit pushed; CI run checked once (batched, no
artifact download). Results reported to parent.

## Open list (numbered)
1. CI result round16 (compile proof, esp. iOS ObjC).
2. Device judges scene16: class draws/indices per frame
   (water/clutter/particle share = EnvironmentQuality=0
   effect), mrtmis (pipeline-fail correlation), sz/inst
   buckets (LOD shape), cull_none share (vegetation),
   depthnw+blend (transparent), minlod/unfwd exposure
   (0 = classes moot, >0 sizes the real fix), glow_env/
   refl/apex >0 (knobs honoured).
3. Final after 03:25 UTC only: version bump, phase93
   packaging from final CI objects, IPA, verify, Drive
   replace same file, numbered test matrix.
4. Still open unproven: MinLOD sampling application,
   indirect/SO/predication encoding (needs exposure >0),
   MRT-mismatch fix shape (needs mrtmis + pipe_fail
   correlation), shadow-PS skip, DontCare semantics,
   sample_c_lz LOD, MipLODBias, ftoi saturation,
   GS/HS/DS, sample-mask application, Bink movie PCM,
   UPLAY_SAVE_Write buffer persistence.
