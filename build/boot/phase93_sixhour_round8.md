# Phase93 — six-hour fix round 8 (content correctness, NO IPA)
Started 2026-12-21 ~23:28 UTC. No IPA before 03:25 UTC Dec 22;
code+host/CI only, Drive untouched, artifact NOT downloaded,
device unproven. Storage 98.14GB/100GB.
Rounds 1-7 f3b1f94..190db72. CI 50925140051 (round7) FAILED
compile: stat_time_add inserted between @try/@catch at
nextDrawable (round7 own mistake, shim missed it because shim
error count stayed baseline). Fixed this round first.
Guard sound/menu/control/census/14194/save/guest-Low/Bink.

## 1. Video_38 defect map (round1 frames; video not local now)
- 150-165s WHITE fullscreen frozen: guest clear / unwritten
  RT presented while frame CBs discarded (placeholder is grey,
  placeholder_tex black, so white != placeholder). Census:
  clear_white vs blits_new/tout judges.
- ~170s cyan blob: partial geometry, untextured/vertex-colour
  or mask-class; not a clear (localized), not stale menu.
- 180-220s black frozen: stale discarded frame / black clear
  (clear_black census), screen-update chain round1 proven.
- 230-250s black + white square: localized untextured quad /
  copy region, not fullscreen clear.
- 260-310s grey flat blocks, 53.5s identical: ASTC placeholder
  grey (astc_ph=12, grey fill phase78) on geometry silhouettes
  + frozen stale frame. Rectangular edges also fit wrong-mip
  clear / crop-upload / scissor-stale classes fixed below.
- 320-340s blue clear + grey blocks: guest blue clear visible
  through discarded frames (clear_blue) + placeholder geometry.
Verdict content=clearW/B/K + ph_srv/astc_ph_live separates
guest-clear-visible from placeholder geometry next device run.

## 2. Depth/stencil audit
- fmt44 R24G8 -> D32F_S8 (260), fmt45 DSV, fmt46 SRV all map
  260; normalize 255->260; stencil attach whenever D32F_S8;
  clear_dsv flags respected (round2). Depth-only passes:
  effective_rt fallback only when no color AND no DS (guarded).
- Depth bias: D3D integer is r-units; Metal setDepthBias is
  also r-units (MoltenVK passes Vulkan constant factor
  through), slope/clamp direct. NO change; depth_bias_draws
  census added to judge guest values on device.
- Reversed-Z: guest compare func + clear depth pass through
  exact (compare_fn map audited 1-8); viewport znear/zfar
  clamped 0-1 (reversed viewport znear>zfar preserved).
- FIX depth copy/resolve: CopyResource/CopyRegion same-format
  depth was skipped (stale depth for post/shadow), MSAA depth
  resolve skipped. Both encoded now, depth_copies counter.
- Open: SRV R32_FLOAT view of D32S8 storage (bpp mismatch, no
  format view; binds depth tex to texture2d slot). Needs
  device proof guest does it before a reinterpret path.

## 3. Post chain / colour
- FIX DXGI format map: 88=B8G8R8X8_UNORM (was BGRA sRGB),
  91=BGRA8 sRGB, 90/92 typeless, 93=BGRX sRGB added. BGRX got
  sRGB conversion, real sRGB BGRA fell to BGRA placeholder.
- FIX blend factors 16-19: dual-source SRC1 (was blend alpha).
  Write mask remap + recipe op_a (round7) audited exact.
- FIX clear identity resource+mip+slice (was resource alone:
  mip-chain clear consumed on wrong level = stale bloom/post
  blocks); flush binds matching subset view. Clear value
  double (UINT UAV exact). ClearRTV fallback narrowed to
  NULL/invalid (depth/ASTC RTV clear painted swapchain).
- FIX ClearUAV buffer pattern fill (byte-fill: float 1.0
  clear became 0), view offset honoured.
- FIX copyRegion buf<->tex box/offset honoured (was full
  texture at origin). Copy/resolve/blit, MRT size-match,
  fb_rt fallback, swapchain format=same-format blit audited;
  layer format follows swap tex (menu proof stands).
