# TGP Metal backend — Apple build & integration

`metal_backend_apple.mm` is the real-Metal implementation of the exact C
ABI in `metal_backend.h` (phase 27). Native Metal only: no Vulkan, no
DXVK, no MoltenVK. The whole TU is guarded by `#if defined(__APPLE__)`;
on Linux it compiles to an empty object and the portable recording
backend (`metal_backend.c`) serves the host harness.

## Build (Mac / CI)

Requires Xcode (iOS SDK). Deployment target iOS 14+ for the pipeline
binary archive; older targets still compile — archive calls are
`@available(iOS 14.0, macOS 11.0, *)`-guarded and pipelines then compile
on demand every launch.

```sh
SDK=$(xcrun --sdk iphoneos --show-sdk-path)
clang++ -x objective-c++ -std=c++17 -fobjc-arc \
  -target arm64-apple-ios14.0 -isysroot "$SDK" \
  -I src/metal -O2 -c src/metal/metal_backend_apple.mm \
  -o metal_backend_apple.o
# link into the app with:
#   -framework Metal -framework QuartzCore -framework Foundation
```

In an Xcode project: add the `.mm` to the app target, set
`CLANG_ENABLE_OBJC_ARC = YES`, link Metal/QuartzCore/Foundation. No
bridging header needed; the ABI is plain C (`extern "C"`).

### Linking `ac4_metal_format_map`

The Apple TU implements every ABI symbol **except**
`ac4_metal_format_map`, which the portable code provides (declared in
the header, used here, never redefined). Link exactly one TU that
provides it. Do **not** link the full recording backend
(`metal_backend.c`) into the Apple app — it defines the same 48 symbols
and will duplicate-symbol against this TU. Extract `ac4_metal_format_map`
(and its table) into its own small TU for the Apple link, or guard the
recording backend's other symbols out on Apple. This split is the
parent/portable side's call; the Apple side only needs the one symbol.

## App-shell integration

```objc
// 1. Init once (idempotent). Paths are copied.
Ac4MetalConfig cfg = {};
cfg.max_live_pipelines = 512;          // hard cap, LRU eviction
cfg.texture_budget_mb  = 0;            // 0 = advisory tracking only
cfg.cb_ring_mb         = 32;           // total, split over 3 segments
cfg.archive_path = "<Application Support>/ac4-pipelines.mtlarchive";
cfg.msl_dir      = "<app bundle>/msl"; // pre-translated MSL, see below
ac4_metal_init(&cfg);

// 2. Hand over the CAMetalLayer (shell retains it; backend assigns).
CAMetalLayer *layer = (CAMetalLayer *)view.layer; // view.layerClass
layer.contentsScale = UIScreen.mainScreen.nativeScale;
layer.drawableSize  = CGSizeMake(w * scale, h * scale);
ac4_metal_set_drawable_source((__bridge void *)layer);

// 3. On resize: update layer.drawableSize, then
ac4_metal_swapchain_resize(swap_handle, w, h);
```

`ac4_metal_present` blits the swapchain texture into
`[layer nextDrawable]`, calls `presentDrawable:` and commits. With no
layer set it only commits (headless/CI). `nextDrawable` can block when
drawables are exhausted — call Present from the render thread, not the
main thread. `sync_interval` is ignored; vsync is the layer's
`displaySyncEnabled`. The swapchain handle itself (or a view of it) is
what gets bound as RTV; there is no separate backbuffer handle in the
ABI.

All public entry points take one recursive dispatch mutex, so guest
threads may call in concurrently; encoding is serialized. Completion
handlers only touch atomics.

## First-launch pipeline bake

```c
// keys: Ac4PipelineKey[] from the shader census / recorded state.
// rt_formats[]/ds_format are MTL pixel-format ids (AC4_MTL_* values),
// matching the runtime key construction — not DXGI ids.
int done = ac4_metal_bake_pipelines(keys, n, progress_cb, ctx);
```

- Compiles VS/PS (or CS) pipelines in batches of 32, adds each to the
  `MTLBinaryArchive`, serializes the archive after every batch, and
  reports `progress(done/n)` after each batch for a first-launch UI.
