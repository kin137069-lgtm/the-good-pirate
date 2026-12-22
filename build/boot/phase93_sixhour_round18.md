# Phase93 — six-hour fix round 18 (texture formats/ASTC/BC census, normal maps, sRGB, mip generation, sampler aniso/LOD bias, residency, NO IPA)
Started 2026-12-22 ~00:34 UTC. No IPA before 03:25 UTC Dec 22;
no Drive/artifact download, device unproven. Storage
98.18GB/100GB. Base round17 ec4d868.
Guarded paths untouched: sound/menu/control/all-shader build,
present bound2, clears, guest-Low values, archive identity,
ring, fx>=1 dispatch path. Derived data never public
(census aggregates only; sidecar/MSL/game data local).

## Census (local derived aggregates, prior phases)
- Forge enumeration: 10279 unique BC chains, enum2/3 BC1 +
  enum4 BC2 + enum5 BC3 only; NO BC4/BC5/BC6H/BC7, no sRGB
  BC in trace scene (263 creates: BC1 152, BC2 5, BC3 106).
- Normals are BC1 (1113 unique / 797MB), not BC5: ASTC 6x6
  decided phase34 (4x4 would double normal bytes; 5x5
  fallback +312MB if device A/B fails). BC2/BC3 -> ASTC 4x4
  byte-neutral. Sidecar 3.01GB, medium, alpha-preserve.
- Runtime BC family/sRGB/typeless/block census did not
  exist: world/DLC creates of other families were invisible
  except astc_ph + srgb_bc (72/78/99 only). tex18 adds it.

## Proven defects fixed
1. Sampler anisotropy: MaxAnisotropy passed to Metal
   unconditionally; D3D11 honours it ONLY for anisotropic
   filters (0x40 bit) and the default desc carries 16 with
   a linear filter, so every linear sampler ran up to 16x
   aniso in Metal (bandwidth + wrong min/mag). Now aniso
   filter only, clamp 1..16; suppressed-field counter
   judges how many samplers were affected.
2. ASTC sRGB: sRGB BC creates (72/78/99) sampled via
   linear LDR ASTC (missing sRGB decode), BC2 sRGB (75)
   unmapped -> BGRA placeholder, sRGB SRV of a linear BC
   resource rejected to linear, typeless/sRGB BC resources
   never sidecar-hooked. Now: ASTC sRGB formats
   186/188/190/194 (phase39 table, SDK static_asserts),
   placeholder + view resolve carry the view colour space
   (SRV only), sidecar hook keyed by linear counterpart
   (payload identical), PixelFormatView usage on ASTC
   (create-retry strips it), srgbview counter = views
   actually bound in sRGB.
3. Format map/geometry gaps: B5G6R5/B5G5R5A1 exact Metal
   formats added; shared DXGI mip-geometry table (trace
   local table missed BC typeless + BGRA sRGB family, so
   those initial subs were silently dropped at create and
   Map geometry fell back to 8192 pitch).
4. CheckFormatSupport returned 0x000fffff for every format
   (BC render-target/blend/depth/mip-autogen, integer
   sample/blend, unknown formats all claimed). Truthful
   FL11_0 class table now (BC sampled via ASTC: sample/
   mip/gather, no RT/autogen; depth, integer, typeless,
   A8, RGB9E5, sRGB, packed classes split).
5. GenerateMips silent + unsafe: no counters, integer
   formats reached blit mip generation (Metal validation
   exception discards the whole command buffer). Now
   calls/encoded/skip/sRGB/view-subset census, integer/
   depth/ASTC/MS/single-mip skipped counted.
6. Residency truth: cube/cubearray resident bytes counted
   arrayLength (1/cubes) not 6 faces (6x undercount, budget
   gate late on sky/env); Texture1D resident never counted;
   Texture3D mip0 only + handle-reuse double count; failed
   creates added resident bytes; non-ASTC budget-downgrade
   estimate was mip0 only (array/mip chains streamed past).
   All exact chain bytes now, add only on real MTL texture.
7. Sampler exposure census: min/max reduction filters and
   LOD-bias sign counted (no Metal equivalent; clamp-shift
   is not equivalent inside the range, still not faked).

## Counters (verdict tex18=, 27 fields, cumulative)
BC1..BC7 creates, BC typeless, ASTC sRGB views bound,
ASTC block4/block6 creates, unknown-format creates,
GenerateMips calls/encoded/skip + sRGB + view-subset,
aniso-true vs suppressed, min/max filters, bias neg/pos,
cube/1D/3D creates, GENERATE_MIPS + RESOURCE_CLAMP misc.
Pure helpers in metal_backend.h: bc_family, bc_linear_of,
astc_srgb/linear_of, sampler_anisotropy, sampler_is_minmax,
dxgi_mip_geom, dxgi_format_support, mtl_is_integer,
tex3d_chain_bytes.

## Host tests
metal_backend_test PASS (round18 matrix + portable census
parity; phase40 sRGB-reject expectation updated to sRGB
view); astc_sidecar_test PASS; dxbc2msl_test.py PASS;
d3d11trace syntax clean; AC4Perf tex18 format/args 27/27.
Shim clang++-23 syntax: 72 pre-existing shim errors vs
147 at round17 base (asserted pixel-format names added to
shim), none in round18 code; real SDK = CI proof
(ASTC sRGB / B5G6R5 / B5G5R5A1 static_asserts).

## CI / commit
Round18 commit pushed; CI run checked once (batched, no
artifact download). Results reported to parent.

## Open list (numbered)
1. CI result round18 (real-SDK ASTC sRGB/B5 asserts).
2. Device judges tex18: aniso supp>0 size = samplers that
   were wrongly 16x (fps/bandwidth delta), bc4-7=0
   expected (bc5>0 = normal class outside enumeration),
   srgbview>0 + colour check, genmips encoded vs skip,
   unk=0, cube resident jump vs budget downgrades,
   bias neg share (sharpening exposure, no fix yet).
3. Final after 03:25 UTC only: version bump, phase93
   packaging from final CI objects, IPA, verify, Drive
   replace same file, numbered test matrix.
4. Still open unproven: MipLODBias application (needs
   per-sampler shader bias), min/max reduction samplers,
   MinLOD sampling, BC1-normal ASTC 6x6 vs 5x5 device A/B,
   GenerateMips subset-view source-level semantics,
   sRGB mip-generation filtering space, indirect/SO/
   predication, MRT-mismatch, shadow-PS skip, GS/HS/DS.