- ASTC sRGB: BC sRGB (72/78/99) sampled via linear LDR ASTC;
  srgb_bc_creates census, no guessed conversion change.

## 4. Texture correctness
- FIX SRV TEXTURE2DARRAY ArraySize word d never forwarded:
  slices=1 forced 2D view for depth2d_array shadow slots
  (24 MSL array shaders; cascade0/class-placeholder). View
  subset helper all dims/kinds host-tested; cube/3D/MS/
  1D-array subsets, typeless-family format views (R/B swap),
  ASTC mip SRVs, A8 swizzle+subset combined.
- FIX cube-array creation (array 12/24 was 2DArray; 2708 MSL
  texturecube files), tex_slice_count cube-array.
- FIX PixelFormatView usage missing: typeless views + copy
  reinterpret could fail and bind whole wrong-format texture.
- FIX sampler: MAXIMUM filter built as comparison sampler
  (filter&0x80); border colour always opaque black (white
  shadow border = occluded outside frustum). Nearest
  expressible border now. LOD bias still dropped (no Metal
  sampler field; blur class only, noted).
- FIX budget-downgrade upload was top-left crop at original
  pitch; nearest-downsample uncompressed subs now.
- Placeholder classes census stands (ph_*); ASTC grey fill,
  mip_drop, swizzle audited. mip_levels=0 full-chain with
  mip0-only init leaves lower mips undefined (D3D undefined
  too unless GenerateMips; noted, not guessed).

## 5. Geometry
- FIX stale scissor/viewport persisted in-encoder when guest
  disabled scissor / set no viewport (clipped blocks). Reset
  to full attachment, cached.
- FIX strip-cut: Metal has no primitive restart; cut index
  drew connecting garbage. Shared-IB scan + split ranges
  (cap 1M indices), strip_cut counters.
- FIX adjacency (GS-bound) / patch draws skipped instead of
  garbage-triangle fallback, adj_patch_skipped counter.
- FIX packed vertex formats 24/25/26/67/87/88 fell to Float4
  (16B read of 4B elem). Integer attrs, index 16/32, instancing
  step rate, cull/front-face (no Y flip in VS census), GS
  fallback audited exact otherwise.

## 6. Host pixel/model tests
- metal_backend_test PASS incl round8 helpers (format map,
  view subset, sampler filter, border, clear key, strip
  ranges, topology) + pixel model mask/blend/depth/clear-
  coalesce/decoupled-present ordering.
- pix45_raster --self-test PASS (same model) + dual-source
  blend factors in raster table.
- astc_sidecar_test PASS; audio_backend_test PASS.
- Apple .mm shim 20 errors = baseline 20; AC4Perf.m shim 20
  = baseline; d3d11trace.c syntax clean. CI real SDK proof
  (round7 failure was exactly the class shim cannot see).

## Changes (round8, code only, unproven on device)
1. Round7 @try/@catch CI compile fix.
2. View-subset generalization + desc word d forwarding.
3. Clear key mip/slice + double + fallback narrow + census.
4. Depth copy/resolve; copyRegion buf<->tex box; ClearUAV
   pattern/exact.
5. Format map 88/90/91/92/93; blend SRC1; sampler filter/
   border; cube-array; PixelFormatView usage; downgrade
   downsample; scissor/viewport reset; strip-cut split;
   adjacency/patch skip; packed vertex formats.
6. Verdict content= counters; host tests + pix self-test.
NOT done: sRGB ASTC conversion, LOD bias, R32 SRV of D32S8,
DontCare, shadow skip (all unproven/device data first).

## Open list (numbered)
1. CI round8 result; artifact NOT downloaded, no IPA
   before 03:25 UTC Dec22.
2. Device after 03:25 only: content= clearW/B/K vs video
   segments, depth_bias_draws, strip_cut, adj_skip,
   depth_copy, srgb_bc, ph_array (shadow array view fix),
   grey blocks vs astc_ph_live/ph_srv.
3. R32_FLOAT SRV of depth storage + sRGB ASTC only with
   device proof of guest usage.
4. Final: bump 0.90 -> 0.91, build IPA after 03:25 UTC.