- Resumable: progress count is written to `<archive_path>.count` after
  each batch; a relaunch with the same key list in the same order skips
  the already-baked prefix. A count covering the whole list resets to 0
  (full re-bake). Delete the sidecar to force a re-bake.
- Runtime pipeline creation passes the archive in
  `descriptor.binaryArchives` (lookup) and adds newly compiled
  pipelines back; the archive is serialized on bake batches and at
  shutdown.
- Live set is capped at `max_live_pipelines` (render + compute share
  the cache); eviction is LRU by last draw/dispatch use.
  `ac4_metal_live_pipelines()` / `ac4_metal_pipeline_evictions()`
  expose it.
- Blend state during bake is recovered only when `state_fnv` matches a
  blend state already created via `ac4_metal_create_state` (hash of its
  desc words, seed `0xB1`); otherwise the no-blend attachment is baked
  and runtime creation with real blending misses the archive and
  compiles on demand. Baking exact blend variants needs the census to
  carry blend words, not just the hash — known gap.

## Shaders (MSL)

`ac4_metal_create_shader(h, stage, dxbc_fnv, bytes)` loads, in order:

1. `<msl_dir>/<fnv8hex>_<stage>.msl`  (primary convention)
2. `<msl_dir>/<fnv-decimal>_<stage>.msl`
3. `<msl_dir>/<stage>_<fnv8hex>.msl`
4. `<msl_dir>/<fnv8hex>.msl`

`<stage>` is `vs|gs|ps|hs|ds|cs`. Entry point is dxbc2msl's
`ac4_<stage>_<fnv8hex>`; if absent, the library's first function is
used. The CS threadgroup size is parsed from dxbc2msl's
`// dcl_thread_group X, Y, Z` comment when present (default 64×1×1).
Missing/uncompilable MSL falls back to a placeholder function
(magenta PS / degenerate VS / empty CS) and is logged throttled — draws
still encode, never crash. GS/HS/DS create no function; draws binding
them increment `skipped_gs_hs_ds` and are skipped (12 of 1105 census
shaders; see header strategy note).

Binding conventions follow dxbc2msl's emitted signatures:

| D3D11 slot | Metal binding |
|---|---|
| CB slot s (VS/PS/CS) | `[[buffer(s)]]` |
| SRV texture slot s | `[[texture(s)]]` |
| SRV structured/raw buffer slot s | `[[buffer(16+s)]]` |
| Sampler slot s | `[[sampler(s)]]` |
| UAV texture slot s | `[[texture(16+s)]]` |
| UAV buffer slot s | `[[buffer(24+s)]]` |
| Vertex buffer stream i | buffer index `30-i` (stream 0 = 30) |

## Resources, state, encoding

- Buffers: `MTLResourceStorageModeShared` (unified memory; Map is a
  pointer). Textures: shared except depth/stencil formats, which are
  private (iOS requirement); private textures upload via a staging
  blit. Format comes from `ac4_metal_format_map`; ASTC-placeholder
  (BC) textures are created and counted, initial BC bytes are **not**
  uploaded (pre-transcoded ASTC data is a data-conversion deliverable).
  `texture_budget_mb` is advisory: resident estimate is tracked and
  overruns logged, creation never fails for budget.
- Views are wrapper objects holding resource handle + view desc;
  resolution follows the handle, so swapchain resize is live. View
  format override applies to pipeline attachment formats.
- State desc words are the raw D3D11 structs as `uint32_t` words
  (floats bit-cast); exact offsets are documented at the top of the
  state-translation section in the `.mm` (blend RT i at `2+i*8`, depth
  front/back stencil at 6/10, raster fill/cull/ccw/bias at 0–5,
  sampler filter/address at 0–3, anisotropy 5, comparison 6, LOD
  clamps 11/12). Short arrays take D3D11 defaults.
- One command buffer in flight; render/compute/blit encoders are
  switched as needed. A render pass is reused while RTV/DSV bindings
  are unchanged; clears become `loadAction = .clear` (a clear issued
  mid-pass restarts the pass). Draw/drawIndexed/instanced variants and
  dispatch encode directly; topology maps point/line/strip/triangle.
