# Phase93 — six-hour fix round 21 (DXGI swapchain/present/output, NO IPA)
Started 2026-12-22 ~01:06 UTC. No IPA before 03:25 UTC Dec 22;
no Drive/artifact download, device unproven. Storage
98.18GB/100GB (98,181,662,201 B measured). Base round20 a3bcefc.
Guarded paths untouched: sound/menu/control/all-shader build,
present bound2 + drawable pool3, clears, guest-Low values,
archive identity, ring, fx>=1 dispatch path. Derived data
never public (census aggregates only; sidecar/MSL/game data
local). Untracked tools/Join-TheGoodPirate.exe + join_parts.c
left alone.

## Proven defects fixed
1. IDXGIDevice1 vtable missing Set/GetMaximumFrameLatency
   (slots 12/13): guest calls landed on OfferResources/
   ReclaimResources (3 args vs 1) = stack corruption.
   EnqueueSetEvent is IDXGIDevice2 slot 16, was 14 (round20).
   Table now full Device2 layout (17 methods + stubs 15/16);
   QI accepts IDXGIDevice2 + IDXGIAdapter1 GUIDs. Latency
   stored truthfully (0=default 3, clamp 16), bound2 unchanged.
2. Present flags dropped at dispatcher: DXGI_PRESENT_TEST did
   a full present + count (occlusion probe advanced frame).
   TEST now presents nothing, returns DXGI_STATUS_OCCLUDED
   while backgrounded. Sync interval + TEST/DO_NOT_WAIT/
   ALLOW_TEARING/unknown flags censused; DO_NOT_WAIT would-be
   WAS_STILL_DRAWING at bound2 counted in backend (return
   unchanged, unproven guest retry behaviour); tearing flag
   invalid (sync!=0 or no ALLOW_TEARING swapchain flag)
   counted — iOS displaySync cannot tear.
3. ResizeBuffers never updated the stored desc (GetDesc/
   GetBuffer kept old size/format/count) and dropped
   BufferCount/NewFormat/Flags; 0 width/height clamped to
   1x1 in backend instead of output-window size. Desc now
   resolved/stored, forwarded via swapchain_resize2 (format
   change recreates swap texture). CreateSwapChain same
   0-dim/0-count normalization; swap_effect+flags now carried
   in Ac4SwapDesc (were dropped).
4. SetFullscreenState was generic S_OK, GetFullscreenState
   always windowed+NULL. State + target output stored and
   read back (AddRef). ResizeTarget mode stored in desc.
5. GetBuffer backbuffer desc: sample quality dropped, 0x20
   written into Usage leaving BindFlags=0 (non-renderable
   desc). Bind now derived from swapchain usage. Bad index
   (>=BufferCount) / bad riid minted a fresh alias anyway;
   now NULL out + INVALID_CALL/E_NOINTERFACE, counted.
6. GetFrameStatistics (swapchain+output) never filled =
   uninitialized guest stack. Filled 32B, PresentCount =
   successful presents, SyncQPC/GPU in QPC units (1MHz).
7. Factory/adapter/output identity churn: EnumAdapters/
   EnumOutputs/GetAdapter/GetContainingOutput/GetParent made
   a fresh object per call. Singletons now, AddRef on reuse,
   exempt from free. MakeWindowAssociation stored,
   GetWindowAssociation read it back (was uninitialized out);
   IsCurrent returned FALSE (0), now TRUE;
   CreateSoftwareAdapter minted the hardware adapter, now
   DXGI_ERROR_UNSUPPORTED + NULL.
8. GetDisplayModeList wrote a mode even with *pNumModes=0
   (guest buffer overflow); capacity respected + counted.
   CheckInterfaceSupport UMD version, QueryResourceResidency
   status array, GetGPUThreadPriority out, ReclaimResources
   discarded BOOLs were uninitialized; all filled.
   CreateSurface S_OK + uninitialized out -> NULL+E_NOTIMPL.
   GetPrivateData S_OK + uninitialized size -> NOT_FOUND+0
   (SetPrivateData still not stored, counted dxgi_other).
9. Drawable format mismatch was log-only with dirty cleared
   (permanent stale screen, no counter); min-size blit crop
   silent. Both counted (drawfmtmis/drawcrop), behaviour
   unchanged — swap fmt28 RGBA8 vs drawable format is the
   device-judged question, not guessed here.

## Census (verdict swap21=, 48 fields, cumulative)
Create/zero/MSAA/flip/tearing-flag/mode-switch, format
bucket RGBA/BGRA/sRGB/other; sync 0/1/2-4/>4, present flags
TEST/DO_NOT_WAIT/tearing/unknown, TEST-occluded, would-still,
tearing-invalid; resize/zero/format/count/flags, ResizeTarget,
fullscreen set/get, GetBuffer/bad, frame-stats, containing-
output, mode-list/capacity, closest-mode, window-assoc
set/get, IsCurrent, latency set/get/value, offer/reclaim,
drawable mismatch/crop, singleton reuse, dxgi_other.
Pure helpers in metal_backend.h: present_unknown_flags,
present_sync_bucket, swap_fmt_bucket, latency_clamp,
swap_dim, backbuffer_bind.

## Host tests
metal_backend_test PASS (round21 helper matrix + portable
create/resize2/present_ex/note21 parity); astc_sidecar_test
PASS; dxbc2msl_test.py PASS; d3d11trace+bootshims syntax
clean (0 errors); AC4Perf swap21 format/args 48/48; shim
clang++-23 apple.mm 94 errors = HEAD baseline 94, none in
round21 code. Real SDK = CI proof.

## CI / commit
Round21 commit pushed; CI dispatched and checked once
(batched, no artifact download). Results reported to parent.

## Open list (numbered)
1. CI result round21 (real-SDK present_ex/resize2/note21).
2. Device judges swap21: sync bucket mix (guest vsync
   setting), pflag TEST/DO_NOT_WAIT/tearing exposure,
   wouldstill share, resize/fs/getbuf counts, latency
   set/value, drawfmtmis/drawcrop expected 0, singleton
   reuse, dxgiother (private-data/gamma/ownership calls).
3. Final after 03:25 UTC only: version bump, phase93
   packaging from final CI objects, IPA, verify, Drive
   replace same file, numbered test matrix.
4. Still open unproven: sync>1 pacing (displaySync owns it),
   DO_NOT_WAIT return, tearing (impossible on iOS layer),
   MSAA swapchain (backend forces sampleCount 1, counted),
   flip-model buffer rotation (single swap texture),
   SetPrivateData storage, gamma/ownership output surface,
   adapter VRAM desc vs 2GB cap (guest-Low guarded, untouched).
