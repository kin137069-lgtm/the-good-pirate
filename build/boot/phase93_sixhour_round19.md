# Phase93 — six-hour fix round 19 (vertex formats/layouts, index, instancing, tess/GS fallback, topology, viewport/scissor/depth-clip, raster/blend/depth census, NO IPA)
Started 2026-12-22 ~00:40 UTC. No IPA before 03:25 UTC Dec 22;
no Drive/artifact download, device unproven. Storage
98.18GB/100GB. Base round18 4927873.
Guarded paths untouched: sound/menu/control/all-shader build,
present bound2, clears, guest-Low values, archive identity,
ring, fx>=1 dispatch path. Derived data never public
(census aggregates only; sidecar/MSL/game data local).

## Proven defects fixed
1. APPEND_ALIGNED_ELEMENT (0xffffffff) layout offsets were
   clamped to 2047 in the vertex descriptor and the stride
   need wrapped small: every appended attribute read wrong
   bytes. Resolved per slot at layout create (descriptor/
   need/recipes agree) and on a copy in render_desc for
   pre-round19 recipe elems. Append count censused.
2. Vertex formats with no exact Metal format fell to
   Float4 (16B read of a 1/2/4B element): A8, packed YUV,
   B5G6R5/B5G5R5A1/B4G4R4A4, BGRA/BGRX typeless, BGRX
   sRGB (91 was missing entirely), typeless/depth formats
   in a layout. Now size-correct approximations, class
   counted at create (exact/approx/unknown).
3. Scissor intersection: x=max(0,left) but width=
   right-left, so a negative left widened/shifted the
   rect. Empty/off-target explicit rect left the stale
   scissor bound and drew clipped content. Now exact
   intersection; empty intersection skips the draw
   (D3D clips every fragment). No-rects-set keeps prior
   behaviour (guard working path).
4. Layout-used VB slot unbound or offset-oob left the
   previous draw's buffer bound in the encoder (stale
   geometry); D3D reads 0. Zero placeholder bound for
   used slots only (no structured/lens clobber beyond
   the existing VB convention).
5. Adjacency topology without GS was drawn as plain
   triangles (primitive_type default) = garbage geometry.
   Adjacency primitives require GS in D3D11: skipped
   always, split from patch skips (+patch control pts).
6. Zero-count draw (verts/indices/instances 0) compiled
   pipelines and encoded a 0-count Metal draw; D3D is a
   no-op. Early return, counted.

## Census (verdict geo19=, 42 fields, cumulative)
Layout creates/elems/append/instance-elems/step>1/
approx/unknown formats/slot>=16/>31 elems/mixed class;
raster creates depth-clip-off/wireframe/cull-none/
scissor/MSAA-AA-line words (DepthClipEnable was parsed
and never applied or counted — Metal iOS has no depth-
clamp encoder state, exposure only, shadow-caster class);
blend a2c/independent/dual-source, stencil-on creates;
draws multi-viewport (only [0] applied), negative vp
origin, partial depth range, multi/partial/empty scissor,
depth-clip-off, IB16/32/other, negative baseVertex,
nonzero startInstance, GS fallback point/line/triangle
(particle expansion loss shape), adjacency vs patch,
VB-missing placeholder binds, stride 0/>2048/<need
(descriptor raises/clamps: constant-vertex and big-
stride semantics lost), zero-draw skips.
Pure helpers in metal_backend.h: dxgi_vertex_bytes,
vertex_format_class, resolve_append, scissor_clip,
patch_ctrl_pts, state19_mask.

## Host tests
metal_backend_test PASS (round19 helper matrix +
portable layout/state census parity); astc_sidecar_test
PASS; dxbc2msl_test.py PASS; d3d11trace syntax clean;
AC4Perf geo19 format/args 42/42.
Shim clang++-23 -fblocks syntax: 72 errors = exactly the
round18 pre-existing shim count, none in round19 code
(duplicate case 92 caught by shim and removed); real
SDK = CI proof.

## CI / commit
Round19 commit pushed; CI dispatched and checked once
(batched, no artifact download). Results reported to
parent.

## Open list (numbered)
1. CI result round19 (real-SDK vertex format names).
2. Device judges geo19: append>0 size = layouts that were
   reading wrong vertices (geometry correctness delta),
   approx/unk=0 expected, clipoff draws>0 = shadow
   depth-clamp exposure, gs point share = particle loss,
   patch/adj skip totals, vbmiss/stride anomalies,
   vp/sc multi (only [0] applied), ib other=0 expected.
3. Final after 03:25 UTC only: version bump, phase93
   packaging from final CI objects, IPA, verify, Drive
   replace same file, numbered test matrix.
4. Still open unproven: GS expansion (mesh/vertex
   amplification), HS/DS tessellation pipeline, depth-
   clamp on iOS, multi-viewport/scissor (GS viewport
   index), semantic-order attribute matching (layout
   order assumed = VS signature order; semantics not
   forwarded), stride-0 constant vertex, slot>=16
   streams, sample-mask application, MipLODBias.

## CI fix (round18 assert name)
CI 50937735251 failed Build: round18 static_assert used
MTLPixelFormatB5G5R5A1Unorm, SDK name is
MTLPixelFormatBGR5A1Unorm (shim had invented the wrong
name, round10 class). Renamed in apple backend + shim,
re-pushed, CI re-dispatched. No artifact downloaded.
CI 50939548310 still failed the assert: id 41 is
A1BGR5, BGR5A1 is 43. Fixed AC4_MTL_B5G5R5A1_UNORM
41->43 (+shim). Same audit: DXGI B4G4R4A4 is 115 not
100 (AYUV), 93 is BGRX sRGB 4B not B4G4R4A4, 89 is
R10G10B10_XR_BIAS_A2; vertex bytes/class/map corrected
(91/93 BGRA sRGB, 115 UShort, 89 1010102). Host test
PASS again, CI re-dispatched.