- Constant-buffer Map (census: 1,066,772 Maps) uses a triple-buffered
  ring: 256B-aligned bump allocation in the current segment, segment
  rotates at Present, Unmap records ring buffer+offset and
  `set_cbuffers` snapshots it, so repeated Map/Unmap of one CB binds
  each draw to its own slice. A segment still in flight is never
  reused; if the ring is full Map falls back to the buffer's own
  shared backing store instead of blocking the guest. Non-CB buffers
  map their contents; textures map a staging copy uploaded at Unmap.
- Deferred contexts: every context command is recorded into a bounded
  per-context log (cleared at Present/Flush, capped at 262144);
  `finish_command_list` moves the log to the list handle and resets
  the context, `execute_command_list` replays it into the executing
  context. **Gap:** the ABI has no immediate-vs-deferred flag, so
  commands also execute as they are issued; a true deferred context
  would therefore execute once early (ordering vs the immediate
  context can differ) and again on Execute. Fixing this needs one ABI
  bit (e.g. a create-context kind or a deferred flag on first use).

## Linux syntax check (what was actually verified here)

No Metal SDK exists on the Linux host. `tools/metal-shim/` contains
minimal Foundation/Metal/QuartzCore declaration shims (syntax only,
never shipped or linked) covering exactly the API surface the `.mm`
uses. Verified 2026-12-17:

```sh
clang++-23 -x objective-c++ -std=c++17 -fobjc-arc -fblocks \
  -fobjc-runtime=ios-14.0 -D__APPLE__=1 \
  -I tools/metal-shim -I src/metal \
  -fsyntax-only -Wall -Wextra src/metal/metal_backend_apple.mm
# -> clean, no warnings
clang++-23 -x objective-c++ -std=c++17 -fsyntax-only \
  src/metal/metal_backend_apple.mm
# -> clean (non-Apple empty TU)
```

This proves C++/ObjC syntax, selector names and types against the shim
declarations. It does **not** prove compilation against the real SDK,
MSL compilation of dxbc2msl output, pipeline creation, or pixels —
all of that needs a Mac/CI run and then a device (A13) test. Shim
declarations were written from the documented API; any drift (e.g. a
renamed property) will surface as a Mac compile error, not silently.

## Known gaps (honest list)

1. Deferred-context early execution (above) — needs an ABI flag.
2. Input layout carries only `elem_count` + `desc_fnv`: vertex
   descriptor is generic float4 attributes, stride `elem_count*16`,
   stream 0 at buffer 30. Real element formats/offsets/strides (and
   per-instance step) need layout elements in the ABI. Pipeline
   creation retries without a descriptor, then with placeholder
   shaders, rather than dropping the draw.
3. Multi-viewport/multi-scissor: only the first is applied (Metal
   needs SPI for arrays). Sample mask is recorded, not applied.
4. Sampler border color is opaque black (Metal has 3 fixed border
   colors; D3D11 RGBA border is dropped) and MipLODBias is dropped
   (`MTLSamplerDescriptor` has no lodBias). Depth-bias units are
   passed through unscaled (D3D11 bias is in depth units, Metal's is
   not identical).
5. MSAA: sample count is taken from the RT texture for the pipeline,
   but there is no resolve attachment handling; rendering into an MSAA
   texture stores multisampled data.
6. Cube/array views: texture type is created, but view slice/mip
   selection (`Ac4ViewDesc` a/b/c) is not turned into texture views
   (`newTextureViewWithPixelFormat:...`); the whole texture is bound.
7. UAV counters, stream-output, predication, `CopySubresourceRegion`
   (only whole-resource copy), and subresource boxes in
   `UpdateSubresource` (whole mip level assumed) are not implemented —
   not in the current census surface.
8. Bake-time blend recovery by hash only (above); bake keys must use
   MTL format ids.
9. Texture budget is advisory; no eviction/mip streaming yet.
10. GS/HS/DS draws are counted and skipped per the header strategy;
    mesh-shader / tessellation routes are separate work items.
