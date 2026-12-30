# The Good Pirate — iOS native port

> Renamed to **The Good Pirate** and made public 2026-12-17 on Hamza's order.
> Public repo contains only our own source: no game data, extracted shaders,
> function lists, pipeline keys or sidecar indexes. CI builds a shell-only
> unsigned IPA; full data stays local.

The Good Pirate (PC, game.exe) statically recompiled
ahead-of-time to native ARM64 for iPhone 11 Pro (A13, 4 GB), 2 GB RAM cap.
100% native CPU: no emulator, interpreter, JIT, Box64 or Wine at runtime.
Native Metal only: no DXVK/MoltenVK/Vulkan. All single-player DLC included;
multiplayer and non-English data already cleaned (18.541 GB verified in game/).

Generated/derived code and game data stay **local only, never in this public repo.**

## Architecture

- `src/lifter/` — Python+capstone x86->C lifter. Decodes functions from
  `functions.json` (152,388 candidates, 87.1% .text coverage) and emits C
  with explicit `Cpu` state. Unsupported instructions become counted
  `ac4_todo()` markers that abort at runtime — never silently wrong code.
- `src/runtime/` — `cpu.h` (guest CPU state, EFLAGS helpers, guest-memory
  accessors, call dispatch), `runtime.h/.c` (Win32/online-service-offline/Bink/
  input/audio/file shim interfaces; stubs log and abort until implemented).
- `src/metal/` — Direct3D 11 -> native Metal interface. DXBC shaders are
  pre-translated to MSL offline; Metal pipelines are baked on-device at
  first launch into a disk binary archive (batched, resumable), then loaded
  on demand under a capped live set with LRU eviction.
- `game/` — cleaned PC data (SP + English + all SP DLC). Pre-translation
  (full-res ASTC textures, audio/video, forge layout; quality in in-game settings) is a later phase.
- `build/` — generated sample code/objects (regenerable, do not commit).

## Phase 4B status (2026-12-16)

First real KERNEL32 shims in `src/runtime/kernel32.c/.h`: **104 of 188**
KERNEL32 imports implemented (heap/VirtualAlloc arenas in guest memory,
file I/O mapped case-insensitively under the game root with writes to a
save root, TLS, critical sections, events/mutex/semaphore, timing,
module/GetProcAddress, string conversion, Interlocked). Convention:
lifted calls push the return VA, args at `[esp+4...]`, stdcall
callee-cleanup in the shim. `gen_imports.py` wires declared shims and
keeps log+abort stubs for the other 290 imports. Host unit test
(`src/runtime/kernel32_test.c`) passes 361 checks; kernel32+runtime+
imports compile to Mach-O arm64. CreateThread returns a fake handle and
does not run the guest thread yet — that plus the PE loader/CRT boot
path are next.

## Phase 4A status (2026-12-16)

Differential testing (`tools/difftest.py`): 600 pure functions
(300 int / 180 SSE / 120 x87, fully lifted, no calls/segments/string ops)
lifted to C, compiled natively, and compared against Unicorn x86-32 from
identical randomized state (full image mapped, scratch/stack/TEB,
4 cases per function). **1,078/1,080 compared cases pass (99.81%),
487/489 functions**; int and SSE are 100% of compared cases, and a second
600-function seed passes 99.65%. The harness found and we fixed real
lifter bugs: x87 two-operand destination (`fsub st(1),st(0)`), fnstsw
TOP bits, fistp rounding-control, shift/rotate and imul/mul flags,
movss upper-lane zeroing, packed-shift lane widths, push/pop word ESP.
The only remaining mismatches are x87 80-bit-vs-double precision
(1-ulp double stores, fistp of huge values) - a documented limitation
on ARM64. Report: `build/difftest/report.txt`.

## Phase 3 status (2026-12-16)

fs:/TEB modeled (guest TEB at 0x7ffde000; census: game reads fs:[0] SEH chain
and fs:[0x2c] TLS array; unknown offsets stay counted TODOs), segment
push/pop/mov lifted, import thunks generated (394 imports / 29 DLLs,
`src/lifter/gen_imports.py` -> `src/runtime/imports.h/.c`, stubs log+abort,
call/jmp through IAT dispatch via `ac4_call_import`), exact function extents
via control-flow reachable-set decode (665/4,986 sampled extents changed,
false-boundary insns removed), jump tables lifted as switch-goto (58 tables,
356 in-function targets in sample). Same sample: **98.9% fully lifted**
(was 97.1%), TODO instructions **152** (was 446). Generated C + runtime +
imports compile to Mach-O arm64.

## Phase 2 status (2026-12-16)

Lifter now covers integer/control-flow (phase 1) plus SSE (moves, ps/pd/ss/sd
arithmetic, logic, shuffles, comiss, conversions, sqrt/min/max, cmpps masks),
x87 stack ops (fld/fstp/fild/fistp, fadd/fsub/fmul/fdiv, fcom/fucomip, fxch;
held as double, 80-bit extended approximated), and lock xadd/cmpxchg/add/sub/
inc/dec via `__atomic` builtins. Same 4,995-function stride sample:
**97.1% fully lifted** (was 67.6%), TODO instructions **0.1%** (was 14.9%).
Remaining TODOs are mostly fs: segment/TLS accesses, segment pushes, in/out,
rdtsc and MMX. Generated C + runtime compile to Mach-O arm64
(`clang --target=arm64-apple-ios14.0`, freestanding shim headers in
`tools/ios-shim/` until a real iOS SDK is used).

Quality note: textures are pre-translated ASTC at full resolution; texture
quality/resolution/effects are in-game settings with per-device presets
(default preset fits the 2 GB RAM cap).

## Rules

- Storage: workspace hard limit 100 GB (`~/workspace/storage-guard.sh`
  before heavy output); stop and remind Hamza at/over it; delete nothing
  without his explicit word.
- Private builds only until Hamza confirms on-device and says release.
- No RAM/FPS/fix claim without his logs/photos.

## Phase 4 status (2026-12-16)

Differential testing vs Unicorn: 99.81% of 1,080 compared cases pass
(int/SSE 100%; remaining = x87 80-bit vs double). First real KERNEL32
shims: 104/188 implemented (heap/virtual, file I/O, TLS, sync, timing),
361 host checks pass, CreateThread still fake. SEH handlers/filters found
in .rdata are all already seeded in functions.json (0 new). MMX + rdtsc
lifted. Sample: **99.2% fully lifted**, TODO instructions **61**.
Generated C + runtime + imports + kernel32 compile to Mach-O arm64.
Next: PE loader/CRT boot path, real guest threads.

## Phase 5 status (2026-12-16)

Boot path built: PE loader (fixed base, no relocations, TLS/PEB/TEB,
402 imports incl. delay-load Steam), all 402 imports wired to shims
(KERNEL32 188/188, USER32/ADVAPI32/online-service-offline/GFSDK/D3D11+DXGI fake
COM/Steam-offline/Bink/WS2-offline), real guest threads (pthread per
thread, own TEB/TLS/stack; 11-check thread/SEH test + 366-check
kernel32 test pass), SEH dispatch (RaiseException chain walk +
RtlUnwind). Boot closure: 5,179 lifted functions (entry + 613 CRT
static initializers + call closure + trace seeds), 16 TODO insns.
Host boot trace: 47,046 import calls through CRT init, static
initializers, WinMain, Steam/online-service offline startup, engine allocator,
7 guest threads, Graphics_DX11 config read/write. Stop point: SIGSEGV
in fn_641210 (wild pointer) before window/D3D11 creation. Runtime +
boot chunk compile to Mach-O arm64. Storage 58.9 GB.
Next: debug stop-point pointer, reach window/D3D11 creation, Metal layer.

## Phase 6 status (2026-12-16)

Wild-pointer root cause found and fixed: TLS shims used the main
thread's TLS array for every guest thread, so workers overwrote
main-thread slots (bogus vsnprintf buffer). Boot now runs through
forge open/read, subsystem init, the Wwise sound window
(CreateWindowExA), MMDeviceEnumerator + XAudio2 (Initialize,
CreateMasteringVoice, GetDeviceDetails, CreateSourceVoice, Start)
and DirectInput8 keyboard/mouse creation. Two more stack-corruption
root causes fixed along the way: generic fake COM cleaned 8 args for
every method, and the XAudio2.7 vtable order was wrong (slot4 is
GetDeviceDetails, not UnregisterForCallbacks; voice interfaces have
no IUnknown base). Traced D3D11/DXGI COM is built (30 interfaces,
per-method log/census, correct stdcall cleanup, plausible
enumeration/desc/Map/Present semantics, unit-tested) but the game
has not called it yet: boot stops with SIGSEGV in input init
(fn_61b940, [edi+0xc] with edi=0) at 50,079 traced imports, closure
10,876 functions. Main window / D3D11CreateDevice /
CreateDXGIFactory not yet reached, so the in-game D3D11 census is
still empty. Runtime compiles to Mach-O arm64; storage ~58.9 GB.
Next: debug the input-init clobber, reach D3D11 creation + census,
then the real Metal layer.

## Phase 7 status (2026-12-16)

Input-init crash root cause proven and fixed: DirectInput COM arg
counts double-counted `this` (EnumObjects cleaned one extra dword
per call, clobbering the caller's saved registers). EnumDevices
callback implemented; GFSDK MultiRes/PSM fail honestly (game
accepts); traced Direct3D9 tables added. Boot now reaches
CreateDXGIFactory1, D3D11CreateDevice (levels 11_0/10_1/10_0),
the main ScimitarEngineWindowClass window, 21 runtime HLSL
compiles + input layouts, and a capability-probe device that
creates buffers/textures/views/shaders and issues one Draw
(traced stubs only, no pixels). Shader census: 8 distinct DXBC
bytecodes (1 VS, 7 PS) + 21 HLSL compiles. No swapchain/Present
yet: boot deadlocks at ~56.4k imports (main waits event 0x250,
worker waits event 0x23c, one thread spins SwitchToThread).
Closure 14,493 functions. Runtime compiles to Mach-O arm64;
storage 59.1 GB. Next: break the deadlock, reach swapchain.

## Phase 8 status (2026-12-16)

Deadlock root cause found and fixed: overlapped forge ReadFile never
published completion (offset ignored, Internal/InternalHigh unset,
hEvent never signaled, GetOverlappedResult returned 0 bytes), so the
streaming worker waited forever on event 0x23c and main on 0x250.
ApexParticles load failure and missing window-activation messages
were proven non-causes; the SwitchToThread thread is an idle
message pump. Boot advanced 56.4k -> 68.4k imports, closure
26,762 functions, census grew to CreateTexture2D x25 / SRV x23 with
real texture descs. No swapchain/Present yet: stop point is unknown
indirect VA 0x007cccd0 in the streaming worker (seeded). Runtime
compiles to Mach-O arm64; storage 59.3 GB.
Next: continue seeding to swapchain + first Present, then Metal.

## Phase 9 status (2026-12-16)

Swapchain and first Present reached. Regional pre-seed
0x400000-0x800000 (+28,189 seeds, 32 chunks) grew the closure to
53,642 functions; boot runs 197,844 imports to Present #10 with a
clean bounded exit (AC4_PRESENT_CAP). Swapchain: 1920x1080
R8G8B8A8_UNORM, 1 buffer, windowed, DISCARD; backbuffer same.
Root causes fixed en route: GUID-aware QueryInterface/GetParent
(IDXGIDevice1 -> adapter -> factory1 chain), missing
IDXGIDeviceSubObject::GetDevice slot in swapchain table, GetDesc
64B copy clobbering caller locals, CopySubresourceRegion /
IASetVertexBuffers arg counts, Map 16MB-per-call heap leak.
Census: 953 shader creates (874 distinct DXBC, 7.13 MB), 2065
queries, 132 buffers, 44 textures, 67 SRV / 40 UAV / 27 RTV, no
depth-stencil view yet; per-frame loading quad = 3 Map/Unmap,
7 RTVs, full state set, Draw(6), Present(sync=1). Runtime +
boot chunk compile to Mach-O arm64; storage 59.9 GB.
Next: past loading frames to menu, then the real Metal layer.

## Phase 10 status (2026-12-16)

Two tracks. (A) Past loading into logo videos: full regional pre-seed
grew the closure to 157,743 functions; real USER32 message queue
delivers activation/focus/size to the guest wndproc; ShowCursor
counter and Bink frame-advance semantics fixed; forge streaming
(251 overlapped reads, 65.5 MB by Present #3000) completes and ends
the disclaimer. Boot plays warning_disclaimer -> TWIMTBP logo
(175/175 frames) -> abstergo_logo, with clean bounded exits at
Present caps 300/1000/3000 and 1.12M imports at cap 300. Census:
228 textures (BC3 x97, BC1 x77), 251 SRV, 214 buffers; still no
DSV, DrawIndexed or deferred command lists — video/loading quad,
not menu yet. Stop point: deterministic SIGSEGV in abstergo_logo
because Wwise audio teardown at disclaimer end zeroes the queue
singleton before the next sound-event post. (B) DXBC->MSL:
distinct shaders dumped to build/shaders/ (874 files, 7.13 MB,
exact vs census); src/metal/dxbc2msl.py translates VS/PS/CS with
zero unsupported instructions — 862/874 fully translated (98.6%),
716 caveat-free; GS/HS/DS (12 shaders) have no Metal equivalent
and emit counted markers. MSL is structure-checked but not
compile-verified (no Metal compiler on this box); main caveat is
sample_c_lz needing a lod-clamped comparison sampler at runtime.
Runtime compiles to Mach-O arm64; storage 62.0 GB.
Next: Wwise teardown root cause, ac4bf_logo -> title screen census,
Metal compile verification of generated MSL.

## Phase 11 status (2026-12-16)

Wwise teardown root-caused and fixed: the guest install root is
C:\TGP, but our path normalizer kept "TGP" as a bundle component, so
the sounddata exists-check failed, no .pck packages registered,
LoadBank("Init.bnk") returned 42, and the game shut Wwise down,
zeroing the queue singleton that the next sound-event post then
dereferenced. normalize_rel now maps C:\TGP to the bundle root; real
.pck files open, the Init bank loads, and boot plays all logos:
warning_disclaimer, TWIMTBP 175/175, abstergo_logo 90/90,
ac4bf_logo 150/150, continuing into post-logo rendering passes at
Present ~4,300-4,550. A second bug fell out: the traced
ID3D11DeviceContext table was missing GetType/GetContextFlags
(FinishCommandList at the wrong slot, null call), and
CreateDeferredContext returned the immediate context; both fixed,
with ID3D11CommandList added. Census now includes depth-stencil
views x15 (D24_UNORM_S8_UINT), ClearDepthStencilView x376,
Finish/ExecuteCommandList x470 over 5 deferred contexts, Dispatch
x564, textures 310, SRV 335, RTV 86, UAV 60; still no DrawIndexed
or UpdateSubresource, so title press-start is not visually proven
(no pixels yet). Shaders unchanged at 874 distinct DXBC / 98.6%
MSL coverage. Input is DirectInput8 keyboard+mouse GetDeviceState
twice per frame; no XInput/async-key polling observed.
kernel32_test 381 checks pass; runtime compiles to Mach-O arm64;
storage 62.1 GB. Stop point: unknown indirect VA chain on worker
threads, one real missing function seeded per iterate cycle.
Next: seed to a clean bounded exit in the post-logo scene, watch
for DrawIndexed (real geometry), then the Metal layer.

## Phase 12 status (2026-12-16)

Batch seeding works: discovery collect mode records every unknown
VA across threads in one run (parked, never fake-executed, grace
exit 43), and a new immediate-referenced-function scan seeded
2,294+431 functions discovery had missed (referenced only as
immediates in .text). Closure is 161,170 functions / 9,400,074
insns / 2,059 TODO. The post-logo SIGSEGV chain was online-service offline
init: empty password, NULL/empty CD-key list (caller requires
count>0 with "ORBIT" prefix), unwritten overlapped result, and
GetAchievements writing its list to arg0 instead of arg2; all
fixed at root, watchpoint proved [obj+0x34] now created. Lifter
gained scas/cmps (CRT strlen) and deterministic temp names so
hash-skip compile actually skips. Milestone: clean bounded
Present-cap exit 42 at Present 5600, no unknown VAs, reproduced
twice with zero recompiles on the repeat. Census: Draw 22,858,
Dispatch 9,414, Finish/ExecuteCommandList 7,845, textures 311,
SRV 335, DSV 15 (D24), UAV creates 14,913; still no DrawIndexed,
index buffers, UpdateSubresource, new shaders (874 distinct DXBC,
98.6% MSL coverage unchanged) or save/profile activity, so title
press-start remains unproven and synthetic Enter+click injection
(polls 4200-4260) showed no transition. Beyond the cap a SIGSEGV
at Present 5771 (fault guest 0xc, fn_a47ea0 chain) is the next
stop point. Runtime compiles to Mach-O arm64; storage 59.4 GB.

## Phase 13 status (2026-12-16)

Injection on/off separated at cap 6000: off = clean exit 42,
on = SIGSEGV Present ~5,572 — but cap 12000 with injection off
also crashes (Present 7,542, EnterCriticalSection wrapper,
garbage CS), so the crash is time/state-caused and injection
only accelerates it. Disassembly: UI page code loads
"UI_Page_Common_curosrPcLayout"; the resource entry's container
owner field [container+0x28] is null, so [entry+4]=0 and CS
wrappers dereference [0+8]. Why that subsystem field is null is
the next watchpoint target. CS shim now rejects misaligned /
uncommitted-region CS addresses (log+skip); guest crash remains,
proving it is guest-side. No DrawIndexed, new shaders (874
distinct DXBC), save/profile or menu activity yet; furthest
clean exit Present 6000. kernel32.c compiles Mach-O arm64;
storage 60.1 GB.

## Phase 14 status (2026-12-16)

UI container traced (AC4_TRACE_UI): container+0x28 owner is NOT null;
the cursor-layout entry's resource field +0x14 is never set, so the
entry is created and destroyed every frame and intermittently races a
worker into a wild-pointer SIGSEGV in the 7fc310 chain. The layout
string lives in DataPC_extra.forge, which opens and streams, but
DataPC_TitleScreen.forge never opens and no save/profile activity
occurs. Injection timing was also wrong (fired before the UI page
first updated); repeated Enter+click injection from poll 4400 to
Present 7152 produced no transition, DrawIndexed, or new file
activity. Overlapped reads now log file+offset. Runtime compiles
Mach-O arm64. Next: find the load-completion path that sets
entry+0x14 / gates the TitleScreen world load.

## Phase 15 status (2026-12-16)

Entry+0x14 load path traced end to end (static report
`build/boot/phase15_static.md`): the only setter for a hash-registered
entry is `ad23a0`, called solely from the Flash/ActionScript layer
(`afea60` registration case, AS event code 0x18) when a named movie clip
instantiates; the other setter creates unregistered anonymous entries.
Container+0x60/+0x64 are FireTween jobs and a listener registry, not load
queues. No TitleScreen/forge-name string exists in the exe — forge/world
names are data-driven (`*.forge` enumeration), so the TitleScreen gate is
world/event state, not an exe literal. Dynamic counters (`[ui15]` in
runtime.c, cap-5000 run) prove the common UI page activates once, its
movie loads once and ticks/advances per frame, but `afea60` fires only
once (code 0xd) and registration never happens, and no second/title page
ever activates: upstream world state is not advancing. No shim fix was
proven, so none was applied and the resource pointer was not faked.
DataPC_TitleScreen.forge still never opens; no DrawIndexed/new shaders/
save activity; churn-race SIGSEGV at Present 4657 in that run. Runtime
compiles Mach-O arm64; storage 60.7 GB.
Next: movie frame/time progression + who fires GoToTitleScreenEvent.

## Phase 16 status (2026-12-16)
Movie playhead advances (98.4 s accumulated, root clip ~0.71 advances/tick);
0x1046b delta is the engine 1/15 s dt clamp, time shims healthy, no fix.
EI callbacks registered but never invoked; AS registration 0x18 never fires.
online-service init completes and Update/GetNextEvent are never polled — not the gate.
No second page / TitleScreen forge / DrawIndexed yet. See PLAN.md phase 16.

## Phase 17 status (2026-12-16)
Event dispatch fully traced: GoToTitleScreenEvent is data/reflection
constructed and queue-posted to TitleMenu's embedded listener; TitleMenu
state 0 advances on +0x128/config/video-done. Dynamic tracing proves
TitleMenu is never created ([0x4ded358]=0, ctor/update/handler zero hits),
video-done=1, config bytes 0, pageMgr ready — gate is upstream initial
world load (EngineLoadWorldEvent never posted/handled), consistent with
TitleScreen forge never opening. Ticking movie identified as globalMaster;
cursor layout movies live in DataPC_extra.forge at never-streamed offsets.
APC completion semantics fixed (ReadFileEx routines queued, alertable
waits return WAIT_IO_COMPLETION, WFMOEx consume fixed) and A/B exonerated
as the gate: clean Present 6200, same state, no DrawIndexed/new shaders.
Runtime compiles Mach-O arm64; storage 61.4 GB.
Next: initial world-load poster / main flow state machine.

## Phase 18 status (2026-12-16)
Initial world load found: WinMain 407d10 synthesizes config entry from
GameBootstrap default world (0x1333e0f7) and async-loads via 55c570
with callback 407a90 — EngineLoadWorldEvent is not the initial poster.
Config/cmdline/INI/registry and forge/data completeness exonerated;
no shim fix proven or applied, nothing faked. Dispatch case8 runs,
packages register, two 55f900 jobs post, delegate flush runs per
frame — but LoadingThread is starved inside a412c0 #92 deserialize
of object 0x837 in DataPC.forge (group loop a53a50/iterator a1e3c0,
stream offsets advancing to near file end by Present 7758; long run
then hit known churn-race SIGSEGV). TitleScreen forge, TitleMenu,
DrawIndexed, new shaders and save activity remain downstream of
that job. Clean Present 6200 run reproduced. Storage 62.3 GB.
Next: per-iteration deserialize id/parent logging to split long
group vs iterator cycle vs chunk short-read. See PLAN.md phase 18.

## Phase 19 status (2026-12-16)
Deserialize verdict proven with AC4_TRACE_DESER19 sampled logging:
0x837 is a long group deserialize, not an iterator cycle, demand-load
loop, or short-read — a53a50 stays at iter=1, a50b70 returns 13,146
sub-entries, ids distinct/climbing, refills exact. It does not exit
here because -O0 lifted deserialize runs 200-400ms per sub-entry on
the shared host (~1h estimated for the group) and the known UI
entry-churn race SIGSEGV (ac6589/d587f9) kills long runs at Present
~5,800-7,700 first. No shim/file fix proven or applied, nothing
faked; title gate still starved. AC4_D3D_QUIET added (census
unchanged). Runtime+d3d11trace compile Mach-O arm64; storage 69.9 GB.
Next: fix churn race at root or speed harness (clang -O1), rerun to
gate open, census title scene. See PLAN.md phase 19.

## Phase 20 status (2026-12-16)
Race fidelity fixes (CS lifetime/dynamic table, VirtualAlloc commit
no-zero, thread-priority mapping, RACE20 ring instrumentation default
off) + selective 23-hot-chunk clang -O1 fast harness (~1.3x subentries,
1.5x 9fbda0 per Present). Combined guard crashed earlier with RACE20 on;
A/B proved pre-existing race exposed by fast timing, race runtime not a
regression, fix not proven. Fast+race RACE20-off cap5000 crash rate
~1/3; long cap30000 crashed Present 4718 ac6589. 0x837 deserialize,
TitleScreen forge, TitleMenu, DrawIndexed still unreached; census/shaders
unchanged. Storage 77.69 GB. See PLAN.md phase 20.

## Phase 21 status (2026-12-16/17)
Race root was shim-side, not guest UI churn (ring proved churn clean):
D3D traced dispatch was unsynchronized across guest threads and Release
leaked every object (101k UAV creates, 117k live heap blocks, registry
exhausted). Fixed with dispatch mutex + slot reuse + heap free on final
Release; WFMO atomic consume also fixed (not root). Crash rate cap5000:
before 4/5 crash ring-on (~1/3 ring-off phase20), after 0/5 crash.
Gate opened: TitleScreen + WhiteRoom forges open/read, textures 325,
buffers 216, no save/DrawIndexed census yet (loading timeout, no crash,
no pixels/title claim). Storage 77.80 GB. See PLAN.md phase 21.

## Phase 22 status (2026-12-17)
Profile counters proved dispatch was the hotspot: 95.9M guest calls
with two 402-entry linear import scans each, plus arena_alloc
99.9M, alloc_find 61.1M and find_obj 70.7M scan iterations.
Fixed with semantics-preserving indexes only: va->fn dispatch hash
(imports+lifted+dynamic, old search as fallback), exact-order arena
free list + base hash (same first-fit addresses), find_obj va hash
(phase-21 mutex/free/singleton semantics unchanged, WFMO untouched).
Scan averages after: arena 6201->35.8, alloc_find 7865->29.1,
find_obj 127->1.0. kernel32_test 381/381, 0 crashes in 6 runs.
Long run: TitleScreen+WhiteRoom forges read, 325 textures, 216
buffers, SRV 350, Draw 18,897, Dispatch 8,322, 874 distinct shaders
(0 new, MSL 862/874), still no DrawIndexed/save/TitleMenu/pixels.
Stop point proven by call histogram + thread stacks: after title
deserialize jobs exit, worker spins in 8175c0 lock leaf (8162d0
x15.3M calls, CS enter/leave x3.98M), Present stuck. Next: identify
that critical section and its holder. Storage 65.5 GB. See PLAN.md.

## Phase 23 status (2026-12-17)
Spin site reinterpreted by disassembly: 8175c0 is
WaitForSingleObject([ecx],INFINITE), 8162d0 is SwitchToThread — most
threads block, one waiter (tid4148, nice 3) spins 13M+ yields on an
async-task flag while the deserialize holder (tid4104, nice 6)
CS-enters 4.2M+ times. SwitchToThread backoff A/B showed no
improvement and was removed. CS table (890 entries) was linear-scanned
under the global lock on every Enter/Leave; addr->CritSec hash index
added, semantics unchanged, wall A/B inconclusive, no unlock claimed.
Present stuck ~2034 in 360s run, 0 crashes, no DrawIndexed/TitleMenu
yet. kernel32.c compiles Mach-O arm64; storage 65.5 GB. See PLAN.md.

## Phase 24 status (2026-12-17)
Root cause found: lifter FPREM/FPREM1 never cleared x87 C2, so CRT
remainder loop (fprem/fnstsw/sahf/jp) spun forever on frame thread
after FXAM set C2; all other threads blocked, async task never
completed. Fixed ac4_fprem in cpu.h + lifter (quotient bits in
C0/C1/C3, C2 cleared), 10 generated sites patched per exe bytes
(9 fprem1, 1 fprem). Post-fix Present 2060->2306, new unknown VAs
seeded, tex2d 400, buffers 302, no DrawIndexed/TitleMenu yet.
New stop: all WFSO-blocked, tid4112 in CS enter; holder next.
kernel32.c Mach-O arm64; storage 65.8 GB. See PLAN.md.

## Phase 25 status (2026-12-17)
Deadlock proven and fixed: global CS 0x2ac269c is entered in one guest
thread and left from another; pthread recursive mutex refused the
non-owner leave, parking holder+waiter forever. Condvar CS model now
matches Windows leave semantics. A/B stuck Present2176/420s -> 2397/51s
twice, tex419 buffers316 distinct shaders 889 (+15), new stop unlifted
movmskpd f19ea8, still no DrawIndexed/TitleMenu/save. x87 audit fixed
fxam/fprem-quotient-bits/fscale/frndint-CW/fsin-fcos-fptan-C2/lahf/
fcom-C1, implemented fxtract/fsincos, 396-case Unicorn harness.
kernel32_test 381/381, Mach-O arm64 proof, storage 66.0 GB. See PLAN.md.

## Phase 26 status (2026-12-17)
SSE/MMX/x87 lifter tail implemented (movmskpd, punpck, pack, pslldq,
dup, addsub, shufpd, psadbw, movnt, cvt*2pi, mm compares, fisttp,
sal/clc/stc/cmc); closure TODO 1987 -> 1476, SSE tail zero.
Differential 53 insns x 300 cases vs Unicorn: 15900/15900 pass
(131 QEMU fisttp-overflow divergences documented). Scene reached:
clean Present-cap 6000, DrawIndexed 177438, IASetIndexBuffer 121615,
tex419 buffers477, no save/profile, no pixels. Distinct shaders
1105, MSL 1093/1105 fully (98.9%, VS/PS/CS 100%). Mach-O arm64
proof, storage 66.0 GB. See PLAN.md phase 26.

## Phase 27 status (2026-12-17)
Native Metal backend built against scene census: `src/metal/metal_backend.h`
ABI, portable recording impl + real-Metal `metal_backend_apple.mm`
(Apple-only), DXGI->Metal/ASTC format map, CB Map ring, pipeline
binary-archive cache with capped LRU live set, GS/HS/DS counted-skip
strategy. Behind `AC4_METAL_BACKEND=1`; default traced path unchanged.
Guard cap6000 clean exit 42 with backend counts matching census.
Apple .mm is shim-syntax-checked only; real SDK/MSL/device proof needs
Mac/CI + A13 (see `src/metal/APPLE_BUILD.md`). Next: iOS app shell/CI.

## Phase 28 status (2026-12-17)
iOS shell in `src/ios/` (CAMetalLayer, bake UI, settings presets with
2 GB default, touch/controller input shapes, RAM/FPS log, boot glue),
XcodeGen `project.yml` + local-only `.github/workflows/ios.yml`
(unsigned IPA; not pushed — Hamza decides). MSL verifier
`tools/verify_msl.sh`: structure 1093/1093 after fixing a proven
dxbc2msl comment bug; Metal compile needs Mac/CI. ASTC census/design:
`tools/forge_texture_census.py`, `src/metal/ASTC_PIPELINE.md`
(38 forges, 88,431 packages; installed estimate 16.2-17.8 GB).
Guard traced cap6000 clean. Nothing published/uploaded.

## Phase 29 status (2026-12-17)
Input wired end to end: AC4Input touch/GCController -> portable
`src/runtime/input_state` bridge -> bootshims GetDeviceState
(DIK256/DIMOUSESTATE20), XInputGetState (pad shape, 1167 when
disconnected) and GetAsyncKeyState; zero default keeps host census
identical (traced + metal cap6000 guards clean exit 42, tex419).
Pipeline keys recorded from census: full Apple-identical keys in both
backends, `build/data/pipeline_keys.bin` 108 keys x 56B for first-launch
bake. Texture correlation logging (`AC4_TRACE_TEXCORR`) + correlator/
payload-search tools: 105/165 non-trivial BC heads found inside forge
entries across 5 forges, full-payload FNV mismatch, layout NOT proven,
no ASTC sidecar guessed (see `src/metal/ASTC_PIPELINE.md`). Injection
runs past scene reached new code/resources (tex444, distinct shaders
1120, MSL 1108/1120 VS/PS/CS 100%); unknown VAs seeded, next f26a85;
no save/profile yet. Arm64 compile proof; storage ~66.1 GB.

## Phase 30 status (2026-12-17)
f26a85 relifted (161,193 fns). Texture init is mip-chain capable
(`ac4_metal_create_texture2d_subs`); `metal_forward_create` forwards all
subresources (guard: 1,849 subs / 73.5 MB), Apple uploads per mip/slice.
Per-subresource texcorr pinned mip layout for a subset: multi-mip BC1
mip0 exact hits 8/123, mip1 at mip0+8192 exactly in extra_chr entries
(header ~265-298 B + contiguous descending mip chain); most payloads
still unmatched, header fields unreversed, no ASTC sidecar guessed.
Traced + metal cap6000 guards clean exit 42. Injection repeat500 cap9000
reproduced tex444/VS269/PS963 new-code state, zero unknowns, no
save/profile, menu not proven. Arm64 + Apple shim syntax proof;
storage 66.08 GB. Local only. See PLAN.md phase 30.

## Phase 31 status (2026-12-17)
Texture header proven for BC1 (59 entries, 4 forges; w/h/mips + tight
chain u32 then mip0), chain pattern pins 130/263 BC creates / 5 forges;
unmatched payloads classified, chunked codec proven by 4-byte-deletion
samples but unidentified, so no ASTC sidecar guessed. Varied injection
(keys/click/pad env, old mode preserved) reaches DataPC_Intro.forge load
twice deterministically (tex538) then SIGSEGV in intro deserialize;
TitleMenu/save still not proven. Audio census: Wwise creates stereo
48kHz float source voice but SubmitSourceBuffer x0; banks/events parsed
(48,597 main events), Bink KB2 attract bug proven; native sink design in
src/runtime/AUDIO_DESIGN.md + audio_backend.h. Guard cap6000 clean
exit42, arm64 compile proof, storage 66.14 GB. Local only. See PLAN.md.

## Phase 32 status (2026-12-17)
Intro SIGSEGV root was shim arena commit (256MB of 512MB) handing out
PROT_NONE; fixed, injection reads past crash point tex593, guard cap6000
clean. Seq6 is Enter-confirm (click irrelevant); pad-from-boot partial
only. Texture chunk codec proven LZO1X+Adler32, decoder built, 162/263
creates byte-exact, BC2/BC3 headers validated. Wwise zero-submit proven:
shim never fires voice callbacks. Storage 66.87 GB. See PLAN.md phase 32.

## Phase 33 status (2026-12-17)
Intro forge streams fully (tex942, +169 shaders =1289, MSL 1277/1289
99.1%) then deterministic null-call/SIGSEGV stop, save/menu unproven,
8192-object registry correlate only. ASTC sidecar stage A: chunk-table
formula dep+44+c proven (88/88 + 900/900 sampled), index of 160 unique
chains covering 162/263 creates, ASTC proxy 37.8MB vs 40.9MB BC.
Audio callbacks delivered env-gated: submit flow proven 14068 buffers/
115MB real PCM, guard OFF cap6000 clean. Storage 67.33GB. Local only.
See PLAN.md phase 33.

## Phase 34 status (2026-12-17)
Intro-end stop proven: D3D registry 8192 cap (legitimate live objects,
not leak) -> untracked GetDesc garbage -> guest UAV loop heap
corruption. Chunked dynamic registry growth fix; run6 clean cap11000,
DrawIndexed 4,047,592, untracked 0, shaders 1651 MSL 99.3%, guard
cap6000 clean tex419. Save/menu/gameplay still unproven. ASTC stage B:
all-forge enumeration 18,415 unique chains, trace 263/263 matched,
BC1 normals -> ASTC 6x6 decided with data. Audio AVAudioEngine sink +
portable ring built/tested, default-off, not wired/SDK-proven.
Storage 67.95GB. Local only. See PLAN.md phase 34.

## Phase 35 status (2026-12-17)
Injection to Present15259/DI5.58M steady-state, save/menu/gameplay/new
forge still unproven, 10 new PS (1661 distinct, MSL99.3%). Audio sink
wired behind both env gates, ON cap3000 accounting exact, OFF guard
cap6000 clean. ASTC encoder absent (blocker, no download), enum3=BC1
1-bit alpha proven, raw enum0/7/8/9 keep-raw policy, sidecar lookup+
override implemented default-off host-tested. Arm64 compile proof,
storage 68.87GB. Local only. See PLAN.md phase 35.

## Private repo / CI (2026-12-17)
Private repo `kin137069-lgtm/ac4-ios` (PRIVATE, shell-only CI, no game
data, no lifted chunks). CI blocked on GitHub account billing
(payments failed / spending limit) — see PLAN.md phase 36b.
astcenc 5.7.1 (official ARM, hash-verified) in tools/astcenc/ (local).

## Phase 36 status (2026-12-17)
Sustained W+Shift+mouse-look vs no-input: identical forge/write/save
state, post-Intro self-running scene, save/menu/gameplay still
unproven; guest-watch logging added env-gated. ASTC sidecar hook
wired dry-run default-off, A/B exact 263 would-override fallback.
Bink census/design done; KB2 attract fix gated A/B proven, Bink2
video decoder source is blocker. Storage 70.20GB. Local only.
See PLAN.md phase 36.

CI: public repo the-good-pirate, run 50093620246 SUCCESS (macos-latest,
43s), shell-only unsigned IPA artifact TheGoodPirate-unsigned-ipa,
SHA-256 37cb0e02c9f080f51d78590dc4f26dbe46c23f2cf07c7666047f878664e431d2.

## Phase 37 status (2026-12-17)
ASTC sample transcode measured (22 chains): BC1 6x6 ~33.6-34.5dB,
BC2/BC3 4x4 49.4/38.9dB, ship sidecar+raw 3.503GB, full thorough
~8.6 core-h / medium ~3 core-h; manifest v1 validated 22/22 lookup.
Assassin4.ini persistence + Bink KB2 flipped default ON with kill
switches, A/B guard cap6000 clean tex419. Camera watch proves
post-Intro eye drift identical with/without sustained input
(self-running scene); save/menu/gameplay still unproven.
Storage 72.03GB. See PLAN.md phase 37.

## Phase 38 Track C status (2026-12-17)
Lifted-chunk delivery design: 64 chunks + table 854.8MB source
(~122MB compressed), arm64 -O1 samples extrapolate 235-255MB objects
/ 220-235MB text, subset ld64.lld Mach-O link proven locally
(strict link misses only 20 libc/libm symbols, no SDK). Public CI
must stay shell-only (public artifacts are world-readable);
recommended full build is private repo + private macOS CI linking a
hash-pinned precompiled arm64 archive from a private release asset,
blocked on GitHub billing/Hamza approval + project.yml chunk-path/
AC4_HAVE_LIFTED_CHUNKS fixes. Detail build/boot/phase38_delivery/REPORT.md.

## Phase 38 status (2026-12-17)
Full ASTC transcode complete: 10,279/10,279 chains, sidecar
3,008,806,832B verified, PSNR = phase37 medium sample. State-driven
menu confirm 4/4; scene proven gameplay-idle with pad-routed control
(keyboard/interact no movement, pad eye decisively different, one
unknown VA seeded closure 161,213); save/menu still unproven.
Guard cap6000 tex419. Storage 79.3GB. See PLAN.md phase 38.

## Phase 39 status (2026-12-17)
Pad map proven: left stick move, right stick look, Start pause/menu
toggle, Back page toggle, A/X/Y distinct effects, B weak; save still
unproven (zero write opens). ASTC real upload wired env-gated with
dry-run default preserved; wrong pre-39 MTL ASTC ids corrected to
LDR 204/206/208/212; A/B cap6000 uploaded 263/263 textures
63.8MB, guard tex419 exit42. project.yml split shell (public CI
unchanged) vs private full target (chunk path/define/opt-strip
fixed, arm64 -O1 samples measured). Storage 80.99GB. See PLAN.md.

## Phase 40 status (2026-12-18)
Full lifted archive compiled locally: 65/65 arm64 -O1 TUs, 0 failures,
255 MB private archive (never public), SDK-less link probe formed
236 MB Mach-O PIE missing only 20 libSystem/libm symbols strict.
Menu hunt: Start submenu entries and Back page mapped by census,
save still unproven (zero writes); left-stick north/south/west proven,
east blocked unproven. ASTC SRV format override wired env-gated,
263/263 SRV overrides on upload A/B, dry/default exact, guard
cap6000 tex419. Next: private full SDK link + device proof.

## Phase 41 status (2026-12-18)
Save census exhausted main/submenu/Back entries with zero writes;
blocker pinned (no SAVE_Write observed, persistence shims unbuilt).
East movement block exonerated delivery/recipe, cause unproven.
Data staging measured: payload 21,474,614,073B, installed ~21.73GB,
all SP DLC in; MSL regeneration and staging dirs are blockers.
Private full-build workflow template ready local; blockers are private
CI billing/minutes, derived-asset storage approval, signing route.
Guard cap6000 tex419 exit42, storage 83.79GB. See PLAN.md phase 41.

## Phase 42 status (2026-12-18)
Readiness fixes applied (entitlements full-only, launch screen/icon,
version 0.42, pipeline_keys Documents fallback, Documents log mirror,
archive target, public workflow MSL-arg fix, bake-done marker).
MSL regenerated 1649 .msl structure-verified (compile pending Mac).
Save still unproven after submenu right/left + main k9/k10 probes;
east cause unproven, no wall claimed. Guard cap6000 tex419 exit42,
storage 84.26GB. Blockers: private CI billing, derived-storage
approval, signing. See PLAN.md phase 42.

## Phase 43-44 status (2026-12-18)
Save census exhausted main/submenu/deep incl. rb/lb x8 + A-after,
zero writes; east freeze persists X-shifted, cause unproven.
Staging payload 21,488,566,152B manifest-validated, Documents route
recommended; project.yml rsync -aL + shell staging guard (full only
by default, public CI shell-only). Signing: AltStore first proof;
tools/package_ipa.sh ad-hoc placeholder-signs data-less IPA with
increased-memory entitlement (dry-run tested 23/23, real codesign
needs Mac); AC4Perf logs os_proc_available_memory limit.
Guard cap6000 tex419 exit42, storage 84.61GB. Local only, no push
pending Hamza execution-risk go-ahead. See PLAN.md phase 43-44.

## Phase 45 status (2026-12-18)
Derived local-only (Hamza): no private upload, private-CI superseded.
Local full link proven: strict ld64.lld shell+runtime+liblifted,
ad-hoc signed data-less IPA 86.6MB local (not device-proven).
Host pixels: menu text rendered/read — Start reload/progress/
upgrades/crafting/inventory/challenges/database/options/quit,
submenu Edward upgrades, deep outfits (rb/lb sort), Back world map;
no save entry, save unproven. Guard cap6000 tex419 exit42 A/B exact,
storage ~86.8GB. No push pending go-ahead. See PLAN.md phase 45.

## Phase 46 status (2026-12-18)
Pixel dialogs/pages read: reload (last checkpoint/restart memory),
quit (to main menu), progress/challenges/database/options pages;
no save entry, checkpoint/autosave only, save unproven zero writes.
Tracked Metal.h extern "C" + errno __error fixes; rebuilt local
data-less IPA 73,158,305B sha256 b3c0ee53...a8122, strict link,
ad-hoc verified, device untested. Staging + entitlement guides in
build/boot/phase46_staging_guide.md. Guard cap6000 tex419 exit42.
Storage ~87.7GB. Local only, no push. See PLAN.md phase 46.

## Phase 47 dyld fix status (2026-12-18)
Device crash fixed at root: _os_proc_available_memory weak-def
import removed, runtime dlsym lookup with 0 fallback (AC4Perf.m).
Audit zero weak imports remain (chained fixups weak ordinal 1->0).
Rebuilt data-less IPA 73,159,083B sha256 d9672a56...605a0 in
build/boot/phase47_link/, Drive file replaced same link.
Device retest pending. See PLAN.md phase 47 dyld fix.

## Phase 224 local status (2026-12-27)
ReportEventA wType bound (EVENTLOG 0/1/2/4/8/16 only, was TRUE for any type), local only NO IPA/push. Host test PASS, bootshims syntax rc0, storage ~91.38GB/100GB. Phone FPS/frames unproven. See build/boot/phase224_local.md.

## Phase 225 local status (2026-12-27)
SHGetSpecialFolderPathW csidl bound (ids <=0x3d, flags subset of 0xd800 only, was TRUE+save path for any csidl), local only NO IPA/push. Host test PASS, bootshims syntax rc0, storage ~91.37GB/100GB. Phone FPS/frames unproven. See build/boot/phase225_local.md.

## Phase 226 local status (2026-12-28)
PeekMessageA wRemoveMsg bound (bits subset of 0x046f0003 only, was any bit0-set flag removing a message), local only NO IPA/push. Host test PASS, bootshims syntax rc0, storage ~91.37GB/100GB. Phone FPS/frames unproven. See build/boot/phase226_local.md.

## Phase 227 local status (2026-12-28)
SystemParametersInfoA fWinIni bound (bits subset of 0x3 only, was fWinIni ignored), local only NO IPA/push. Host test PASS, bootshims syntax rc0, storage ~91.37GB/100GB. Phone FPS/frames unproven. See build/boot/phase227_local.md.

## Phase 228 local status (2026-12-28)
LoadImageA fuLoad bound (bits subset of 0xb0f1 only, was fuLoad ignored), local only NO IPA/push. Host test PASS, bootshims syntax rc0, storage ~91.41GB/100GB. Phone FPS/frames unproven. See build/boot/phase228_local.md.

## Phase 231 status (2026-12-28)
Scene traffic decisive logging (worst-CB indices/dispatch/copy/pass-pixels/maps/ring/top-op, bind-class and Map-byte counters, AC4LOG113 v231= pf splits), counters only, zero behaviour change, local only NO IPA/push. Host test PASS, apple.mm syntax rc0, storage ~91.41GB/100GB. Phone FPS/frames unproven; next logs name the GPU hog class. See build/boot/phase231_trafficlog.md.

## Phase 232 status (2026-12-28)
Private test 1.19/119 built from phase230, Drive verified shared=false, delivered; Hamza test pending, blocks/FPS not claimed fixed. See build/boot/phase232_119.md.

## Phase 233 local status (2026-12-28)
SetPixelFormat ppfd bound (readable 40B descriptor, nSize>=40, nVersion==1 only, was ppfd ignored), local only NO IPA/push. Host test PASS, bootshims syntax rc0. Phone FPS/frames unproven. See build/boot/phase233_local.md.

## Phase 234 local status (2026-12-28)
RegOpenKeyExA ulOptions 0/8 + RegCreateKeyExA Reserved 0 bound (was arg2 ignored), valid calls exact prior, local only NO IPA/push. Host test PASS incl 9 phase234 asserts, bootshims syntax rc0, storage ~91.24GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase234_local.md.

## Phase 235 local status (2026-12-28)
ExtEscape buffer bound (non-negative sizes, readable buffer for nonzero size only, was sizes/buffers ignored), valid calls exact prior, local only NO IPA/push. Host test PASS incl 7 phase235 asserts, bootshims syntax rc0, storage ~91.24GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase235_local.md.

## Phase 236 local status (2026-12-28)
CreateSemaphoreA counts bound (initial>=0, maximum>0, initial<=maximum only, was any pair issuing a handle), valid calls exact prior, local only NO IPA/push. Host test PASS incl 8 phase236 asserts, kernel32 syntax rc0, storage ~91.09GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase236_local.md.

## Phase 237 local status (2026-12-28)
ReleaseSemaphore count bound (release>0, count+release<=maximum only, was negative releases shrinking the count and over-maximum clamping, both TRUE), valid calls exact prior, local only NO IPA/push. Host test PASS incl 10 phase237 asserts, kernel32 syntax rc0, storage ~91.09GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase237_local.md.

## Phase 238 local status (2026-12-28)
LockFileEx flags/reserved bound (flags subset of 1|2, dwReserved==0 only, was unknown bits dropped and any reserved accepted), valid calls exact prior, local only NO IPA/push. Host test PASS incl 8 phase238 asserts, kernel32 syntax rc0, storage ~91.10GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase238_local.md.

## Phase 239 local status (2026-12-28)
TerminateProcess handle bound (GetCurrentProcess pseudo handle only, was any handle incl NULL/garbage exiting this process), valid call exact prior, local only NO IPA/push. Host test PASS incl 6 phase239 asserts, kernel32 syntax rc0, storage ~91.10GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase239_local.md.

## Phase 240 local status (2026-12-28)
IsValidLocale flags bound (nonempty subset of LCID_INSTALLED|LCID_SUPPORTED only, was dwFlags ignored), valid calls exact prior, local only NO IPA/push. Host test PASS incl 6 phase240 asserts, kernel32 syntax rc0, storage ~91.34GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase240_local.md.

## Phase 241 local status (2026-12-28)
FreeLibrary NULL bound (NULL now FALSE/6, was TRUE via the module_name(0) exe alias), every non-NULL handle exact prior, local only NO IPA/push. Host test PASS incl 6 phase241 asserts, kernel32 syntax rc0, storage ~91.34GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase241_local.md.

## Phase 242 local status (2026-12-28)
GetStringTypeW dwInfoType bound (CT_CTYPE1/2/3 only, was dwInfoType ignored, any value TRUE + writes), valid calls exact prior, local only NO IPA/push. Host test PASS incl 6 phase242 asserts, kernel32 syntax rc0, storage ~91.35GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase242_local.md.

## Phase 243 local status (2026-12-28)
HeapSet/QueryInformation heap handle bound (issued heaps only, was handle ignored), valid calls exact prior, local only NO IPA/push. Host test PASS incl 6 phase243 asserts, kernel32 syntax rc0, storage ~91.35GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase243_local.md.

## Phase 244 local status (2026-12-28)
HeapAlloc/Free/ReAlloc/Size heap handle bound (issued heaps only, was handle ignored), valid calls exact prior, local only NO IPA/push. Host test PASS incl 6 phase244 asserts, kernel32 syntax rc0, storage ~91.38GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase244_local.md.

## Phase 245 local status (2026-12-28)
HeapCreate args bound (documented flOptions only, initial<=nonzero maximum; was all args ignored), valid calls exact prior, local only NO IPA/push. Host test PASS incl 6 phase245 asserts, kernel32 syntax rc0, storage ~91.37GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase245_local.md.

## Phase 246 local status (2026-12-28)
HeapAlloc/Free/ReAlloc/Size flags bound (documented dwFlags masks only, was unknown bits ignored), valid calls exact prior, local only NO IPA/push. Host test PASS incl 7 phase246 asserts, kernel32 syntax rc0, storage ~91.38GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase246_local.md.

## Phase 247 local status (2026-12-28)
LocalAlloc uFlags bound (LMEM_VALID_FLAGS 0x0f72 only, was unknown bits ignored), valid calls exact prior, local only NO IPA/push. Host test PASS incl 7 phase247 asserts, kernel32 syntax rc0, storage ~91.58GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase247_local.md.

## Phase 248 local status (2026-12-28)
VirtualFree dwFreeType bound (exactly MEM_DECOMMIT/MEM_RELEASE, was combined/unknown bits ignored), valid calls exact prior, local only NO IPA/push. Host test PASS incl 7 phase248 asserts, kernel32 syntax rc0, storage ~91.58GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase248_local.md.

## Phase 249 local status (2026-12-28)
LocalFree failure error bound (invalid/double-free now handle + ERROR_INVALID_HANDLE(6), was stale last-error), success/NULL exact prior, local only NO IPA/push. Host test PASS incl 6 phase249 asserts, kernel32 syntax rc0, storage ~91.58GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase249_local.md.

## Phase 250 local status (2026-12-28)
VirtualAlloc flAllocationType bound (documented types only, was unknown bits ignored), valid calls exact prior, local only NO IPA/push. Host test PASS incl 8 phase250 asserts, kernel32 syntax rc0, storage ~91.38GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase250_local.md.

## Phase 251 local status (2026-12-28)
GetTimeZoneInformation failure error bound (unreadable buffer now TIME_ZONE_ID_INVALID + ERROR_INVALID_PARAMETER(87), was stale last-error), readable buffer exact prior, local only NO IPA/push. Host test PASS incl 4 phase251 asserts, kernel32 syntax rc0, storage ~91.38GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase251_local.md.

## Phase 252 local status (2026-12-28)
Move/Copy/RemoveDirectory unreadable-path error bound (FALSE + ERROR_INVALID_PARAMETER(87), was stale last-error), readable paths exact prior, local only NO IPA/push. Host test PASS incl 4 phase252 asserts, kernel32 syntax rc0, storage ~91.38GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase252_local.md.

## Phase 253 local status (2026-12-28)
GetFullPathNameA/W name error bound (unreadable name now 0 + ERROR_INVALID_PARAMETER(87), was stale last-error), readable names exact prior, local only NO IPA/push. Host test PASS incl 4 phase253 asserts, kernel32 syntax rc0, storage ~91.38GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase253_local.md.

## Phase 254 local status (2026-12-28)
ExpandEnvironmentStringsA source error bound (unreadable source now 0 + ERROR_INVALID_PARAMETER(87), was stale last-error), readable source exact prior, local only NO IPA/push. Host test PASS incl 4 phase254 asserts, kernel32 syntax rc0, storage ~91.38GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase254_local.md.

## Phase 255 local status (2026-12-28)
SystemTimeToFileTime date bound (real calendar dates only, was impossible dates converting), valid dates exact prior, local only NO IPA/push. Host test PASS incl 8 phase255 asserts, kernel32 syntax rc0, storage ~91.38GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase255_local.md.

## Phase 256 local status (2026-12-28)
GetStartupInfoW cb bound (short declared struct no longer overwritten past cb), cb==0/cb>=68 exact prior, local only NO IPA/push. Host test PASS incl 6 phase256 asserts, kernel32 syntax rc0, storage ~91.38GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase256_local.md.

## Phase 257 local status (2026-12-28)
GetExitCodeThread pseudo-handle bound (GetCurrentThread handle now TRUE/STILL_ACTIVE 259, was FALSE/6), issued/invalid exact prior, local only NO IPA/push. Host test PASS incl 6 phase257 asserts, kernel32 syntax rc0, storage ~91.38GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase257_local.md.

## Phase 258 local status (2026-12-28)
SetHandleCount cap bound (reported handles capped at documented max 255, was echoing any request), <=255 exact prior, local only NO IPA/push. Host test PASS incl 5 phase258 asserts, kernel32 syntax rc0, storage ~91.38GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase258_local.md.

## Phase 259 local status (2026-12-28)
GetFileSizeEx error bound (valid handle + unreadable out now FALSE/87, was FALSE/6), bad handle/valid exact prior, local only NO IPA/push. Host test PASS incl 4 phase259 asserts, kernel32 syntax rc0, storage ~91.38GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase259_local.md.

## Phase 260 local status (2026-12-28)
GetFileInformationByHandle error bound (valid handle + unreadable out now FALSE/87, was FALSE/6), bad handle/valid exact prior, local only NO IPA/push. Host test PASS incl 4 phase260 asserts, kernel32 syntax rc0, storage ~91.62GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase260_local.md.

## Phase 261 local status (2026-12-28)
FreeLibrary unknown-module error bound (unknown module now FALSE/126, was FALSE with stale last-error), NULL/known exact prior, local only NO IPA/push. Host test PASS incl 6 phase261 asserts, kernel32 syntax rc0, storage ~91.62GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase261_local.md.

## Phase 262 local status (2026-12-28)
GetExitCodeThread error bound (valid/pseudo handle + unreadable out now FALSE/87, was FALSE/6), bad handle/valid exact prior, local only NO IPA/push. Host test PASS incl 4 phase262 asserts, kernel32 syntax rc0, storage ~91.62GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase262_local.md.

## Phase 263 local status (2026-12-28)
ReleaseSemaphore previous-count out bound (non-NULL unreadable lpPreviousCount now FALSE/87, no release, was skipped then TRUE), NULL/readable/bad-handle/bad-count/over-maximum exact prior, local only NO IPA/push. Host test PASS incl 5 phase263 asserts, kernel32 syntax rc0, storage ~91.62GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase263_local.md.

## Phase 264 local status (2026-12-28)
CreateThread thread-id out bound (non-NULL unreadable lpThreadId now NULL/87, no thread created, was skipped then handle returned), NULL/readable/creation-failure exact prior, local only NO IPA/push. Host test PASS incl 5 phase264 asserts, kernel32 syntax rc0, storage ~91.62GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase264_local.md.

## Phase 265 local status (2026-12-28)
GetFileSize file-size-high out bound (non-NULL unreadable lpFileSizeHigh now INVALID_FILE_SIZE/87, was skipped then low size + ERROR_SUCCESS), NULL/readable/bad-handle/size-failure exact prior, local only NO IPA/push. Host test PASS incl 5 phase265 asserts, kernel32 syntax rc0, storage ~91.62GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase265_local.md.

## Phase 266 local status (2026-12-28)
SetFilePointer file-pointer-high in/out bound (non-NULL unreadable lpDistanceToMoveHigh now INVALID_SET_FILE_POINTER/87 before any seek, was ignored both sides and seek ran low-dword-only with ERROR_SUCCESS), NULL/readable/bad-handle/dir/bad-method exact prior, local only NO IPA/push. Host test PASS incl 5 phase266 asserts, kernel32 syntax rc0, storage ~91.62GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase266_local.md.

## Phase 267 local status (2026-12-28)
WideCharToMultiByte used-default-char out bound (non-NULL unreadable lpUsedDefaultChar now 0/87 before any conversion, was skipped then byte count returned as success), NULL/readable/bad-src exact prior, local only NO IPA/push. Host test PASS incl 5 phase267 asserts, kernel32 syntax rc0, storage ~91.62GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase267_local.md.

## Phase 268 local status (2026-12-28)
VirtualProtect old-protect out bound (non-NULL unreadable lpflOldProtect now 0/87 before any protection change, was skipped after changing protection then success returned), NULL/readable/bad-size/bad-prot exact prior, local only NO IPA/push. Host test PASS incl 5 phase268 asserts, kernel32 syntax rc0, storage ~91.63GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase268_local.md.

## Phase 269 local status (2026-12-28)
WriteConsoleW chars-written out bound (non-NULL unreadable lpNumberOfCharsWritten now FALSE/87 before any character is written, was skipped then characters written and TRUE returned), NULL/readable/bad-handle/buffer/reserved exact prior, local only NO IPA/push. Host test PASS incl 5 phase269 asserts, kernel32 syntax rc0, storage ~91.63GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase269_local.md.

## Phase 270 local status (2026-12-28)
RegCreateKeyExA disposition out bound (non-NULL unreadable lpdwDisposition now 87 before any key/handle creation, was skipped then key created, handle issued and ERROR_SUCCESS returned), NULL/readable/open/bad-out/subkey/path/arg2 exact prior, local only NO IPA/push. Host test PASS incl 5 phase270 asserts, bootshims syntax rc0, storage ~91.63GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase270_local.md.

## Phase 271 local status (2026-12-28)
ReadFile bytes-read out bound (non-NULL unreadable lpNumberOfBytesRead now FALSE/87 before any transfer, was skipped then transferred and TRUE returned), NULL/readable/bad-buffer/handle/dir/access/overlapped exact prior, local only NO IPA/push. Host test PASS incl 5 phase271 asserts, kernel32 syntax rc0, storage ~91.63GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase271_local.md.

## Phase 272 local status (2026-12-28)
WriteFile bytes-written out bound (non-NULL unreadable lpNumberOfBytesWritten now FALSE/87 before any write, was skipped then written and TRUE returned), NULL/readable/bad-buffer/handle/dir/access/overlapped exact prior, local only NO IPA/push. Host test PASS incl 5 phase272 asserts, kernel32 syntax rc0, storage ~91.63GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase272_local.md.

## Phase 273 local status (2026-12-28)
RegQueryValueExA type out bound (non-NULL unreadable lpType now 87 before any size/data write on hit, was skipped then ERROR_SUCCESS/MORE_DATA returned), NULL/readable/bad-handle/name/not-found exact prior, local only NO IPA/push. Host test PASS incl 5 phase273 asserts, bootshims syntax rc0, storage ~91.63GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase273_local.md.

## Phase 274 local status (2026-12-28)
RegQueryValueExA data-size out bound (non-NULL unreadable lpcbData now 87 before any type/size/data write on hit, was skipped with capacity 0 then ERROR_SUCCESS on size query/zero-length value), NULL/readable/bad-handle/name/not-found exact prior, local only NO IPA/push. Host test PASS incl 5 phase274 asserts, bootshims syntax rc0, storage ~91.63GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase274_local.md.

## Phase 275 local status (2026-12-28)
GetDeviceData count out bound (NULL/unreadable required pdwInOut now DIERR_INVALIDPARAM, was skipped then DI_OK returned), readable count exact prior, local only NO IPA/push. Host test PASS incl 5 phase275 asserts, bootshims syntax rc0, storage ~91.63GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase275_local.md.

## Phase 276 local status (2026-12-28)
GetAdaptersAddresses size out bound (NULL/unreadable required SizePointer now 87, was skipped then ERROR_NO_DATA returned), readable size exact prior, local only NO IPA/push. Host test PASS incl 5 phase276 asserts, bootshims syntax rc0, storage ~91.63GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase276_local.md.

## Phase 277 local status (2026-12-28)
WSAGetOverlappedResult outs bound (flags zero to arg4 lpdwFlags, was arg3 fWait/never written; NULL/unreadable either required out now WSAEFAULT 10014, was skipped then 996), both readable exact prior, local only NO IPA/push. Host test PASS incl 6 phase277 asserts, bootshims syntax rc0, storage ~91.63GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase277_local.md.

## Phase 278 local status (2026-12-28)
WSASendTo bytes-sent out bound (bytes-sent zero to arg3 lpNumberOfBytesSent, was arg4 dwFlags/never written; non-NULL unreadable arg3 now WSAEFAULT 10014, was skipped then WSAENETDOWN), NULL/readable exact prior, local only NO IPA/push. Host test PASS incl 5 phase278 asserts, bootshims syntax rc0, storage ~91.66GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase278_local.md.

## Phase 279 local status (2026-12-28)
WSARecvFrom bytes-recvd out bound (bytes-recvd zero to arg3 lpNumberOfBytesRecvd, was arg4 lpFlags/never written; non-NULL unreadable arg3 now WSAEFAULT 10014, was skipped then WSAENETDOWN), NULL/readable exact prior, local only NO IPA/push. Host test PASS incl 5 phase279 asserts, bootshims syntax rc0, storage ~91.70GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase279_local.md.

## Phase 280 local status (2026-12-28)
WSAIoctl bytes-returned out bound (non-NULL unreadable arg6 lpcbBytesReturned now WSAEFAULT 10014, was skipped then WSAENETDOWN), NULL/readable exact prior, local only NO IPA/push. Host test PASS incl 5 phase280 asserts, bootshims syntax rc0, storage ~91.70GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase280_local.md.

## Phase 281 local status (2026-12-28)
getsockopt optlen out bound (non-NULL unreadable arg4 optlen now WSAEFAULT 10014, was unchecked then WSAENETDOWN), NULL/readable exact prior, local only NO IPA/push. Host test PASS incl 5 phase281 asserts, bootshims syntax rc0, storage ~91.70GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase281_local.md.

## Phase 282 local status (2026-12-28)
getsockname namelen out bound (non-NULL unreadable arg2 namelen now WSAEFAULT 10014 at WS2_32 ordinal6 + WSOCK32 ordinal5, was unchecked then WSAENETDOWN), NULL/readable exact prior, local only NO IPA/push. Host test PASS incl 5 phase282 asserts, bootshims syntax rc0, storage ~91.70GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase282_local.md.

## Phase 283 local status (2026-12-28)
getpeername namelen out bound (non-NULL unreadable arg2 namelen now WSAEFAULT 10014, was unchecked then WSAENETDOWN), NULL/readable exact prior, local only NO IPA/push. Host test PASS incl 5 phase283 asserts, bootshims syntax rc0, storage ~91.70GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase283_local.md.

## Phase 284 local status (2026-12-28)
accept addrlen out bound (non-NULL unreadable arg2 addrlen now WSAEFAULT 10014, was unchecked then WSAENETDOWN), NULL/readable exact prior, local only NO IPA/push. Host test PASS incl 5 phase284 asserts, bootshims syntax rc0, storage ~91.70GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase284_local.md.

## Phase 285 local status (2026-12-28)
recvfrom fromlen out bound (non-NULL unreadable arg5 fromlen now WSAEFAULT 10014, was unchecked then WSAENETDOWN), NULL/readable exact prior, local only NO IPA/push. Host test PASS incl 5 phase285 asserts, bootshims syntax rc0, storage ~91.70GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase285_local.md.

## Phase 286 local status (2026-12-28)
WSARecvFrom fromlen out bound (non-NULL unreadable arg6 lpFromlen now WSAEFAULT 10014 before any write, was unchecked then WSAENETDOWN), NULL/readable exact prior, local only NO IPA/push. Host test PASS incl 5 phase286 asserts, bootshims syntax rc0, storage ~91.70GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase286_local.md.

## Phase 287 local status (2026-12-28)
WSARecvFrom flags out bound (non-NULL unreadable arg4 lpFlags now WSAEFAULT 10014 before any write, was unchecked then WSAENETDOWN), NULL/readable exact prior, local only NO IPA/push. Host test PASS incl 5 phase287 asserts, bootshims syntax rc0, storage ~91.70GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase287_local.md.

## Phase 288 local status (2026-12-28)
select timeval out bound (non-NULL unreadable arg4 timeval now WSAEFAULT 10014 before any write/sleep, was silently ignored then timeout 0), NULL/readable exact prior, local only NO IPA/push. Host test PASS incl 5 phase288 asserts, bootshims syntax rc0, storage ~91.70GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase288_local.md.

## Phase 289 local status (2026-12-28)
WSAIoctl out-buffer bound (nonzero cbOutBuffer with NULL/unfitting lpvOutBuffer span now WSAEFAULT 10014 before any write, was unchecked then WSAENETDOWN), cbOutBuffer 0/readable span exact prior, local only NO IPA/push. Host test PASS incl 5 phase289 asserts, bootshims syntax rc0, storage ~91.70GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase289_local.md.

## Phase 290 local status (2026-12-28)
setsockopt optval span bound (nonzero optlen with NULL/unfitting optval span now WSAEFAULT 10014, was unchecked generic WSA_FAIL then WSAENETDOWN), optlen 0/readable span exact prior, local only NO IPA/push. Host test PASS incl 5 phase290 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase290_local.md.

## Phase 291 local status (2026-12-28)
WSAIoctl in-buffer bound (nonzero cbInBuffer with NULL/unfitting lpvInBuffer span now WSAEFAULT 10014 before any write, was unchecked then WSAENETDOWN), cbInBuffer 0/readable span exact prior, local only NO IPA/push. Host test PASS incl 5 phase291 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase291_local.md.

## Phase 292 local status (2026-12-28)
bind addr span bound (nonzero addrlen with NULL/unfitting addr span now WSAEFAULT 10014 before any write, was unchecked generic WSA_FAIL then WSAENETDOWN), addrlen 0/readable span exact prior, local only NO IPA/push. Host test PASS incl 5 phase292 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase292_local.md.

## Phase 293 local status (2026-12-28)
connect addr span bound (nonzero addrlen with NULL/unfitting addr span now WSAEFAULT 10014 before any write, was unchecked generic WSA_FAIL then WSAENETDOWN), addrlen 0/readable span exact prior, local only NO IPA/push. Host test PASS incl 5 phase293 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase293_local.md.

## Phase 294 local status (2026-12-28)
send buf span bound (nonzero len with NULL/unfitting buf span now WSAEFAULT 10014 before any write, was unchecked generic WSA_FAIL then WSAENETDOWN), len 0/readable span exact prior, local only NO IPA/push. Host test PASS incl 5 phase294 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase294_local.md.

## Phase 295 local status (2026-12-28)
recv buf span bound (nonzero len with NULL/unfitting buf span now WSAEFAULT 10014 before any write, was unchecked generic WSA_FAIL then WSAENETDOWN), len 0/readable span exact prior, local only NO IPA/push. Host test PASS incl 5 phase295 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase295_local.md.

## Phase 296 local status (2026-12-28)
sendto buf span bound (nonzero len with NULL/unfitting buf span now WSAEFAULT 10014 before any write, was unchecked generic WSA_FAIL then WSAENETDOWN), len 0/readable span exact prior, local only NO IPA/push. Host test PASS incl 5 phase296 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase296_local.md.

## Phase 297 local status (2026-12-28)
recvfrom buf span bound (nonzero len with NULL/unfitting buf span now WSAEFAULT 10014 before any write, was unchecked then WSAENETDOWN; phase285 fromlen check kept), len 0/readable span exact prior, local only NO IPA/push. Host test PASS incl 5 phase297 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase297_local.md.

## Phase 298 local status (2026-12-28)
sendto addr span bound (nonzero tolen with NULL/unfitting to span now WSAEFAULT 10014 before any write, was unchecked then WSAENETDOWN; phase296 buf check kept), tolen 0/readable span exact prior, local only NO IPA/push. Host test PASS incl 5 phase298 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase298_local.md.

## Phase 299 local status (2026-12-28)
WSASendTo addr span bound (nonzero iToLen with NULL/unfitting lpTo span now WSAEFAULT 10014 before any write, was unchecked then WSAENETDOWN; phase278 bytes-sent check kept), iToLen 0/readable span exact prior, local only NO IPA/push. Host test PASS incl 5 phase299 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase299_local.md.

## Phase 300 local status (2026-12-28)
WSASendTo buffers array bound (nonzero dwBufferCount with NULL/unfitting lpBuffers WSABUF array now WSAEFAULT 10014 before any write, was unchecked then WSAENETDOWN; phase278/299 checks kept), count 0/readable array exact prior, local only NO IPA/push. Host test PASS incl 5 phase300 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase300_local.md.

## Phase 301 local status (2026-12-28)
WSARecvFrom buffers array bound (nonzero dwBufferCount with NULL/unfitting lpBuffers WSABUF array now WSAEFAULT 10014 before any write, was unchecked then WSAENETDOWN; phase279/286/287 checks kept), count 0/readable array exact prior, local only NO IPA/push. Host test PASS incl 5 phase301 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase301_local.md.

## Phase 302 local status (2026-12-28)
WSAGetOverlappedResult lpOverlapped bound (NULL/unreadable required arg1 now WSAEFAULT 10014 before any write, was unchecked then outs written + 996; phase277 outs check kept), readable arg1 exact prior, local only NO IPA/push. Host test PASS incl 5 phase302 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase302_local.md.

## Phase 303 local status (2026-12-28)
getsockopt optval span bound (nonzero *optlen with NULL/unfitting optval span now WSAEFAULT 10014 before any write, was unchecked then WSAENETDOWN; phase281 optlen check kept), NULL optlen/*optlen 0/readable span exact prior, local only NO IPA/push. Host test PASS incl 5 phase303 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase303_local.md.

## Phase 304 local status (2026-12-28)
accept addr span bound (nonzero *addrlen with NULL/unfitting addr span now WSAEFAULT 10014 before any write, was unchecked then WSAENETDOWN; phase284 addrlen check kept), NULL addrlen/*addrlen 0/readable span exact prior, local only NO IPA/push. Host test PASS incl 5 phase304 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase304_local.md.

## Phase 305 local status (2026-12-28)
getpeername name span bound (nonzero *namelen with NULL/unfitting name span now WSAEFAULT 10014 before any write, was unchecked then WSAENETDOWN; phase283 namelen check kept), NULL namelen/*namelen 0/readable span exact prior, local only NO IPA/push. Host test PASS incl 5 phase305 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase305_local.md.

## Phase 306 local status (2026-12-28)
getsockname name span bound (nonzero *namelen with NULL/unfitting name span now WSAEFAULT 10014 before any write, was unchecked then WSAENETDOWN; phase282 namelen check kept), NULL namelen/*namelen 0/readable span exact prior, local only NO IPA/push. Host test PASS incl 5 phase306 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase306_local.md.

## Phase 307 local status (2026-12-28)
recvfrom/WSARecvFrom from span bound (nonzero *fromlen with NULL/unfitting from span now WSAEFAULT 10014 before any write, was unchecked then WSAENETDOWN; phases285/286 fromlen checks kept), NULL fromlen/*fromlen 0/readable span exact prior, local only NO IPA/push. Host test PASS incl 5 phase307 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase307_local.md.

## Phase 308 local status (2026-12-28)
select fd_set bound (non-NULL unreadable arg1-arg3 fd_set now WSAEFAULT 10014 before any write/sleep, was silently treated as empty then timeout 0 returned; phase288 timeout check kept), NULL/readable sets exact prior, local only NO IPA/push. Host test PASS incl 5 phase308 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase308_local.md.

## Phase 309 local status (2026-12-28)
WSA arg7 lpOverlapped bound (WSAIoctl/WSASendTo/WSARecvFrom non-NULL unreadable arg7 now WSAEFAULT 10014 before any write, was unchecked then WSAENETDOWN), NULL/readable arg7 exact prior, local only NO IPA/push. Host test PASS incl 5 phase309 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase309_local.md.

## Phase 310 local status (2026-12-28)
WSASocketA arg3 lpProtocolInfo bound (non-NULL unreadable arg3 now WSAEFAULT 10014 before any write, was unchecked then WSAENETDOWN), NULL/readable arg3 exact prior, local only NO IPA/push. Host test PASS incl 5 phase310 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase310_local.md.

## Phase 311 local status (2026-12-28)
gethostbyname name bound (non-NULL unreadable arg0 name now WSAEFAULT 10014 returning NULL, was unchecked then empty-name local hostent success), NULL/readable arg0 exact prior, local only NO IPA/push. Host test PASS incl 5 phase311 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase311_local.md.

## Phase 312 local status (2026-12-28)
getaddrinfo node bound (non-NULL unreadable arg0 node now WSAEFAULT 10014, nothing written, was unchecked then empty-node loopback success), NULL/readable arg0 exact prior, local only NO IPA/push. Host test PASS incl 5 phase312 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase312_local.md.

## Phase 313 local status (2026-12-28)
getaddrinfo service bound (non-NULL unreadable arg1 service now WSAEFAULT 10014, nothing written, was unchecked then empty-service port-0 loopback success; phase312 node check kept), NULL/readable exact prior, local only NO IPA/push. Host test PASS incl 5 phase313 asserts, bootshims syntax rc0, storage ~91.78GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase313_local.md.

## Phase 314 local status (2026-12-28)
getaddrinfo hints bound (non-NULL unreadable arg2 hints now WSAEFAULT 10014, nothing written, was unchecked then default-field loopback success), NULL/readable arg2 exact prior, local only NO IPA/push. Host test PASS incl 5 phase314 asserts, bootshims syntax rc0, storage ~91.78GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase314_local.md.

## Phase 315 local status (2026-12-28)
getaddrinfo res bound (NULL/unreadable arg3 res now WSAEFAULT 10014 before any write/alloc, was unchecked then phase164 11001 fallback), readable arg3 exact prior, local only NO IPA/push. Host test PASS incl 5 phase315 asserts, bootshims syntax rc0, storage ~91.78GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase315_local.md.

## Phase 316 local status (2026-12-28)
getnameinfo sa bound (NULL/unreadable arg0 sa now WSAEFAULT 10014 before any write, was 11001 after clearing host/serv), readable arg0 exact prior, local only NO IPA/push. Host test PASS incl 5 phase316 asserts, bootshims syntax rc0, storage ~91.78GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase316_local.md.

## Phase 317 local status (2026-12-28)
getnameinfo host bound (NULL/unfitting declared host/hostlen span now WSAEFAULT 10014 before any write, was unchecked before buffer clearing then 11001 or late WSAEFAULT), hostlen 0/readable span exact prior, local only NO IPA/push. Host test PASS incl 5 phase317 asserts, bootshims syntax rc0, storage ~91.78GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase317_local.md.

## Phase 318 local status (2026-12-28)
getnameinfo serv bound (servlen nonzero with NULL/unfitting arg4 serv span now WSAEFAULT 10014 before any write, was unchecked then host cleared and 11001/late WSAEFAULT), servlen 0/readable span exact prior, local only NO IPA/push. Host test PASS incl 5 phase318 asserts, bootshims syntax rc0, storage ~91.79GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase318_local.md.

## Phase 319 local status (2026-12-28)
getnameinfo outs bound (hostlen 0 and servlen 0, neither output requested, now WSAEINVAL 10022 before any write, was success 0), either length nonzero exact prior, local only NO IPA/push. Host test PASS incl 5 phase319 asserts, bootshims syntax rc0, storage ~91.79GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase319_local.md.

## Phase 320 local status (2026-12-28)
getnameinfo salen bound (arg1 salen<16 now WSAEINVAL 10022 before any write, was ignored then success 0/11001 from bytes beyond the declared sockaddr), salen>=16 exact prior, local only NO IPA/push. Host test PASS incl 5 phase320 asserts, bootshims syntax rc0, storage ~91.79GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase320_local.md.

## Phase 321 local status (2026-12-28)
getnameinfo flags bound (arg6 unknown bits outside documented NI_* mask 0x1f now WSAEINVAL 10022 before any write, was ignored then success 0/11001), any documented subset exact prior, local only NO IPA/push. Host test PASS incl 5 phase321 asserts, bootshims syntax rc0, storage ~91.79GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase321_local.md.

## Phase 322 local status (2026-12-28)
getaddrinfo node/service bound (node and service both NULL now 11001 with *res cleared before any alloc, was loopback success), either pointer given exact prior, local only NO IPA/push. Host test PASS incl 5 phase322 asserts, bootshims syntax rc0, storage ~91.79GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase322_local.md.

## Phase 323 local status (2026-12-28)
WSAStartup version bound (undocumented 0.x/1.2+/3.x+ now WSAVERNOTSUPPORTED 10092, no refcount bump, was success), documented 1.0/1.1/2.0-2.2 exact prior, local only NO IPA/push. Host test PASS incl 6 phase323 asserts, bootshims syntax rc0, storage ~91.79GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase323_local.md.

## Phase 324 local status (2026-12-28)
closesocket initialisation bound (before WSAStartup/after last WSACleanup now WSANOTINITIALISED 10093, was WSAENOTSOCK 10038), initialised exact prior, local only NO IPA/push. Host test PASS incl 5 phase324 asserts, bootshims syntax rc0, storage ~91.79GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase324_local.md.

## Phase 325 local status (2026-12-28)
WSACreateEvent initialisation bound (before WSAStartup/after last WSACleanup now WSA_INVALID_EVENT/WSANOTINITIALISED 10093, nothing issued, was success), initialised exact prior, local only NO IPA/push. Host test PASS incl 5 phase325 asserts, bootshims syntax rc0, storage ~91.79GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase325_local.md.

## Phase 326 local status (2026-12-28)
getaddrinfo initialisation bound (before WSAStartup/after last WSACleanup now WSANOTINITIALISED 10093 before any write/alloc, was loopback success/11001), initialised exact prior, local only NO IPA/push. Host test PASS incl 5 phase326 asserts, bootshims syntax rc0, storage ~91.79GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase326_local.md.

## Phase 327 local status (2026-12-28)
getnameinfo initialisation bound (before WSAStartup/after last WSACleanup now WSANOTINITIALISED 10093 before any write, was success 0/11001), initialised exact prior, local only NO IPA/push. Host test PASS incl 5 phase327 asserts, bootshims syntax rc0, storage ~91.79GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase327_local.md.

## Phase 328 local status (2026-12-28)
WSACloseEvent initialisation bound (before WSAStartup/after last WSACleanup now FALSE/WSANOTINITIALISED 10093, nothing closed, was TRUE/WSAEINVAL), initialised exact prior, duplicate phase327 getnameinfo-ready definition/asserts removed exactly, local only NO IPA/push. Host test PASS incl 5 phase328 asserts, bootshims syntax rc0, storage ~91.79GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase328_local.md.

## Phase 329 local status (2026-12-28)
WSAResetEvent initialisation bound (before WSAStartup/after last WSACleanup now FALSE/WSANOTINITIALISED 10093, nothing reset, was TRUE/WSAEINVAL), initialised exact prior, local only NO IPA/push. Host test PASS incl 5 phase329 asserts, bootshims syntax rc0, storage ~91.79GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase329_local.md.

## Phase 330 local status (2026-12-28)
WSAWaitForMultipleEvents initialisation bound (before WSAStartup/after last WSACleanup now WSA_WAIT_FAILED/WSANOTINITIALISED 10093 without waiting, was WAIT_TIMEOUT/WSAEINVAL), initialised exact prior, local only NO IPA/push. Host test PASS incl 5 phase330 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase330_local.md.

## Phase 331 local status (2026-12-28)
WSAGetOverlappedResult initialisation bound (before WSAStartup/after last WSACleanup now FALSE/WSANOTINITIALISED 10093, nothing written, was 996 after writing both outs), initialised exact prior, local only NO IPA/push. Host test PASS incl 5 phase331 asserts, bootshims syntax rc0, storage ~91.72GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase331_local.md.

## Phase 332 local status (2026-12-28)
WSASendTo/WSARecvFrom initialisation bound (before WSAStartup/after last WSACleanup now SOCKET_ERROR/WSANOTINITIALISED 10093, nothing written, was bytes out written then 10093), initialised exact prior, local only NO IPA/push. Host test PASS incl 5 phase332 asserts, bootshims syntax rc0, storage ~91.68GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase332_local.md.

## Phase 333 local status (2026-12-28)
freeaddrinfo initialisation bound (before WSAStartup/after last WSACleanup now WSANOTINITIALISED 10093, void return kept, was silent success with stale last-error), initialised exact prior, local only NO IPA/push. Host test PASS incl 5 phase333 asserts, bootshims syntax rc0, storage ~91.68GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase333_local.md.

## Phase 334 local status (2026-12-28)
select timeout value bound (negative tv_sec/tv_usec now SOCKET_ERROR/WSAEINVAL 10022 before any write/sleep, was expired-timeout success 0), non-negative exact prior, local only NO IPA/push. Host test PASS incl 5 phase334 asserts, bootshims syntax rc0, storage ~91.69GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase334_local.md.

## Phase 335 local status (2026-12-28)
getaddrinfo hints family bound (hints ai_family other than AF_UNSPEC/AF_INET now EAI_FAMILY 10047, *res cleared, before alloc, was AF_INET loopback success), no-hints/AF_UNSPEC/AF_INET exact prior, local only NO IPA/push. Host test PASS incl 5 phase335 asserts, bootshims syntax rc0, storage ~91.69GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase335_local.md.

## Phase 336 local status (2026-12-28)
getaddrinfo hints socktype bound (hints ai_socktype outside documented 0..5 now EAI_SOCKTYPE 10044, *res cleared, before alloc, was loopback success), no-hints/documented-socktype exact prior, local only NO IPA/push. Host test PASS incl 5 phase336 asserts, bootshims syntax rc0, storage ~91.69GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase336_local.md.

## Phase 337 local status (2026-12-28)
shutdown how bound (how outside SD_RECEIVE/SD_SEND/SD_BOTH now WSAEINVAL 10022 on WS2_32+WSOCK32 ordinal22, was WSAENETDOWN), documented how exact prior, local only NO IPA/push. Host test PASS incl 5 phase337 asserts, bootshims syntax rc0, storage ~91.69GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase337_local.md.

## Phase 338 local status (2026-12-28)
getaddrinfo hints protocol bound (hints ai_protocol outside 0..255 now WSAEPROTONOSUPPORT 10043, *res cleared, before alloc, was loopback success), no-hints/protocol 0..255 exact prior, local only NO IPA/push. Host test PASS incl 5 phase338 asserts, bootshims syntax rc0, storage ~91.69GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase338_local.md.

## Phase 339 local status (2026-12-28)
getaddrinfo hints flags bound (unknown AI_* bits / FQDN+CANONNAME now EAI_BADFLAGS 10022, *res cleared, before alloc, was loopback success), no-hints/documented-flags exact prior, local only NO IPA/push. Host test PASS incl 6 phase339 asserts, bootshims syntax rc0, storage ~91.69GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase339_local.md.

## Phase 340 local status (2026-12-28)
getaddrinfo hints tail bound (nonzero ai_addrlen/ai_canonname/ai_addr/ai_next now EAI_BADFLAGS 10022, *res cleared, before alloc, was loopback success), no-hints/all-zero-tail exact prior, local only NO IPA/push. Host test PASS incl 5 phase340 asserts, bootshims syntax rc0, storage ~91.69GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase340_local.md.

## Phase 341 local status (2026-12-28)
getaddrinfo canonname/fqdn node bound (AI_CANONNAME/AI_FQDN with node NULL now WSANO_RECOVERY 11003, *res cleared, before alloc, was loopback success), node-given/neither-bit exact prior, local only NO IPA/push. Host test PASS incl 6 phase341 asserts, bootshims syntax rc0, storage ~91.69GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase341_local.md.

## Phase 342 local status (2026-12-28)
getaddrinfo numeric-host bound (AI_NUMERICHOST with node NULL/empty/non-numeric now EAI_NONAME 11001, *res cleared, before alloc, was loopback success), bit-clear/numeric-node exact prior, local only NO IPA/push. Host test PASS incl 6 phase342 asserts, bootshims syntax rc0, storage ~91.69GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase342_local.md.

## Phase 343 local status (2026-12-28)
getaddrinfo numeric-serv bound (AI_NUMERICSERV with service NULL/empty/non-numeric now EAI_NONAME 11001, *res cleared, before alloc, was atoi port 0 loopback success), numeric-service/bit-clear exact prior, local only NO IPA/push. Host test PASS incl 6 phase343 asserts, bootshims syntax rc0, storage ~91.69GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase343_local.md.

## Phase 344 local status (2026-12-28)
getaddrinfo numeric port range bound (all-digits service above 65535 now EAI_NONAME 11001, *res cleared, before alloc, was atoi/uint16_t port wrap loopback success), non-numeric/numeric 0..65535 exact prior, local only NO IPA/push. Host test PASS incl 6 phase344 asserts, bootshims syntax rc0, storage ~91.69GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase344_local.md.

## Phase 345 local status (2026-12-28)
getaddrinfo IDN flag mask fix (documented AI_DISABLE_IDN_ENCODING 0x80000 was outside phase339 mask 0x7cd07 and rejected 10022; mask now 0xfcd07, documented bit exact prior, unknown/FQDN+CANONNAME unchanged), local only NO IPA/push. Host test PASS incl 6 phase345 asserts, bootshims syntax rc0, storage ~91.69GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase345_local.md.

## Phase 346 local status (2026-12-28)
getaddrinfo passive wildcard (AI_PASSIVE with NULL node now returns wildcard 0.0.0.0/INADDR_ANY instead of loopback 127.0.0.1; node given/no hints/bit clear exact prior), local only NO IPA/push. Host test PASS incl 6 phase346 asserts, bootshims syntax rc0, storage ~91.69GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase346_local.md.

## Phase 347 local status (2026-12-28)
getaddrinfo numericserv flag mask fix (documented AI_NUMERICSERV 0x08 was outside mask 0xfcd07 and rejected 10022, making phase343 handling unreachable; mask now 0xfcd0f, documented bit reaches phase343, unknown/FQDN+CANONNAME unchanged), local only NO IPA/push. Host test PASS incl 6 phase347 asserts, bootshims syntax rc0, storage ~91.69GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase347_local.md.

## Phase 348 local status (2026-12-28)
getaddrinfo service-name port (documented alias "http"=80 etc. now resolves to its port instead of atoi port 0; numeric/NULL/unknown-name exact prior), local only NO IPA/push. Host test PASS incl 8 phase348 asserts, bootshims syntax rc0, storage ~91.69GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase348_local.md.

## Phase 349 local status (2026-12-28)
getaddrinfo empty-node bound (empty node string now EAI_NONAME 11001 instead of being treated like NULL with loopback success; NULL/non-empty node exact prior), local only NO IPA/push. Host test PASS incl 4 phase349 asserts, bootshims syntax rc0, storage ~91.69GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase349_local.md.

## Phase 350 local status (2026-12-28)
getaddrinfo empty-service bound (empty service string now EAI_NONAME 11001 instead of being treated like NULL with atoi port 0 loopback success; NULL/non-empty service exact prior), local only NO IPA/push. Host test PASS incl 4 phase350 asserts, bootshims syntax rc0, storage ~91.69GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase350_local.md.

## Phase 351 local status (2026-12-28)
getaddrinfo dash-service bound (dash-leading service string now EAI_NONAME 11001 instead of atoi wrapping "-1" to port 65535 loopback success; NULL/non-dash service exact prior), local only NO IPA/push. Host test PASS incl 4 phase351 asserts, bootshims syntax rc0, storage ~91.69GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase351_local.md.

## Phase 352 local status (2026-12-28)
getaddrinfo canonname only when requested (ai_canonname published only with hints AI_CANONNAME/AI_FQDN, NULL otherwise incl. no hints, instead of always publishing a canonical name never requested; address/port/flags exact prior), local only NO IPA/push. Host test PASS incl 6 phase352 asserts, bootshims syntax rc0, storage ~91.69GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase352_local.md.

## Phase 353 local status (2026-12-28)
getnameinfo service name (documented services-file name e.g. 80="http" when NI_NUMERICSERV clear, NI_DGRAM selects UDP, instead of always numeric; NI_NUMERICSERV set/unknown port exact prior numeric), local only NO IPA/push. Host test PASS incl 9 phase353 asserts, bootshims syntax rc0, storage ~91.70GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase353_local.md.

## Phase 354 local status (2026-12-28)
gethostbyname empty-name bound (empty name string now WSAHOST_NOT_FOUND 11001 returning NULL instead of being treated like NULL with hostent success; NULL/non-empty name exact prior), local only NO IPA/push. Host test PASS incl 4 phase354 asserts, bootshims syntax rc0, storage ~91.70GB/100GB. Phone FPS/frames unproven; 1.19 test pending. See build/boot/phase354_local.md.

## Phase 355 status (2026-12-28)
1.19 verdict: some improvement (Hamza), menu 33fps, clean UBISOFT Presents, one good scene frame, blocks/grey/torn remain scene 2-5.5fps. Logs: DontCare unlearns collapsed (dc0/storedc4/stencil0 vs 1023/997/1063 in 1.18) so phase229 KEPT/guarded, not undone; err10-13/disc37/tornskip25 worse, worst CB gpu7761ms. No code change, NO IPA/push, storage ~91.70GB/100GB. See build/boot/phase355_119verdict.md.

## Phase 356 local status (2026-12-28)
Keep the passes, speed them up (Hamza): depth-unused sig DontCare mirroring stencil-unused (depth load was unconditional Load in DS passes; 1.19 cds7807, depthoff47632, stencildc saved 793MB on 1-byte plane, depth is 4 bytes). No pass removed/merged/skipped, phase229 guarded, host test PASS incl 8 phase356 asserts, storage ~91.70GB/100GB, NO IPA/push, phone unproven. See build/boot/phase356_local.md.
Phase357: short-CB placeholder (declared Ac4CB size parsed from MSL; bound CB shorter than declared binds zero placeholder instead of page-faulting; 1.19 err10-13, fault top 028ab90024cb6659). Passes kept, phase229+356 guarded, host PASS incl 7 asserts, storage ~91.70GB/100GB, NO IPA/push, phone unproven. See build/boot/phase357_local.md.

## Phase 358 local status (2026-12-28)
Keep the passes, speed them up (Hamza): color-unused sig DontCare per RT index mirroring depth/stencil (write-mask-0 index never written, load+store was unconditional; clear vetoes, swapchain/MSAA excluded, x2 learn, blacklist on contradiction). No pass removed, phase229/356/357 guarded, host test PASS incl 8 phase358 asserts, storage ~91.70GB/100GB, NO IPA/push, phone unproven. See build/boot/phase358_local.md.

## Phase 359 local status (2026-12-28)
Keep the passes, speed them up (Hamza): layout-less VB fetch guard mirroring generic descriptor slot0 stride attrs*16 (was unguarded, span past slot0 page-faulted; 1.19 err10-13 top_vbmin1560; 0-attr SV_VertexID exact prior). No pass removed, phase229/356/357/358 guarded, host PASS incl 8 asserts, apple.mm syntax rc0, storage ~91.70GB/100GB, NO IPA/push, phone unproven. See build/boot/phase359_local.md.

## Phase 360 local status (2026-12-28)
Keep the passes, speed them up (Hamza): compute-encoder desired-state bind cache cc_* mirroring render bc_* (dispatch re-encoded all binds + re-resolved handles x~90 for placeholder scan; final state identical, note_ring/hazard unchanged, counters csenc/cshit). No pass removed, phase229/356/357/358/359 guarded, host PASS incl 7 asserts, storage ~91.70GB/100GB, NO IPA/push, phone unproven. See build/boot/phase360_local.md.

## Phase 361 local status (2026-12-28)
Keep the passes, speed them up (Hamza): res-replace stale-cache guard (create/alias overwriting a live handle bumped no res_gen, bind plan hit on handle values and kept stale/wrong-class texture bound, err10-13 class; now res_gen++ + IB/per-ctx Res caches dropped, fresh-handle creates exact prior, counter resrepl). No pass removed, phase229/356/357/358/359/360 guarded, host PASS incl 4 asserts, apple.mm syntax rc0, storage ~91.76GB/100GB, NO IPA/push, phone unproven. See build/boot/phase361_local.md.

## Phase 362 local status (2026-12-28)
Keep the passes, speed them up (Hamza): OM UAV Res+owner cache (PS UAV loop every draw did 3-5 hash finds/slot x15; now filled at set time, cleared on release/replace, zero finds on hit, miss exact prior, counters omuav). No pass removed, phase229/356-361 guarded, host PASS incl 6 asserts, storage ~91.74GB/100GB, NO IPA/push (Hamza choice pending), phone unproven. See build/boot/phase362_local.md.

## Phase 363 local status (2026-12-28)
Keep the passes, speed them up (Hamza): VB cached owner Res now actually used in apply loop + fetch guard (was buf_of hash finds per draw/slot despite round14 cache; ring/no-Res exact prior, counter vbres). No pass removed, phase229/356-362 guarded, host PASS incl 4 asserts, storage ~91.71GB/100GB, NO IPA/push (choice pending), phone unproven. See build/boot/phase363_local.md.

## Phase 364 local status (2026-12-28)
Keep the passes, speed them up (Hamza): EffRT resolved-tex reuse (RT/DS tex_of'd ~4x/draw across effective_rt/pipeline/pass_matches/ensure/apply; now resolved once and carried in EffRT, downstream zero finds, counter efftex). No pass removed, phase229/356-363 guarded, host PASS incl 3 asserts, storage ~91.71GB/100GB, NO IPA/push (Hamza choice pending), phone unproven. See build/boot/phase364_local.md.

## Phase 365 local status (2026-12-28)
Keep the passes, speed them up (Hamza): sampler Res cache (sampler state find_res'd per slot on bind-plan misses, cmp scans and all 16 CS slots per dispatch; now cached at set time per ctx, cleared release/replace, counter samp). No pass removed, phase229/356-364 guarded, host PASS incl 4 asserts, storage ~91.71GB/100GB, NO IPA/push (Hamza choice pending), phone unproven. See build/boot/phase365_local.md.

## Phase 366 local status (2026-12-28)
Keep the passes, speed them up (Hamza): SRV Res+owner cache (bind_srv_sampler/class loops/CS loop re-resolved SRV handles 3-5 finds/slot; now cached at CT_SRV set, cleared release/replace, owner-is-view fallback exact prior, counter srv). No pass removed, phase229/356-365 guarded, host PASS incl 4 asserts, apple.mm syntax rc0, storage ~91.71GB/100GB, NO IPA/push (choice pending), phone unproven. See build/boot/phase366_local.md.

## Phase 367 local status (2026-12-28)
Keep the passes, speed them up (Hamza chose keep fixing locally, no IPA yet): IB owner cache (span-cache owner buf_of'd per indexed draw even on ib_cache hit; now cached at fill, cleared all invalidation sites, counter ibown). No pass removed, phase229/356-366 guarded, host PASS incl 4 asserts, apple.mm syntax rc0, storage ~91.72GB/100GB, NO IPA/push, phone unproven. See build/boot/phase367_local.md.

## Phase 368 local status (2026-12-28)
Keep the passes, speed them up (Hamza, test IPA at phase380): CS UAV Res+owner cache (dispatch UAV loop/bufinfo/class loops/fog/lens re-resolved handles per dispatch; now cached at CT_UAV set, cleared release/replace, counter csuav). No pass removed, phase229/356-367 guarded, host PASS incl 4 asserts, storage ~91.72GB/100GB, NO IPA before 380, phone unproven. See build/boot/phase368_local.md.

## Phase 369 local status (2026-12-28)
Keep the passes, speed them up (Hamza, test IPA at phase380): fill_buf_lens SRV/OM-UAV branches + PS UAV class loop now use cached Res+owner (366/362) instead of per-draw hash finds, identical lens/tex, fallback exact prior. No pass removed, phase229/356-368 guarded, host PASS incl 5 asserts, storage ~91.72GB/100GB, NO IPA before 380, phone unproven. See build/boot/phase369_local.md.

## Phase 370 local status (2026-12-28)
Keep the passes, speed them up (Hamza, test IPA at phase380): RT/DSV Res+owner cache (effective_rt re-resolved up to 8 RTV + DSV handles per draw; now lazy-cached per ctx, cleared release/replace, counter rt, tex derived fresh from Res). No pass removed, phase229/356-369 guarded, host PASS incl 5 asserts, storage ~91.72GB/100GB, NO IPA before 380, phone unproven. See build/boot/phase370_local.md.

## Phase 371 local status (2026-12-28)
Keep the passes, speed them up (Hamza, test IPA at phase380): pending-clear draw/dispatch scans + CS hazard scan now derive res_key from cached SRV/OM/CS UAV Res (362/366/368) instead of per-slot hash finds (dispatch scan also single key per hit), identical flush/barrier verdicts, miss exact prior, counter clearres. No pass removed, phase229/356-370 guarded, host PASS incl 6 asserts, storage ~92.06GB/100GB, NO IPA before 380, phone unproven. See build/boot/phase371_local.md.

## Phase 372 local status (2026-12-28)
Keep the passes, speed them up (Hamza, test IPA at phase380): pipeline-key derived cache (pipeline_for_ctx re-hashed blend words + re-derived layout need[16] per draw; now lazy-cached in the Res itself, identical key, stride census/eff hash per draw exact, counter pipehash). No pass removed, phase229/356-371 guarded, host PASS incl 6 asserts, shim errors 21->21, storage ~92.06GB/100GB, NO IPA before 380, phone unproven. See build/boot/phase372_local.md.

## Phase 373 local status (2026-12-28)
Keep the passes, speed them up (Hamza, test IPA at phase380): eff-stride state_fnv cache in Ctx keyed by held blend/layout ResPtr identity + exact strides[16] (was 16-slot eff loop + stride census + hash per draw), hit replays identical census deltas, miss exact prior, counter effhash. No pass removed, phase229/356-372 guarded, host PASS incl 5 asserts, shim syntax 0 errors, storage ~92.06GB/100GB, NO IPA before 380, phone unproven. See build/boot/phase373_local.md.

## Phase 374 local status (2026-12-28)
Keep the passes, speed them up (Hamza, test IPA at phase380): layout guard/used derived cache (apply_render_state used19 walk + fetch_oob_guard need_v/need_i/step_i derivation per draw; now lazy-cached in the layout Res itself, identical verdicts/binds, slot caps per draw exact, counter guard). No pass removed, phase229/356-373 guarded, host PASS incl 6 asserts, shim syntax 0 errors, storage ~92.06GB/100GB, NO IPA before 380, phone unproven. See build/boot/phase374_local.md.

## Phase 375 local status (2026-12-28)
Keep the passes, speed them up (Hamza, test IPA at phase380): GS/HS shader Res cache (per GS-bound draw find_res x2 -> round14 shader_res[6] direct slot read, cleared release/replace; raster first-draw via raster_res), identical fnv/census, counter gshs. No pass removed, phase229/356-374 guarded, host PASS incl 4 asserts, storage ~92.06GB/100GB, NO IPA before 380, phone unproven. See build/boot/phase375_local.md.

## Phase 376 local status (2026-12-28)
Keep the passes, speed them up (Hamza, test IPA at phase380): shader class-slot mask cache (class_tex_owned/bind_srv_sampler/CS scan linear-scanned up to 5 class vectors + cmp per slot per draw/dispatch; now depth/cmp/tex3d/ms/cube/array masks lazy-cached in the shader Res, invalidated at parse/restore, placeholder checks fresh), identical verdicts/binds, counter classmask. No pass removed, phase229/356-375 guarded, host PASS incl 8 asserts, shim syntax 21->21 zero new, storage ~92.06GB/100GB, NO IPA before 380, phone unproven. See build/boot/phase376_local.md.

## Phase 377 local status (2026-12-28)
Keep the passes, speed them up (Hamza, test IPA at phase380): overflow-chunk bind verdict cache (note_ring_bind linear-scanned up to 32 ovf_chunks per non-ring bc_set_buf; now direct-mapped 256-entry pointer verdict cache, membership-gen bumped at alloc push + pressure erase only, identical chunk gen/last_present mutation), counter ovfbind. No pass removed, phase229/356-376 guarded, host PASS incl 6 asserts, shim syntax 21->21 zero new, storage ~92.07GB/100GB, NO IPA before 380, phone unproven. See build/boot/phase377_local.md.

## Phase 378 local status (2026-12-28)
Keep the passes, speed them up (Hamza, test IPA at phase380): per-PS census slot cache (note_scene_draw unordered_map operator[] per encoded draw -> node pointer cached in the shader Res, gen-bumped on the >8192 clear, miss exact prior), identical census values, counter pscensus. No pass removed, phase229/356-377 guarded, host PASS incl 4 asserts, shim syntax 21->21 zero new, storage ~92.07GB/100GB, NO IPA before 380, phone unproven. See build/boot/phase378_local.md.

## Phase 379 local status (2026-12-28)
Keep the passes, speed them up (Hamza, test IPA at phase380): recorded-key cache (per draw/dispatch non-consecutive pipeline repeats re-hashed the 56B key inside rec_key_set.insert + set probe; now caller hashes once, direct-mapped 256-entry cache keyed by that hash, filled only post-insert, set never erased, miss exact prior), identical recorded set/order, counter reckey. No pass removed, phase229/356-378 guarded, host PASS incl 6 asserts, shim syntax 21->21 zero new, storage ~92.07GB/100GB, NO IPA before 380, phone unproven. See build/boot/phase379_local.md.

## Phase 380 local status (2026-12-28)
Keep the passes, speed them up (Hamza, test IPA at phase380): VB plan skip (used19+VB loop per draw -> snapshot compare on bind-plan hit, identical encoder state, miss exact prior, counter vbplan). Phase379 recorded-key + PS UAV plan skip guarded. No pass removed, phase229/356-379 guarded, host PASS incl 5 asserts, storage ~92.07GB/100GB, private test 1.20 from this phase. See build/boot/phase380_local.md.

Keep the passes, speed them up (Hamza, local only after phase380 test): CB plan skip (bind_cb both stages per draw -> snapshot compare of shader/placeholder + declared CB handle/Res/ring-slice inputs, identical encoder state, miss exact prior, repeat census replayed, counter cbplan). No pass removed, phase229/356-380 guarded, host PASS incl 4 asserts, apple.mm shim rc0, storage ~92.62GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase381_local.md.

## Phase 382 local status (2026-12-28)
Keep the passes, speed them up (Hamza, local only after phase380 test): bind-plan generation shortcut (per-draw declared-handle hash -> per-ctx bind_input_gen bumped only on actual VS/PS SRV/sampler/OM UAV change + unique ctx_uid; identical uid/gen/shaders/res_gen skips hash exact, mismatch exact prior hash, counter bpgen). No pass removed, phase229/356-381 guarded, host PASS incl 6 asserts, storage ~92.62GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase382_local.md.

## Phase 383 local status (2026-12-28)
Keep the passes, speed them up (Hamza, local only after phase380 test): fixed-state plan skip (depth/blend/raster resolves + pass-used learning + stencil/cull/winding/fill/depth-bias/blend-colour/viewport/scissor compares per draw -> exact input snapshot in live encoder, hit re-applies pass-used ORs + replays repeat census, miss exact prior, placeholder 14/15 outside, counter fxplan). No pass removed, phase229/356-382 guarded, host PASS incl 4 asserts, apple.mm shim rc0, storage ~92.62GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase383_local.md.

## Phase 384 local status (2026-12-28)
Keep the passes, speed them up (Hamza, local only after phase380 test): last-PSO plan skip (pipeline key rebuild + 56B hash/record/map find per draw -> exact input snapshot ctx uid/VS-PS Res+fn/layout-blend/VB strides/eff tex-ds, hit returns identical PSO + replays repeat census, any pipeline call/eviction clears, miss exact prior, counter psoplan). No pass removed, phase229/356-383 guarded, host PASS incl 4 asserts, apple.mm shim zero new errors, storage ~92.62GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase384_local.md.

## Phase 385 local status (2026-12-28)
Keep the passes, speed them up (Hamza, local only after phase380 test): fetch-guard cap plan skip (16 slot caps recomputed per draw -> exact layout/VS/VB snapshot, hit re-checks spans against identical caps, fill only full pass cached-Res, repeat census replayed, counter guardplan). No pass removed, phase229/356-384 guarded, host PASS incl 4 asserts, storage ~92.63GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase385_local.md.

## Phase 386 local status (2026-12-28)
Keep the passes, speed them up (Hamza, local only after phase380 test): set-time re-resolve skip (replay CB/SRV/sampler/UAV/VB/IB/OM-UAV sets re-ran find_res/buf_of per slot even for identical already-resolved handles -> skip only same handle + complete cached Res/owner, null-cache exact prior, sweeps guard handle reuse, ring/stride/offset still write, counter setres). No pass removed, phase229/356-385 guarded, host PASS incl 5 asserts, storage ~92.63GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase386_local.md.

## Phase 387 local status (2026-12-28)
Keep the passes, speed them up (Hamza, local only after phase380 test): effective-RT plan skip (effective_rt re-derived RT/DSV tex + pixelFormat class per draw -> exact ctx/targets/cache/derived-tex snapshot + res_gen, hit returns identical EffRT + replays repeat census, fill only non-fallback complete resolution, counter effplan). No pass removed, phase229/356-386 guarded, host PASS incl 10 asserts, storage ~92.63GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase387_local.md.

## Phase 388 local status (2026-12-28)
Keep the passes, speed them up (Hamza, local only after phase380 test): CS bind-plan skip (impl_dispatch re-ran CB/SRV/sampler/UAV bind loops per dispatch -> exact ctx/CS/per-slot cached-Res/derived-identity snapshot + res_gen, live compute encoder only, hit skips four loops + replays repeat census and ring/tex-read side effects, placeholder/bufinfo/class/lens/hazard exact prior, fill only complete resolution, counter csplan). No pass removed, phase229/356-387 guarded, host PASS incl 10 asserts, storage ~92.64GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase388_local.md.

## Phase 389 local status (2026-12-28)
Keep the passes, speed them up (Hamza, local only after phase380 test): CS tail-plan skip (placeholder/bufinfo/class/lens tail re-ran per dispatch even on a phase388 cs-plan hit -> hit only on cs-plan hit + exact tail snapshot + res_gen, skip tail + replay repeat census, fill only pure desired-state-hit tail with covered slots and cached-owner resolution, counter cstail). No pass removed, phase229/356-388 guarded, host PASS incl 11 asserts, storage ~92.88GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase389_local.md.

## Phase 390 local status (2026-12-28)
Keep the passes, speed them up (Hamza, local only after phase380 test): draw clear-scan skip (192 reader slots scanned per draw while any clear pending, each linear over both clear maps -> complete no-hit scan cached by ctx/bind_input_gen/clear_gen/res_gen with clear_gen bumped at all 13 mutation sites, repeat skips + replays census, counter clrscan). No pass removed, phase229/356-389 guarded, host PASS incl 9 asserts, storage ~92.88GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase390_local.md.

## Phase 391 local status (2026-12-28)
Zero-counter undo + present-source logging (Hamza go-ahead, local only after phase380 test): undid exactly 357 cbshort, 358 colordc, 359 genericvb, 362 omuav, 367 ibown (code/counters/helpers/tests only, later 369/371/381/383/385/386/388/389/390 references adapted, exact pre-phase behaviour for those five, counters grep-gone from src/); added bounded AC4PRES391 present-source lines naming the presented RT/texture (h/uid/fmt/size/tex/outcome) with err/disc/tornskip/first-error/fault-top state, census pres391 + src last identity, logging only. No pass removed, phase229 + remaining phases guarded, host PASS incl 11 asserts, storage ~92.83GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase391_local.md.

## Phase 392 local status (2026-12-29)
Keep the passes, speed them up (local only after phase380 test): IB span front cache (per-indexed-draw unordered_map find on the phase105 span cache -> direct-mapped 256-entry front cache, identical entry only on exact uid/content-gen/offset/count/isz/strip + cache-gen match, mismatch exact prior find/scan, counter ibfront). No pass removed, phase229/390/391 guarded, host PASS incl 11 asserts, storage ~92.88GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase392_local.md.

## Phase 393 local status (2026-12-29)
Keep the passes, speed them up (local only after phase380 test): dispatch clear-scan skip, twin of phase390 draw scan (128 CS reader slots scanned per dispatch with a clear pending -> complete no-hit scan cached by ctx uid + cs_input_gen + clear_gen + res_gen, repeat skips + replays census, mismatch exact prior scan, counter csclrscan). Tasked as 392, parallel 392 landed, renumbered. No pass removed, phase229/390-392 guarded, host PASS incl 6 asserts, storage ~92.88GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase393_local.md.

## Phase 394 local (2026-12-29) - keep passes, speed them: quarantine verdict cache, local only, NO IPA
- Hamza keep passes/speed them; phase380 test 1.20 sent/tested, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. quarantined() scanned 8 atomic q_keys slots every draw+dispatch (~340k draws 1.20, qkeys 0 whole run) although q_keys mutate only by CAS 0->cand in completion handler, never cleared. Direct-mapped 256-entry verdict cache keyed exact key + q_gen (bumped after CAS), hit skips scan, miss exact prior + fill with pre-scan gen, counter qplan census part2c. Parallel vbmin phase394 extracted its own work mid-tree, none swept. Phase229/356/360/361/363-366/368-393 guarded. Host PASS incl 6 asserts, census fmt/args 147/147, apple.mm shim 94 errors = HEAD zero new, storage ~92.88GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase394_local.md.

## Phase 395 local status (2026-12-29)
Keep the passes, speed them up (local only after phase380 test): VB-min scan skip (16 VB slots scanned per encoded draw for phase121 note_op vbmin -> cached value keyed ctx uid + vb_input_gen + res_gen, repeat skips, mismatch exact prior scan, counter vbmin). Tasked as 394, parallel 394 landed, renumbered. No pass removed, phase229/390-394 guarded, host PASS incl 5 asserts, storage ~92.88GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase395_local.md.

## Phase 396 local status (2026-12-29)
Keep the passes, speed them up (local only after phase380 test): scene-census state no-copy (raster/depth/blend ResPtr copied per encoded draw only to read cull/depth/blend -> matching cached handle reads Res in place, mismatch exact prior find_res, counter scenestate). No pass removed, phase229/390-395 guarded, host PASS incl 5 asserts, storage ~92.88GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase396_local.md.

## Phase 397 local status (2026-12-29)
Keep the passes, speed them up (local only after phase380 test): eff pending-clear verdict cache (eff_has_pending_clear re-derived up to 9 clear keys per draw while a clear pending -> cached verdict keyed exact RTV/DSV handles + clear_gen + res_gen, complete-resolution fill only, clear_key_of single-find, counter effclr). Tasked as 396, parallel 396 landed, renumbered. No pass removed, phase229/390-396 guarded, host PASS incl 6 asserts, storage ~92.88GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase397_local.md.

## Phase 398 local status (2026-12-29)
Keep the passes, speed them up (Hamza: new IPA at phase400, none before): scissor-empty verdict cache (raster ResPtr copy + tex size/clip per draw -> cached verdict keyed ctx/raster/nsc/sc[0]/eff-tex/res_gen, slot-current fill only, counter sc19). No pass removed, phase229/390-397 guarded, host PASS incl 5 asserts, storage ~92.90GB/100GB, phone unproven. See build/boot/phase398_local.md.

## Phase 399 local status (2026-12-29)
Keep the passes, speed them up (Hamza: new IPA at phase400, none before): layout state no-copy (layout ResPtr copied in vb-plan compare + fetch guard per draw -> matching cached handle reads in place, mismatch exact prior find_res, counter laystate). No pass removed, phase229/390-398 guarded, host PASS incl 5 asserts, storage ~92.90GB/100GB, phone unproven. See build/boot/phase399_local.md.

## Phase 400 local status (2026-12-29)
Keep the passes, speed them up (Hamza: new IPA at phase400): placeholder 14/15 plan (up to 4 bc_set_buf/draw outside every plan -> per-slot skip when bc cache still placeholder/0 + proven non-ring/negative-ovf, lens/VB15 overwrites re-bind exact prior, counter ph1415). No pass removed, phase229/390-399 guarded, host PASS incl 5 asserts, storage ~92.90GB/100GB, private test 1.21 from this phase, phone unproven. See build/boot/phase400_local.md.

## Phase 401 local status (2026-12-29)
Keep the passes, speed them up (local only after phase400 test 1.21): CS hazard verdict cache (per-dispatch hazard derivation/overlap/prev-rebuild -> cached verdict keyed ctx/cs_input_gen/res_gen/exact prev-UAV set, complete-resolution fill only, counter hz). Tasked as 398, parallel 398-400 landed, renumbered. No pass removed, phase229/390-400 guarded, host PASS incl 5 asserts, storage ~92.90GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase401_local.md.

## Phase 402 local status (2026-12-29)
Keep the passes, speed them up (local only after phase400 test 1.21): cb_latest Res no-copy (held CbBind ResPtr copied per call only to read ring fields -> held Res reads in place, no-held exact prior find_res, counter cblatest). No pass removed, phase229/390-401 guarded, zero undos stay undone, host PASS incl 2 asserts, storage ~93.26GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase402_local.md.

## Phase 403 local status (2026-12-29)
Keep the passes, speed them up (local only after phase400 test 1.21): fx-plan generation shortcut (whole phase383 snapshot re-compared per draw -> ctx uid + fx_input_gen bumped only on actual fixed-state change at sole replay sites + res_gen + attachment/default-depth identity, complete-resolution fill only, counter fxgen). Tasked as 402, parallel 402 landed, renumbered. No pass removed, phase229/390-402 guarded, zero undos stay undone, host PASS incl 7 asserts, storage ~93.26GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase403_local.md.

## Phase 404 local status (2026-12-29)
Keep the passes, speed them up (local only after phase400 test 1.21): shader Res no-copy at draw (VS+PS cached_res by-value shared_ptr copies per draw -> slot referenced in place on exact cache hit, miss exact prior cached_res in a local, counter shres). No pass removed, phase229/390-403 guarded, zero undos stay undone, host PASS incl 5 asserts, storage ~93.26GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase404_local.md.

## Phase 405 local status (2026-12-29)
Keep the passes, speed them up (local only after phase400 test 1.21): UAV-plan generation shortcut (15 OM UAV handles re-compared per draw -> ctx uid + bind_input_gen bumped only on actual CT_RT_UAV change + PS/res_gen on bind-plan hit, mismatch exact prior compare, counter uavgen). Tasked as 404, parallel 404 landed, renumbered. No pass removed, phase229/390-404 guarded, zero undos stay undone, host PASS incl 7 asserts, storage ~93.26GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase405_local.md.

## Phase 406 local status (2026-12-29)
Keep the passes, speed them up (local only after phase400 test 1.21): PSO layout/blend Res no-copy (layout+blend cached_res by-value shared_ptr copies per PSO-plan miss -> slot referenced in place on exact cache hit, miss exact prior cached_res in a local, counter psores). No pass removed, phase229/390-405 guarded, zero undos stay undone, host PASS incl 5 asserts, storage ~93.26GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase406_local.md.

## Phase 407 local status (2026-12-29)
Keep the passes, speed them up (local only after phase400 test 1.21): eff-plan generation shortcut (8 RTV + 9 rt-cache slots re-compared per draw -> ctx uid + rt_input_gen bumped only on actual CT_RT/CT_RT_UAV target change + res_gen, mismatch exact prior compare, counter effgen). Tasked as 406, parallel 406 landed, renumbered. No pass removed, phase229/390-406 guarded, zero undos stay undone, host PASS incl 6 asserts, storage ~93.26GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase407_local.md.

## Phase 408 local status (2026-12-29)
Keep the passes, speed them up (local only after phase400 test 1.21): IB Res no-copy at indexed draw (ib_res ResPtr copied per indexed draw + again into span-scan ib_owner -> matching cached handle reads slot in place, mismatch exact prior nullptr, null owner exact prior buf_of local, counter ibres). No pass removed, phase229/390-407 guarded, zero undos stay undone, host PASS incl 5 asserts, storage ~93.26GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase408_local.md.

## Phase 409 local status (2026-12-29)
Keep the passes, speed them up (local only after phase400 test 1.21): PSO-plan generation shortcut (16 VB strides + 8 eff tex pointers re-compared per draw after head identity matched -> head same + ctx uid/vb_input_gen/rt_input_gen/res_gen skips both loops, CT_VB stride change bumps vb_input_gen, mismatch exact prior compare, counter psogen). Tasked as 408, parallel 408 landed, renumbered. No pass removed, phase229/390-408 guarded, zero undos stay undone, host PASS incl 7 asserts, storage ~93.26GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase409_local.md.

## Phase 410 local status (2026-12-29)
Keep the passes, speed them up (local only after phase400 test 1.21): VB Res no-copy (vb[slot].res ResPtr copied per bound slot per draw + again in guard slot_cap -> reference slot in place, null exact prior buf_of, counter vbresnc; vbres578700 in 1.20 proves path hot). No pass removed, phase229/390-409 guarded, zero undos stay undone, host PASS incl 2 asserts, storage ~93.27GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase410_local.md.

## Phase 411 local status (2026-12-29)
Keep the passes, speed them up (local only after phase400 test 1.21): VB-plan generation shortcut completed (16 VB slots re-compared per draw after head matched -> head same + ctx uid/vb_input_gen/ring_gen/res_gen skips loop, CT_VB offset change bumps vb_input_gen, ring sites bump ring_gen, mismatch exact prior compare, counter vbgen). Tasked as 410, parallel 410 ac415d9 swept the gen code into its commit; renumbered, census/asserts wired here. No pass removed, phase229/390-410 guarded, zero undos stay undone, host PASS incl 7 asserts, storage ~93.27GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase411_local.md.

## Phase 412 local status (2026-12-29)
Keep the passes, speed them up (local only after phase400 test 1.21): sampler Res no-copy (sampler_res slot returned by value per sampler slot per draw -> const ResPtr& in place on exact phase365 hit, miss exact prior find_res fill, counter sampresnc; samp1870622 in 1.20). No pass removed, phase229/390-411 guarded, zero undos stay undone, host PASS incl 5 asserts, storage ~93.27GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase412_local.md.

## Phase 413 local status (2026-12-29)
Keep the passes, speed them up (local only after phase400 test 1.21): guard-plan generation shortcut (16 VB slots re-compared per draw after guard head matched -> head same + ctx uid/vb_input_gen/ring_gen/res_gen skips loop, mismatch exact prior compare, counter guardgen). Tasked as 412, parallel 412 landed, renumbered. No pass removed, phase229/390-412 guarded, zero undos stay undone, host PASS incl 7 asserts, storage ~93.27GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase413_local.md.

## Phase 414 local status (2026-12-29)
1.21 verdict (pics+Drive logs): blocks/FPS not fixed (menu17.5 torn, Cape2-5 blocks, wheel1fps black/cyan), err17 vs1.20 err33 but disc/torn/tout133 vs64/64/65, pres391 proves presented source always the same swap texture (corruption inside swap/stale tornskip, not wrong present), counters381-400 absent because census part2c FORMAT-NIL at 159 args. Split part2c into 2c91+2d94 logging only, no phase undone on absent counters, phase229/368-413 guarded, storage ~93.28GB/100GB, NO IPA until sure/Hamza asks. See build/boot/phase414_local.md.

## Phase 415 local status (2026-12-29)
1.21 evidence, logging only: pres391 proved presented source never changes (corruption inside swap/stale tornskip, disc/torn/tout133, err17), so swap-write census counts swap passes by load action and per-present blitdc/nowrite/faultnear/torndc to name the sink before any fix, census part2e. No pass removed, phase229/368-414 guarded, host PASS incl 7 asserts, storage ~93.28GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase415_local.md.

## Phase 416 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): CB-plan generation shortcut (phase381 plan re-compared up to 28 VS/PS CB slots x 8 fields per draw -> ctx uid/cb_input_gen/ring_gen/res_gen + shader/mask/placeholder head skips loop, mismatch exact prior compare, counter cbgen part2d). Tasked as 414, parallel 414/415 landed, renumbered. No pass removed, phase229/368-415 guarded, zero undos stay undone, host PASS incl 8 asserts, storage ~93.28GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase416_local.md.

## Phase 417 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): scene-census verdict cache (raster/depth/blend re-resolved + cull/depth/blend verdicts re-derived per draw -> identical handle/slot/res_gen replays verdict + exact scene_state census, mismatch exact prior, counter scenegen part2d). No pass removed, phase229/368-416 guarded, zero undos stay undone, host PASS incl 5 asserts, storage ~93.28GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase417_local.md.

## Phase 418 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): CS-plan generation shortcut (phase388 plan re-compared 76 CB/SRV/UAV/sampler slots per dispatch -> ctx uid/CS Res/placeholder/default-sampler head + cs_input_gen/ring_gen/res_gen skips compare, mismatch exact prior compare, counter csgen part2d). Tasked as 417, parallel 417 landed, renumbered. No pass removed, phase229/368-417 guarded, zero undos stay undone, host PASS incl 7 asserts, storage ~93.18GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase418_local.md.

## Phase 419 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): SRV Res+owner no-copy (srv_res/srv_owner ResPtr slots copied per declared tex/buf slot per draw -> raw Res* into slots on exact phase366 hit, miss exact prior find_res fill, counter srvresnc part2d; srv hits995162 in 1.20). No pass removed, phase229/368-418 guarded, zero undos stay undone, host PASS incl 6 asserts, storage ~93.35GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase419_local.md.

## Phase 420 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): strip-cut ranges no-copy (cut strip draw allocated + widening-copied whole index run per draw -> ranges IB contents in place, 32-bit direct + new strip_ranges16, identical splits, counter stripnc part2d). Tasked as 419, parallel 419 landed, renumbered. No pass removed, phase229/368-419 guarded, zero undos stay undone, host PASS incl 11 asserts, storage ~93.35GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase420_local.md.

## Phase 422 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): CS UAV Res+owner no-copy (cs_uav_res/cs_uav_owner ResPtr slots copied per declared CS UAV slot per dispatch -> raw Res* into slots on exact phase368 hit, miss exact prior find_res fill, counter csuavnc part2d; tasked 421, parallel 421 uncommitted, renumbered, none swept). No pass removed, phase229/368-421 guarded, zero undos stay undone, host PASS incl 6 asserts, storage ~93.35GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase422_local.md.

## Phase 421 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): strip ranges stack-first (strip-cut draw heap-allocated + zero-filled ~4 bytes/index of ranges -> 64-range stack fill, exact heap refill only nr>64, identical splits, counter striprng part2d; parallel 422 landed mid-work, waited, none swept). No pass removed, phase229/368-420+422 guarded, zero undos stay undone, host PASS incl 12 asserts, storage ~93.16GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase421_local.md.

## Phase 423 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): fx depth/raster Res no-copy (fx-plan miss copied depth/raster ResPtr slots only to read them -> reference slot in place on exact cached_res hit, res_cache_hits replayed exact, miss exact prior, counter fxresnc part2d). No pass removed, phase229/368-422 guarded, zero undos stay undone, host PASS incl 5 asserts, storage ~93.16GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase423_local.md.

## Phase 424 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): CS shader Res no-copy (impl_dispatch copied shader_res[CS] ResPtr slot by value per dispatch -> reference slot in place on exact cached_res hit, res_cache_hits replayed exact, miss exact prior, counter csresnc part2d; tasked 423, parallel 423 landed, renumbered, none swept). No pass removed, phase229/368-423 guarded, zero undos stay undone, host PASS incl 5 asserts, storage ~93.16GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase424_local.md.

## Phase 425 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): GS/HS stage Res no-copy (stage_res_of copied shader_res[GS/HS] ResPtr slot by value per GS/HS-bound draw -> reference slot in place on exact phase375 hit, gshs_cache_hits exact, miss exact prior fill, counter gshsnc part2d). No pass removed, phase229/368-424 guarded, zero undos stay undone, host PASS incl 5 asserts, storage ~93.40GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase425_local.md.

## Phase 426 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): pass-first Res no-copy (note_pass_draw copied raster/blend/PS/depth ResPtr slots by value per pass first draw -> reference slot in place on exact prior slot_h==h incl 0==0, miss exact prior find_res, counter pass1nc part2d; tasked 425, parallel 425 landed, renumbered, none swept). No pass removed, phase229/368-425 guarded, zero undos stay undone, host PASS incl 5 asserts, storage ~93.40GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase426_local.md.

## Phase 427 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): dc-sig PS Res no-copy (ensure_render_encoder copied shader_res[PS] ResPtr slot by value per new pass -> reference slot in place on exact prior slot_h==h incl 0==0, miss exact prior find_res, identical fnv/dc_sig, counter dcsignc part2d). No pass removed, phase229/368-426 guarded, zero undos stay undone, host PASS incl 5 asserts, storage ~93.40GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase427_local.md.

## Phase 428 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): RT Res+owner no-copy (rt_tex_of copied rt_res/rt_owner ResPtr slots by value per eff-plan-miss target slot -> raw Res* into slots on exact phase370 hit, miss exact prior find_res fill, counter rtresnc part2d; tasked 427, parallel 427 landed mid-inspection, renumbered, none swept). No pass removed, phase229/368-427 guarded, zero undos stay undone, host PASS incl 6 asserts, storage ~93.40GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase428_local.md.

## Phase 429 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): tex/buf_of raw Res read (ResPtr copy per call -> raw read under g_mu, owner-wanted exact prior copy from same iterator, counter resrawnc part2d). No pass removed, phase229/368-428 guarded, zero undos stay undone, host PASS incl 4 asserts, storage ~93.41GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase429_local.md.

## Phase 430 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): ensure-fn Res no-copy (ensure_shader_fn/restore_shader_meta/load_shader_function took shader ResPtr by value per CS dispatch + PSO-plan-miss draw -> const ResPtr&, every caller holds its ResPtr whole call, counter ensfnnc part2d; tasked 429, parallel 429 landed mid-inspection, renumbered, none swept). No pass removed, phase229/368-429 guarded, zero undos stay undone, host PASS incl 3 asserts, storage ~93.41GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase430_local.md.

## Phase 431 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): clear-key Res raw read (res_key/clear_key_of/eff_has_pending_clear ResPtr copy per pass attach/clear/hazard scan -> find_res_raw under g_mu, identical key, null exact handle-as-key, counter clrkeync part2d). No pass removed, phase229/368-430 guarded, zero undos stay undone, host PASS incl 3 asserts, storage ~93.41GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase431_local.md.

## Phase 432 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): sub-mip owner Res no-copy (sub_mip_slice took owner ResPtr by value per copy/resolve/update/readback decode, last by-value ResPtr param in backend -> const ResPtr&, every caller holds owner local whole call, counter submipnc part2d; tasked 431, parallel 431 landed mid-inspection, renumbered, none swept). No pass removed, phase229/368-431 guarded, zero undos stay undone, host PASS incl 3 asserts, storage ~93.41GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase432_local.md.

## Phase 433 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): ctx raw read (find_ctx shared_ptr<Ctx> copy per D3D call -> raw Ctx* on exact cache hit under AC4_LOCK, miss exact prior map find/create, counter ctxrawnc part2d). No pass removed, phase229/368-432 guarded, zero undos stay undone, host PASS incl 3 asserts, storage ~93.41GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase433_local.md.

## Phase 434 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): set-time Res fill direct to slot (replay CT_CB/CT_SRV/CT_UAV set-miss ResPtr local copy + slot copy-assign per bind change -> find_res straight into slot, owner/ring exact prior, CT_CB moves CbBind, counter setfillnc part2d; tasked 433, parallel 433 landed mid-inspection, renumbered, none swept). No pass removed, phase229/368-433 guarded, zero undos stay undone, host PASS incl 3 asserts, storage ~93.41GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase434_local.md.

## Phase 435 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): lazy-fill Res direct to slot (rt/srv/cs_uav lazy-fill misses copied Res+owner ResPtr through locals + two slot copy-assigns -> find_res straight into Res slot, owner exact prior, counter lazyfillnc part2d; parallel phase435 withdrew uncommitted, none swept). No pass removed, phase229/368-434 guarded, zero undos stay undone, host PASS incl 3 asserts, storage ~93.41GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase435_local.md.

## Phase 436 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): VB/IB Res fill direct to slot (replay CT_VB/CT_IB set-miss owner ResPtr local copy + slot copy-assign per bind change -> reset slot, buf_of writes owner straight in, reset keeps exact prior null slot on buf_of miss, counter vbibfillnc part2d; tasked 435, parallel 435 landed mid-inspection, withdrew/renumbered, none swept). No pass removed, phase229/368-435 guarded, zero undos stay undone, host PASS incl 3 asserts, storage ~93.41GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase436_local.md.

## Phase 437 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): OM UAV Res raw read (last Res+owner resolver copying both ResPtrs per lens/tex call -> Res* find_res_raw, identical identity, phase391 cache undo not revived, counter omuavnc part2d). No pass removed, phase229/368-436 guarded, zero undos stay undone, host PASS incl 3 asserts, storage ~93.41GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase437_local.md.

## Phase 438 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): clear-scan OM Res raw read (scan_om ResPtr copy per OM UAV slot on clr-scan miss -> Res* find_res_raw, identical identity/clr_complete/key, phase391 cache undo not revived, counter clromnc part2d). No pass removed, phase229/368-437 guarded, zero undos stay undone, host PASS incl 3 asserts, storage ~93.42GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase438_local.md.

## Phase 439 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): sc19 raster Res raw read (plan-miss raster ResPtr copy only to read raster.scissor -> slot in place / find_res_raw, identical identity, null exact, counter sc19nc part2d; tasked 438, parallel 438 landed identical work, renumbered, none swept). No pass removed, phase229/368-438 guarded, zero undos stay undone, host PASS incl 3 asserts, storage ~93.42GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase439_local.md.

## Phase 440 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): OM UAV bind single resolve (tex_of+buf_of+buf_view_offset up to 4 hash finds/slot -> one phase437 raw Res+owner resolve deriving t/b/boff exact, owner-view exact prior, counter omuavbindnc part2d; parallel cgen hunks left unswept). No pass removed, phase229/368-439 guarded, zero undos stay undone, host PASS incl 3 asserts, storage ~93.42GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase440_local.md.

## Phase 441 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): cgen bump Res raw read (copy/copyRegion/clearUAV owner ResPtr copy via buf_of only to bump content_gen -> raw RK_VIEW walk via find_res_raw mirroring buf_of exactly, bump iff leaf owner+buf, counter cgennc part2d; tasked 440, parallel 440 landed, renumbered, none swept). No pass removed, phase229/368-440 guarded, zero undos stay undone, host PASS incl 4 asserts, storage ~93.42GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase441_local.md.

## Phase 442 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): copy tex+buf single resolve (copy buf_of+tex_of / copyRegion tex_of(owner copy)+buf_of per handle -> one tex_buf_of raw walk mirroring tex_of/buf_of exactly incl ASTC-view stop, res_raw census replayed exact, counter copyresnc part2d; parallel identical hunks removed by that worker, none swept). No pass removed, phase229/368-441 guarded, zero undos stay undone, host PASS incl 3 asserts, storage ~93.42GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase442_local.md.

## Phase 443 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): genmips Res raw read (owner+view ResPtr copies per GenerateMips only to read tex for subset census -> one raw RK_VIEW walk mirroring tex_of exactly, res_raw census replayed, counter genmipnc part2d; tasked 442, parallel identical 442 landed, renumbered, none swept). No pass removed, phase229/368-442 guarded, zero undos stay undone, host PASS incl 3 asserts, storage ~93.44GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase443_local.md.
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): clear tex+key single raw resolve (clearRTV/clearUAV tex_of+clear_key_of double find per clear -> one find_res_raw, tex walk mirrors tex_of exactly, identical key, census replayed, counter clrresnc part2e; parallel update-Res hunks left unswept). No pass removed, phase229/368-443 guarded, zero undos stay undone, host PASS incl 3 asserts, storage ~93.44GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase444_local.md.

## Phase 445 local status (2026-12-29)
Keep the passes, speed them up (local only after 1.21 judged blocks/FPS not fixed): update Res raw read (buf_of owner ResPtr copy per UpdateSubresource + tex_of re-walk/second copy on texture path -> one raw RK_VIEW walk mirroring both exactly, res_raw census replayed, counter updresnc part2e; tasked 444, parallel 444 landed mid-work, renumbered, none swept). No pass removed, phase229/368-444 guarded, zero undos stay undone, host PASS incl 3 asserts, storage ~93.44GB/100GB, NO IPA until sure/Hamza asks, phone unproven. See build/boot/phase445_local.md.
- Hamza 2026-12-29 06:43 UTC: phases now run harder/full to make games work ASAP (bigger proven-sink batches per phase, parallel where tree-safe, counters still, guard phase229/all fixes, never guess, undo useless/crashed exactly, keep every pass). Private test 1.22/122 from phase445 on his "An ipa" order, labelled private test NOT proven working.

## Phase 446 local status (2026-12-29)
HARDER batch (Hamza 06:43 harder/full; 1.22/122 already sent, NO IPA here): 20 miss-path sites one phase - cached_res by-value at 7 callers -> slot const&, 13 find_res/buf_of miss stores -> raw, identical identity/null, counter missrawnc part2e. No pass removed, phase229/368-445 guarded, host PASS incl 3 asserts, storage ~93.55GB/100GB, phone unproven. See build/boot/phase446_local.md.

## Phase 447 local status (2026-12-29)
HARDER batch, NO IPA: ~15 tex/buf/owner multi-walk sites -> single raw walks exact, counter tbrawnc part2e. No pass removed, phase229/368-446 guarded, host PASS, storage ~93.55GB/100GB, phone unproven. See build/boot/phase447_local.md.

## Phase 448 local status (2026-12-29)
HARDER batch, NO IPA: dc verdict cache + single DSV clear find + slot clear keys, counter dcvnc part2e. No pass removed, phase229/368-447 guarded, host PASS, storage ~93.55GB/100GB, phone unproven. See build/boot/phase448_local.md.

## Phase 449 local status (2026-12-29)
HARDER batch, NO IPA: clear/res key direct cache, counter clrkeycache part2e. No pass removed, phase229/368-448 guarded, host PASS, storage ~93.55GB/100GB, phone unproven. See build/boot/phase449_local.md.

## Phase 450 local status (2026-12-29)
HARDER batch, NO IPA: attach property locals, counter attachnc part2e. No pass removed, phase229/368-449 guarded, host PASS, storage ~93.55GB/100GB, phone unproven. See build/boot/phase450_local.md.

## Phase 451 local status (2026-12-29)
HARDER batch, NO IPA: map-family raw walks x10, counter maprawnc part2e. No pass removed, phase229/368-450 guarded, host PASS, storage ~93.55GB/100GB, phone unproven. See build/boot/phase451_local.md.

## Phase 452 local status (2026-12-29)
HARDER batch, NO IPA: fx attachment size locals x7 sites/draw, counter fxattnc part2e. No pass removed, phase229/368-451 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase452_local.md.

## Phase 453 local status (2026-12-29)
HARDER batch, NO IPA: class/wrong-class property locals x6 sites, counter clspropnc part2e. No pass removed, phase229/368-452 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase453_local.md.

## Phase 454 local status (2026-12-29)
HARDER batch, NO IPA: pipeline-key + VB/IB property locals, counter keypropnc part2e. No pass removed, phase229/368-453 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase454_local.md.

## Phase 455 local status (2026-12-29)
HARDER batch, NO IPA: CS plan fill counts accumulated in bind loops, counter csfillnc part2e. No pass removed, phase229/368-454 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase455_local.md.

## Phase 456 local status (2026-12-29)
HARDER batch, NO IPA: DS attachment object locals, counter dsattnc part2e. No pass removed, phase229/368-455 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase456_local.md.

## Phase 457 local status (2026-12-29)
HARDER batch, NO IPA: render_desc descriptor locals, counter descpropnc part2e. No pass removed, phase229/368-456 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase457_local.md.

## Phase 458 local status (2026-12-29)
HARDER batch, NO IPA: copy/resolve format locals, counter copyfmtnc part2e. No pass removed, phase229/368-457 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase458_local.md.

## Phase 459 local status (2026-12-29)
HARDER batch, NO IPA: copyRegion format locals, counter regionfmtnc part2e. No pass removed, phase229/368-458 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase459_local.md.

## Phase 460 local status (2026-12-29)
HARDER batch, NO IPA: tex property locals remainder, counter texpropnc part2e. No pass removed, phase229/368-459 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase460_local.md.

## Phase 461 local status (2026-12-29)
HARDER batch, NO IPA: buffer contents/storage locals, counter bufpropnc part2e. No pass removed, phase229/368-460 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase461_local.md.

## Phase 462 local status (2026-12-29)
HARDER batch, NO IPA: texture-create descriptor locals, counter texcreatenc part2e. No pass removed, phase229/368-461 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase462_local.md.

## Phase 463 local status (2026-12-29)
HARDER batch, NO IPA: view-create owner texture/format/type locals, counter viewcreatenc part2e. No pass removed, phase229/368-462 guarded, host PASS, storage ~93.80GB/100GB, phone unproven. See build/boot/phase463_local.md.

## Phase 464 local status (2026-12-29)
HARDER batch, NO IPA: present swap/layer/drawable property locals, counter presnc part2e. No pass removed, phase229/368-463 guarded, host PASS, storage ~93.80GB/100GB, phone unproven. See build/boot/phase464_local.md.

## Phase 465 local status (2026-12-29)
HARDER batch, NO IPA: buffer + texture1D/3D create descriptor locals, counter createrestnc part2e. No pass removed, phase229/368-464 guarded, host PASS, storage ~93.80GB/100GB, phone unproven. See build/boot/phase465_local.md.

## Phase 466 local status (2026-12-29)
HARDER batch, NO IPA: map/unmap/readback staging locals, counter maprestnc part2e. No pass removed, phase229/368-465 guarded, host PASS, storage ~93.80GB/100GB, phone unproven. See build/boot/phase466_local.md.

## Phase 467 local status (2026-12-29)
HARDER batch, NO IPA: replay command locals, counter replaync part2e. No pass removed/merged/skipped, phase229/368-466 guarded, host PASS, storage ~93.75GB/100GB, phone unproven. See build/boot/phase467_local.md.

## Phase 468 local status (2026-12-29)
HARDER batch, NO IPA: end_encoders pass locals, counter endencnc part2e. No pass removed/merged/skipped, phase229/368-467 guarded, host PASS, storage ~93.75GB/100GB, phone unproven. See build/boot/phase468_local.md.

## Phase 469 local status (2026-12-29)
HARDER batch, NO IPA: commit_cb command-buffer locals, counter commitcbnc part2e. No pass removed/merged/skipped, phase229/368-468 guarded, host PASS, storage ~93.75GB/100GB, phone unproven. See build/boot/phase469_local.md.

## Phase 470 local status (2026-12-29)
HARDER batch, NO IPA: ensure/note_op/recover locals, counter ensurenc part2e. No pass removed/merged/skipped, phase229/368-469 guarded, host PASS, storage ~93.75GB/100GB, phone unproven. See build/boot/phase470_local.md.

## Phase 471 local status (2026-12-29)
HARDER batch, NO IPA: swapchain/resize/alias locals + census syntax repair, counter swapnc part2e. No pass removed/merged/skipped, phase229/368-470 guarded, host PASS, storage ~93.75GB/100GB, phone unproven. See build/boot/phase471_local.md.

## Phase 472 local status (2026-12-29)
HARDER batch, NO IPA: shader/layout/state create locals, counter statecrenc part2e. No pass removed/merged/skipped, phase229/368-471 guarded, host PASS, storage ~93.75GB/100GB, phone unproven. See build/boot/phase472_local.md.

## Phase 473 local status (2026-12-29)
HARDER batch, NO IPA: release slot-sweep locals, counter releasenc part2e. No pass removed/merged/skipped, phase229/368-472 guarded, host PASS, storage ~93.75GB/100GB, phone unproven. See build/boot/phase473_local.md.

## Phase 474 local status (2026-12-29)
HARDER batch, NO IPA: command-record wrapper locals, counter cmdrecnc part2e. No pass removed/merged/skipped, phase229/368-473 guarded, host PASS, storage ~93.75GB/100GB, phone unproven. See build/boot/phase474_local.md.

## Phase 475 local status (2026-12-29)
HARDER batch, NO IPA: ctx/note wrapper locals, counter ctxnotenc part2e. No pass removed/merged/skipped, phase229/368-474 guarded, host PASS, storage ~93.76GB/100GB, phone unproven. See build/boot/phase475_local.md.

## Phase 476 local status (2026-12-29)
HARDER batch, NO IPA: prebuild recipe locals, counter prebuildnc part2e. No pass removed/merged/skipped, phase229/368-475 guarded, host PASS, storage ~93.76GB/100GB, phone unproven. See build/boot/phase476_local.md.

## Phase 477 local status (2026-12-29)
HARDER batch, NO IPA: bake/build-all-shaders locals, counter bakeallnc part2e. No pass removed/merged/skipped, phase229/368-476 guarded, host PASS, storage ~93.76GB/100GB, phone unproven. See build/boot/phase477_local.md.

## Phase 478 local status (2026-12-29)
HARDER batch, NO IPA: whole-game/pressure/stats locals, counter wgstatsnc part2e. No pass removed/merged/skipped, phase229/368-477 guarded, host PASS, storage ~93.76GB/100GB, phone unproven. See build/boot/phase478_local.md.

## Phase 479 local status (2026-12-29)
HARDER batch, NO IPA: sampler/state-cache/compile/archive locals, counter statearchnc part2e. No pass removed/merged/skipped, phase229/368-478 guarded, host PASS, storage ~93.76GB/100GB, phone unproven. See build/boot/phase479_local.md.

## Phase 480 local status (2026-12-29)
HARDER batch, NO IPA: init/background/command-list locals, counter initcmdnc part2e. No pass removed/merged/skipped, phase229/368-479 guarded, host PASS, storage ~93.76GB/100GB, phone unproven. See build/boot/phase480_local.md.

## Phase 481 local status (2026-12-29)
HARDER batch, NO IPA: clear/flush-pending locals, counter clearflushnc part2e. No pass removed/merged/skipped, phase229/368-480 guarded, host PASS, storage ~93.76GB/100GB, phone unproven. See build/boot/phase481_local.md.

## Phase 482 local status (2026-12-29)
HARDER batch, NO IPA: note-pass/scene census locals, counter notescenenc part2e. No pass removed/merged/skipped, phase229/368-481 guarded, host PASS, storage ~93.76GB/100GB, phone unproven. See build/boot/phase482_local.md.

## Phase 482 local status (2026-12-29)
HARDER batch, NO IPA: store-track/pass-match locals, counter storetracknc part2e. No pass removed/merged/skipped, phase229/368-481 guarded, host PASS, storage ~93.76GB/100GB, phone unproven. See build/boot/phase482_local.md.

## Phase 483 local status (2026-12-29)
HARDER batch, NO IPA: dispatch head/plan locals, counter dispatchnc part2e. No pass removed/merged/skipped, phase229/368-482 guarded, host PASS, storage ~93.76GB/100GB, phone unproven. See build/boot/phase483_local.md.

## Phase 484 local status (2026-12-29)
HARDER batch, NO IPA: ring-alloc/update locals, counter ringupdnc part2e. No pass removed/merged/skipped, phase229/368-483 guarded, host PASS, storage ~93.76GB/100GB, phone unproven. See build/boot/phase484_local.md.

## Phase 485 local status (2026-12-29)
HARDER batch, NO IPA: resolve/genmips/clear-uav + ring need fix locals, counter resolveclearnc part2e. No pass removed/merged/skipped, phase229/368-484 guarded, host PASS, storage ~93.76GB/100GB, phone unproven. See build/boot/phase485_local.md.

## Phase 486 local status (2026-12-29)
HARDER batch, NO IPA: bind-cache/ring-bind locals, counter bindcachenc part2e. No pass removed/merged/skipped, phase229/368-485 guarded, host PASS, storage ~93.76GB/100GB, phone unproven. See build/boot/phase486_local.md.

## Phase 487 local status (2026-12-29)
HARDER batch, NO IPA: srv/cb bind-loop locals, counter srvbindnc part2e. No pass removed/merged/skipped, phase229/368-486 guarded, host PASS, storage ~93.76GB/100GB, phone unproven. See build/boot/phase487_local.md.

## Phase 488 local status (2026-12-29)
HARDER batch, NO IPA: buf-lens fill locals, counter lensfillnc part2e. No pass removed/merged/skipped, phase229/368-487 guarded, host PASS, storage ~93.76GB/100GB, phone unproven. See build/boot/phase488_local.md.

## Phase 489 local status (2026-12-29)
HARDER batch, NO IPA: class-mask/class-bind locals, counter classbindnc part2e. No pass removed/merged/skipped, phase229/368-488 guarded, host PASS, storage ~93.76GB/100GB, phone unproven. See build/boot/phase489_local.md.

## Phase 490 local status (2026-12-29)
HARDER batch, NO IPA: res-cache/tex-buf walk locals, counter rescachenc part2e. No pass removed/merged/skipped, phase229/368-489 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase490_local.md.

## Phase 491 local status (2026-12-29)
HARDER batch, NO IPA: shader-meta/fnv publish locals, counter shmetanc part2e. No pass removed/merged/skipped, phase229/368-490 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase491_local.md.

## Phase 492 local status (2026-12-29)
HARDER batch, NO IPA: cb-latest/bc-set/rotate locals, counter cblatestnc part2e. No pass removed/merged/skipped, phase229/368-491 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase492_local.md.

## Phase 493 local status (2026-12-29)
HARDER batch, NO IPA: pipeline-evict/archive locals, counter evictarchnc part2e. No pass removed/merged/skipped, phase229/368-492 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase493_local.md.

## Phase 494 local status (2026-12-29)
HARDER batch, NO IPA: present-source census locals, counter pressrcnc part2e. No pass removed/merged/skipped, phase229/368-493 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase494_local.md.

## Phase 495 local status (2026-12-29)
HARDER batch, NO IPA: map/unmap hot locals, counter maphotnc part2e. No pass removed/merged/skipped, phase229/368-494 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase495_local.md.

## Phase 496 local status (2026-12-29)
HARDER batch, NO IPA: whole-game cache/pressure locals, counter wgcachenc part2e. No pass removed/merged/skipped, phase229/368-495 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase496_local.md.

## Phase 497 local status (2026-12-29)
HARDER batch, NO IPA: copy/resolve hot locals, counter copyhotnc part2e. No pass removed/merged/skipped, phase229/368-496 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase497_local.md.

## Phase 498 local status (2026-12-29)
HARDER batch, NO IPA: pipeline-cache hot locals, counter psohotnc part2e. No pass removed/merged/skipped, phase229/368-497 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase498_local.md.

## Phase 499 local status (2026-12-29)
HARDER batch, NO IPA: present hot locals, counter preshotnc part2e. No pass removed/merged/skipped, phase229/368-498 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase499_local.md.

## Phase 500 local status (2026-12-29)
HARDER batch, NO IPA: draw hot locals, counter drawhotnc part2e. No pass removed/merged/skipped, phase229/368-499 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase500_local.md.

## Phase 501 local status (2026-12-29)
HARDER batch, NO IPA: record/note-draw hot locals, counter recordhotnc part2e. No pass removed/merged/skipped, phase229/368-500 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase501_local.md.

## Phase 502 local status (2026-12-29)
HARDER batch, NO IPA: fetch-oob guard hot locals, counter guardhotnc part2e. No pass removed/merged/skipped, phase229/368-501 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase502_local.md.

## Phase 503 local status (2026-12-29)
HARDER batch, NO IPA: apply-render-state hot locals, counter applystatenc part2e. No pass removed/merged/skipped, phase229/368-502 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase503_local.md.

## Phase 504 local status (2026-12-29)
HARDER batch, NO IPA: ensure-render-encoder hot locals, counter renderencnc part2e. No pass removed/merged/skipped, phase229/368-503 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase504_local.md.

## Phase 505 local status (2026-12-29)
HARDER batch, NO IPA: pipeline-for-ctx hot locals, counter pipectxnc part2e. No pass removed/merged/skipped, phase229/368-504 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase505_local.md.

## Phase 506 local status (2026-12-29)
HARDER batch, NO IPA: replay hot locals, counter replayhotnc part2e. No pass removed/merged/skipped, phase229/368-505 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase506_local.md.

## Phase 507 local status (2026-12-29)
HARDER batch, NO IPA: end-encoders remaining hot locals, counter endenchotnc part2e. No pass removed/merged/skipped, phase229/368-506 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase507_local.md.

## Phase 508 local status (2026-12-29)
HARDER batch, NO IPA: census part2e split into 2e70/2f70 logging only. No pass removed/merged/skipped, phase229/368-507 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase508_local.md.

## Phase 509 local status (2026-12-29)
HARDER batch, NO IPA: commit-cb remaining hot locals, counter commithotnc part2f. No pass removed/merged/skipped, phase229/368-508 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase509_local.md.

## Phase 510 local status (2026-12-29)
HARDER batch, NO IPA: tex-format18 census hot locals, counter fmt18hotnc part2f. No pass removed/merged/skipped, phase229/368-509 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase510_local.md.

## Phase 511 local status (2026-12-29)
HARDER batch, NO IPA: ensure-cb snapshot hot locals, counter ensurecbhotnc part2f. No pass removed/merged/skipped, phase229/368-510 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase511_local.md.

## Phase 512 local status (2026-12-29)
HARDER batch, NO IPA: clear-flush hot locals, counter clearflushhotnc part2f. No pass removed/merged/skipped, phase229/368-511 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase512_local.md.

## Phase 513 local status (2026-12-29)
HARDER batch, NO IPA: genmips/sampler/state-cache hot locals, counter genmipshotnc part2f. No pass removed/merged/skipped, phase229/368-512 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase513_local.md.

## Phase 514 local status (2026-12-29)
HARDER batch, NO IPA: prebuild-recipes remaining hot locals, counter prebuildhotnc part2f. No pass removed/merged/skipped, phase229/368-513 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase514_local.md.

## Phase 515 local status (2026-12-29)
HARDER batch, NO IPA: create-view hot locals, counter viewcreatehotnc part2f. No pass removed/merged/skipped, phase229/368-514 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase515_local.md.

## Phase 516 local status (2026-12-29)
HARDER batch, NO IPA: create-texture2d-subs/buffer hot locals, counter texcreatehotnc part2f. No pass removed/merged/skipped, phase229/368-515 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase516_local.md.

## Phase 517 local status (2026-12-29)
HARDER batch, NO IPA: create-layout hot locals, counter layouthotnc part2f. No pass removed/merged/skipped, phase229/368-516 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase517_local.md.

## Phase 518 local status (2026-12-29)
HARDER batch, NO IPA: create-state remaining hot locals, counter statehotnc part2f. No pass removed/merged/skipped, phase229/368-517 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase518_local.md.

## Phase 519 local status (2026-12-29)
HARDER batch, NO IPA: rt-tex-of hot locals, counter rthotnc part2f. No pass removed/merged/skipped, phase229/368-518 guarded, host PASS, storage ~93.77GB/100GB, phone unproven. See build/boot/phase519_local.md.

## Phase 520 local status (2026-12-29)
HARDER batch, NO IPA: effective-rt hot locals, counter effrthotnc part2f. No pass removed/merged/skipped, phase229/368-519 guarded, host PASS, storage ~93.78GB/100GB, phone unproven. See build/boot/phase520_local.md.

## Phase 521 local status (2026-12-29)
HARDER batch, NO IPA: render-desc hot locals, counter renderdeschotnc part2f. No pass removed/merged/skipped, phase229/368-520 guarded, host PASS, storage ~93.78GB/100GB, phone unproven. See build/boot/phase521_local.md.

## Phase 522 local status (2026-12-29)
HARDER batch, NO IPA: srv/cs-uav/om-uav res + bind/pass-desc hot locals, counter srvreshotnc part2f. No pass removed/merged/skipped, phase229/368-521 guarded, host PASS, storage ~93.78GB/100GB, phone unproven. See build/boot/phase522_local.md.

## Phase 523 local status (2026-12-29)
HARDER batch, NO IPA: clear-rtv/uav + swapchain/init hot locals, counter clearhotnc part2f. No pass removed/merged/skipped, phase229/368-522 guarded, host PASS, storage ~93.78GB/100GB, phone unproven. See build/boot/phase523_local.md.

## Phase 524 local status (2026-12-29)
HARDER batch, NO IPA: build-all/trim/bake/whole-game/pressure hot locals, counter buildallhotnc part2f. No pass removed/merged/skipped, phase229/368-523 guarded, host PASS, storage ~93.78GB/100GB, phone unproven. See build/boot/phase524_local.md.

## Phase 525 local status (2026-12-29)
HARDER batch, NO IPA: res-walk/cache/quarantine hot locals, counter reswalkhotnc part2f. No pass removed/merged/skipped, phase229/368-524 guarded, host PASS, storage ~93.78GB/100GB, phone unproven. See build/boot/phase525_local.md.

## Phase 526 local status (2026-12-29)
HARDER batch, NO IPA: shader compile/function/archive hot locals, counter shaderhotnc part2f. No pass removed/merged/skipped, phase229/368-525 guarded, host PASS, storage ~93.78GB/100GB, phone unproven. See build/boot/phase526_local.md.

## Phase 527 local status (2026-12-29)
HARDER batch, NO IPA: ctx draw/setter/flush + create-tex/shader hot locals, counter ctxhotnc part2f. No pass removed/merged/skipped, phase229/368-526 guarded, host PASS, storage ~93.78GB/100GB, phone unproven. See build/boot/phase527_local.md.

## Phase 528 local status (2026-12-29)
HARDER batch, NO IPA: upd/tex-buf/buf-len walk + encode-timer hot locals, counter updwalkhotnc part2f. No pass removed/merged/skipped, phase229/368-527 guarded, host PASS, storage ~93.78GB/100GB, phone unproven. See build/boot/phase528_local.md.

## Phase 529 local status (2026-12-29)
HARDER batch, NO IPA: any-clear verdict cache + eff empty-count skip, counter anyclrnc part2f. No pass removed/merged/skipped, phase229/368-528 guarded, host PASS, storage ~93.78GB/100GB, phone unproven. See build/boot/phase529_local.md.

## Phase 530 local status (2026-12-29)
HARDER batch, NO IPA: cb/present completion-handler + any-clear stats hot locals, counter cbhandhotnc part2f. No pass removed/merged/skipped, phase229/368-529 guarded, host PASS, storage ~93.78GB/100GB, phone unproven. See build/boot/phase530_local.md.

## Phase 531 local status (2026-12-29)
HARDER batch, NO IPA: apply-render fx-plan/placeholder/res-gen hot locals, counter fxplanhotnc part2f. No pass removed/merged/skipped, phase229/368-530 guarded, host PASS, storage ~93.78GB/100GB, phone unproven. See build/boot/phase531_local.md.

## Phase 532 local status (2026-12-29)
HARDER batch, NO IPA: dispatch cs-tail/cs-plan/prev-uav/res-gen hot locals, counter cstailhotnc part2f. No pass removed/merged/skipped, phase229/368-531 guarded, host PASS, storage ~93.78GB/100GB, phone unproven. See build/boot/phase532_local.md.

## Phase 533 local status (2026-12-29)
HARDER batch, NO IPA: pipeline-ctx pso-plan/gen/res-gen hot locals, counter psoplanhotnc part2f. No pass removed/merged/skipped, phase229/368-532 guarded, host PASS, storage ~93.78GB/100GB, phone unproven. See build/boot/phase533_local.md.

## Phase 534 local status (2026-12-29)
HARDER batch, NO IPA: present skip-held/encode/hold/frame-state hot locals, counter preskiphotnc part2f. No pass removed/merged/skipped, phase229/368-533 guarded, host PASS, storage ~93.78GB/100GB, phone unproven. See build/boot/phase534_local.md.

## Phase 535 local status (2026-12-29)
HARDER batch, NO IPA: draw clr-scan/ib-span/sc19/res-gen hot locals, counter drawscanhotnc part2f. No pass removed/merged/skipped, phase229/368-534 guarded, host PASS, storage ~93.78GB/100GB, phone unproven. See build/boot/phase535_local.md.

## Phase 536 local status (2026-12-29)
HARDER batch, NO IPA: effective-rt eff-plan/gen/res-gen hot locals, counter effplanhotnc part2f. No pass removed/merged/skipped, phase229/368-535 guarded, host PASS, storage ~93.78GB/100GB, phone unproven. See build/boot/phase536_local.md.

## Phase 537 local status (2026-12-29)
HARDER batch, NO IPA: note-scene verdict/ps-census hot locals, counter scenehotnc part2f. No pass removed/merged/skipped, phase229/368-536 guarded, host PASS, storage ~93.78GB/100GB, phone unproven. See build/boot/phase537_local.md.

## Phase 538 local status (2026-12-29)
HARDER batch, NO IPA: fetch-guard guard-plan/gen hot locals, counter guardplanhotnc part2f. No pass removed/merged/skipped, phase229/368-537 guarded, host PASS, storage ~93.78GB/100GB, phone unproven. See build/boot/phase538_local.md.

## Phase 539 local status (2026-12-29)
HARDER batch, NO IPA: render-encoder renc/pass-dc/clear-map hot locals, counter rencpasshotnc part2f. No pass removed/merged/skipped, phase229/368-538 guarded, host PASS, storage ~93.78GB/100GB, phone unproven. See build/boot/phase539_local.md.

## Phase 540 local status (2026-12-29)
HARDER batch, NO IPA: apply-render bc/ph1415/ring hot locals, counter applybchotnc part2f. No pass removed/merged/skipped, phase229/368-539 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase540_local.md.

## Phase 541 local status (2026-12-29)
HARDER batch, NO IPA: dispatch placeholder/cenc/default-sampler hot locals, counter csphhotnc part2f. No pass removed/merged/skipped, phase229/368-540 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase541_local.md.

## Phase 542 local status (2026-12-29)
HARDER batch, NO IPA: draw clr-scan/sc19/vbmin/ib plan hot locals, counter drawplanhotnc part2f. No pass removed/merged/skipped, phase229/368-541 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase542_local.md.

## Phase 543 local status (2026-12-29)
HARDER batch, NO IPA: end-encoders pass/dc-learn/plan-valid hot locals, counter endencpasshotnc part2f. No pass removed/merged/skipped, phase229/368-542 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase543_local.md.

## Phase 544 local status (2026-12-29)
HARDER batch, NO IPA: commit-cb + completion-handler hot locals + duplicate st530 decl removed, counter cbcommithotnc part2f. No pass removed/merged/skipped, phase229/368-543 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase544_local.md.

## Phase 545 local status (2026-12-29)
HARDER batch, NO IPA: ensure-cb snapshot + flush-pending-clears hot locals, counter ensureflushhotnc part2f. No pass removed/merged/skipped, phase229/368-544 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase545_local.md.

## Phase 546 local status (2026-12-29)
HARDER batch, NO IPA: census part2f split 2f/2g, counter census2fsplitnc part2f/2g. No pass removed/merged/skipped, phase229/368-545 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase546_local.md.

## Phase 547 local status (2026-12-29)
HARDER batch, NO IPA: present dirty/inflight/rec/frame hot locals, counter presdirtyhotnc part2g. No pass removed/merged/skipped, phase229/368-546 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase547_local.md.

## Phase 548 local status (2026-12-29)
HARDER batch, NO IPA: ring-alloc + bc-reset hot locals, counter ringalloc2hotnc part2g. No pass removed/merged/skipped, phase229/368-547 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase548_local.md.

## Phase 549 local status (2026-12-29)
HARDER batch, NO IPA: eff-pending-clear + effective-rt remaining hot locals, counter effclrhotnc part2g. No pass removed/merged/skipped, phase229/368-548 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase549_local.md.

## Phase 548 local status (2026-12-29)
HARDER batch, NO IPA: cc bind-cache buf/tex/samp/pso/lens/bufinfo hot locals, counter ccbindhotnc part2g. No pass removed/merged/skipped, phase229/368-547 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase548_local.md.

## Phase 550 local status (2026-12-29)
HARDER batch, NO IPA: cs-plan inputs-same + fill hot locals, counter csplanhotnc part2g. No pass removed/merged/skipped, phase229/368-549 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase550_local.md.

## Phase 551 local status (2026-12-29)
HARDER batch, NO IPA: impl-dispatch remaining hot locals, counter dispatchhot2nc part2g. No pass removed/merged/skipped, phase229/368-550 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase551_local.md.

## Phase 552 local status (2026-12-29)
HARDER batch, NO IPA: apply-render-state remaining hot locals, counter applyhot2nc part2g. No pass removed/merged/skipped, phase229/368-551 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase552_local.md.

## Phase 553 local status (2026-12-29)
HARDER batch, NO IPA: recipe load/record hash-set + layout-elems hot locals, counter recipehotnc part2g. No pass removed/merged/skipped, phase229/368-552 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase553_local.md.

## Phase 554 local status (2026-12-29)
HARDER batch, NO IPA: shader fn/meta-map publish+restore+ensure hot locals, counter shmetahotnc part2g. No pass removed/merged/skipped, phase229/368-553 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase554_local.md.

## Phase 555 local status (2026-12-29)
HARDER batch, NO IPA: stats snapshot wg/res/frame/ps/device hot locals, counter statshotnc part2g. No pass removed/merged/skipped, phase229/368-554 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase555_local.md.

## Phase 556 local status (2026-12-29)
HARDER batch, NO IPA: pipeline-for-ctx remaining pso-plan/key/cache hot locals, counter pipectx2hotnc part2g. No pass removed/merged/skipped, phase229/368-555 guarded, host PASS, storage ~93.80GB/100GB, phone unproven. See build/boot/phase556_local.md.

## Phase 557 local status (2026-12-29)
HARDER batch, NO IPA: fetch-oob-guard remaining guard-plan/cap hot locals, counter guard2hotnc part2g. No pass removed/merged/skipped, phase229/368-556 guarded, host PASS, storage ~93.80GB/100GB, phone unproven. See build/boot/phase557_local.md.

## Phase 558 local status (2026-12-29)
HARDER batch, NO IPA: create-texture2d-subs remaining cfg/budget/astc hot locals, counter texcreate2hotnc part2g. No pass removed/merged/skipped, phase229/368-557 guarded, host PASS, storage ~93.80GB/100GB, phone unproven. See build/boot/phase558_local.md.

## Phase 559 local status (2026-12-29)
HARDER batch, NO IPA: end-encoders + commit-cb remaining + gpu-end decl repair hot locals, counter endcommit2hotnc part2g. No pass removed/merged/skipped, phase229/368-558 guarded, host PASS, storage ~93.80GB/100GB, phone unproven. See build/boot/phase559_local.md.

## Phase 560 local status (2026-12-29)
HARDER batch, NO IPA: impl-draw + note-pass/scene-draw remaining hot locals, counter drawnotehotnc part2g. No pass removed/merged/skipped, phase229/368-559 guarded, host PASS, storage ~93.80GB/100GB, phone unproven. See build/boot/phase560_local.md.

## Phase 561 local status (2026-12-29)
HARDER batch, NO IPA: ensure-render-encoder + pass-matches remaining hot locals, counter renc2hotnc part2g. No pass removed/merged/skipped, phase229/368-560 guarded, host PASS, storage ~93.80GB/100GB, phone unproven. See build/boot/phase561_local.md.

## Phase 562 local status (2026-12-29)
HARDER batch, NO IPA: render-desc/render+compute-pipeline remaining cache/device/archive hot locals, counter pipecreatehotnc part2g. No pass removed/merged/skipped, phase229/368-561 guarded, host PASS, storage ~93.80GB/100GB, phone unproven. See build/boot/phase562_local.md.

## Phase 563 local status (2026-12-29)
HARDER batch, NO IPA: note-present-src remaining pres-src hot locals, counter pressrc2hotnc part2g. No pass removed/merged/skipped, phase229/368-562 guarded, host PASS, storage ~93.80GB/100GB, phone unproven. See build/boot/phase563_local.md.

## Phase 564 local status (2026-12-29)
HARDER batch, NO IPA: build-whole-game + memory-pressure remaining archive/pressure hot locals, counter wholegamehotnc part2g. No pass removed/merged/skipped, phase229/368-563 guarded, host PASS, storage ~93.80GB/100GB, phone unproven. See build/boot/phase564_local.md.

## Phase 565 local status (2026-12-29)
HARDER batch, NO IPA: release + map remaining res/ctx hot locals, counter relmaphotnc part2g. No pass removed/merged/skipped, phase229/368-564 guarded, host PASS, storage ~93.80GB/100GB, phone unproven. See build/boot/phase565_local.md.

## Phase 566 local status (2026-12-29)
HARDER batch, NO IPA: ensure-cb/recover-queue/note-op remaining cb/op hot locals, counter ensurecb2hotnc part2g. No pass removed/merged/skipped, phase229/368-565 guarded, host PASS, storage ~93.80GB/100GB, phone unproven. See build/boot/phase566_local.md.

## Phase 567 local status (2026-12-29)
HARDER batch, NO IPA: present-ex + create-buffer remaining present/buffer hot locals, counter pres2hot part2g. No pass removed/merged/skipped, phase229/368-566 guarded, host PASS, storage ~93.80GB/100GB, phone unproven. See build/boot/phase567_local.md.

## Phase 567 local status (2026-12-29)
HARDER batch, NO IPA: res/ctx lookup + clear-key/any-clear remaining hot locals, counter reslookuphotnc part2g. No pass removed/merged/skipped, phase229/368-566 guarded, host PASS, storage ~93.80GB/100GB, phone unproven. See build/boot/phase567_local.md.

## Phase 568 local status (2026-12-29)
HARDER batch, NO IPA: init + shutdown remaining cfg/res/plan hot locals, counter initshuthot part2g. No pass removed/merged/skipped, phase229/368-567 guarded, host PASS, storage ~93.80GB/100GB, phone unproven. See build/boot/phase568_local.md.

## Phase 569 local status (2026-12-29)
HARDER batch, NO IPA: note-ring-bind + bc-set buf/tex/samp remaining bind hot locals, counter ringbind2hot part2g. No pass removed/merged/skipped, phase229/368-568 guarded, host PASS, storage ~93.80GB/100GB, phone unproven. See build/boot/phase569_local.md.

## Phase 570 local status (2026-12-29)
HARDER batch, NO IPA: prebuild-recipes + bake-pipelines + build-all-shaders remaining first-launch hot locals, counter prebuild2hot part2g. No pass removed/merged/skipped, phase229/368-569 guarded, host PASS, storage ~93.80GB/100GB, phone unproven. See build/boot/phase570_local.md.

## Phase 571 local status (2026-12-29)
HARDER batch, NO IPA: record-pipeline-key + quarantine + cb-done/blit remaining hot locals, counter reckeyhotnc part2g. No pass removed/merged/skipped, phase229/368-570 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase571_local.md.

## Phase 572 local status (2026-12-29)
HARDER batch, NO IPA: depth/sampler state make+cache remaining hot locals, counter statecachehotnc part2g. No pass removed/merged/skipped, phase229/368-571 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase572_local.md.

## Phase 573 local status (2026-12-29)
HARDER batch, NO IPA: shader compile/load + pipeline evict + archive remaining hot locals, counter pipearchivehotnc part2g. No pass removed/merged/skipped, phase229/368-572 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase573_local.md.

## Phase 574 local status (2026-12-29)
HARDER batch, NO IPA: clear-rtv/dsv + flush-pending-clears-for + clear-uav-inner remaining hot locals, counter clear2hotnc part2g. No pass removed/merged/skipped, phase229/368-573 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase574_local.md.

## Phase 575 local status (2026-12-29)
HARDER batch, NO IPA: create-tex1d/3d + state/view/shader/layout remaining hot locals, counter tex13dstatehotnc part2g. No pass removed/merged/skipped, phase229/368-574 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase575_local.md.

## Phase 576 local status (2026-12-29)
HARDER batch, NO IPA: unmap + unmap-data remaining hot locals, counter unmaphotnc part2g. No pass removed/merged/skipped, phase229/368-575 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase576_local.md.

## Phase 577 local status (2026-12-29)
HARDER batch, NO IPA: note-tex-read + store-dc-attach + pass-desc-template remaining hot locals, counter texreadhotnc part2g. No pass removed/merged/skipped, phase229/368-576 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase577_local.md.

## Phase 578 local status (2026-12-29)
HARDER batch, NO IPA: cc-reset/cc-set-buf/update-inner/create-swapchain/alias-res/alias-ctx/rotate-ring + passphhot census wiring repair hot locals, counter ccupdhotnc part2g. No pass removed/merged/skipped, phase229/368-577 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase578_local.md.

## Phase 579 local status (2026-12-29)
HARDER batch, NO IPA: recipes/bind-cb/cc-set-tex-samp/set-drawable/ctx-finish-restore/trim/recorded-dump-keys/stats-dump hot locals, counter tailbindhotnc part2g. No pass removed/merged/skipped, phase229/368-578 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase579_local.md.

## Phase 580 local status (2026-12-29)
HARDER batch, NO IPA: census part2g split 2g/2h, counter census2gsplitnc part2h. No pass removed/merged/skipped, phase229/368-579 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase580_local.md.

## Phase 581 local status (2026-12-29)
HARDER batch, NO IPA: copy/resolve/sub-mip/gen-mips inner remaining hot locals, counter copyreshotnc part2h. No pass removed/merged/skipped, phase229/368-580 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase581_local.md.

## Phase 582 local status (2026-12-29)
HARDER batch, NO IPA: note20/21 + ctx draw/dispatch/copy wrappers remaining hot locals, counter ctxwraphotnc part2h. No pass removed/merged/skipped, phase229/368-581 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase582_local.md.

## Phase 583 local status (2026-12-29)
HARDER batch, NO IPA: sampler/stage/res-key/tex-buf/upd lookup helpers remaining hot locals, counter lookup2hotnc part2h. No pass removed/merged/skipped, phase229/368-582 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase583_local.md.

## Phase 584 local status (2026-12-29)
HARDER batch, NO IPA: tb/map/owner/buf-len raw helpers remaining hot locals, counter rawownhotnc part2h. No pass removed/merged/skipped, phase229/368-583 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase584_local.md.

## Phase 585 local status (2026-12-29)
HARDER batch, NO IPA: rt-tex/cb-latest/class-masks/srv+cs+om-uav res helpers remaining hot locals, counter srvuavhotnc part2h. No pass removed/merged/skipped, phase229/368-584 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase585_local.md.

## Phase 586 local status (2026-12-29)
HARDER batch, NO IPA: class-placeholder/count + view-len/fill-lens/layout-guard remaining hot locals, counter classlenshotnc part2h. No pass removed/merged/skipped, phase229/368-585 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase586_local.md.

## Phase 587 local status (2026-12-29)
HARDER batch, NO IPA: remaining direct-G cached-res/record/encode-timer/tex-reinterpret/ring-slice/apply/set-bg/present-handler/fmt18/uav-counts/scissors/instanced/minlod/rt-uav/flush/live-pipelines hot locals, counter lastghotnc part2h. No pass removed/merged/skipped, phase229/368-586 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase587_local.md.

## Phase 588 local status (2026-12-29)
HARDER batch, NO IPA: ctx set-vertex-buffers/render-targets/render-targets-uavs Cmd vector reserve hot locals, counter cmdreservehotnc part2h. No pass removed/merged/skipped, phase229/368-587 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase588_local.md.

## Phase 589 local status (2026-12-29)
HARDER batch, NO IPA: remaining ctx setter/clear/update/copy-region/resolve wrappers hot locals, counter ctxsethotnc part2h. No pass removed/merged/skipped, phase229/368-588 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase589_local.md.

## Phase 590 local status (2026-12-29)
HARDER batch, NO IPA: commit-cb completion-handler remaining direct-G field aliases hot locals, counter cbhandlerhotnc part2h. No pass removed/merged/skipped, phase229/368-589 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase590_local.md.

## Phase 591 local status (2026-12-29)
HARDER batch, NO IPA: dispatch cs-prev assign + clear-flush keys reserve vector realloc avoidance, counter vecassignhotnc part2h. No pass removed/merged/skipped, phase229/368-590 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase591_local.md.

## Phase 592 local status (2026-12-29)
HARDER batch, NO IPA: state-cache entry move + whole-game wg-cache insert-or-assign move, counter statemvhotnc part2h. No pass removed/merged/skipped, phase229/368-591 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase592_local.md.

## Phase 593 local status (2026-12-29)
HARDER batch, NO IPA: recipe dedupe seen-set reserve + seed/keep move push, counter recipemvhotnc part2h. No pass removed/merged/skipped, phase229/368-592 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase593_local.md.

## Phase 594 local status (2026-12-29)
HARDER batch, NO IPA: shader-load sized read_file + lazy MSL candidate paths, counter shaderloadhotnc part2h. No pass removed/merged/skipped, phase229/368-593 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase594_local.md.

## Phase 595 local status (2026-12-29)
HARDER batch, NO IPA: shader-meta publish insert-or-assign/move + find-only restore, counter shmetapubhotnc part2h. No pass removed/merged/skipped, phase229/368-594 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase595_local.md.

## Phase 596 local status (2026-12-29)
HARDER batch, NO IPA: parse-slot-masks single-pass scan, counter shparsehotnc part2h. No pass removed/merged/skipped, phase229/368-595 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase596_local.md.

## Phase 597 local status (2026-12-29)
HARDER batch, NO IPA: build-all-shaders ident stat + msl capacity, counter buildidenthotnc part2h. No pass removed/merged/skipped, phase229/368-596 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase597_local.md.

## Phase 598 local status (2026-12-29)
HARDER batch, NO IPA: archive stat/access remaining attrs+exists, counter archstathotnc part2h. No pass removed/merged/skipped, phase229/368-597 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase598_local.md.

## Phase 599 local status (2026-12-29)
HARDER batch, NO IPA: shader class-slot bounded scans, counter classscanboundhotnc part2h. No pass removed/merged/skipped, phase229/368-598 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase599_local.md.

## Phase 600 local status (2026-12-29)
HARDER batch, NO IPA: progress small-file snprintf+fwrite, counter progwritehotnc part2h. No pass removed/merged/skipped, phase229/368-599 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase600_local.md.

## Phase 601 local status (2026-12-29)
HARDER batch, NO IPA: build-all ident path reuse, counter buildpathhotnc part2h. No pass removed/merged/skipped, phase229/368-600 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase601_local.md.

## Phase 602 local status (2026-12-29)
HARDER batch, NO IPA: shader-build filename fast parse, counter shnamehotnc part2h. No pass removed/merged/skipped, phase229/368-601 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase602_local.md.

## Phase 603 local status (2026-12-29)
HARDER batch, NO IPA: whole-game index line snprintf, counter wgindexhotnc part2h. No pass removed/merged/skipped, phase229/368-602 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase603_local.md.

## Phase 604 local status (2026-12-29)
HARDER batch, NO IPA: shader-load candidate path reuse, counter shpathhotnc part2h. No pass removed/merged/skipped, phase229/368-603 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase604_local.md.

## Phase 605 local status (2026-12-29)
HARDER batch, NO IPA: recipe files bulk read, counter recipebulkhotnc part2h. No pass removed/merged/skipped, phase229/368-604 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase605_local.md.

## Phase 606 local status (2026-12-29)
HARDER batch, NO IPA: bake-log cached append handle, counter bakeloghotnc part2h. No pass removed/merged/skipped, phase229/368-605 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase606_local.md.

## Phase 607 local status (2026-12-29)
HARDER batch, NO IPA: recipes-load-hashes bulk read, counter recloadbulkhotnc part2h. No pass removed/merged/skipped, phase229/368-606 guarded, host PASS, storage ~93.83GB/100GB, phone unproven. See build/boot/phase607_local.md.

## Phase 608 local status (2026-12-29)
HARDER batch, NO IPA: recipe seed/dedupe single-hash insert, counter dedupehashhotnc part2h. No pass removed/merged/skipped, phase229/368-607 guarded, host PASS, storage ~93.83GB/100GB, phone unproven. See build/boot/phase608_local.md.

## Phase 609 local status (2026-12-29)
HARDER batch, NO IPA: archive-serialize skip before NSString path, counter archskiphotnc part2h. No pass removed/merged/skipped, phase229/368-608 guarded, host PASS, storage ~93.83GB/100GB, phone unproven. See build/boot/phase609_local.md.

## Phase 610 local status (2026-12-29)
HARDER batch, NO IPA: build-all suffix direct chars + worker UTF8 cache, counter buildnamehotnc part2h. No pass removed/merged/skipped, phase229/368-609 guarded, host PASS, storage ~93.83GB/100GB, phone unproven. See build/boot/phase610_local.md.

## Phase 611 local status (2026-12-29)
HARDER batch, NO IPA: progress tmp path precompute, counter progtmphotnc part2h. No pass removed/merged/skipped, phase229/368-610 guarded, host PASS, storage ~93.83GB/100GB, phone unproven. See build/boot/phase611_local.md.

## Phase 612 local status (2026-12-29)
HARDER batch, NO IPA: recipe split emplace-in-place + seed key-only read, counter recipeemplacehotnc part2h. No pass removed/merged/skipped, phase229/368-611 guarded, host PASS, storage ~93.83GB/100GB, phone unproven. See build/boot/phase612_local.md.

## Phase 613 local status (2026-12-29)
HARDER batch, NO IPA: shader RDEF class single-pass scan, counter rdefhotnc part2h. No pass removed/merged/skipped, phase229/368-612 guarded, host PASS, storage ~93.83GB/100GB, phone unproven. See build/boot/phase613_local.md.

## Phase 614 local status (2026-12-29)
HARDER batch, NO IPA: parse-slot-masks known name lengths + memcmp, counter slotnamehotnc part2h. No pass removed/merged/skipped, phase229/368-613 guarded, host PASS, storage ~93.83GB/100GB, phone unproven. See build/boot/phase614_local.md.

## Phase 615 local status (2026-12-29)
HARDER batch, NO IPA: shader class-slot number fast parse, counter slotparsehotnc part2h. No pass removed/merged/skipped, phase229/368-614 guarded, host PASS, storage ~93.83GB/100GB, phone unproven. See build/boot/phase615_local.md.

## Phase 616 local status (2026-12-29)
HARDER batch, NO IPA: read_file fopen/fread instead of ifstream, counter readfilehotnc part2h. No pass removed/merged/skipped, phase229/368-615 guarded, host PASS, storage ~93.83GB/100GB, phone unproven. See build/boot/phase616_local.md.

## Phase 617 local status (2026-12-29)
HARDER batch, NO IPA: census part2h split logging-only, counter census2hsplitnc census. No pass removed/merged/skipped, phase229/368-616 guarded, host PASS, storage ~93.78GB/100GB, phone unproven. See build/boot/phase617_local.md.

## Phase 618 local status (2026-12-29)
HARDER batch, NO IPA: shader thread-group sscanf fast parse, counter tgparsehotnc census. No pass removed/merged/skipped, phase229/368-617 guarded, host PASS, storage ~93.78GB/100GB, phone unproven. See build/boot/phase618_local.md.

## Phase 619 local status (2026-12-29)
HARDER batch, NO IPA: build-all msl suffix direct chars, counter buildsuffixhotnc census. No pass removed/merged/skipped, phase229/368-618 guarded, host PASS, storage ~93.78GB/100GB, phone unproven. See build/boot/phase619_local.md.

## Phase 620 local status (2026-12-29)
HARDER batch, NO IPA: whole-game index FILE write, counter wgfilehotnc census. No pass removed/merged/skipped, phase229/368-619 guarded, host PASS, storage ~93.78GB/100GB, phone unproven. See build/boot/phase620_local.md.

## Phase 621 local status (2026-12-29)
HARDER batch, NO IPA: progress resume read_file first line, counter progreadhotnc census. No pass removed/merged/skipped, phase229/368-620 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase621_local.md.

## Phase 622 local status (2026-12-29)
HARDER batch, NO IPA: build identity FNV pointer walk, counter identfnvhotnc census. No pass removed/merged/skipped, phase229/368-621 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase622_local.md.

## Phase 623 local status (2026-12-29)
HARDER batch, NO IPA: whole-game state grid word vector reuse, counter wgstatehotnc census. No pass removed/merged/skipped, phase229/368-622 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase623_local.md.

## Phase 624 local status (2026-12-29)
HARDER batch, NO IPA: clear-UAV staging pattern doubling fill, counter uavstagehotnc census. No pass removed/merged/skipped, phase229/368-623 guarded, host PASS, storage ~93.79GB/100GB, phone unproven. See build/boot/phase624_local.md.

## Phase 625 local status (2026-12-29)
HARDER batch, NO IPA: build-all ident stage single guard, counter identstagehotnc census. No pass removed/merged/skipped, phase229/368-624 guarded, host PASS, storage ~93.80GB/100GB, phone unproven. See build/boot/phase625_local.md.

## Phase 626 local status (2026-12-29)
HARDER batch, NO IPA: shader-load fnv hex manual digits, counter fnvhexhotnc census. No pass removed/merged/skipped, phase229/368-625 guarded, host PASS, storage ~93.80GB/100GB, phone unproven. See build/boot/phase626_local.md.

## Phase 627 local status (2026-12-29)
HARDER batch, NO IPA: shader-load fnv decimal manual digits, counter fnvdechotnc census. No pass removed/merged/skipped, phase229/368-626 guarded, host PASS, storage ~93.80GB/100GB, phone unproven. See build/boot/phase627_local.md.

## Phase 628 local status (2026-12-29)
HARDER batch, NO IPA: vertex-desc generic key manual digits, counter vdkeyhotnc census. No pass removed/merged/skipped, phase229/368-627 guarded, host PASS, storage ~93.80GB/100GB, phone unproven. See build/boot/phase628_local.md.

## Phase 629 local status (2026-12-29)
HARDER batch, NO IPA: shader-load find explicit lengths, counter findlenhotnc census. No pass removed/merged/skipped, phase229/368-628 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase629_local.md.

## Phase 630 local status (2026-12-29)
HARDER batch, NO IPA: bounded-search known needle length, counter withinnhotnc census. No pass removed/merged/skipped, phase229/368-629 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase630_local.md.

## Phase 631 local status (2026-12-29)
HARDER batch, NO IPA: slot-mask name first-char dispatch, counter slotdispatchhotnc census. No pass removed/merged/skipped, phase229/368-630 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase631_local.md.

## Phase 632 local status (2026-12-29)
HARDER batch, NO IPA: color-outputs saturated early exit, counter coloroutshotnc census. No pass removed/merged/skipped, phase229/368-631 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase632_local.md.

## Phase 633 local status (2026-12-29)
HARDER batch, NO IPA: build-all manifest path buffer reuse, counter manpathhotnc census. No pass removed/merged/skipped, phase229/368-632 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase633_local.md.

## Phase 634 local status (2026-12-29)
HARDER batch, NO IPA: bake sidecar manual decimal digits, counter sidecarhotnc census. No pass removed/merged/skipped, phase229/368-633 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase634_local.md.

## Phase 635 local status (2026-12-29)
HARDER batch, NO IPA: shader-build progress line manual format, counter shprogfmthotnc census. No pass removed/merged/skipped, phase229/368-634 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase635_local.md.

## Phase 636 local status (2026-12-29)
HARDER batch, NO IPA: whole-game progress line manual format, counter wgprogfmthotnc census. No pass removed/merged/skipped, phase229/368-635 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase636_local.md.

## Phase 637 local status (2026-12-29)
HARDER batch, NO IPA: whole-game index line manual format, counter wgidxfmthotnc census. No pass removed/merged/skipped, phase229/368-636 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase637_local.md.

## Phase 638 local status (2026-12-29)
HARDER batch, NO IPA: shader entry name manual format no reserve alloc, counter entrynamehotnc census. No pass removed/merged/skipped, phase229/368-637 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase638_local.md.

## Phase 639 local status (2026-12-29)
HARDER batch, NO IPA: shader candidate path suffix manual format, counter candpathhotnc census. No pass removed/merged/skipped, phase229/368-638 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase639_local.md.

## Phase 640 local status (2026-12-29)
HARDER batch, NO IPA: read_file fstat size regular files, counter readstathotnc census. No pass removed/merged/skipped, phase229/368-639 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase640_local.md.

## Phase 641 local status (2026-12-29)
HARDER batch, NO IPA: whole-game resume manual parse, counter wgprogparsehotnc census. No pass removed/merged/skipped, phase229/368-640 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase641_local.md.

## Phase 642 local status (2026-12-29)
HARDER batch, NO IPA: shader-build resume manual parse, counter shprogparsehotnc census. No pass removed/merged/skipped, phase229/368-641 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase642_local.md.

## Phase 643 local status (2026-12-29)
HARDER batch, NO IPA: shader-load source locals, counter srclocalshotnc census. No pass removed/merged/skipped, phase229/368-642 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase643_local.md.

## Phase 644 local status (2026-12-29)
HARDER batch, NO IPA: shader compile entry C-string, counter entrycstrhotnc census. No pass removed/merged/skipped, phase229/368-643 guarded, host PASS, storage ~93.81GB/100GB, phone unproven. See build/boot/phase644_local.md.

## Phase 645 local status (2026-12-29)
HARDER batch, NO IPA: placeholder MSL literal + compile src C-string, counter phmslhotnc census. No pass removed/merged/skipped, phase229/368-644 guarded, host PASS, storage ~93.84GB/100GB, phone unproven. See build/boot/phase645_local.md.

## Phase 646 local status (2026-12-29)
HARDER batch, NO IPA: build-all fallback stage direct chars, counter stagenamehotnc census. No pass removed/merged/skipped, phase229/368-645 guarded, host PASS, storage ~93.84GB/100GB, phone unproven. See build/boot/phase646_local.md.

## Phase 647 local status (2026-12-29)
HARDER batch, NO IPA: build identity fold+length single pass, counter identlenhotnc census. No pass removed/merged/skipped, phase229/368-646 guarded, host PASS, storage ~93.84GB/100GB, phone unproven. See build/boot/phase647_local.md.

## Phase 648 local status (2026-12-29)
HARDER batch, NO IPA: shader entry NSString known length, counter entrynshotnc census. No pass removed/merged/skipped, phase229/368-647 guarded, host PASS, storage ~93.84GB/100GB, phone unproven. See build/boot/phase648_local.md.

## Phase 649 local status (2026-12-29)
HARDER batch, NO IPA: render pipeline key locals bug fix (self-init vs/ps/ds/rt0 -> key fields), counter pipekeyhotnc census. No pass removed/merged/skipped, phase229/368-648 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase649_local.md.

## Phase 650 local status (2026-12-29)
HARDER batch, NO IPA: pipeline eviction batch select (one scan + nth_element exact k oldest), counter evictbatchhotnc census. No pass removed/merged/skipped, phase229/368-649 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase650_local.md.

## Phase 651 local status (2026-12-29)
HARDER batch, NO IPA: recipes load key-only read (magic/version/key, no full-record copy), counter recloadkeyhotnc census. No pass removed/merged/skipped, phase229/368-650 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase651_local.md.

## Phase 652 local status (2026-12-29)
HARDER batch, NO IPA: stats top-4 early skip (at/below 4th value never enters), counter statstop4hotnc census. No pass removed/merged/skipped, phase229/368-651 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase652_local.md.

## Phase 653 local status (2026-12-29)
HARDER batch, NO IPA: census part2i split 72 + part2j 76, counter census2isplitnc census. No pass removed/merged/skipped, phase229/368-652 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase653_local.md.

## Phase 654 local status (2026-12-29)
HARDER batch, NO IPA: census part2j arg bug fix (stray ), from 653 split removed, 76 fmt = 76 args), counter census2jarghotnc census. No pass removed/merged/skipped, phase229/368-653 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase654_local.md.

## Phase 655 local status (2026-12-29)
HARDER batch, NO IPA: ovf chunk single-pass compaction (was O(n^2) erase-shift), counter ovfcompacthotnc census. No pass removed/merged/skipped, phase229/368-654 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase655_local.md.

## Phase 656 local status (2026-12-29)
HARDER batch, NO IPA: frame percentile nth_element (was full insertion sort per snapshot), counter framepcthotnc census. No pass removed/merged/skipped, phase229/368-655 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase656_local.md.

## Phase 657 local status (2026-12-29)
HARDER batch, NO IPA: shader meta restore empty-vector skip (6 slot vectors), counter metavecskiphotnc census. No pass removed/merged/skipped, phase229/368-656 guarded, host PASS, storage ~93.82GB/100GB, phone unproven. See build/boot/phase657_local.md.

## Phase 658 local status (2026-12-29)
HARDER batch, NO IPA: clear-flush keys vector reuse, counter clearkeyvechotnc census. No pass removed/merged/skipped, phase229/368-657 guarded, host PASS, storage ~93.83GB/100GB, phone unproven. See build/boot/phase658_local.md.

## Phase 659 local status (2026-12-29)
HARDER batch, NO IPA: fault same-key+keys fill single pass, counter faultkeyfillhotnc census. No pass removed/merged/skipped, phase229/368-658 guarded, host PASS, storage ~93.83GB/100GB, phone unproven. See build/boot/phase659_local.md.

## Phase 660 local status (2026-12-29)
HARDER batch, NO IPA: present tex_of single lookup, counter prestexhotnc census. No pass removed/merged/skipped, phase229/368-659 guarded, host PASS, storage ~93.83GB/100GB, phone unproven. See build/boot/phase660_local.md.

## Phase 661 local status (2026-12-29)
HARDER batch, NO IPA: memory-pressure pending-empty hoist, counter presspendhotnc census. No pass removed/merged/skipped, phase229/368-660 guarded, host PASS, storage ~93.83GB/100GB, phone unproven. See build/boot/phase661_local.md.

## Phase 662 local status (2026-12-29)
HARDER batch, NO IPA: vertex-buffer words bulk insert, counter vbwordsbulkhotnc census. No pass removed/merged/skipped, phase229/368-661 guarded, host PASS, storage ~93.83GB/100GB, phone unproven. See build/boot/phase662_local.md.

## Phase 663 local status (2026-12-29)
HARDER batch, NO IPA: render-target pad resize, counter rtpadresizehotnc census. No pass removed/merged/skipped, phase229/368-662 guarded, host PASS, storage ~93.83GB/100GB, phone unproven. See build/boot/phase663_local.md.

## Phase 664 local status (2026-12-29)
HARDER batch, NO IPA: render-target/UAV handles bulk insert, counter rtuavbulkhotnc census. No pass removed/merged/skipped, phase229/368-663 guarded, host PASS, storage ~93.83GB/100GB, phone unproven. See build/boot/phase664_local.md.

## Phase 665 local status (2026-12-29)
HARDER batch, NO IPA: frame percentile equal-index skip, counter framepctskiphotnc census. No pass removed/merged/skipped, phase229/368-664 guarded, host PASS, storage ~93.83GB/100GB, phone unproven. See build/boot/phase665_local.md.
- Hamza 2026-12-29 14:11 UTC "An ipa": private test 1.23/123 from phase665, labelled private test NOT proven working, Madeira skipped, keep every pass, guard phase229/all fixes.

## Phase 666 local status (2026-12-29)
HARDER batch, NO IPA: dc learn count order, counter dclearnorderhotnc census. No pass removed/merged/skipped, phase229/368-665 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase666_local.md.

## Phase 667 local status (2026-12-29)
HARDER batch, NO IPA: present frame head wrap, counter frameheadhotnc census. No pass removed/merged/skipped, phase229/368-666 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase667_local.md.


## Phase 668 local status (2026-12-29)
HARDER batch, NO IPA: texture sub mip single modulo, counter submipmodhotnc census. No pass removed/merged/skipped, phase229/368-667 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase668_local.md.


## Phase 669 local status (2026-12-29)
HARDER batch, NO IPA: frame p95-is-max skip max scan, counter framep95maxhotnc census. No pass removed/merged/skipped, phase229/368-668 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase669_local.md.

## Phase 670 local status (2026-12-29)
HARDER batch, NO IPA: clear-flush any-scan break, counter clearanybreakhotnc census. No pass removed/merged/skipped, phase229/368-669 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase670_local.md.

## Phase 671 local status (2026-12-29)
HARDER batch, NO IPA: IB span scan isz hoist, counter ibscanhotnc census. No pass removed/merged/skipped, phase229/368-670 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase671_local.md.

## Phase 672 local status (2026-12-29)
HARDER batch, NO IPA: ASTC grey placeholder doubling fill, counter greyfillhotnc census. No pass removed/merged/skipped, phase229/368-671 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase672_local.md.

## Phase 673 local status (2026-12-29)
HARDER batch, NO IPA: effective-clear count skip after hit, counter effclrcounthotnc census. No pass removed/merged/skipped, phase229/368-672 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase673_local.md.

## Phase 674 local status (2026-12-29)
HARDER batch, NO IPA: pipe-failed empty-set count skip, counter pipefailhotnc census. No pass removed/merged/skipped, phase229/368-673 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase674_local.md.

## Phase 675 local status (2026-12-29)
HARDER batch, NO IPA: ensure-shader fn-cache empty count skip, counter fncachehotnc census. No pass removed/merged/skipped, phase229/368-674 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase675_local.md.

## Phase 676 local status (2026-12-29)
HARDER batch, NO IPA: dc verdict empty-set count skip, counter dcvhotnc census. No pass removed/merged/skipped, phase229/368-675 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase676_local.md.

## Phase 677 local status (2026-12-29)
HARDER batch, NO IPA: recipe-hash empty-set count skip, counter reccounthotnc census. No pass removed/merged/skipped, phase229/368-676 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase677_local.md.

## Phase 678 local status (2026-12-29)
HARDER batch, NO IPA: vertex-descriptor instance-step precompute (was O(16n) rescan), counter vdinststephotnc census. No pass removed/merged/skipped, phase229/368-677 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase678_local.md.

## Phase 679 local status (2026-12-29)
HARDER batch, NO IPA: strip-cut fallback scan typed loops, counter stripscanhotnc census. No pass removed/merged/skipped, phase229/368-678 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase679_local.md.

## Phase 680 local status (2026-12-29)
HARDER batch, NO IPA: vertex-descriptor cache move-key insert (no long-key copy), counter vdkeymovehotnc census. No pass removed/merged/skipped, phase229/368-679 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase680_local.md.

## Phase 681 local status (2026-12-29)
HARDER batch, NO IPA: IB span cache insert_or_assign, counter ibspaninserthotnc census. No pass removed/merged/skipped, phase229/368-680 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase681_local.md.

## Phase 682 local status (2026-12-29)
HARDER batch, NO IPA: ctx cache insert_or_assign, counter ctxinserthotnc census. No pass removed/merged/skipped, phase229/368-681 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase682_local.md.

## Phase 683 local status (2026-12-29)
HARDER batch, NO IPA: command-list insert_or_assign, counter listinserthotnc census. No pass removed/merged/skipped, phase229/368-682 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase683_local.md.

## Phase 684 local status (2026-12-29)
HARDER batch, NO IPA: progress modulo mask, counter progmodhotnc census. No pass removed/merged/skipped, phase229/368-683 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase684_local.md.

## Phase 685 local status (2026-12-29)
HARDER batch, NO IPA: build identity path appends, counter identpathhotnc census. No pass removed/merged/skipped, phase229/368-684 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase685_local.md.

## Phase 686 local status (2026-12-29)
HARDER batch, NO IPA: pipeline cache insert_or_assign (render+compute), counter pipeinserthotnc census. No pass removed/merged/skipped, phase229/368-685 guarded, host PASS, storage ~93.90GB/100GB, phone unproven. See build/boot/phase686_local.md.

## Phase 687 local status (2026-12-29)
HARDER batch, NO IPA: pending-map insert_or_assign (all 5 Map sites), counter pendmapinserthotnc census. No pass removed/merged/skipped, phase229/368-686 guarded, host PASS, storage ~93.90GB/100GB, phone unproven. See build/boot/phase687_local.md.

## Phase 688 local status (2026-12-29)
HARDER batch, NO IPA: alias map insert_or_assign (res + ctx alias), counter aliasinserthotnc census. No pass removed/merged/skipped, phase229/368-687 guarded, host PASS, storage ~93.90GB/100GB, phone unproven. See build/boot/phase688_local.md.

## Phase 689 local status (2026-12-29)
HARDER batch, NO IPA: dc unused-streak reset insert_or_assign (stencil+depth), counter streakresethotnc census. No pass removed/merged/skipped, phase229/368-688 guarded, host PASS, storage ~93.90GB/100GB, phone unproven. See build/boot/phase689_local.md.

## Phase 690 local status (2026-12-29)
HARDER batch, NO IPA: clear-rtv insert_or_assign (clearRTV + clearUAV tex), counter clrrtvinserthotnc census. No pass removed/merged/skipped, phase229/368-689 guarded, host PASS, storage ~93.90GB/100GB, phone unproven. See build/boot/phase690_local.md.

## Phase 691 local status (2026-12-29)
HARDER batch, NO IPA: clear-dsv insert_or_assign (clearDSV), counter clrdsvinserthotnc census. No pass removed/merged/skipped, phase229/368-690 guarded, host PASS, storage ~93.90GB/100GB, phone unproven. See build/boot/phase691_local.md.

## Phase 692 local status (2026-12-29)
HARDER batch, NO IPA: blend-state cache insert_or_assign (create_state kind 0), counter blendinserthotnc census. No pass removed/merged/skipped, phase229/368-691 guarded, host PASS, storage ~93.90GB/100GB, phone unproven. See build/boot/phase692_local.md.

## Phase 693 local status (2026-12-29)
HARDER batch, NO IPA: store-track try_emplace (store_dc_attach), counter storeemplacehotnc census. No pass removed/merged/skipped, phase229/368-692 guarded, host PASS, storage ~93.90GB/100GB, phone unproven. See build/boot/phase693_local.md.

## Phase 694 local status (2026-12-29)
HARDER batch, NO IPA: census part2j split (part2j 78 + part2k 80), counter census2jsplitnc census. No pass removed/merged/skipped, phase229/368-693 guarded, host PASS, storage ~93.90GB/100GB, phone unproven. See build/boot/phase694_local.md.

## Phase 695 local status (2026-12-29)
HARDER batch, NO IPA: dc learn count empty-skip (color+stencil+depth), counter dclearncounthotnc census. No pass removed/merged/skipped, phase229/368-694 guarded, host PASS, storage ~93.90GB/100GB, phone unproven. See build/boot/phase695_local.md.

## Phase 696 local status (2026-12-29)
HARDER batch, NO IPA: overflow chunk move push, counter ovfmovehotnc census. No pass removed/merged/skipped, phase229/368-695 guarded, host PASS, storage ~93.90GB/100GB, phone unproven. See build/boot/phase696_local.md.

## Phase 697 local status (2026-12-29)
HARDER batch, NO IPA: cb-done ahead empty erase skip, counter cbdonehotnc census. No pass removed/merged/skipped, phase229/368-696 guarded, host PASS, storage ~93.90GB/100GB, phone unproven. See build/boot/phase697_local.md.

## Phase 698 local status (2026-12-29)
HARDER batch, NO IPA: dc streak try_emplace increment (stencil+depth), counter streakinchotnc census. No pass removed/merged/skipped, phase229/368-697 guarded, host PASS, storage ~93.90GB/100GB, phone unproven. See build/boot/phase698_local.md.

## Phase 699 local status (2026-12-29)
HARDER batch, NO IPA: dc sig erase empty-skip, counter dcerasehotnc census. No pass removed/merged/skipped, phase229/368-698 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase699_local.md.

## Phase 700 local status (2026-12-29)
HARDER batch, NO IPA: clear find empty-skip, counter clrfindhotnc census. No pass removed/merged/skipped, phase229/368-699 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase700_local.md.

## Phase 701 local status (2026-12-29)
HARDER batch, NO IPA: shader fn find empty-skip, counter fnfindhotnc census. No pass removed/merged/skipped, phase229/368-700 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase701_local.md.

## Phase 702 local status (2026-12-29)
HARDER batch, NO IPA: vtx-desc find empty-skip, counter vtxfindhotnc census. No pass removed/merged/skipped, phase229/368-701 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase702_local.md.

## Phase 703 local status (2026-12-29)
HARDER batch, NO IPA: dc erase syntax fix, counter dcerasefixhotnc census part2k. No pass removed/merged/skipped, phase229/368-702 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase703_local.md.

## Phase 704 local status (2026-12-29)
HARDER batch, NO IPA: pipeline find empty-skip, counter pipefindhotnc census part2k. No pass removed/merged/skipped, phase229/368-703 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase704_local.md.

## Phase 705 local status (2026-12-29)
HARDER batch, NO IPA: shader meta find empty-skip, counter metafindhotnc census part2k. No pass removed/merged/skipped, phase229/368-704 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase705_local.md.

## Phase 706 local status (2026-12-29)
HARDER batch, NO IPA: res/ctx find empty-skip, counter resfindhotnc census part2k. No pass removed/merged/skipped, phase229/368-705 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase706_local.md.

## Phase 707 local status (2026-12-29)
HARDER batch, NO IPA: wg-cache find empty-skip, counter wgfindhotnc census. No pass removed/merged/skipped, phase229/368-706 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase707_local.md.

## Phase 708 local status (2026-12-29)
HARDER batch, NO IPA: pending-map find empty-skip, counter pendfindhotnc census. No pass removed/merged/skipped, phase229/368-707 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase708_local.md.

## Phase 709 local status (2026-12-29)
HARDER batch, NO IPA: IB span find empty-skip, counter ibspanfindhotnc census. No pass removed/merged/skipped, phase229/368-708 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase709_local.md.

## Phase 710 local status (2026-12-29)
HARDER batch, NO IPA: command-list find empty-skip, counter listfindhotnc census. No pass removed/merged/skipped, phase229/368-709 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase710_local.md.

## Phase 711 local status (2026-12-29)
HARDER batch, NO IPA: shader fn-by-fnv find empty-skip, counter fnbyfnvfindhotnc census part2k. No pass removed/merged/skipped, phase229/368-710 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase711_local.md.

## Phase 712 local status (2026-12-29)
HARDER batch, NO IPA: blend-state find empty-skip, counter blendfindhotnc census part2k. No pass removed/merged/skipped, phase229/368-711 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase712_local.md.

## Phase 713 local status (2026-12-29)
HARDER batch, NO IPA: placeholder find empty-skip, counter placefindhotnc census part2k. No pass removed/merged/skipped, phase229/368-712 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase713_local.md.

## Phase 714 local status (2026-12-29)
HARDER batch, NO IPA: wg resident/evict find empty-skip, counter wgfind2hotnc census part2k. No pass removed/merged/skipped, phase229/368-713 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase714_local.md.

## Phase 715 local status (2026-12-29)
HARDER batch, NO IPA: release erase empty-skip, counter relerasehot census. No pass removed/merged/skipped, phase229/368-714 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase715_local.md.

## Phase 716 local status (2026-12-29)
HARDER batch, NO IPA: clear-flush erase empty-skip, counter clrflusherasehot census. No pass removed/merged/skipped, phase229/368-715 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase716_local.md.

## Phase 717 local status (2026-12-29)
HARDER batch, NO IPA: shader slot-vector clear empty-skip, counter slotclearhot census. No pass removed/merged/skipped, phase229/368-716 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase717_local.md.

## Phase 718 local status (2026-12-29)
HARDER batch, NO IPA: census part2k split (part2k 64 + part2l 64), counter census2ksplitnc census part2l. No pass removed/merged/skipped, phase229/368-717 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase718_local.md.

## Phase 719 local status (2026-12-29)
HARDER batch, NO IPA: store-track find empty-skip, counter trackfindhotnc census part2l. No pass removed/merged/skipped, phase229/368-718 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase719_local.md.

## Phase 720 local status (2026-12-29)
HARDER batch, NO IPA: clear-keys vector clear empty-skip, counter clrkeyclearhotnc census part2l. No pass removed/merged/skipped, phase229/368-719 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase720_local.md.

## Phase 721 local status (2026-12-29)
HARDER batch, NO IPA: ctx log clear empty-skip, counter ctxlogclearhotnc census part2l. No pass removed/merged/skipped, phase229/368-720 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase721_local.md.

## Phase 722 local status (2026-12-29)
HARDER batch, NO IPA: shader tg find explicit length, counter tgfindhot census. No pass removed/merged/skipped, phase229/368-721 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase722_local.md.

## Phase 723 local status (2026-12-29)
HARDER batch, NO IPA: build ident path clear empty-skip, counter identpclearhot census. No pass removed/merged/skipped, phase229/368-722 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase723_local.md.

## Phase 724 local status (2026-12-29)
HARDER batch, NO IPA: shader candidate path clear empty-skip, counter candpclearhot census. No pass removed/merged/skipped, phase229/368-723 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase724_local.md.

## Phase 725 local status (2026-12-29)
HARDER batch, NO IPA: shutdown map clear empty-skip, counter shutclearhot census. No pass removed/merged/skipped, phase229/368-724 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase725_local.md.

## Phase 726 local status (2026-12-29)
HARDER batch, NO IPA: dc companion sig clear empty-skip, counter dcclearhot census. No pass removed/merged/skipped, phase229/368-725 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase726_local.md.

## Phase 727 local status (2026-12-29)
HARDER batch, NO IPA: pressure fn-by-fnv clear empty-skip, counter pressfnclearhot census. No pass removed/merged/skipped, phase229/368-726 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase727_local.md.

## Phase 728 local status (2026-12-29)
HARDER batch, NO IPA: bake dir clear empty-skip, counter bakedirclrhot census. No pass removed/merged/skipped, phase229/368-727 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase728_local.md.

## Phase 729 local status (2026-12-29)
HARDER batch, NO IPA: read-file resize same-size skip, counter readresizehot census. No pass removed/merged/skipped, phase229/368-728 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase729_local.md.

## Phase 730 local status (2026-12-29)
HARDER batch, NO IPA: clear-UAV words resize, counter clruavwordshot census. No pass removed/merged/skipped, phase229/368-729 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase730_local.md.

## Phase 731 local status (2026-12-29)
HARDER batch, NO IPA: map staging resize+memset, counter mapstagehot census. No pass removed/merged/skipped, phase229/368-730 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase731_local.md.

## Phase 732 local status (2026-12-29)
HARDER batch, NO IPA: state words resize+memcpy, counter statewordshot census. No pass removed/merged/skipped, phase229/368-731 guarded, host PASS, storage ~93.94GB/100GB, phone unproven. See build/boot/phase732_local.md.

## Phase 733 local status (2026-12-29)
HARDER batch, NO IPA: layout elems resize+memcpy, counter elemshot census. No pass removed/merged/skipped, phase229/368-732 guarded, host PASS, storage ~93.95GB/100GB, phone unproven. See build/boot/phase733_local.md.

## Phase 734 local status (2026-12-29)
HARDER batch, NO IPA: make-cmd handles resize+memcpy, counter cmdhshot census. No pass removed/merged/skipped, phase229/368-733 guarded, host PASS, storage ~93.95GB/100GB, phone unproven. See build/boot/phase734_local.md.

## Phase 735 local status (2026-12-29)
HARDER batch, NO IPA: cs-prev assign resize+memcpy, counter csprevcpyhot census. No pass removed/merged/skipped, phase229/368-734 guarded, host PASS, storage ~93.95GB/100GB, phone unproven. See build/boot/phase735_local.md.

## Phase 736 local status (2026-12-29)
HARDER batch, NO IPA: recipe raw resize same-size skip, counter recipereadhot census. No pass removed/merged/skipped, phase229/368-735 guarded, host PASS, storage ~93.95GB/100GB, phone unproven. See build/boot/phase736_local.md.

## Phase 737 local status (2026-12-29)
HARDER batch, NO IPA: vb words resize+memcpy, counter vbwordshot census. No pass removed/merged/skipped, phase229/368-736 guarded, host PASS, storage ~93.95GB/100GB, phone unproven. See build/boot/phase737_local.md.

## Phase 738 local status (2026-12-29)
HARDER batch, NO IPA: rt-uav handles resize+memcpy, counter rtuavhshot census. No pass removed/merged/skipped, phase229/368-737 guarded, host PASS, storage ~93.95GB/100GB, phone unproven. See build/boot/phase738_local.md.

## Phase 739 local status (2026-12-29)
HARDER batch, NO IPA: ovf resize same-size skip, counter ovfresizehot census. No pass removed/merged/skipped, phase229/368-738 guarded, host PASS, storage ~93.95GB/100GB, phone unproven. See build/boot/phase739_local.md.

## Phase 740 local status (2026-12-29)
HARDER batch, NO IPA: layout elems copy resize+memcpy, counter elemcopyhot census. No pass removed/merged/skipped, phase229/368-739 guarded, host PASS, storage ~93.95GB/100GB, phone unproven. See build/boot/phase740_local.md.

## Phase 741 local status (2026-12-29)
HARDER batch, NO IPA: vertex-descriptor key reserve+append, counter vdkeyapphot census. No pass removed/merged/skipped, phase229/368-740 guarded, host PASS, storage ~93.95GB/100GB, phone unproven. See build/boot/phase741_local.md.

## Phase 742 local status (2026-12-29)
HARDER batch, NO IPA: scissor words assign, counter scwordshot census. No pass removed/merged/skipped, phase229/368-741 guarded, host PASS, storage ~93.95GB/100GB, phone unproven. See build/boot/phase742_local.md.

## Phase 743 local status (2026-12-29)
HARDER batch, NO IPA: update bytes assign, counter updbyteshot census. No pass removed/merged/skipped, phase229/368-742 guarded, host PASS, storage ~93.95GB/100GB, phone unproven. See build/boot/phase743_local.md.

## Phase 744 local status (2026-12-29)
HARDER batch, NO IPA: clear-UAV values assign, counter clruavvalhot census. No pass removed/merged/skipped, phase229/368-743 guarded, host PASS, storage ~93.95GB/100GB, phone unproven. See build/boot/phase744_local.md.

## Phase 745 local status (2026-12-29)
HARDER batch, NO IPA: copy-region words resize+memcpy, counter cpyregwordshot census. No pass removed/merged/skipped, phase229/368-744 guarded, host PASS, storage ~93.95GB/100GB, phone unproven. See build/boot/phase745_local.md.

## Phase 746 local status (2026-12-29)
HARDER batch, NO IPA: resolve words resize+memcpy, counter resolvewordshot census. No pass removed/merged/skipped, phase229/368-745 guarded, host PASS, storage ~93.95GB/100GB, phone unproven. See build/boot/phase746_local.md.

## Phase 747 local status (2026-12-29)
HARDER batch, NO IPA: wholegame depth words resize+memcpy, counter wgdepthwordshot census. No pass removed/merged/skipped, phase229/368-746 guarded, host PASS, storage ~93.95GB/100GB, phone unproven. See build/boot/phase747_local.md.

## Phase 748 local status (2026-12-29)
HARDER batch, NO IPA: wholegame sampler words resize+memcpy, counter wgsamplerwordshot census. No pass removed/merged/skipped, phase229/368-747 guarded, host PASS, storage ~93.95GB/100GB, phone unproven. See build/boot/phase748_local.md.

## Phase 749 local status (2026-12-29)
HARDER batch, NO IPA: meta slot copy resize+memcpy, counter metaslotcopyhot census. No pass removed/merged/skipped, phase229/368-748 guarded, host PASS, storage ~93.96GB/100GB, phone unproven. See build/boot/phase749_local.md.

## Phase 750 local status (2026-12-29)
HARDER batch, NO IPA: default state words resize+memcpy, counter defstatewordshot census. No pass removed/merged/skipped, phase229/368-749 guarded, host PASS, storage ~93.96GB/100GB, phone unproven. See build/boot/phase750_local.md.

## Phase 751 local status (2026-12-29)
HARDER batch, NO IPA: recipe elems resize+memcpy, counter recipeelemshot census. No pass removed/merged/skipped, phase229/368-750 guarded, host PASS, storage ~93.96GB/100GB, phone unproven. See build/boot/phase751_local.md.

## Phase 752 local status (2026-12-29)
HARDER batch, NO IPA: viewport words assign, counter vpwordshot census. No pass removed/merged/skipped, phase229/368-751 guarded, host PASS, storage ~93.96GB/100GB, phone unproven. See build/boot/phase752_local.md.

## Phase 753 local status (2026-12-29)
HARDER batch, NO IPA: clear-UAV staging uninit alloc, counter uavstage2hot census. No pass removed/merged/skipped, phase229/368-752 guarded, host PASS, storage ~93.96GB/100GB, phone unproven. See build/boot/phase753_local.md.

## Phase 754 local status (2026-12-29)
HARDER batch, NO IPA: ASTC grey placeholder buf uninit alloc, counter greybufhot census. No pass removed/merged/skipped, phase229/368-753 guarded, host PASS, storage ~93.96GB/100GB, phone unproven. See build/boot/phase754_local.md.

## Phase 755 local status (2026-12-29)
HARDER batch, NO IPA: budget downsample buf uninit alloc, counter downsamplehot census. No pass removed/merged/skipped, phase229/368-754 guarded, host PASS, storage ~93.96GB/100GB, phone unproven. See build/boot/phase755_local.md.

## Phase 756 local status (2026-12-29)
HARDER batch, NO IPA: strip ranges heap uninit alloc, counter striprangehot census. No pass removed/merged/skipped, phase229/368-755 guarded, host PASS, storage ~93.96GB/100GB, phone unproven. See build/boot/phase756_local.md.

## Phase 757 local status (2026-12-29)
HARDER batch, NO IPA: census part2l split, counters census2lsplit + rawrecipehot census. No pass removed/merged/skipped, phase229/368-756 guarded, host PASS, storage ~93.96GB/100GB, phone unproven. See build/boot/phase757_local.md.

## Phase 758 local status (2026-12-29)
HARDER batch, NO IPA: vertex descriptor key explicit length, counter vdkeylenhot census. No pass removed/merged/skipped, phase229/368-757 guarded, host PASS, storage ~93.96GB/100GB, phone unproven. See build/boot/phase758_local.md.

## Phase 759 local status (2026-12-29)
HARDER batch, NO IPA: recorded key emplace_back, counter recemplacehot census. No pass removed/merged/skipped, phase229/368-758 guarded, host PASS, storage ~93.96GB/100GB, phone unproven. See build/boot/phase759_local.md.

## Phase 760 local status (2026-12-29)
HARDER batch, NO IPA: shader-build progress path reserve+append, counter progpathhot census. No pass removed/merged/skipped, phase229/368-759 guarded, host PASS, storage ~93.96GB/100GB, phone unproven. See build/boot/phase760_local.md.

## Phase 761 local status (2026-12-29)
HARDER batch, NO IPA: fault keys sort skip when all same, counter faultsorthot census. No pass removed/merged/skipped, phase229/368-760 guarded, host PASS, storage ~93.96GB/100GB, phone unproven. See build/boot/phase761_local.md.

## Phase 762 local status (2026-12-29)
HARDER batch, NO IPA: frame percentile trivial skip, counter frametrivhot census. No pass removed/merged/skipped, phase229/368-761 guarded, host PASS, storage ~93.96GB/100GB, phone unproven. See build/boot/phase762_local.md.

## Phase 763 local status (2026-12-29)
HARDER batch, NO IPA: recipe dedupe in-place compaction, counter recipededuphot census. No pass removed/merged/skipped, phase229/368-762 guarded, host PASS, storage ~93.96GB/100GB, phone unproven. See build/boot/phase763_local.md.

## Phase 764 local status (2026-12-29)
HARDER batch, NO IPA: state-cache entry in-place emplace, counter stateenthot census. No pass removed/merged/skipped, phase229/368-763 guarded, host PASS, storage ~93.97GB/100GB, phone unproven. See build/boot/phase764_local.md.

## Phase 765 local status (2026-12-29)
HARDER batch, NO IPA: seed recipe in-place emplace, counter seedrecipehot census. No pass removed/merged/skipped, phase229/368-764 guarded, host PASS, storage ~93.97GB/100GB, phone unproven. See build/boot/phase765_local.md.

## Phase 766 local status (2026-12-29)
HARDER batch, NO IPA: eviction candidate in-place emplace, counter evictcandhot census. No pass removed/merged/skipped, phase229/368-765 guarded, host PASS, storage ~93.97GB/100GB, phone unproven. See build/boot/phase766_local.md.

## Phase 767 local status (2026-12-29)
HARDER batch, NO IPA: command log emplace_back, counter logemplacehot census. No pass removed/merged/skipped, phase229/368-766 guarded, host PASS, storage ~93.97GB/100GB, phone unproven. See build/boot/phase767_local.md.

## Phase 768 local status (2026-12-29)
HARDER batch, NO IPA: recipes path reserve+append, counter recpathhot census. No pass removed/merged/skipped, phase229/368-767 guarded, host PASS, storage ~93.97GB/100GB, phone unproven. See build/boot/phase768_local.md.

## Phase 769 local status (2026-12-29)
HARDER batch, NO IPA: recorded-keys path reserve+append, counter keyspathhot census. No pass removed/merged/skipped, phase229/368-768 guarded, host PASS, storage ~93.97GB/100GB, phone unproven. See build/boot/phase769_local.md.

## Phase 770 local status (2026-12-29)
HARDER batch, NO IPA: recipe compaction tmp path reserve+append, counter rectmppathhot census. No pass removed/merged/skipped, phase229/368-769 guarded, host PASS, storage ~93.97GB/100GB, phone unproven. See build/boot/phase770_local.md.

## Phase 771 local status (2026-12-29)
HARDER batch, NO IPA: bake sidecar path reserve+append, counter sidecarpathhot census. No pass removed/merged/skipped, phase229/368-770 guarded, host PASS, storage ~93.97GB/100GB, phone unproven. See build/boot/phase771_local.md.

## Phase 772 local status (2026-12-29)
HARDER batch, NO IPA: bake log path reserve+append, counter bakelogpathhot census. No pass removed/merged/skipped, phase229/368-771 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase772_local.md.

## Phase 773 local status (2026-12-29)
HARDER batch, NO IPA: seed keys path reserve+append, counter seedkeyspathhot census. No pass removed/merged/skipped, phase229/368-772 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase773_local.md.

## Phase 774 local status (2026-12-29)
HARDER batch, NO IPA: wholegame progress/index paths reserve+append, counter wgpathshot census. No pass removed/merged/skipped, phase229/368-773 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase774_local.md.

## Phase 775 local status (2026-12-29)
HARDER batch, NO IPA: wholegame progress tmp path reserve+append, counter wgtmppathhot census. No pass removed/merged/skipped, phase229/368-774 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase775_local.md.

## Phase 776 local status (2026-12-29)
HARDER batch, NO IPA: shader slot emplace_back, counter slotemplacehot census. No pass removed/merged/skipped, phase229/368-775 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase776_local.md.

## Phase 777 local status (2026-12-29)
HARDER batch, NO IPA: clear-keys emplace_back, counter clrkeyemplacehot census. No pass removed/merged/skipped, phase229/368-776 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase777_local.md.

## Phase 778 local status (2026-12-29)
HARDER batch, NO IPA: wholegame LRU emplace_back, counter wglruemplacehot census. No pass removed/merged/skipped, phase229/368-777 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase778_local.md.

## Phase 779 local status (2026-12-29)
HARDER batch, NO IPA: render-target DSV emplace_back, counter rtdsvemplacehot census. No pass removed/merged/skipped, phase229/368-778 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase779_local.md.

## Phase 780 local status (2026-12-29)
HARDER batch, NO IPA: overflow chunk emplace_back, counter ovfchunkemplacehot census. No pass removed/merged/skipped, phase229/368-779 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase780_local.md.

## Phase 781 local status (2026-12-29)
HARDER batch, NO IPA: candidate path append, counter candpathappendhot census. No pass removed/merged/skipped, phase229/368-780 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase781_local.md.

## Phase 782 local status (2026-12-29)
HARDER batch, NO IPA: identity path append, counter identpathappendhot census. No pass removed/merged/skipped, phase229/368-781 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase782_local.md.

## Phase 783 local status (2026-12-29)
HARDER batch, NO IPA: vertex descriptor key append, counter vdkeyappendhot census. No pass removed/merged/skipped, phase229/368-782 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase783_local.md.

## Phase 784 local status (2026-12-29)
HARDER batch, NO IPA: dont-care sig/blacklist emplace, counter dcemplacehot census. No pass removed/merged/skipped, phase229/368-783 guarded, host PASS, storage ~93.90GB/100GB, phone unproven. See build/boot/phase784_local.md.

## Phase 785 local status (2026-12-29)
HARDER batch, NO IPA: stencil/depth dont-care emplace, counter stdepdcemplacehot census. No pass removed/merged/skipped, phase229/368-784 guarded, host PASS, storage ~93.91GB/100GB, phone unproven. See build/boot/phase785_local.md.

## Phase 786 local status (2026-12-29)
HARDER batch, NO IPA: recipe hash emplace, counter recipehashemplacehot census. No pass removed/merged/skipped, phase229/368-785 guarded, host PASS, storage ~93.91GB/100GB, phone unproven. See build/boot/phase786_local.md.

## Phase 787 local status (2026-12-29)
HARDER batch, NO IPA: pipe-failed emplace, counter pipefailemplacehot census. No pass removed/merged/skipped, phase229/368-786 guarded, host PASS, storage ~93.91GB/100GB, phone unproven. See build/boot/phase787_local.md.

## Phase 788 local status (2026-12-29)
HARDER batch, NO IPA: cb-done stats fix + ahead emplace, counter cbdonefixhot census. No pass removed/merged/skipped, phase229/368-787 guarded, host PASS, storage ~93.90GB/100GB, phone unproven. See build/boot/phase788_local.md.

## Phase 789 local status (2026-12-29)
HARDER batch, NO IPA: recorded key set emplace, counter reckeysetemplacehot census. No pass removed/merged/skipped, phase229/368-788 guarded, host PASS, storage ~93.90GB/100GB, phone unproven. See build/boot/phase789_local.md.

## Phase 790 local status (2026-12-29)
HARDER batch, NO IPA: seed hash emplace, counter seedhashemplacehot census. No pass removed/merged/skipped, phase229/368-789 guarded, host PASS, storage ~93.90GB/100GB, phone unproven. See build/boot/phase790_local.md.

## Phase 791 local status (2026-12-29)
HARDER batch, NO IPA: recipe dedupe seen emplace, counter seenemplacehot census. No pass removed/merged/skipped, phase229/368-790 guarded, host PASS, storage ~93.90GB/100GB, phone unproven. See build/boot/phase791_local.md.

## Phase 792 local status (2026-12-29)
HARDER batch, NO IPA: fn-by-fnv count find, counter fncounthot census. No pass removed/merged/skipped, phase229/368-791 guarded, host PASS, storage ~93.91GB/100GB, phone unproven. See build/boot/phase792_local.md.

## Phase 793 local status (2026-12-29)
HARDER batch, NO IPA: pending-clear count find, counter clrcounthot census. No pass removed/merged/skipped, phase229/368-792 guarded, host PASS, storage ~93.91GB/100GB, phone unproven. See build/boot/phase793_local.md.

## Phase 794 local status (2026-12-29)
HARDER batch, NO IPA: dont-care verdict count find, counter dccounthot census. No pass removed/merged/skipped, phase229/368-793 guarded, host PASS, storage ~93.91GB/100GB, phone unproven. See build/boot/phase794_local.md.

## Phase 795 local status (2026-12-29)
HARDER batch, NO IPA: pending-maps count find, counter pendcounthot census. No pass removed/merged/skipped, phase229/368-794 guarded, host PASS, storage ~93.91GB/100GB, phone unproven. See build/boot/phase795_local.md.

## Phase 796 local status (2026-12-29)
HARDER batch, NO IPA: census part2m split, counter census2msplit census. No pass removed/merged/skipped, phase229/368-795 guarded, host PASS, storage ~93.91GB/100GB, phone unproven. See build/boot/phase796_local.md.

## Phase 797 local status (2026-12-29)
HARDER batch, NO IPA: resource map insert_or_assign, counter resassignhot census. No pass removed/merged/skipped, phase229/368-796 guarded, host PASS, storage ~93.91GB/100GB, phone unproven. See build/boot/phase797_local.md.

## Phase 798 local status (2026-12-29)
HARDER batch, NO IPA: read_file uninit buffer, counter readfilebufhot census. No pass removed/merged/skipped, phase229/368-797 guarded, host PASS, storage ~93.91GB/100GB, phone unproven. See build/boot/phase798_local.md.

## Phase 799 local status (2026-12-29)
HARDER batch, NO IPA: manifest path append, counter manpathappendhot census. No pass removed/merged/skipped, phase229/368-798 guarded, host PASS, storage ~93.91GB/100GB, phone unproven. See build/boot/phase799_local.md.

## Phase 800 local status (2026-12-29)
HARDER batch, NO IPA: dont-care learn find, counter dclearnfindhot census. No pass removed/merged/skipped, phase229/368-799 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase800_local.md.

## Phase 801 local status (2026-12-29)
HARDER batch, NO IPA: recipe hash find, counter recfindhot census. No pass removed/merged/skipped, phase229/368-800 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase801_local.md.

## Phase 802 local status (2026-12-29)
HARDER batch, NO IPA: pipe-failed find, counter pipefailfindhot census. No pass removed/merged/skipped, phase229/368-801 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase802_local.md.

## Phase 803 local status (2026-12-29)
HARDER batch, NO IPA: progress line memchr, counter proglinehot census. No pass removed/merged/skipped, phase229/368-802 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase803_local.md.

## Phase 804 local status (2026-12-29)
HARDER batch, NO IPA: recipes path append, counter recpathappendhot census. No pass removed/merged/skipped, phase229/368-803 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase804_local.md.

## Phase 805 local status (2026-12-29)
HARDER batch, NO IPA: keys path append, counter keyspathappendhot census. No pass removed/merged/skipped, phase229/368-804 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase805_local.md.

## Phase 806 local status (2026-12-29)
HARDER batch, NO IPA: recipe tmp path append, counter rectmpappendhot census. No pass removed/merged/skipped, phase229/368-805 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase806_local.md.

## Phase 807 local status (2026-12-29)
HARDER batch, NO IPA: sidecar path append, counter sidecarappendhot census. No pass removed/merged/skipped, phase229/368-806 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase807_local.md.

## Phase 808 local status (2026-12-29)
HARDER batch, NO IPA: bake log path append, counter bakelogappendhot census. No pass removed/merged/skipped, phase229/368-807 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase808_local.md.

## Phase 809 local status (2026-12-29)
HARDER batch, NO IPA: keys tmp path append, counter keystmpappendhot census. No pass removed/merged/skipped, phase229/368-808 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase809_local.md.

## Phase 810 local status (2026-12-29)
HARDER batch, NO IPA: seed keys path append, counter seedkeysappendhot census. No pass removed/merged/skipped, phase229/368-809 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase810_local.md.

## Phase 811 local status (2026-12-29)
HARDER batch, NO IPA: shader progress path append, counter progappendhot census. No pass removed/merged/skipped, phase229/368-810 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase811_local.md.

## Phase 812 local status (2026-12-29)
HARDER batch, NO IPA: wholegame paths append, counter wgpathsappendhot census. No pass removed/merged/skipped, phase229/368-811 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase812_local.md.

## Phase 813 local status (2026-12-29)
HARDER batch, NO IPA: wholegame tmp path append, counter wgtmpappendhot census. No pass removed/merged/skipped, phase229/368-812 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase813_local.md.

## Phase 814 local status (2026-12-29)
HARDER batch, NO IPA: buf_lens find, counter buflensfindhot census. No pass removed/merged/skipped, phase229/368-813 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase814_local.md.

## Phase 815 local status (2026-12-29)
HARDER batch, NO IPA: discard_fragment find, counter discardfindhot census. No pass removed/merged/skipped, phase229/368-814 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase815_local.md.

## Phase 816 local status (2026-12-29)
HARDER batch, NO IPA: _count find, counter countfindhot census. No pass removed/merged/skipped, phase229/368-815 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase816_local.md.

## Phase 817 local status (2026-12-29)
HARDER batch, NO IPA: depth find, counter depthfindhot census. No pass removed/merged/skipped, phase229/368-816 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase817_local.md.

## Phase 818 local status (2026-12-29)
HARDER batch, NO IPA: comparison sampler find, counter cmpfindhot census. No pass removed/merged/skipped, phase229/368-817 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase818_local.md.

## Phase 819 local status (2026-12-29)
HARDER batch, NO IPA: texture3d find, counter tex3dfindhot census. No pass removed/merged/skipped, phase229/368-818 guarded, host PASS, storage ~93.92GB/100GB, phone unproven. See build/boot/phase819_local.md.

## Phase 820 local status (2026-12-29)
HARDER batch, NO IPA: texture2d_ms find, counter msfindhot census. No pass removed/merged/skipped, phase229/368-819 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase820_local.md.

## Phase 821 local status (2026-12-29)
HARDER batch, NO IPA: texturecube find, counter cubefindhot census. No pass removed/merged/skipped, phase229/368-820 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase821_local.md.

## Phase 822 local status (2026-12-29)
HARDER batch, NO IPA: texture2d_array find, counter arrayfindhot census. No pass removed/merged/skipped, phase229/368-821 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase822_local.md.

## Phase 823 local status (2026-12-29)
HARDER batch, NO IPA: dcl_thread_group find, counter tgstrfindhot census. No pass removed/merged/skipped, phase229/368-822 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase823_local.md.

## Phase 824 local status (2026-12-29)
HARDER batch, NO IPA: cmp slot emplace, counter cmpslotemplacehot census. No pass removed/merged/skipped, phase229/368-823 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase824_local.md.

## Phase 825 local status (2026-12-29)
HARDER batch, NO IPA: tex3d slot emplace, counter tex3dslotemplacehot census. No pass removed/merged/skipped, phase229/368-824 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase825_local.md.

## Phase 826 local status (2026-12-29)
HARDER batch, NO IPA: ms slot emplace, counter msslotemplacehot census. No pass removed/merged/skipped, phase229/368-825 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase826_local.md.

## Phase 827 local status (2026-12-29)
HARDER batch, NO IPA: cube slot emplace, counter cubeslotemplacehot census. No pass removed/merged/skipped, phase229/368-826 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase827_local.md.

## Phase 828 local status (2026-12-29)
HARDER batch, NO IPA: seeded recipe find, counter seedrecfindhot census. No pass removed/merged/skipped, phase229/368-827 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase828_local.md.

## Phase 829 local status (2026-12-29)
HARDER batch, NO IPA: hs resize, counter hsresizehot census. No pass removed/merged/skipped, phase229/368-828 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase829_local.md.

## Phase 830 local status (2026-12-29)
HARDER batch, NO IPA: archive path string, counter archpathstrhot census. No pass removed/merged/skipped, phase229/368-829 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase830_local.md.

## Phase 831 local status (2026-12-29)
HARDER batch, NO IPA: msl dir string, counter dirpathstrhot census. No pass removed/merged/skipped, phase229/368-830 guarded, host PASS, storage ~93.93GB/100GB, phone unproven. See build/boot/phase831_local.md.

## Phase 832 local status (2026-12-29)
HARDER batch, NO IPA: archive load path string, counter archloadpathstrhot census. No pass removed/merged/skipped, phase229/368-831 guarded, host PASS, storage ~93.69GB/100GB, phone unproven. See build/boot/phase832_local.md.

## Phase 833 local status (2026-12-29)
HARDER batch, NO IPA: msl sort skip, counter mslsorthot census. No pass removed/merged/skipped, phase229/368-832 guarded, host PASS, storage ~93.69GB/100GB, phone unproven. See build/boot/phase833_local.md.

## Phase 834 local status (2026-12-29)
HARDER batch, NO IPA: msl name length, counter msllenhot census. No pass removed/merged/skipped, phase229/368-833 guarded, host PASS, storage ~93.69GB/100GB, phone unproven. See build/boot/phase834_local.md.

## Phase 835 local status (2026-12-29)
HARDER batch, NO IPA: function firstObject, counter fnfirsthot census. No pass removed/merged/skipped, phase229/368-834 guarded, host PASS, storage ~93.69GB/100GB, phone unproven. See build/boot/phase835_local.md.

## Phase 836 local status (2026-12-29)
HARDER batch, NO IPA: array slot emplace, counter arrayslotemplacehot census. No pass removed/merged/skipped, phase229/368-835 guarded, host PASS, storage ~93.69GB/100GB, phone unproven. See build/boot/phase836_local.md.

## Phase 837 local status (2026-12-29)
HARDER batch, NO IPA: clear dsv key emplace, counter clrdsvkeyemplacehot census. No pass removed/merged/skipped, phase229/368-836 guarded, host PASS, storage ~93.69GB/100GB, phone unproven. See build/boot/phase837_local.md.

## Phase 838 local status (2026-12-29)
HARDER batch, NO IPA: recipe dst emplace, counter recipedstemplacehot census. No pass removed/merged/skipped, phase229/368-837 guarded, host PASS, storage ~93.69GB/100GB, phone unproven. See build/boot/phase838_local.md.

## Phase 839 local status (2026-12-29)
HARDER batch, NO IPA: count assign, counter countassignhot census. No pass removed/merged/skipped, phase229/368-838 guarded, host PASS, storage ~93.69GB/100GB, phone unproven. See build/boot/phase839_local.md.

## Phase 840 local status (2026-12-29)
HARDER batch, NO IPA: lens assign, counter lensassignhot census. No pass removed/merged/skipped, phase229/368-839 guarded, host PASS, storage ~93.69GB/100GB, phone unproven. See build/boot/phase840_local.md.

## Phase 841 local status (2026-12-29)
HARDER batch, NO IPA: placeholder assign, counter placeassignhot census. No pass removed/merged/skipped, phase229/368-840 guarded, host PASS, storage ~93.69GB/100GB, phone unproven. See build/boot/phase841_local.md.

## Phase 842 local status (2026-12-29)
HARDER batch, NO IPA: class assign, counter classassignhot census. No pass removed/merged/skipped, phase229/368-841 guarded, host PASS, storage ~93.69GB/100GB, phone unproven. See build/boot/phase842_local.md.

## Phase 843 local status (2026-12-29)
HARDER batch, NO IPA: function assign, counter fnassignhot census. No pass removed/merged/skipped, phase229/368-842 guarded, host PASS, storage ~93.69GB/100GB, phone unproven. See build/boot/phase843_local.md.

## Phase 844 local status (2026-12-29)
HARDER batch, NO IPA: census part2n split, counter census2nsplit census. No pass removed/merged/skipped, phase229/368-843 guarded, host PASS, storage ~93.69GB/100GB, phone unproven. See build/boot/phase844_local.md.

## Phase 845 local status (2026-12-29)
HARDER batch, NO IPA: tg assign, counter tgassignhot census. No pass removed/merged/skipped, phase229/368-844 guarded, host PASS, storage ~93.69GB/100GB, phone unproven. See build/boot/phase845_local.md.

## Phase 846 local status (2026-12-29)
HARDER batch, NO IPA: slot masks assign, counter maskassignhot census. No pass removed/merged/skipped, phase229/368-845 guarded, host PASS, storage ~93.69GB/100GB, phone unproven. See build/boot/phase846_local.md.

## Phase 847 local status (2026-12-29)
HARDER batch, NO IPA: depth slots assign, counter depthassignhot census. No pass removed/merged/skipped, phase229/368-846 guarded, host PASS, storage ~93.69GB/100GB, phone unproven. See build/boot/phase847_local.md.

## Phase 848 local status (2026-12-29)
HARDER batch, NO IPA: cmp slots assign, counter cmpassignhot census. No pass removed/merged/skipped, phase229/368-847 guarded, host PASS, storage ~93.70GB/100GB, phone unproven. See build/boot/phase848_local.md.

## Phase 849 local status (2026-12-29)
HARDER batch, NO IPA: tex3d slots assign, counter tex3dassignhot census. No pass removed/merged/skipped, phase229/368-848 guarded, host PASS, storage ~93.70GB/100GB, phone unproven. See build/boot/phase849_local.md.

## Phase 850 local status (2026-12-29)
HARDER batch, NO IPA: ms slots assign, counter msassignhot census. No pass removed/merged/skipped, phase229/368-849 guarded, host PASS, storage ~93.70GB/100GB, phone unproven. See build/boot/phase850_local.md.

## Phase 851 local status (2026-12-29)
HARDER batch, NO IPA: cube slots assign, counter cubeassignhot census. No pass removed/merged/skipped, phase229/368-850 guarded, host PASS, storage ~93.70GB/100GB, phone unproven. See build/boot/phase851_local.md.

## Phase 852 local status (2026-12-29)
HARDER batch, NO IPA: array slots assign, counter arrayassignhot census. No pass removed/merged/skipped, phase229/368-851 guarded, host PASS, storage ~93.70GB/100GB, phone unproven. See build/boot/phase852_local.md.

## Phase 853 local status (2026-12-29)
HARDER batch, NO IPA: ensure fn assign, counter ensfnassignhot census. No pass removed/merged/skipped, phase229/368-852 guarded, host PASS, storage ~93.70GB/100GB, phone unproven. See build/boot/phase853_local.md.

## Phase 854 local status (2026-12-29)
HARDER batch, NO IPA: ensure placeholder assign, counter ensplaceassignhot census. No pass removed/merged/skipped, phase229/368-853 guarded, host PASS, storage ~93.70GB/100GB, phone unproven. See build/boot/phase854_local.md.

## Phase 855 local status (2026-12-29)
HARDER batch, NO IPA: ensure depth slots assign, counter ensdepthassignhot census. No pass removed/merged/skipped, phase229/368-854 guarded, host PASS, storage ~93.70GB/100GB, phone unproven. See build/boot/phase855_local.md.

## Phase 856 local status (2026-12-29)
HARDER batch, NO IPA: ensure cmp slots assign, counter enscmpassignhot census. No pass removed/merged/skipped, phase229/368-855 guarded, host PASS, storage ~93.70GB/100GB, phone unproven. See build/boot/phase856_local.md.

## Phase 857 local status (2026-12-29)
HARDER batch, NO IPA: ensure tex3d slots assign, counter enstex3dassignhot census. No pass removed/merged/skipped, phase229/368-856 guarded, host PASS, storage ~93.70GB/100GB, phone unproven. See build/boot/phase857_local.md.

## Phase 858 local status (2026-12-29)
HARDER batch, NO IPA: ensure ms slots assign, counter ensmsassignhot census. No pass removed/merged/skipped, phase229/368-857 guarded, host PASS, storage ~93.70GB/100GB, phone unproven. See build/boot/phase858_local.md.

## Phase 859 local status (2026-12-29)
HARDER batch, NO IPA: ensure cube slots assign, counter enscubeassignhot census. No pass removed/merged/skipped, phase229/368-858 guarded, host PASS, storage ~93.70GB/100GB, phone unproven. See build/boot/phase859_local.md.

## Phase 860 local status (2026-12-29)
HARDER batch, NO IPA: ensure array slots assign, counter ensarrayassignhot census. No pass removed/merged/skipped, phase229/368-859 guarded, host PASS, storage ~93.70GB/100GB, phone unproven. See build/boot/phase860_local.md.

## Phase 861 local status (2026-12-29)
HARDER batch, NO IPA: ensure lens assign, counter enslensassignhot census. No pass removed/merged/skipped, phase229/368-860 guarded, host PASS, storage ~93.70GB/100GB, phone unproven. See build/boot/phase861_local.md.

## Phase 862 local status (2026-12-29)
HARDER batch, NO IPA: ensure count assign, counter enscountassignhot census. No pass removed/merged/skipped, phase229/368-861 guarded, host PASS, storage ~93.70GB/100GB, phone unproven. See build/boot/phase862_local.md.

## Phase 863 local status (2026-12-29)
HARDER batch, NO IPA: ensure slot masks assign, counter ensmaskassignhot census. No pass removed/merged/skipped, phase229/368-862 guarded, host PASS, storage ~93.70GB/100GB, phone unproven. See build/boot/phase863_local.md.

## Phase 864 local status (2026-12-30)
HARDER batch, NO IPA: ensure class assign, counter ensclassassignhot census. No pass removed/merged/skipped, phase229/368-863 guarded, host PASS, storage ~93.71GB/100GB, phone unproven. See build/boot/phase864_local.md.

## Phase 865 local status (2026-12-30)
HARDER batch, NO IPA: ensure tg assign, counter enstgassignhot census. No pass removed/merged/skipped, phase229/368-864 guarded, host PASS, storage ~93.71GB/100GB, phone unproven. See build/boot/phase865_local.md.

## Phase 866 local status (2026-12-30)
HARDER batch, NO IPA: vtx desc cache assign, counter vdcacheassignhot census. No pass removed/merged/skipped, phase229/368-865 guarded, host PASS, storage ~93.71GB/100GB, phone unproven. See build/boot/phase866_local.md.

## Phase 867 local status (2026-12-30)
HARDER batch, NO IPA: wholegame cache assign, counter wgcacheassignhot census. No pass removed/merged/skipped, phase229/368-866 guarded, host PASS, storage ~93.71GB/100GB, phone unproven. See build/boot/phase867_local.md.
- Hamza 2026-12-30 00:05 UTC "Make an ipa": private test 1.24/124 from phase867, labelled private test NOT proven working, Madeira skipped, keep every pass, guard phase229/all fixes.

## Phase 868 local status (2026-12-30)
HARDER batch, NO IPA: render pipeline assign, counter pipeassignhot census. No pass removed/merged/skipped, phase229/368-867 guarded, host PASS, storage ~93.71GB/100GB, phone unproven. See build/boot/phase868_local.md.

## Phase 869 local status (2026-12-30)
HARDER batch, NO IPA: compute pipeline assign, counter cpipeassignhot census. No pass removed/merged/skipped, phase229/368-868 guarded, host PASS, storage ~93.71GB/100GB, phone unproven. See build/boot/phase869_local.md.

## Phase 870 local status (2026-12-30)
HARDER batch, NO IPA: ib span assign, counter ibspanassignhot census. No pass removed/merged/skipped, phase229/368-869 guarded, host PASS, storage ~93.71GB/100GB, phone unproven. See build/boot/phase870_local.md.

## Phase 871 local status (2026-12-30)
HARDER batch, NO IPA: ctx alias assign, counter ctxaliasassignhot census. No pass removed/merged/skipped, phase229/368-870 guarded, host PASS, storage ~93.71GB/100GB, phone unproven. See build/boot/phase871_local.md.

## Phase 872 local status (2026-12-30)
HARDER batch, NO IPA: ctx store assign, counter ctxstoreassignhot census. No pass removed/merged/skipped, phase229/368-871 guarded, host PASS, storage ~93.83GB/100GB, phone unproven. See build/boot/phase872_local.md.

## Phase 873 local status (2026-12-30)
HARDER batch, NO IPA: stencil streak assign, counter ststreakassignhot census. No pass removed/merged/skipped, phase229/368-872 guarded, host PASS, storage ~93.83GB/100GB, phone unproven. See build/boot/phase873_local.md.

## Phase 874 local status (2026-12-30)
HARDER batch, NO IPA: depth streak assign, counter depstreakassignhot census. No pass removed/merged/skipped, phase229/368-873 guarded, host PASS, storage ~93.83GB/100GB, phone unproven. See build/boot/phase874_local.md.

## Phase 875 local status (2026-12-30)
HARDER batch, NO IPA: res alias assign, counter resaliasassignhot census. No pass removed/merged/skipped, phase229/368-874 guarded, host PASS, storage ~93.83GB/100GB, phone unproven. See build/boot/phase875_local.md.

## Phase 876 local status (2026-12-30)
HARDER batch, NO IPA: census part2o split, counter census2osplit census. No pass removed/merged/skipped, phase229/368-875 guarded, host PASS, storage ~93.84GB/100GB, phone unproven. See build/boot/phase876_local.md.

## Phase 876 local status (2026-12-30)
HARDER batch, NO IPA: census part2o split, counter census2osplit census. No pass removed/merged/skipped, phase229/368-875 guarded, host PASS, storage ~93.84GB/100GB, phone unproven. See build/boot/phase876_local.md.

## Phase 877 local status (2026-12-30)
HARDER batch, NO IPA: clear rtv assign, counter clrrtvassignhot census. No pass removed/merged/skipped, phase229/368-876 guarded, host PASS, storage ~93.84GB/100GB, phone unproven. See build/boot/phase877_local.md.

## Phase 878 local status (2026-12-30)
HARDER batch, NO IPA: clear dsv assign, counter clrdsvassignhot census. No pass removed/merged/skipped, phase229/368-877 guarded, host PASS, storage ~93.84GB/100GB, phone unproven. See build/boot/phase878_local.md.

## Phase 879 local status (2026-12-30)
HARDER batch, NO IPA: pending map assign, counter pendmapassignhot census. No pass removed/merged/skipped, phase229/368-878 guarded, host PASS, storage ~93.84GB/100GB, phone unproven. See build/boot/phase879_local.md.

## Phase 880 local status (2026-12-30)
HARDER batch, NO IPA: blend assign, counter blendassignhot census. No pass removed/merged/skipped, phase229/368-879 guarded, host PASS, storage ~93.84GB/100GB, phone unproven. See build/boot/phase880_local.md.

## Phase 881 local status (2026-12-30)
HARDER batch, NO IPA: command list assign, counter listassignhot census. No pass removed/merged/skipped, phase229/368-880 guarded, host PASS, storage ~93.84GB/100GB, phone unproven. See build/boot/phase881_local.md.

## Phase 882 local status (2026-12-30)
HARDER batch, NO IPA: resource store assign, counter resstoreassignhot census. No pass removed/merged/skipped, phase229/368-881 guarded, host PASS, storage ~93.84GB/100GB, phone unproven. See build/boot/phase882_local.md.

## Phase 883 local status (2026-12-30)
HARDER batch, NO IPA: meta slot resize skip, counter metaslotresizehot census. No pass removed/merged/skipped, phase229/368-882 guarded, host PASS, storage ~93.84GB/100GB, phone unproven. See build/boot/phase883_local.md.

## Phase 884 local (2026-12-30) - HARDER CS prev resize skip, NO IPA
- CS hazard prev-vector copy resized unconditionally (same-size resize skipped, identical prev contents/order) -> via header verdict. Identical verdicts/order, counter csprevresizehot census part2p fmt/args exact (90), part2o 76. No pass removed/merged/skipped, phase229/368-883 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.84GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase884_local.md.

## Phase 885 local (2026-12-30) - HARDER map staging resize skip, NO IPA
- texture map staging resized unconditionally (same-size resize skipped, identical staging contents/order, memset kept) -> via header verdict. Identical verdicts/order, counter mapstageresizehot census part2p fmt/args exact (92), part2o 76. No pass removed/merged/skipped, phase229/368-884 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.84GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase885_local.md.

## Phase 886 local (2026-12-30) - HARDER layout elems resize skip, NO IPA
- input-layout elems copy resized unconditionally (same-size resize skipped, identical elems contents/order) -> via header verdict. Identical verdicts/order, counter layoutelemsresizehot census part2p fmt/args exact (94), part2o 76. No pass removed/merged/skipped, phase229/368-885 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.84GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase886_local.md.

## Phase 887 local (2026-12-30) - HARDER state words resize skip, NO IPA
- state desc words copy resized unconditionally (same-size resize skipped, identical words contents/order) -> via header verdict. Identical verdicts/order, counter statewordsresizehot census part2p fmt/args exact (96), part2o 76. No pass removed/merged/skipped, phase229/368-886 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.84GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase887_local.md.

## Phase 888 local (2026-12-30) - HARDER cmd hs resize skip, NO IPA
- make_cmd handles copy resized unconditionally (same-size resize skipped, identical handles contents/order) -> via header verdict. Identical verdicts/order, counter cmdhsresizehot census part2p fmt/args exact (98), part2o 76. No pass removed/merged/skipped, phase229/368-887 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.84GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase888_local.md.

## Phase 889 local (2026-12-30) - HARDER vb words resize skip, NO IPA
- vertex-buffer strides/offsets words resized unconditionally (same-size resize skipped, identical words contents/order) -> via header verdict. Identical verdicts/order, counter vbwordsresizehot census part2p fmt/args exact (100), part2o 76. No pass removed/merged/skipped, phase229/368-888 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.84GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase889_local.md.

## Phase 890 local (2026-12-30) - HARDER copy region words resize skip, NO IPA
- copy-region words resized unconditionally (same-size resize skipped, identical words contents/order) -> via header verdict. Identical verdicts/order, counter cpyregwordsresizehot census part2p fmt/args exact (102), part2o 76. No pass removed/merged/skipped, phase229/368-889 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.84GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase890_local.md.

## Phase 891 local (2026-12-30) - HARDER resolve words resize skip, NO IPA
- resolve words resized unconditionally (same-size resize skipped, identical words contents/order) -> via header verdict. Identical verdicts/order, counter resolvewordsresizehot census part2p fmt/args exact (104), part2o 76. No pass removed/merged/skipped, phase229/368-890 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.84GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase891_local.md.

## Phase 892 local (2026-12-30) - HARDER elem copy resize skip, NO IPA
- elem-copy elems resized unconditionally (same-size resize skipped, identical elems contents/order) -> via header verdict. Identical verdicts/order, counter elemcopyresizehot census part2p fmt/args exact (106), part2o 76. No pass removed/merged/skipped, phase229/368-891 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.85GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase892_local.md.

## Phase 893 local (2026-12-30) - HARDER default depth words resize skip, NO IPA
- default-depth words resized unconditionally (same-size resize skipped, identical words contents/order) -> via header verdict. Identical verdicts/order, counter defdwresizehot census part2p fmt/args exact (108), part2o 76. No pass removed/merged/skipped, phase229/368-892 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.85GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase893_local.md.

## Phase 894 local (2026-12-30) - HARDER default sampler words resize skip, NO IPA
- default-sampler words resized unconditionally (same-size resize skipped, identical words contents/order) -> via header verdict. Identical verdicts/order, counter defswresizehot census part2p fmt/args exact (110), part2o 76. No pass removed/merged/skipped, phase229/368-893 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.85GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase894_local.md.

## Phase 895 local (2026-12-30) - HARDER clear uav words resize skip, NO IPA
- clear-UAV words resized unconditionally (same-size resize skipped, fresh words identical zeroed contents/order) -> via header verdict. Identical verdicts/order, counter clruavwordsresizehot census part2p fmt/args exact (112), part2o 76. No pass removed/merged/skipped, phase229/368-894 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.85GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase895_local.md.

## Phase 896 local (2026-12-30) - HARDER rt uav hs resize skip, NO IPA
- rt-uav hs resized unconditionally (same-size resize skipped, fresh hs identical zeroed handles/order) -> via header verdict. Identical verdicts/order, counter rtuavhsresizehot census part2p fmt/args exact (114), part2o 76. No pass removed/merged/skipped, phase229/368-895 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.85GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase896_local.md.

## Phase 897 local (2026-12-30) - HARDER recipe elems resize skip, NO IPA
- recipe elems resized unconditionally (same-size resize skipped, identical elems contents/order) -> via header verdict. Identical verdicts/order, counter recipeelemsresizehot census part2p fmt/args exact (116), part2o 76. No pass removed/merged/skipped, phase229/368-896 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.85GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase897_local.md.

## Phase 898 local (2026-12-30) - HARDER wg depth words resize skip, NO IPA
- whole-game depth words resized unconditionally (same-size resize skipped, identical words contents/order) -> via header verdict. Identical verdicts/order, counter wgdepthwordsresizehot census part2p fmt/args exact (118), part2o 76. No pass removed/merged/skipped, phase229/368-897 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.85GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase898_local.md.

## Phase 899 local (2026-12-30) - HARDER wg sampler words resize skip, NO IPA
- whole-game sampler words resized unconditionally (same-size resize skipped, identical words contents/order) -> via header verdict. Identical verdicts/order, counter wgsamplerwordsresizehot census part2p fmt/args exact (120), part2o 76. No pass removed/merged/skipped, phase229/368-898 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.85GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase899_local.md.

## Phase 900 local (2026-12-30) - HARDER vp words assign, NO IPA
- viewport words range-assign (same-size resize skip + memcpy, identical bits/order) -> via header verdict. Identical verdicts/order, counter vpwordsassignhot census part2p fmt/args exact (122), part2o 76. No pass removed/merged/skipped, phase229/368-899 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.85GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase900_local.md.

## Phase 901 local (2026-12-30) - HARDER scissor words assign, NO IPA
- scissor words range-assign (same-size resize skip + memcpy, identical words/order) -> via header verdict. Identical verdicts/order, counter scwordsassignhot census part2p fmt/args exact (124), part2o 76. No pass removed/merged/skipped, phase229/368-900 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.85GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase901_local.md.

## Phase 902 local (2026-12-30) - HARDER update bytes assign, NO IPA
- update-subresource bytes range-assign (same-size resize skip + memcpy, identical bytes/order) -> via header verdict. Identical verdicts/order, counter updbytesassignhot census part2p fmt/args exact (126), part2o 76. No pass removed/merged/skipped, phase229/368-901 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.85GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase902_local.md.

## Phase 903 local (2026-12-30) - HARDER clear uav values assign, NO IPA
- clear-UAV values range-assign (same-size resize skip + memcpy, identical words/order) -> via header verdict. Identical verdicts/order, counter clruavvalassignhot census part2p fmt/args exact (128), part2o 76. No pass removed/merged/skipped, phase229/368-902 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.85GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase903_local.md.

## Phase 904 local (2026-12-30) - HARDER state depth words assign, NO IPA
- state-cache depth words copy-assign (fresh entry, same-size resize skip + memcpy, identical words/order) -> via header verdict. Identical verdicts/order, counter statedepwordsassignhot census part2p fmt/args exact (130), part2o 76. No pass removed/merged/skipped, phase229/368-903 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.86GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase904_local.md.

## Phase 905 local (2026-12-30) - HARDER state sampler words assign, NO IPA
- state-cache sampler words copy-assign (fresh entry, same-size resize skip + memcpy, identical words/order) -> via header verdict. Identical verdicts/order, counter statesampwordsassignhot census part2p fmt/args exact (132), part2o 76. No pass removed/merged/skipped, phase229/368-904 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.86GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase905_local.md.

## Phase 906 local (2026-12-30) - HARDER blend factor assign, NO IPA
- blend factor memcpy into cmd.f (direct 4 float stores, identical factor/order, rest of f untouched) -> via header verdict. Identical verdicts/order, counter blendfactorassignhot census part2p fmt/args exact (134), part2o 76. No pass removed/merged/skipped, phase229/368-905 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.86GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase906_local.md.

## Phase 907 local (2026-12-30) - HARDER clear rtv rgba assign, NO IPA
- clear-RTV rgba memcpy into cmd.f (direct 4 float stores, identical rgba/order, rest of f untouched) -> via header verdict. Identical verdicts/order, counter clrrtvrgbaassignhot census part2p fmt/args exact (136), part2o 76. No pass removed/merged/skipped, phase229/368-906 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.86GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase907_local.md.

## Phase 908 local (2026-12-30) - census part2d FORMAT-NIL split, NO IPA
- 1.24 part2d (150 args, fmt/args exact in code) FORMAT-NIL every cycle; device-proven working max is 124 (1.20 part2c), 140/150 nil. Split part2d 150 into part2d 76/76 + part2d2 74/74 at submipnc, identical counters/order, logging only.

## Phase 909 local (2026-12-30) - census part2p FORMAT-NIL split, NO IPA
- part2p had grown to 136 args (fmt/args exact), inside the 140/150 FORMAT-NIL zone proven in 1.24 (part2o140/part2d150 nil, 124 worked). Split part2p 136 into part2p 68/68 + part2p2 68/68, identical counters/order, logging only. Every census part now <=91 args exact (2a48 2b48 2c91 2d76 2d2-74 2e70 2f72 2g72 2h72 2i72 2j78 2k64 2l72 2m76 2n86 2o76 2p68 2p2-68); new counters go in part2p2, split before 91.

## Phase 910 local (2026-12-30) - fault-tainted swap blit hold, NO IPA
- Proven sink: 1.24 swap415 faultnear6, load1504/clear827/dc0/blitdc0/torndc0. Faulted CB partially writes swap; load-only composite keeps partial contents. CB error now taints swap; present holds blit (last drawable stays, every pass still encoded/committed) while tainted + committed frame has swap passes but no clear-pass rewrite, bounded 3 holds then blit+cap counter, clear-pass committed frame recovers. Counters swap910hold hold/recover/cap census part2p2 71/71.

## Phase 911 local (2026-12-30) - nowrite swap blit hold, NO IPA
- Proven sink: 1.24 swap415 nowrite13. Committed offscreen-only frame (commit_state1, swap passes0) blitted stale/unwritten swap; now hold blit (last drawable stays, screen identical, every pass kept), skip/none state0 last-good blit kept exact and counted. Counters swap911hold hold/keep census part2p2 73/73.

## Phase 912 local (2026-12-30) - swap blit class census, NO IPA
- Logging only discriminating phase910/911: blit class clear-frame full-rewrite vs load-only composite counters swap912blit census part2p2 75/75, every pass kept.

## Phase 913 local (2026-12-30) - color attachment bytes once, NO IPA
- Attachment sink: color-attachment tw*th*bpp product recomputed at 7 accounting sites per pass; computed once (ab913) and reused, identical attach/dc/load/store byte counters and load/store actions, every pass kept. Counter attach913 census part2p2 77/77. Judge nocopy>0, part2p2 present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24 on next explicitly-asked test; zero/worse = undo exactly.

## Phase 914 local (2026-12-30) - depth attachment bytes once, NO IPA
- Attachment sink: depth/stencil attachment byte products recomputed at 8 accounting sites per pass; computed once (db914, stencil plane bpp1) and reused, identical attach/dc/load/store counters and DontCare verdicts (phase229/356 guarded), every pass kept. Counter dattach914 census part2p2 79/79. Judge nocopy>0, part2p2 present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 915 local (2026-12-30) - bind reset inline valid check, NO IPA
- Binds sink: bc_set_buf/tex/samp called bc_reset_if_needed on every bind (~13k binds/worst pass) only to return when bc_valid; valid check inlined at all 3 sites, reset still runs exact when invalid, identical bind cache/order/API calls, every pass kept. Counter bindreset915 census part2p2 81/81. Judge nocopy>0, part2p2 present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 916 local (2026-12-30) - swap415 census folded into attach loop, NO IPA
- Attachment/disc sink: swap415 census ran a second loop over color attachments every pass; folded into the attach loop where load action is already known, identical swap415 pass/clear/dc/load counts and swap910 frame-clear count, swap910/911 holds untouched, every pass kept. Counter swapfold916 census part2p2 83/83. Judge nocopy>0 with swap415 classes unchanged in shape vs 1.24, part2p2 present; zero/worse = undo exactly.

## Phase 917 local (2026-12-30) - pending-clear verdict once, NO IPA
- eff_has_pending_clear ran twice on pass-match+pending path (~111 passes/worst CB, maybe_commit_segment proven no-op); lazy verdict reused exact, no extra eval on no-match, identical verdicts, swap910/911 untouched, every pass kept. Counter pendclr917 census part2p2 85/85. Judge nocopy>0, part2p2 present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 918 local (2026-12-30) - pass-desc nil-slot reset skip, NO IPA
- Template reset wrote 8 fields x10 attachments/pass (~111/worst CB); nil-texture slots already reset by induction, skip exact, used slots reset exact, identical descriptor, swap910/911 untouched, every pass kept. Counter passdesc918 census part2p2 87/87. Judge nocopy>0, part2p2 present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 919 local (2026-12-30) - attach load-action known enum, NO IPA
- attached_la read back att.loadAction after writing it per color attachment/pass; known enum stored direct exact, swap415/swap910 counts identical, holds untouched, every pass kept. Counter attachla919 census part2p2 89/89. Judge nocopy>0, part2p2 present, swap415 shape unchanged vs 1.24; zero/worse = undo exactly.

## Phase 920 local (2026-12-30) - census part2p2 split, NO IPA
- part2p2 89 split before 91 into part2p2 44/44 + part2p3 45/45 at rtuavhsresizehot, identical counters/order, logging only, swap910/911 carried exact. New counters part2p3, split before 91. Judge both present not FORMAT-NIL on next explicitly-asked test.

## Phase 921 local (2026-12-30) - store-dc known load action, NO IPA
- Attachment sink: store_dc_attach color arg read att.loadAction ObjC property per color attachment/pass (~111 passes/worst CB) although attached_la[i] already holds the exact known enum from phase919; use attached_la exact, identical store-DontCare verdicts/order, swap910/911 untouched, every pass kept. Counter storela921 census part2p3 47/47. Judge nocopy>0, part2p3 present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 922 local (2026-12-30) - depth store-dc known load action, NO IPA
- Attachment sink: depth store_dc_attach arg read da456.loadAction ObjC property per depth pass (~111 passes/worst CB) although the exact Load/Clear/DontCare branch just set it; tracked depth_load922 exact in both Load branches, identical store-DontCare verdicts/order, phase229/356 depth DontCare guarded, swap910/911 untouched, every pass kept. Counter depthla922 census part2p3 49/49. Judge nocopy>0, part2p3 present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 923 local (2026-12-30) - swap census load-action once, NO IPA
- Attachment/disc sink: swap415 census read attached_la[i] four times per swap attachment/pass for Clear/DontCare/Load/last_dc; read once into la923 exact, identical swap415 and swap910 frame-clear counts, swap910/911 holds untouched, every pass kept. Counter swapla923 census part2p3 51/51. Judge nocopy>0, part2p3 present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 924 local (2026-12-30) - dead attached texture stores removed, NO IPA
- Attachment sink: attached[8]/attached_ds locals retained every color/depth texture per pass under ARC then were only (void) cast at return (pass snapshot uses eff.tex exact since phase364, att.texture retains for the pass); dead stores removed exact, identical descriptor/pass identity/order, swap910/911 untouched, every pass kept. Counter attachdead924 census part2p3 53/53. Judge nocopy>0, part2p3 present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 925 local (2026-12-30) - color attachment msaa bytes once, NO IPA
- Attachment sink: ab913*tsc450 product recomputed twice per color attachment/pass (~111 passes/worst CB); computed once (abs925) and reused for store/load+store byte counters, identical attach counters/load/store actions, swap910/911 untouched, every pass kept. Counter attachmsaa925 census part2p3 55/55. Judge nocopy>0, part2p3 present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 926 local (2026-12-30) - depth attachment msaa bytes once, NO IPA
- Attachment sink: db914*tsc450 product recomputed twice per depth pass (~111 passes/worst CB); computed once (dbs926) and reused, identical attach counters and DontCare verdicts (phase229/356 guarded), swap910/911 untouched, every pass kept. Counter dattachmsaa926 census part2p3 57/57. Judge nocopy>0, part2p3 present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 927 local (2026-12-30) - stencil format verdict once, NO IPA
- Attachment sink: is_stencil_fmt(fmt450) recomputed at stencil-clear site per depth pass although phs539 already holds the exact verdict for the same fmt450; reuse phs539 exact, identical stencil load/clear actions, phase229 guarded, swap910/911 untouched, every pass kept. Counter stencilfmt927 census part2p3 59/59. Judge nocopy>0, part2p3 present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 928 local (2026-12-30) - dsv slot verdict once, NO IPA
- Attachment sink: c.rt_res_h[8]==eff.dsv slot verdict evaluated twice per depth pass (~111 passes/worst CB); computed once (dsvslot928) and reused exact, identical clear-key census/verdicts, swap910/911 untouched, every pass kept. Counter dsvslot928 census part2p3 61/61. Judge nocopy>0, part2p3 present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 929 local (2026-12-30) - swap identity verdict once, NO IPA
- Attachment/disc sink: eff.rtv[i]==swapchain_h evaluated for swap415 census and again negated for store-DontCare eligibility per color attachment/pass (~111 passes/worst CB); computed once (isswap929) and reused exact, identical swap415/swap910 counts, eligibility and holds, every pass kept. Counter swap929 census part2p3 63/63. Judge nocopy>0, part2p3 present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 930 local (2026-12-30) - color load verdict once, NO IPA
- Attachment sink: attached_la[i]==MTLLoadActionLoad evaluated for census and again as store_dc_attach next_load arg per color attachment/pass; computed once (loadla930) and reused exact, identical store-DontCare verdicts/order, swap910/911 untouched, every pass kept. Counter loadla930 census part2p3 65/65. Judge nocopy>0, part2p3 present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 931 local (2026-12-30) - depth clear flags once, NO IPA
- Attachment sink: pending depth-clear flags cl448->second[2] read three times per depth pass (stencil-clear, depth-clear, cflags); read once (cflags931, 0 when no pending clear) and reused exact, identical clear actions/verdicts, phase229/356 guarded, swap910/911 untouched, every pass kept. Counter clrflags931 census part2p3 67/67. Judge nocopy>0, part2p3 present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 932 local (2026-12-30) - depth single-sample verdict once, NO IPA
- Attachment sink: tsc450==1 evaluated at stencil-DontCare, depth-DontCare and depth store-DontCare eligibility per depth pass; computed once (single932) and reused exact, identical DontCare verdicts/actions, phase229/356 guarded, swap910/911 untouched, every pass kept. Counter singlesample932 census part2p3 69/69. Judge nocopy>0, part2p3 present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 933 local (2026-12-30) - effective RTV count once, NO IPA
- Attachment sink: eff.nrtv read at both pass counters, dc-sig loop bound and mix, color attach loop bound and pass snapshot per pass (~111 passes/worst CB); read once (nrtv933) and reused exact, identical dc sig/attachments/snapshot, swap910/911 untouched, every pass kept. Counter nrtv933 census part2p3 71/71. Judge nocopy>0, part2p3 present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 934 local (2026-12-30) - live encoder verdict once, NO IPA
- Attachment sink: renc539 presence tested twice after maybe_commit_segment per pass restart (~111 passes/worst CB); computed once (hasrenc934, after the commit that can end encoders) and reused exact, identical pending-clear census/pass-break count, swap910/911 untouched, every pass kept. Counter hasrenc934 census part2p3 73/73. Judge nocopy>0, part2p3 present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 935 local (2026-12-30) - color RTV handle once, NO IPA
- Attachment sink: eff.rtv[i] read at both skip logs, slot compare, both clear-key paths and swap929 identity per color attachment/pass (~111 passes/worst CB); read once (rtv935) and reused exact, identical clear keys/swap415 counts/store eligibility, swap910/911 untouched, every pass kept. Counter rtv935 census part2p3 75/75. Judge nocopy>0, part2p3 present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 936 local (2026-12-30) - depth pending-clear verdict once, NO IPA
- Attachment sink: cl448!=cld539.end() evaluated for clear flags, its census, stencil-clear, depth-clear and the clear branch per depth pass (~111 passes/worst CB); computed once (hasclr936, before the erase inside the branch) and reused exact, identical clear/DontCare actions, phase229/356 guarded, swap910/911 untouched, every pass kept. Counter hasclr936 census part2p3 77/77. Judge nocopy>0, part2p3 present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 937 local (2026-12-30) - color single-sample verdict once, NO IPA
- Attachment sink: tsc450==1 evaluated in store-DontCare eligibility per color attachment/pass (~111 passes/worst CB); computed once (csingle937) exact, identical eligibility/actions, swap910/911 untouched, every pass kept. Counter csingle937 census part2p3 79/79. Judge nocopy>0, part2p3 present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 938 local (2026-12-30) - effective fallback verdict once, NO IPA
- Attachment sink: eff.fallback read in store-DontCare eligibility per color attachment and again for pass census per pass (~111 passes/worst CB); read once (fallback938) exact, identical eligibility/census, swap910/911 untouched, every pass kept. Counter fallback938 census part2p3 81/81. Judge nocopy>0, part2p3 present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 939 local (2026-12-30) - pass has-color verdict once, NO IPA
- Attachment sink: ncolor zero verdict evaluated for ds-only, color/ds census and ds-atlas paths per pass (~111 passes/worst CB); computed once (hascolor939) exact, identical census/atlas verdicts, swap910/911 untouched, every pass kept. Counter hascolor939 census part2p3 83/83. Judge nocopy>0, part2p3 present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 940 local (2026-12-30) - depth DSV handle once, NO IPA
- Attachment sink: eff.dsv read at depth branch, both skip logs, slot verdict, both clear-key paths and pass snapshot per pass (~111 passes/worst CB); read once (dsv940) exact, identical clear keys/snapshot, phase229/356 guarded, swap910/911 untouched, every pass kept. Counter dsv940 census part2p3 85/85. Judge nocopy>0, part2p3 present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.
- Hamza 2026-12-30 01:41 UTC "Send an ipa": private test 1.25/125 from phase940, labelled private test NOT proven working, Madeira skipped, keep every pass, guard phase229/swap910/911/all fixes, census parts <=91.

## Phase 941 local (2026-12-30) - census part2p3 split, NO IPA
- Census sink: part2p3 85 args inside proven FORMAT-NIL zone (124 works, 140 nil on device); split into part2p3 45/45 + part2p4 40/40 at storela921, identical counters/order, logging only, swap910/911 counters carried in part2p3 exact, every pass kept. Counter census part2p3 45/45 + part2p4 40/40. Judge nocopy>0, census present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 942 local (2026-12-30) - depth ds_tex once, NO IPA
- Attachment sink: eff.ds_tex read for dc-sig, depth attach and pass snapshot per pass (~111 passes/worst CB); read once (dstex942) exact, identical dc sig/attachments/snapshot, phase229/356 guarded, swap910/911 untouched, every pass kept. Counter census part2p4 42/42. Judge nocopy>0, census present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 943 local (2026-12-30) - pass has-ds verdict once, NO IPA
- Attachment sink: has_ds verdict read for color/ds census, pass snapshot and ds-atlas paths per pass (~111 passes/worst CB); computed once (hasds943) exact, identical census/snapshot/atlas verdicts, swap910/911 untouched, every pass kept. Counter census part2p4 44/44. Judge nocopy>0, census present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 944 local (2026-12-30) - pass size casts once, NO IPA
- Attachment sink: aw/ah cast to uint32_t for size bucket, pass snapshot and ds-atlas verdict per pass (~111 passes/worst CB); cast once (paw944/pah944) exact, identical bucket/snapshot/atlas verdicts, swap910/911 untouched, every pass kept. Counter census part2p4 46/46. Judge nocopy>0, census present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 945 local (2026-12-30) - rtv loop limit once, NO IPA
- Attachment sink: dc-sig and color attach loop bound nrtv933&&i<8 evaluated per iteration/pass (~111 passes/worst CB); computed once (rtvlim945) exact, identical dc sig/attachments, swap910/911 untouched, every pass kept. Counter rtvlim945 census part2p4 48/48. Judge nocopy>0, census present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 946 local (2026-12-30) - pass pixels casts once, NO IPA
- Attachment sink: pass_pixels recomputed aw*ah from NSUInteger after paw944/pah944 casts per pass; reuse casts exact, identical pixel census, swap910/911 untouched, every pass kept. Counter passpix946 census part2p4 50/50. Judge nocopy>0, census present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 947 local (2026-12-30) - pass mrt verdict once, NO IPA
- Attachment sink: ncolor>1 MRT verdict evaluated per pass (~111 passes/worst CB); computed once (passmrt947) exact, identical mrt census, swap910/911 untouched, every pass kept. Counter passmrt947 census part2p4 52/52. Judge nocopy>0, census present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 948 local (2026-12-30) - pass msaa verdict once, NO IPA
- Attachment sink: asc>1 MSAA verdict evaluated per pass (~111 passes/worst CB); computed once (passmsaa948) exact, identical msaa census, swap910/911 untouched, every pass kept. Counter passmsaa948 census part2p4 54/54. Judge nocopy>0, census present, err/disc same-or-better vs 1.24; zero/worse = undo exactly.

## Phase 949 local (2026-12-30) - pass ds-only verdict once, NO IPA
- Attachment sink: !hascolor939 && hasds943 DS-only verdict evaluated twice per pass (~111 passes/worst CB); computed once (dsonly949) exact, identical ds-atlas/ds-only census, swap910/911 untouched, every pass kept. Counter dsonly949 census part2p4 56/56. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 950 local (2026-12-30) - pass color-ds verdict once, NO IPA
- Attachment sink: hascolor939 && hasds943 color+DS verdict evaluated per pass (~111 passes/worst CB); computed once (colords950) exact, identical pass color census, swap910/911 untouched, every pass kept. Counter colords950 census part2p4 58/58. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 951 local (2026-12-30) - depth dc bytes twice once, NO IPA
- Attachment sink: depth DontCare sb*2 byte product evaluated twice per depth-dc pass; computed once (sb951) exact, identical depth_dc/attach byte counters and DontCare verdicts, phase229/356 and swap910/911 untouched, every pass kept. Counter depthdcbytes951 census part2p4 60/60. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 952 local (2026-12-30) - depth clear flag once, NO IPA
- Attachment sink: cflags931 & 1 depth-clear flag evaluated for depth_clear and again inside the pending-clear branch per depth pass; computed once (depthflag952) exact, identical clear/DontCare actions, phase229/356 and swap910/911 untouched, every pass kept. Counter depthflag952 census part2p4 62/62. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 953 local (2026-12-30) - stencil clear flag once, NO IPA
- Attachment sink: cflags931 & 2 stencil-clear flag evaluated for st_clear and again in pending-clear branch per depth pass; computed once (stencilflag953) exact, identical clear/DontCare actions, phase229/356 and swap910/911 untouched, every pass kept. Counter stencilflag953 census part2p4 64/64. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 954 local (2026-12-30) - stencil dc bytes twice once, NO IPA
- Attachment sink: stencil DontCare sb*2 byte product evaluated in attach_bytes min per stencil-dc pass after sb computed; computed once (sb954) exact, identical stencil_dc/attach byte counters and DontCare verdicts, phase229/356 and swap910/911 untouched, every pass kept. Counter stencildcbytes954 census part2p4 66/66. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 955 local (2026-12-30) - pass no-color verdict once, NO IPA
- Attachment sink: !hascolor939 evaluated for ds-only census and again in dsonly949 verdict per pass (~111 passes/worst CB); computed once (nocolor955) exact, identical ds-only/atlas census, swap910/911 untouched, every pass kept. Counter nocolor955 census part2p4 68/68. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 956 local (2026-12-30) - pass ds-atlas verdict once, NO IPA
- Attachment sink: g561.pass_ds_atlas written then read back for ds-only atlas census per pass; computed once (passatlas956) exact, identical atlas census/snapshot, swap910/911 untouched, every pass kept. Counter passatlas956 census part2p4 70/70. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 957 local (2026-12-30) - stencil clear verdict once, NO IPA
- Attachment sink: hasclr936 && stencilflag953 evaluated for stencil-clear use then negated for DontCare eligibility per depth pass; computed once (stclear957) exact, identical stencil clear/DontCare actions, swap910/911 untouched, every pass kept. Counter stclear957 census part2p4 72/72. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 958 local (2026-12-30) - depth clear verdict once, NO IPA
- Attachment sink: hasclr936 && depthflag952 evaluated for depth-used then negated for depth DontCare eligibility per depth pass; computed once (depthclear958) exact, identical depth clear/DontCare actions, phase229/356 guarded, swap910/911 untouched, every pass kept. Counter depthclear958 census part2p4 74/74. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 959 local (2026-12-30) - pass color-no-ds verdict once, NO IPA
- Attachment sink: hascolor939 re-evaluated in the else-if after colords950 per pass (~111 passes/worst CB); color-no-ds verdict computed once (colnods959 = hascolor939 && !hasds943) exact, identical pass census, swap910/911 untouched, every pass kept. Counter colnods959 census part2p4 76/76. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 960 local (2026-12-30) - pass ds-only small verdict once, NO IPA
- Attachment sink: dsonly949 then passatlas956 nested branches for ds-only atlas/small census per pass; small verdict computed once (dssmall960 = dsonly949 && !passatlas956) exact since atlas implies ds-only, identical atlas/small census, swap910/911 untouched, every pass kept. Counter dssmall960 census part2p4 78/78. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 961 local (2026-12-30) - color attach bytes twice once, NO IPA
- Attachment sink: abs925 * 2 load+store byte product evaluated per color attachment/pass (~111 passes/worst CB); computed once (abs961) exact, identical attach byte counters/actions, swap910/911 untouched, every pass kept. Counter attachbytes961 census part2p4 80/80. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 962 local (2026-12-30) - depth attach bytes twice once, NO IPA
- Attachment sink: dbs926 * 2 load+store byte product evaluated per depth pass; computed once (dbs962) exact, identical attach byte counters/DontCare verdicts, phase229/356 and swap910/911 untouched, every pass kept. Counter dattachbytes962 census part2p4 82/82. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 963 local (2026-12-30) - dc sig state words once, NO IPA
- Attachment sink: dc-sig blend/depth and raster/nvp/nsc state words assembled inline per pass (~111 passes/worst CB); assembled once (dcstate963/dcraster963) exact, identical dc sig/DontCare verdicts, phase229 and swap910/911 untouched, every pass kept. Counter dcsigstate963 census part2p4 84/84. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 964 local (2026-12-30) - pass snapshot arrays once, NO IPA
- Attachment sink: pass snapshot loop re-indexed eff.rtv/eff.tex and g561.pass_rtv/pass_tex arrays per slot/pass; array bases read once (ertv964/etex964/prtv964/ptex964) exact, identical snapshot/pass identity, swap910/911 untouched, every pass kept. Counter passsnap964 census part2p4 86/86. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 965 local (2026-12-30) - census part2p4 split, NO IPA
- Census part2p4 86 args split first before 91 into part2p4 32/32 + part2p5 54/54 at csingle937, identical counters/order, logging only, swap910/911 untouched, every pass kept. Census part2p4 32/32 + part2p5 54/54. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 966 local (2026-12-30) - color clear rgba once, NO IPA
- Attachment sink: color clear re-indexed cl->second[0..3] per attachment/pass; array base read once (clr966) exact, identical clear colour/order, swap910/911 untouched, every pass kept. Counter clrrgba966 Census part2p5 56/56. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 967 local (2026-12-30) - depth clear values once, NO IPA
- Attachment sink: depth/stencil clear re-indexed cl->second[0]/[1] per pass; values read once (dclr967/sclr967) exact, identical clear depth/stencil/order, phase229 and swap910/911 untouched, every pass kept. Counter depthclr967 Census part2p5 58/58. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 968 local (2026-12-30) - pass load/clear verdicts once, NO IPA
- Attachment sink: any_load/any_clear read separately for pass census and snapshot per pass; verdicts read once (pload968/pclear968) exact, identical census/snapshot/order, swap910/911 untouched, every pass kept. Counter passload968 Census part2p5 60/60. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 969 local (2026-12-30) - census split arg repair, NO IPA
- Census audit caught phase965 arg boundary mismatch; moved exact 12 arg lines, identical counters/order, logging only. Census part2p4 32/32 + part2p5 60/60. Judge census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 970 local (2026-12-30) - census part2p4 comma repair, NO IPA
- Census audit caught part2p4 format missing comma (phase965 split); restored exact, identical counters/order, logging only. Census part2p4 32/32 + part2p5 60/60 audit exact. Judge census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 971 local (2026-12-30) - census part3 opening repair, NO IPA
- Census audit caught part3 missing AC4Log opening (earlier split); restored exact, identical counters/order, logging only. Census part2p5 60/60 audit exact. Judge census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 972 local (2026-12-30) - dc sig eff tex base once, NO IPA
- Attachment sink: dc-sig loop and color loop re-indexed eff.tex per slot/pass; base read once (etex972) exact, identical dc sig/attachments/order, swap910/911 untouched, every pass kept. Counter efftex972 census part2p5 62/62. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 973 local (2026-12-30) - dc sig ps slot once, NO IPA
- Attachment sink: dc-sig PS handle/res indexed c.shader_res_h/shader/shader_res[PS] three times per pass; slot read once (psh973) exact, identical dc sig/verdicts, phase229 and swap910/911 untouched, every pass kept. Counter psslot973 census part2p5 64/64. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 974 local (2026-12-30) - dc verdict gen once, NO IPA
- Attachment sink: dc verdict cache read g561.dc_gen for hit check and again on store per pass; gen read once (dcgen974) exact, identical verdicts/order, phase229 and swap910/911 untouched, every pass kept. Counter dcgen974 census part2p5 66/66. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 975 local (2026-12-30) - pass any-load verdict once, NO IPA
- Attachment sink: any_load read for load-action census and again for pass snapshot per pass; verdict read once (pload975/pclear975) exact, identical census/snapshot/order, swap910/911 untouched, every pass kept. Counter passany975 census part2p5 68/68. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 976 local (2026-12-30) - census part2p5 paren repair, NO IPA
- Census audit caught part2p5 stray closing parens after passload968/efftex972/psslot973/dcgen974 args (call closed at 60 args vs 68 conversions); removed exact, identical counters/order, logging only, swap910/911 untouched, every pass kept. Census part2p5 68/68 audit exact all parts. Judge census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 977 local (2026-12-30) - eff rtv base once, NO IPA
- Attachment sink: color loop re-indexed eff.rtv per slot/pass (~111 passes/worst CB); base read once (ertv977) exact, identical attachments/clear keys/swap415 counts, swap910/911 untouched, every pass kept. Counter effrtv977 census part2p5 70/70. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 978 local (2026-12-30) - color attachments base once, NO IPA
- Attachment sink: pd.colorAttachments ObjC property read per color slot/pass (~111 passes/worst CB); array read once (catt978) exact, identical descriptor/attachments/order, swap910/911 untouched, every pass kept. Counter catt978 census part2p5 72/72. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 979 local (2026-12-30) - dc sig vp sc bases once, NO IPA
- Attachment sink: dc-sig loop re-indexed c.vp[0]/c.sc[0] per element/pass (~111 passes/worst CB); bases read once (vp979/sc979) exact, identical dc sig/DontCare verdicts, phase229 and swap910/911 untouched, every pass kept. Counter dcvpsc979 census part2p5 74/74. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 980 local (2026-12-30) - dc verdict set refs once, NO IPA
- Attachment sink: dc verdict miss path re-walked g561 dc/stencil/depth sig+blacklist sets for empty/find/end per pass (~111 passes/worst CB); refs read once (dcs980/dcb980/sts980/dps980/dpb980) exact, identical DontCare verdicts/order, phase229 and swap910/911 untouched, every pass kept. Counter dcsets980 census part2p5 76/76. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 981 local (2026-12-30) - rt res bases once, NO IPA
- Attachment sink: color loop re-indexed c.rt_res_h/c.rt_res per slot/pass and depth slot [8] (~111 passes/worst CB); bases read once (rth981/rtr981) exact, identical clear keys/verdicts/order, phase229 and swap910/911 untouched, every pass kept. Counter rtres981 census part2p5 78/78. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 982 local (2026-12-30) - swap tex cached once, NO IPA
- Attachment sink: swap415 census read g561.swap_tex_cached twice per swap attachment/pass; read once (swtex982) exact, identical swap415/swap910 counts/order, phase229 and swap910/911 untouched, every pass kept. Counter swaptex982 census part2p5 80/80. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 983 local (2026-12-30) - depth clear array base once, NO IPA
- Attachment sink: depth/stencil clear re-indexed cl->second[0]/[1] per pass; array base read once (dcl983) exact, identical clear depth/stencil/order, phase229 and swap910/911 untouched, every pass kept. Counter dclrarr983 census part2p5 82/82. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 984 local (2026-12-30) - dc sig ps res bases once, NO IPA
- Attachment sink: dc-sig PS cache re-indexed c.shader_res_h/c.shader_res per pass (~111 passes/worst CB); bases read once (psrh984/psr984) exact, identical dc sig/DontCare verdicts/order, phase229 and swap910/911 untouched, every pass kept. Counter psres984 census part2p5 84/84. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 985 local (2026-12-30) - swapchain handle once, NO IPA
- Attachment sink: swap identity re-read g561.swapchain_h per color slot/pass (~111 passes/worst CB); handle read once (swaph985) exact, identical swap415/swap910 counts and store eligibility, swap910/911 untouched, every pass kept. Counter swaph985 census part2p5 86/86. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 986 local (2026-12-30) - clear rtv end once, NO IPA
- Attachment sink: color clear lookup re-made clr539.end() per slot/pass (~111 passes/worst CB); end read once (clr_end986) exact, identical clear keys/actions/order, phase229 and swap910/911 untouched, every pass kept. Counter clrend986 census part2p5 88/88. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 987 local (2026-12-30) - census part2p5 split, NO IPA
- Census part2p5 88 split before 91 into part2p5 44/44 + part2p6 44/44, identical counters/order, logging only, swap910/911 untouched, every pass kept. Judge census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 988 local (2026-12-30) - depth clear end once, NO IPA
- Attachment sink: depth clear lookup re-made cld539.end() for find fallback and hasclr compare per pass (~111 passes/worst CB); end read once (cld_end988) exact, identical clear keys/actions/order, phase229 and swap910/911 untouched, every pass kept. Counter cldend988 census part2p6 46/46. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 989 local (2026-12-30) - pass snapshot eff bases reuse, NO IPA
- Attachment sink: pass snapshot re-read eff.rtv/eff.tex bases although ertv977/etex972 already hold them exact per pass (~111 passes/worst CB); bases reused exact, identical snapshot/order, phase229 and swap910/911 untouched, every pass kept. Counter snapbase989 census part2p6 48/48. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 990 local (2026-12-30) - clear rtv empty verdict once, NO IPA
- Attachment sink: color clear lookup re-read clr539.empty() per slot/pass (~111 passes/worst CB); initial verdict read once (clr_empty990, loop only erases so find/end verdict identical) exact, identical clear keys/actions/order, phase229 and swap910/911 untouched, every pass kept. Counter clrempty990 census part2p6 50/50. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 991 local (2026-12-30) - swap tex cached hoist, NO IPA
- Attachment sink: swap415 census re-read g561.swap_tex_cached per color slot/pass (~111 passes/worst CB); read once before loop (swtex991, unchanged in loop) exact, identical swap415/swap910 counts/order, phase229 and swap910/911 untouched, every pass kept. Counter swtex991 census part2p6 52/52. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 992 local (2026-12-30) - depth clear empty hoist, NO IPA
- Attachment sink: depth clear lookup re-read cld539.empty() per pass (~111 passes/worst CB); verdict read once before color loop (cld_empty992, color loop/store_dc never touch clear_dsv) exact, identical clear keys/actions/order, phase229 and swap910/911 untouched, every pass kept. Counter cldempty992 census part2p6 54/54. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 993 local (2026-12-30) - attached load action once, NO IPA
- Attachment sink: attached_la[i] read twice per color slot/pass for swap415 census and store-DontCare load verdict (~111 passes/worst CB); read once (la993) exact, identical swap415/swap910 counts and store eligibility/order, phase229 and swap910/911 untouched, every pass kept. Counter attachla993 census part2p6 56/56. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 994 local (2026-12-30) - depth has-aw verdict once, NO IPA
- Attachment sink: depth size-mismatch and aw-set re-read aw verdict per pass (~111 passes/worst CB); verdict read once after color loop (hasaw994, aw unchanged until set) exact, identical descriptor/attachments/order, phase229 and swap910/911 untouched, every pass kept. Counter hasaw994 census part2p6 58/58. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 995 local (2026-12-30) - pass desc color attachments base once, NO IPA
- Attachment sink: pass_desc_template re-read pd.colorAttachments ObjC property per slot/pass (~111 passes/worst CB); array read once (catt995) exact, identical descriptor reset/order, phase229 and swap910/911 untouched, every pass kept. Counter catt995 census part2p6 60/60. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 996 local (2026-12-30) - depth has-stencil verdict once, NO IPA
- Attachment sink: depth stencil verdict phs539 re-read for stencil attach, census and stencil clear per pass (~111 passes/worst CB); verdict read once (hasstencil996, unchanged in depth block) exact, identical descriptor/clear/order, phase229 and swap910/911 untouched, every pass kept. Counter hasstencil996 census part2p6 62/62. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 997 local (2026-12-30) - depth DontCare verdict once, NO IPA
- Attachment sink: depth DontCare verdict pddc539 re-read for load/store branches per pass (~111 passes/worst CB); local mirror read once (depthdc997, global write kept exact) identical load/store/order, phase229 and swap910/911 untouched, every pass kept. Counter depthdc997 census part2p6 64/64. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 998 local (2026-12-30) - redundant stencil reset skip, NO IPA
- Attachment sink: depth block re-wrote psu539/psdc539=false per pass although both were reset false before the color loop and nothing in that loop writes them (~111 passes/worst CB); redundant writes skipped exact, identical stencil state/order, phase229 and swap910/911 untouched, every pass kept. Counter streset998 census part2p6 66/66. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 999 local (2026-12-30) - depth tex presence once, NO IPA
- Attachment sink: depth texture presence t re-tested for format/width/height/sampleCount per pass (~111 passes/worst CB); verdict read once (hast999) exact, identical descriptor/attachments/order, phase229 and swap910/911 untouched, every pass kept. Counter hast999 census part2p6 68/68. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 1000 local (2026-12-30) - depth attach local verdict reuse, NO IPA
- Attachment sink: depth attach-local census re-tested t!=nil per pass although hast999 already holds the exact verdict (~111 passes/worst CB); verdict reused exact, identical descriptor/attachments/order, phase229 and swap910/911 untouched, every pass kept. Counter dattachlocal1000 census part2p6 70/70. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 1001 local (2026-12-30) - color attach local verdict known, NO IPA
- Attachment sink: color attach-local census re-tested t!=nil per slot/pass although the continue above proves t non-nil (~111 passes/worst CB); known verdict exact, identical descriptor/attachments/order, phase229 and swap910/911 untouched, every pass kept. Counter cattachlocal1001 census part2p6 72/72. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 1002 local (2026-12-30) - pass snapshot alias removal, NO IPA
- Attachment sink: pass snapshot re-aliased ertv977/etex972 into ertv964/etex964 per pass (~111 passes/worst CB); aliases removed exact, identical snapshot/order, phase229 and swap910/911 untouched, every pass kept. Counter snapalias1002 census part2p6 74/74. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 1003 local (2026-12-30) - depth tex guard verdict once, NO IPA
- Attachment sink: depth texture presence re-tested in non-depth, size-mismatch and attach guards per pass (~111 passes/worst CB); verdict tracked once (dt1003, cleared exactly where t=nil) exact, identical descriptor/attachments/order, phase229 and swap910/911 untouched, every pass kept. Counter dtexguard1003 census part2p6 76/76. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.

## Phase 1004 local (2026-12-30) - dc count verdict once, NO IPA
- Attachment sink: dc verdict miss path re-evaluated pure dccounthot verdict five times per pass; verdict read once (dccount1004) exact, identical DontCare verdicts/order (~111 passes/worst CB); exact, identical descriptor/attachments/order, phase229 and swap910/911 untouched, every pass kept. Counter dccount1004 census part2p6 78/78. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.

## Phase 1005 local (2026-12-30) - depth clear alias removal, NO IPA
- Attachment sink: depth clear iterator re-aliased cl448 into cl per pass; alias removed exact, identical clear keys/actions/order (~111 passes/worst CB); exact, identical descriptor/attachments/order, phase229 and swap910/911 untouched, every pass kept. Counter clalias1005 census part2p6 80/80. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.

## Phase 1006 local (2026-12-30) - depth bytes alias removal, NO IPA
- Attachment sink: depth DontCare/store paths re-aliased db914 into sb per pass; aliases removed exact, identical DontCare verdicts/byte counters/order (~111 passes/worst CB); exact, identical descriptor/attachments/order, phase229 and swap910/911 untouched, every pass kept. Counter dbsalias1006 census part2p6 82/82. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.

## Phase 1007 local (2026-12-30) - swap tex alias removal, NO IPA
- Attachment sink: swap415 census re-aliased swtex991 into swtex982 per color slot/pass; alias removed exact, identical swap415/swap910 counts/order (~111 passes/worst CB); exact, identical descriptor/attachments/order, phase229 and swap910/911 untouched, every pass kept. Counter swtexalias1007 census part2p6 84/84. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.

- Phase1008 local: depth store sb undefined fix, keep passes, NO IPA. Depth store-DontCare branch used undefined sb left by phase1006 alias removal (next Apple build breaker); exact db914 restored, identical attach counters/order, phase229/swap910/911 untouched, every pass kept.

- Phase1009 local: swap load alias removal, keep passes, NO IPA. Swap415 census re-aliased la993 into la923 per swap slot/pass; alias removed exact, identical swap415/swap910 counts/order, every pass kept.

- Phase1010 local: color store sb alias removal, keep passes, NO IPA. Color store-DontCare re-aliased ab913 into sb per slot/pass; alias removed exact, identical store verdicts/attach counters/order, every pass kept.

- Phase1011 local: census part2p6 split, keep passes, NO IPA. Census part2p6 90 split into part2p6 46/46 + part2p7 46/46 before 91, identical counters/order plus split counter, logging only, every pass kept.

- Phase1012 local: depth clear flags dead alias removal, keep passes, NO IPA. Depth-clear block re-aliased cflags931 into dead cflags per depth pass (never read; depthflag952/stencilflag953 already exact); alias removed exact, identical clear actions/order. Every pass kept.

- Phase1013 local: depth clear value alias removal, keep passes, NO IPA. Depth clear re-aliased dcl983[0] into dclr967 per depth-clear pass; alias removed exact, clearDepth identical/order. Every pass kept.

- Phase1014 local: color attach bytes alias removal, keep passes, NO IPA. Color attach re-aliased abs925*2 into abs961 per slot/pass; alias removed exact (nonzero verdict via abs925 identical), attach byte counters/order identical. Every pass kept.

- Phase1015 local: depth attach bytes alias removal, keep passes, NO IPA. Depth attach re-aliased dbs926*2 into dbs962 per depth pass; alias removed exact (nonzero verdict via dbs926 identical), attach byte counters/DontCare verdicts/order identical, phase229/356 guarded. Every pass kept.

- Phase1016 local: stencil dc bytes alias removal, keep passes, NO IPA. Stencil DontCare re-aliased sb*2 into sb954 per stencil-dc pass; alias removed exact (nonzero verdict via sb identical), stencil_dc/attach byte counters and DontCare verdicts/order identical, phase229/356 guarded. Every pass kept.

- Phase1017 local: depth dc bytes alias removal, keep passes, NO IPA. Depth DontCare re-aliased db914*2 into sb951 per depth-dc pass; alias removed exact (nonzero verdict via db914 identical), depth_dc/attach byte counters and DontCare verdicts/order identical, phase229/356 guarded. Every pass kept.

- Phase1018 local: depth tex verdict alias removal, keep passes, NO IPA. Depth tex verdict re-aliased t!=nil into hast999 then dt1003 per depth pass; single dt1003 verdict exact (cleared exactly where t=nil), descriptor/attachments/clear order identical, phase229/356 guarded. Every pass kept.

- Phase1019 local: pass has-ds alias removal, keep passes, NO IPA. Pass census re-aliased has_ds into hasds943 per pass; alias removed exact, pass census/snapshot/atlas verdicts and order identical. Every pass kept.

- Phase1020 local: has-stencil alias removal, keep passes, NO IPA. Depth block re-aliased phs539 into hasstencil996 per depth pass; alias removed exact, phs539 direct (unchanged in depth block), descriptor/stencil-clear/order identical, phase229/356 guarded. Counter hasstencilalias1020 census part2p7 64/64. Every pass kept.

- Phase1021 local: pass any-load/clear alias removal, keep passes, NO IPA. Pass census re-aliased any_load/any_clear into pload975/pclear975 per pass; aliases removed exact, any_load/any_clear direct, load census/snapshot/order identical. Counter passanyalias1021 census part2p7 66/66. Every pass kept.

- Phase1022 local: dc-sig state alias removal, keep passes, NO IPA. Dc-sig re-aliased blend/depth state word into dcstate963 per pass; alias removed exact, state word direct in mix/counter, dc sig/DontCare verdicts/order identical, phase229 guarded. Counter dcstatealias1022 census part2p7 68/68. Every pass kept.

- Phase1023 local: dc-sig raster alias removal, keep passes, NO IPA. Dc-sig re-aliased raster/nvp/nsc word into dcraster963 per pass; alias removed exact, raster word direct in mix, dc sig/DontCare verdicts/order identical, phase229 guarded. Counter dcrasteralias1023 census part2p7 70/70. Every pass kept.

- Phase1024 local: dc-sig vp/sc alias removal, keep passes, NO IPA. Dc-sig re-aliased vp/sc bases into vp979/sc979 per pass; aliases removed exact, c.vp[0]/c.sc[0] direct in mix loop, dc sig/DontCare verdicts/order identical, phase229 guarded. Counter dcvpscalias1024 census part2p7 72/72. Every pass kept.

- Phase1025 local: pass snapshot ptr alias removal, keep passes, NO IPA. Pass snapshot re-aliased pass_rtv/pass_tex into prtv964/ptex964 per pass; aliases removed exact, g561.pass_rtv/pass_tex direct, snapshot/pass identity/order identical. Counter snapptralias1025 census part2p7 74/74. Every pass kept.

- Phase1026 local: no-color alias removal, keep passes, NO IPA. Pass census re-aliased !hascolor939 into nocolor955 per pass; alias removed exact, !hascolor939 direct at ds-only/dsonly verdicts, census/order identical. Counter nocoloralias1026 census part2p7 76/76. Every pass kept.

- Phase1027 local: pass MRT alias removal, keep passes, NO IPA. Pass census re-aliased ncolor>1 into passmrt947 per pass; alias removed exact, ncolor>1 direct, mrt census/order identical. Counter passmrtalias1027 census part2p7 78/78. Every pass kept.

- Phase1028 local: color+DS alias removal, keep passes, NO IPA. Pass census re-aliased hascolor939&&has_ds into colords950 per pass; alias removed exact, expression direct, census/order identical. Counter colordsalias1028 census part2p7 80/80. Every pass kept.

- Phase1029 local: color-no-DS alias removal, keep passes, NO IPA. Pass census re-aliased hascolor939&&!has_ds into colnods959 per pass; alias removed exact, expression direct, census/order identical. Counter colnodsalias1029 census part2p7 82/82. Every pass kept.

- Phase1030 local: pass MSAA alias removal, keep passes, NO IPA. Pass census re-aliased asc>1 into passmsaa948 per pass; alias removed exact, asc>1 direct, msaa census/order identical. Counter passmsaaalias1030 census part2p7 84/84. Every pass kept.

- Phase1031 local: DS-only alias removal, keep passes, NO IPA. Pass census re-aliased !hascolor939&&has_ds into dsonly949 per pass; alias removed exact, expression direct at atlas/small verdicts, census/order identical. Counter dsonlyalias1031 census part2p7 86/86. Every pass kept.

- Phase1032 local: census part2p7 split, keep passes, NO IPA. Census part2p7 86 split into part2p7 42/42 + part2p8 46/46 before 91, identical counters/order plus split counter, logging only, every pass kept. Counter census2p7split1032 census part2p8 46/46. Every pass kept.

- Phase1033 local: ds-small alias removal, keep passes, NO IPA. Pass census re-aliased (!hascolor939&&has_ds)&&!passatlas956 into dssmall960 per pass; alias removed exact, expression direct at census/small verdicts, census/order identical. Counter dssmallalias1033 census part2p8 48/48. Every pass kept.

- Phase1034 local: stencil-clear alias removal, keep passes, NO IPA. Stencil block re-aliased hasclr936&&stencilflag953 into stclear957 per stencil pass; alias removed exact, expression direct, stencil clear/DontCare actions and order identical, phase229/356 guarded. Counter stclearalias1034 census part2p8 50/50. Every pass kept.

- Phase1035 local: depth-clear alias removal, keep passes, NO IPA. Depth block re-aliased hasclr936&&depthflag952 into depthclear958 per depth pass; alias removed exact, expression direct, depth clear/DontCare actions and order identical, phase229/356 guarded. Counter depthclearalias1035 census part2p8 52/52. Every pass kept.

- Phase1036 local: swap-identity alias removal, keep passes, NO IPA. Color loop re-aliased rtv935==swaph985 into isswap929 per slot/pass; alias removed exact, expression direct, swap415/swap910 counts and store eligibility/order identical. Counter isswapalias1036 census part2p8 54/54. Every pass kept.

- Phase1037 local: color single-sample alias removal, keep passes, NO IPA. Store-DontCare block re-aliased tsc450==1 into csingle937 per slot/pass; alias removed exact, expression direct, eligibility/actions/order identical. Counter csinglealias1037 census part2p8 56/56. Every pass kept.

- Phase1038 local: load-action alias removal, keep passes, NO IPA. Store-DontCare block re-aliased la993==MTLLoadActionLoad into loadla930 per slot/pass; alias removed exact, expression direct, store verdicts/order identical. Counter loadlaalias1038 census part2p8 58/58. Every pass kept.

- Phase1039 local: has-aw alias removal, keep passes, NO IPA. Depth block re-aliased aw!=0 into hasaw994 per pass; alias removed exact, expression direct (aw unchanged before both uses), descriptor/attachments/order identical. Counter hasawalias1039 census part2p8 60/60. Every pass kept.

- Phase1040 local: has-renc alias removal, keep passes, NO IPA. Pass-begin block re-aliased renc539!=nil into hasrenc934 per pass; alias removed exact, expression direct (renc539 unchanged before end_encoders), clear-coalesce/pass-break verdicts/order identical. Counter hasrencalias1040 census part2p8 62/62. Every pass kept.

- Phase1041 local: dc-gen alias removal, keep passes, NO IPA. Dc-verdict block re-aliased g561.dc_gen into dcgen974 per pass; alias removed exact, expression direct (dc_gen unchanged across hit check and store), verdict cache/order identical, phase229 guarded. Counter dcgenalias1041 census part2p8 64/64. Every pass kept.

- Phase1042 local: fallback alias removal, keep passes, NO IPA. Color loop re-aliased eff.fallback into fallback938 per pass; alias removed exact, expression direct (eff const), store eligibility/pass census/order identical. Counter fallbackalias1042 census part2p8 66/66. Every pass kept.

- Phase1043 local: nrtv alias removal, keep passes, NO IPA. Pass-begin block re-aliased eff.nrtv into nrtv933 per pass; alias removed exact, expression direct (eff const), dc sig/loops/snapshot/order identical. Counter nrtvalias1043 census part2p8 68/68. Every pass kept.

- Phase1044 local: ds-tex alias removal, keep passes, NO IPA. Pass-begin block re-aliased eff.ds_tex into dstex942 per pass; alias removed exact, eff.ds_tex direct (eff const), dc sig/depth attach/snapshot/order identical. Counter dstexalias1044 census part2p8 70/70. Every pass kept.

- Phase1045 local: eff-tex alias removal, keep passes, NO IPA. Pass-begin block re-aliased eff.tex into etex972 per pass; alias removed exact, eff.tex direct (eff const), dc sig/color loop/snapshot/order identical. Counter etexalias1045 census part2p8 72/72. Every pass kept.

- Phase1046 local: eff-rtv alias removal, keep passes, NO IPA. Color loop re-aliased eff.rtv into ertv977 per pass; alias removed exact, eff.rtv direct (eff const), color loop/snapshot/order identical. Counter ertvalias1046 census part2p8 74/74. Every pass kept.

- Phase1047 local: swap-handle alias removal, keep passes, NO IPA. Color loop re-aliased g561.swapchain_h into swaph985 per pass; alias removed exact, g561.swapchain_h direct (unchanged in ensure_render_encoder), swap415/swap910 counts/store eligibility/order identical. Counter swaphalias1047 census part2p8 76/76. Every pass kept.

- Phase1048 local: color-attachments alias removal, keep passes, NO IPA. Color loop re-aliased pd.colorAttachments into catt978 per pass; alias removed exact, pd.colorAttachments direct (pd unchanged in ensure_render_encoder), descriptor/attachments/order identical. Counter cattalias1048 census part2p8 78/78. Every pass kept.

- Phase1049 local: rtv-limit alias removal, keep passes, NO IPA. Pass-begin block re-aliased eff.nrtv limit into rtvlim945 per pass; alias removed exact, limit expression direct (eff const), dc sig/color loop/order identical. Counter rtvlimalias1049 census part2p8 80/80. Every pass kept.

- Phase1050 local: ps-slot alias removal, keep passes, NO IPA. Dc-sig block re-aliased c.shader[AC4_STAGE_PS] into psh973 per pass; alias removed exact, slot direct (unchanged in dc-sig block), dc sig/DontCare verdicts/order identical, phase229 guarded. Counter pshalias1050 census part2p8 82/82. Every pass kept.

- Phase1051 local: swap-tex alias removal, keep passes, NO IPA. Color loop re-aliased g561.swap_tex_cached into swtex991 per pass; alias removed exact, g561.swap_tex_cached direct (unchanged in ensure_render_encoder), swap415/swap910 counts/order identical. Counter swtexalias1051 census part2p8 84/84. Every pass kept.

- Phase1052 local: census part2p8 split, keep passes, NO IPA. Census part2p8 84 split into part2p8 42/42 + part2p9 44/44 before 91, identical counters/order plus split counter, logging only, every pass kept. Counter census2p8split1052 census part2p9 44/44. Every pass kept.


- Phase1053 local: clear-end alias removal, keep passes, NO IPA. Color loop re-aliased clr539.end() into clr_end986 per pass; alias removed exact, clr539.end() direct (erase invalidates only erased element), clear keys/actions/order identical. Counter clrendalias1053 census part2p9 46/46. Every pass kept.

- Phase1054 local: depth-clear-empty alias removal, keep passes, NO IPA. Pass-begin block re-aliased cld539.empty() into cld_empty992 per pass; alias removed exact, cld539.empty() direct (color loop never touches clear_dsv), clear keys/actions/order identical. Counter cldemptyalias1054 census part2p9 48/48. Every pass kept.

- Phase1055 local: load-action alias removal, keep passes, NO IPA. Color loop re-aliased attached_la[i] into la993 per slot/pass; alias removed exact, attached_la[i] direct (unchanged after load-action set), swap415/swap910 counts/store verdicts/order identical. Counter laalias1055 census part2p9 50/50. Every pass kept.

- Phase1056 local: PS-res alias removal, keep passes, NO IPA. Dc-sig block re-aliased c.shader_res_h/c.shader_res into psrh984/psr984 per pass; aliases removed exact, c.shader_res_h/c.shader_res direct (c unchanged in dc-sig block), dc sig/DontCare verdicts/order identical, phase229 guarded. Counter psresalias1056 census part2p9 52/52. Every pass kept.

- Phase1057 local: dc-sets alias removal, keep passes, NO IPA. Dc-verdict miss block re-aliased g561 dc/stencil/depth sig and blacklist sets into dcs980/dcb980/sts980/dps980/dpb980 per pass; aliases removed exact, g561 sets direct (unchanged in verdict block), DontCare verdicts/order identical, phase229 guarded. Counter dcsetsalias1057 census part2p9 54/54. Every pass kept.

- Phase1058 local: RT-res alias removal, keep passes, NO IPA. Pass-begin block re-aliased c.rt_res_h/c.rt_res into rth981/rtr981 per pass; aliases removed exact, c.rt_res_h/c.rt_res direct (c unchanged in ensure_render_encoder), clear keys/depth slot/order identical. Counter rtresalias1058 census part2p9 56/56. Every pass kept.

- Phase1059 local: clear-empty alias removal, keep passes, NO IPA. Pass-begin block re-aliased clr539.empty() into clr_empty990 per pass; alias removed exact, clr539.empty() direct (empty find returns end exact, loop only erases), clear keys/actions/order identical. Counter clremptyalias1059 census part2p9 58/58. Every pass kept.

- Phase1060 local: rtv-limit loop fix, keep passes, NO IPA. Color loop still used rtvlim945 after phase1049 removed its definition, which would break the next Apple build; loop limit expression direct exact (eff const), color loop/attachments/order identical, phase1049 completed. Counter rtvlimfix1060 census part2p9 60/60. Every pass kept.

- Phase1061 local: has-color alias removal, keep passes, NO IPA. Pass census re-aliased ncolor!=0 into hascolor939 per pass; alias removed exact, ncolor!=0 direct (ncolor unchanged after color loop), pass census/atlas/order identical. Counter hascoloralias1061 census part2p9 62/62. Every pass kept.

- Phase1062 local: pass-size alias removal, keep passes, NO IPA. Pass census re-aliased (uint32_t)aw/ah into paw944/pah944 per pass; aliases removed exact, casts direct (aw/ah unchanged after attach loops), size bucket/snapshot/atlas/pixels/order identical. Counter passwhalias1062 census part2p9 64/64. Every pass kept.

- Phase1063 local: pass-atlas alias removal, keep passes, NO IPA. Pass census re-aliased ds-atlas verdict into passatlas956 per pass; alias removed exact, verdict expression direct (ncolor/has_ds/aw/ah unchanged), atlas/small census/order identical. Counter passatlasalias1063 census part2p9 66/66. Every pass kept.

- Phase1064 local: single-sample alias removal, keep passes, NO IPA. Depth block re-aliased tsc450==1 into single932 per pass; alias removed exact, tsc450==1 direct (tsc450 unchanged in depth block), stencil/depth DontCare and store eligibility/order identical, phase229/356 guarded. Counter singlealias1064 census part2p9 68/68. Every pass kept.

- Phase1065 local: dsv-slot alias removal, keep passes, NO IPA. Depth block re-aliased c.rt_res_h[8]==dsv940 into dsvslot928 per pass; alias removed exact, comparison direct (c.rt_res_h[8]/dsv940 unchanged in depth block), clear-key census/order identical. Counter dsvslotalias1065 census part2p9 70/70. Every pass kept.

- Phase1066 local: stencil-flag alias removal, keep passes, NO IPA. Depth block re-aliased (cflags931&2)!=0 into stencilflag953 per pass; alias removed exact, flag expression direct (cflags931 unchanged in depth block), stencil clear/DontCare actions/order identical, phase229/356 guarded. Counter stencilflagalias1066 census part2p9 72/72. Every pass kept.

- Phase1067 local: depth-flag alias removal, keep passes, NO IPA. Depth block re-aliased (cflags931&1)!=0 into depthflag952 per pass; alias removed exact, flag expression direct (cflags931 unchanged in depth block), depth clear/DontCare actions/order identical, phase229/356 guarded. Counter depthflagalias1067 census part2p9 74/74. Every pass kept.

- Phase1068 local: elig alias removal, keep passes, NO IPA. Color store-DontCare block re-aliased !eff.fallback && !(rtv935==g561.swapchain_h) && (tsc450==1) into elig per attachment/pass; alias removed exact, eligibility expression direct into store_dc_attach (eff/rtv935/tsc450 unchanged), store DontCare verdicts/order identical. Counter eligalias1068 census part2p9 76/76. Every pass kept.

- Phase1069 local: hasclr alias removal, keep passes, NO IPA. Depth block re-aliased cl448!=cld_end988 into hasclr936 per pass; alias removed exact, comparison direct (cl448/cld_end988 unchanged until erase, after which verdict unused), clear/DontCare actions/order identical, phase229/356 guarded. Counter hasclralias1069 census part2p9 78/78. Every pass kept.

- Phase1070 local: cflags alias removal, keep passes, NO IPA. Depth block re-aliased pending-clear flags into cflags931 per pass; alias removed exact, flag expression direct (cl448 unchanged until erase, after which flags unused), depth/stencil clear actions/order identical, phase229/356 guarded. Counter cflagsalias1070 census part2p9 80/80. Every pass kept.

- Phase1071 local: dcl alias removal, keep passes, NO IPA. Depth clear block re-aliased cl448->second into dcl983 reference per pass; alias removed exact, cl448->second direct (cl448 unchanged until erase), clear depth/stencil values/order identical, phase229/356 guarded. Counter dclalias1071 census part2p9 82/82. Every pass kept.

- Phase1072 local: clr966 alias removal, keep passes, NO IPA. Color clear block re-aliased cl->second into clr966 reference per attachment/pass; alias removed exact, cl->second direct (cl unchanged until erase), clear colour/order identical. Counter clr966alias1072 census part2p9 84/84. Every pass kept.

- Phase1073 local: rtv935 alias removal, keep passes, NO IPA. Color loop re-aliased eff.rtv[i] into rtv935 per attachment/pass; alias removed exact, eff.rtv[i] direct (eff const, i unchanged in loop body), clear keys/swap415/store eligibility/order identical. Counter rtv935alias1073 census part2p9 86/86. Every pass kept.

- Phase1074 local: dsv940 alias removal, keep passes, NO IPA. Pass-begin block re-aliased eff.dsv into dsv940 per pass; alias removed exact, eff.dsv direct (eff const), clear keys/snapshot/order identical, phase229/356 guarded. Counter dsv940alias1074 census part2p9 88/88. Every pass kept.

- Phase1075 local: att alias removal, keep passes, NO IPA. Color loop re-aliased pd.colorAttachments[i] into att per attachment/pass; alias removed exact, pd.colorAttachments[i] direct (pd/i unchanged in loop body), descriptor/load/store/clear/order identical. Counter attalias1075 census part2p9 90/90. Every pass kept.

- Phase1076 local: census part2p9 split, keep passes, NO IPA. Census part2p9 90 split into part2p9 44/44 + part2p10 48/48 before 91, identical counters/order plus split counter, logging only, every pass kept. Counter census2p9split1076 census part2p10 48/48. Every pass kept.

- Phase1077 local: sb alias removal, keep passes, NO IPA. Stencil DontCare block re-aliased ac4_metal_dattach914_bytes(tw450, th450, 1) into sb per pass; alias removed exact, byte expression direct (tw450/th450 unchanged, pure function), stencil DontCare bytes/actions/order identical, phase229/356 guarded. Counter sbalias1077 census part2p10 50/50. Every pass kept.

- Phase1078 local: dsv-res alias removal, keep passes, NO IPA. Depth block re-aliased slot Res verdict into dsv_res448 per pass; alias removed exact, c.rt_res[8].get()!=nullptr direct at the slot-path replay (only site that read it), clear-key census/actions/order identical, phase229/356 guarded. Counter dsvresalias1078 census part2p10 52/52. Every pass kept.

- Phase1079 local: depth-dc mirror removal, keep passes, NO IPA. Depth block mirrored pddc539 into depthdc997 per pass; mirror removed exact, pddc539 direct (reset false before color loop, set only in depth DontCare branch), depth load/store DontCare actions/order identical, phase229/356 guarded. Counter depthdcalias1079 census part2p10 54/54. Every pass kept.

- Phase1080 local: depth/stencil attachment alias removal, keep passes, NO IPA. Pass-begin block re-aliased pd.depthAttachment/pd.stencilAttachment into da456/sa456 per pass; aliases removed exact, pd.depthAttachment/pd.stencilAttachment direct (pd unchanged in ensure_render_encoder), descriptor/load/store/clear/order identical, phase229/356 guarded. Counter da456alias1080 census part2p10 56/56. Every pass kept.

- Phase1081 local: depth-tex verdict alias removal, keep passes, NO IPA. Depth block re-aliased t!=nil into dt1003 per pass; alias removed exact, t!=nil direct (t nilled exactly where dt1003 was cleared), descriptor/clear/DontCare/order identical, phase229/356 guarded. Counter dt1003alias1081 census part2p10 58/58. Every pass kept.

- Phase1082 local: dc-count verdict alias removal, keep passes, NO IPA. Dc-verdict miss block re-aliased ac4_metal_dccounthot_maybe(1) into dccount1004 per pass; alias removed exact, pure verdict direct (fresh!=0), DontCare verdicts/order identical, phase229 guarded. Counter dccountalias1082 census part2p10 60/60. Every pass kept.

- Phase1083 local: color format alias removal, keep passes, NO IPA. Color loop re-aliased (uint32_t)t.pixelFormat into fmt450 per attachment/pass; alias removed exact, (uint32_t)t.pixelFormat direct (t unchanged in loop body), bpp/renderable verdicts/order identical. Counter fmt450alias1083 census part2p10 62/62. Every pass kept.

- Phase1084 local: dt1003 compile-breaker fix, keep passes, NO IPA. Phase1081 left an invalid identifier in the Apple file (the alias name was substituted into the counter call), which would have broken the next Apple build; restored exact dt1003alias1081 counter call, t!=nil direct unchanged, descriptor/clear/DontCare/order identical, phase229/356 guarded. Counter dt1003fix1084 census part2p10 64/64. Every pass kept.

- Phase1085 local: dead depth/stencil attachment declaration removal, keep passes, NO IPA. Pass-begin still declared da456/sa456 after phase1080 replaced every use with pd.depthAttachment/pd.stencilAttachment direct; dead declarations removed exact, descriptor/load/store/clear/order identical, phase229/356 guarded. Counter da456dead1085 census part2p10 66/66. Every pass kept.

- Phase1086 local: depth format alias removal, keep passes, NO IPA. Depth block re-aliased (t!=nil)?(uint32_t)t.pixelFormat:0 into fmt450 per pass; alias removed exact, expression direct (t unchanged before bpp/depth-format verdicts), bpp/renderable verdicts/order identical, phase229/356 guarded. Counter dfmt450alias1086 census part2p10 68/68. Every pass kept.

- Phase1087 local: color bpp alias removal, keep passes, NO IPA. Color loop re-aliased bpp_for_mtl((uint32_t)t.pixelFormat) into bpp450 per attachment/pass for its single read in the attachment-byte product; alias removed exact, bpp expression direct into ac4_metal_attach913_bytes (t unchanged), attach bytes/census/order identical. Counter cbpp450alias1087 census part2p10 70/70. Every pass kept.

- Phase1088 local: depth fmt450 compile-breaker fix, keep passes, NO IPA. Phase1086 removed the depth fmt450 definition but is_stencil_fmt(fmt450) still used it, which would have broken the next Apple build; format expression direct exact (t non-nil in block), stencil verdict/order identical, phase229/356 guarded. Counter fmt450fix1088 census part2p10 72/72. Every pass kept.

- Phase1089 local: depth bpp alias removal, keep passes, NO IPA. Depth block re-aliased bpp_for_mtl(format) into bpp450 per pass for its single read in the depth attachment-byte product; alias removed exact, bpp expression direct into ac4_metal_dattach914_bytes (t unchanged), attach bytes/census/order identical. Counter dbpp450alias1089 census part2p10 74/74. Every pass kept.

- Phase1090 local: color clear Res alias removal, keep passes, NO IPA. Color loop re-aliased c.rt_res[i].get() into rr448 per attachment/pass; alias removed exact, slot Res direct at clear-key census and clear_key_of_res (slot unchanged), clear keys/actions/order identical. Counter crr448alias1090 census part2p10 76/76. Every pass kept.

- Phase1091 local: depth clear Res alias removal, keep passes, NO IPA. Depth block re-aliased c.rt_res[8].get() into rr448 per pass; alias removed exact, slot Res direct at clear-key census and clear_key_of_res (slot unchanged), clear keys/actions/order identical, phase229/356 guarded. Counter drr448alias1091 census part2p10 78/78. Every pass kept.

- Phase1092 local: color MSAA bytes alias removal, keep passes, NO IPA. Color loop re-aliased ac4_metal_attachmsaa925_bytes(ab913, tsc450) into abs925 per attachment/pass; alias removed exact, pure byte expression direct at store/attach verdicts (ab913/tsc450 unchanged), attach bytes/census/order identical. Counter abs925alias1092 census part2p10 80/80. Every pass kept.

- Phase1093 local: depth MSAA bytes alias removal, keep passes, NO IPA. Depth block re-aliased ac4_metal_dattachmsaa926_bytes(db914, tsc450) into dbs926 per pass; alias removed exact, pure byte expression direct at attach verdicts (db914/tsc450 unchanged), attach bytes/census/order identical, phase229/356 guarded. Counter dbs926alias1093 census part2p10 82/82. Every pass kept.

- Phase1094 local: color tex size alias removal, keep passes, NO IPA. Color loop re-aliased t.width/t.height into tw450/th450 per attachment/pass; aliases removed exact, t.width/t.height direct (t unchanged in loop body), size verdicts/attach bytes/order identical. Counter ctwthalias1094 census part2p10 84/84. Every pass kept.

- Phase1095 local: color sample-count alias removal, keep passes, NO IPA. Color loop re-aliased t.sampleCount into tsc450 per attachment/pass; alias removed exact, t.sampleCount direct (t unchanged in loop body), sample/MSAA/store eligibility/order identical. Counter ctscalias1095 census part2p10 86/86. Every pass kept.

- Phase1096 local: census part2p10 split, keep passes, NO IPA. Census part2p10 86 split first, before 91, into part2p10 42/42 + part2p11 46/46, identical counters/order plus split counter pair in part2p11, logging only. Counter census2p10split1096 census part2p10 42/42 + part2p11 46/46. Every pass kept.

- Phase1097 local: depth tex size alias removal, keep passes, NO IPA. Depth block re-aliased conditional t.width/t.height into tw450/th450 per pass; aliases removed exact, conditional size direct (t unchanged in depth block), size verdicts/attach bytes/order identical, phase229/356 guarded. Counter dtwthalias1097 census part2p11 48/48. Every pass kept.

- Phase1098 local: depth sample-count alias removal, keep passes, NO IPA. Depth block re-aliased conditional t.sampleCount into tsc450 per pass; alias removed exact, conditional sampleCount direct (t unchanged in depth block), sample/MSAA/DontCare eligibility/order identical, phase229/356 guarded. Counter dtscalias1098 census part2p11 50/50. Every pass kept.

- Phase1099 local: depth clear-end alias removal, keep passes, NO IPA. Depth block re-aliased cld539.end() into cld_end988 per pass; alias removed exact, cld539.end() direct (erase invalidates only the erased element), clear keys/actions/order identical, phase229/356 guarded. Counter cldendalias1099 census part2p11 52/52. Every pass kept.

- Phase1100 local: tex-read gen alias removal, keep passes, NO IPA. Tex-read note re-aliased g575.store_track_gen into gen482 per call; alias removed exact, g575.store_track_gen direct (unchanged in the note path), cache verdict/order identical, phase229 guarded. Counter gen482alias1100 census part2p11 54/54. Every pass kept.

- Phase1101 local: store-DontCare tex shape alias removal, keep passes, NO IPA. Store-DontCare attach re-aliased t.width/t.height/t.pixelFormat into t_w453/t_h453/t_fmt453 per pass; aliases removed exact, shape properties direct (t unchanged in attach), shape verdict/DontCare actions/order identical, phase229/356 guarded. Counter tshape453alias1101 census part2p11 56/56. Every pass kept.

- Phase1102 local: CB-latest ring alias removal, keep passes, NO IPA. CB-latest re-aliased b.ring_valid/b.ring/b.ring_off into b_ring_valid492/b_ring492/b_ring_off492 per draw; aliases removed exact, bind fields direct (b unchanged in cb_latest), stale verdict/offset/order identical. Counter cbring492alias1102 census part2p11 58/58. Every pass kept.

- Phase1103 local: CB-latest res ring alias removal, keep passes, NO IPA. CB-latest re-aliased r?r->ring_buf:nil into r_ring_buf492 per draw; alias removed exact, conditional ring buffer direct (r unchanged in cb_latest), stale verdict/return/order identical. Counter rring492alias1103 census part2p11 60/60. Every pass kept.

- Phase1104 local: store-DontCare pend/read alias removal, keep passes, NO IPA. Store-DontCare re-aliased tr.pending/tr.read into pend482/read482 per pass; aliases removed exact, tr.pending/tr.read direct (unchanged until pending reset after verdicts), wasted/learned/DontCare verdicts/order identical, phase229 guarded. Counter pendread482alias1104 census part2p11 62/62. Every pass kept.

- Phase1105 local: pass-matches tex row alias removal, keep passes, NO IPA. Pass-matches re-aliased e.tex/g561.pass_tex into et482/pt482 per pass; aliases removed exact, e.tex/g561.pass_tex direct (unchanged in match loop), identity verdict/order identical. Counter etpt482alias1105 census part2p11 64/64. Every pass kept.

- Phase1106 local: overflow-bind gen alias removal, keep passes, NO IPA. Overflow-bind re-aliased g569.ovf_membership_gen/commit_seq_next into mgen486/csn486 per bind; aliases removed exact, generation fields direct (unchanged in note path), cache verdict/chunk gen/order identical. Counter ovfgen486alias1106 census part2p11 66/66. Every pass kept.

- Phase1107 local: CB-bind row alias removal, keep passes, NO IPA. CB-bind re-aliased c.cb[stage] into cb_row487 per draw; alias removed exact, c.cb[stage] direct (c unchanged in bind loop), slot binds/order identical. Counter cbrow487alias1107 census part2p11 68/68. Every pass kept.

- Phase1108 local: SRV tex-mask alias removal, keep passes, NO IPA. Bind-SRV re-aliased parsed slot_tex_mask into tex_mask487 per draw; alias removed exact, mask expression direct (parsed/sh unchanged in bind loop, short-circuit order identical), srv/want-tex verdicts/order identical. Counter texmask487alias1108 census part2p11 70/70. Every pass kept.

- Phase1109 local: SRV buf-mask alias removal, keep passes, NO IPA. Bind-SRV re-aliased parsed slot_buf_mask into buf_mask487 per draw; alias removed exact, mask expression direct (parsed/sh unchanged in bind loop, short-circuit order identical), srv/want-buf verdicts/order identical. Counter bufmask487alias1109 census part2p11 72/72. Every pass kept.

- Phase1110 local: Sampler mask alias removal, keep passes, NO IPA. Bind-sampler re-aliased parsed slot_samp_mask into samp_mask487 per draw; alias removed exact, mask expression direct (parsed/sh unchanged in bind loop), sampler slot iteration/order identical. Counter sampmask487alias1110 census part2p11 74/74. Every pass kept.

- Phase1111 local: Shader-placeholder alias removal, keep passes, NO IPA. Bind-SRV/sampler re-aliased sh placeholder verdict into sh_ph487 per draw; alias removed exact, verdict expression direct (sh unchanged in bind loops), wrong-class/cmp-owned verdicts/order identical. Counter shph487alias1111 census part2p11 76/76. Every pass kept.

- Phase1112 local: Placeholder-tex alias removal, keep passes, NO IPA. Bind-SRV re-aliased g575.placeholder_tex into ph_tex487 per draw; alias removed exact, placeholder direct (set only at init, unchanged in bind loop), placeholder srv binds/order identical. Counter phtex487alias1112 census part2p11 78/78. Every pass kept.

- Phase1113 local: Placeholder-buf alias removal, keep passes, NO IPA. Bind-SRV re-aliased g575.placeholder_buf into ph_buf487 per draw; alias removed exact, placeholder direct (set only at init, unchanged in bind loop), placeholder buf binds/order identical. Counter phbuf487alias1113 census part2p11 80/80. Every pass kept.

- Phase1114 local: Placeholder-cmp-sampler alias removal, keep passes, NO IPA. Bind-sampler re-aliased g575.placeholder_cmp_sampler into ph_cmp487 per draw; alias removed exact, placeholder direct (set only at init, unchanged in bind loop), cmp-owned verdict/order identical. Counter phcmp487alias1114 census part2p11 82/82. Every pass kept.

- Phase1115 local: Default-sampler alias removal, keep passes, NO IPA. Bind-sampler re-aliased g575.default_sampler into def_samp487 per draw; alias removed exact, sampler direct (set only at init, unchanged in bind loop), sampler binds/order identical. Counter defsamp487alias1115 census part2p11 84/84. Every pass kept.

- Phase1116 local: census part2p11 split, keep passes, NO IPA. Census part2p11 84 split into part2p11 42/42 + part2p12 44/44 before 91, identical counters/order plus split counter, logging only. Counter census2p11split1116 census part2p12 44/44. Every pass kept.

- Phase1117 local: Tex-format alias removal, keep passes, NO IPA. Bind-SRV wrong-class block re-aliased conditional t.pixelFormat into t_fmt453 per slot; alias removed exact, conditional format direct at is_depth_fmt (t unchanged, short-circuit order identical), wrong-class verdict/order identical. Counter tfmt453alias1117 census part2p12 46/46. Every pass kept.

- Phase1118 local: Cmp-owned alias removal, keep passes, NO IPA. Bind-sampler re-aliased cmp-owned verdict into cmp_owned per slot; alias removed exact, verdict expression direct in continue check (sh/s/placeholder unchanged), cmp-owned skip/order identical. Counter cmpownedalias1118 census part2p12 48/48. Every pass kept.

- Phase1119 local: Sampler-state alias removal, keep passes, NO IPA. Bind-sampler re-aliased chosen sampler into ss per slot; alias removed exact, sampler expression direct at nil check and bind (s/default unchanged), sampler binds/order identical. Counter ssalias1119 census part2p12 50/50. Every pass kept.

- Phase1120 local: Parsed alias removal, keep passes, NO IPA. Bind-SRV/sampler re-aliased sh&&slots_parsed into parsed per call; alias removed exact, expression direct at mask/want verdicts (sh unchanged, slots_parsed set only at shader load), srv/sampler masks and binds/order identical. Counter parsedalias1120 census part2p12 52/52. Every pass kept.

- Phase1121 local: Want-tex alias removal, keep passes, NO IPA. Bind-SRV re-aliased want-tex verdict into want_tex per slot; alias removed exact, verdict expression direct at tex bind check (sh/slot unchanged across srv_tex_buf), tex/placeholder binds/order identical. Counter wanttexalias1121 census part2p12 54/54. Every pass kept.

- Phase1122 local: Want-buf alias removal, keep passes, NO IPA. Bind-SRV re-aliased want-buf verdict into want_buf per slot; alias removed exact, verdict expression direct at srv_tex_buf and buf bind check (sh/slot unchanged), buf/placeholder binds/order identical. Counter wantbufalias1122 census part2p12 56/56. Every pass kept.

- Phase1123 local: Tex-type alias removal, keep passes, NO IPA. Bind-SRV wrong-class block re-aliased conditional t.textureType into t_ty453 per slot; alias removed exact, conditional type direct at class verdicts (t/cmask unchanged), wrong-class verdict/order identical. Counter tty453alias1123 census part2p12 58/58. Every pass kept.

- Phase1124 local: SRV-lens-mask alias removal, keep passes, NO IPA. Fill-buf-lens re-aliased buf_mask>>16 into srv_lens_mask488 per draw; alias removed exact, shifted mask direct (buf_mask unchanged), lens slots/order identical. Counter srvlensmask488alias1124 census part2p12 60/60. Every pass kept.

- Phase1125 local: UAV-lens-mask alias removal, keep passes, NO IPA. Fill-buf-lens re-aliased buf_mask>>24 into uav_lens_mask488 per draw; alias removed exact, shifted mask direct (buf_mask unchanged), lens slots/order identical. Counter uavlensmask488alias1125 census part2p12 62/62. Every pass kept.

- Phase1126 local: SRV-row alias removal, keep passes, NO IPA. Fill-buf-lens re-aliased c.srv[stage] into srv_row488 per draw; alias removed exact, row direct (stage/handles unchanged in lens loop), lens slots/order identical. Counter srvrow488alias1126 census part2p12 64/64. Every pass kept.

- Phase1127 local: Guard-raw-slot alias removal, keep passes, NO IPA. Layout-guard cache re-aliased clamped e.slot into raw per element; alias removed exact, clamped slot direct (e unchanged), guard need/step/order identical. Counter guardrawalias1127 census part2p12 66/66. Every pass kept.

- Phase1128 local: Vdesc488 alias removal, keep passes, NO IPA. View-num-stride re-aliased r->vdesc.b/a into num488/first488 per call; aliases removed exact, vdesc fields direct (r unchanged before owner resolve), num/first/stride/order identical. Counter vdesc488alias1128 census part2p12 68/68. Every pass kept.

- Phase1129 local: Stride488 alias removal, keep passes, NO IPA. View-num-stride re-aliased owner stride into stride488 per call; alias removed exact, conditional stride direct (o unchanged), stride/bpp fallback/order identical. Counter stride488alias1129 census part2p12 70/70. Every pass kept.

- Phase1130 local: Lens-h alias removal, keep passes, NO IPA. Fill-buf-lens re-aliased c.srv[stage][slot] into h per slot; alias removed exact, srv handle direct (srv_res_of mutates only cache, handle unchanged), lens slots/order identical. Counter lenshalias1130 census part2p12 72/72. Every pass kept.

- Phase1131 local: Guard-slot alias removal, keep passes, NO IPA. Layout-guard cache re-aliased ac4_metal_guard_slot(e.slot) into slot per element; alias removed exact, pure guard-slot direct (e unchanged), guard need/step/order identical. Counter guardslotalias1131 census part2p12 74/74. Every pass kept.

- Phase1132 local: Ty alias removal, keep passes, NO IPA. Tex-class re-aliased t.textureType into ty per call; alias removed exact, textureType direct (t unchanged), class verdict/order identical. Counter tyalias1132 census part2p12 76/76. Every pass kept.

- Phase1133 local: Guard-bytes alias removal, keep passes, NO IPA. Layout-guard cache re-aliased vertex-format bytes into bytes per element; alias removed exact, pure bytes expression with 16 fallback direct (e unchanged), guard end/order identical. Counter guardbytesalias1133 census part2p12 78/78. Every pass kept.

- Phase1134 local: Guard-abytes alias removal, keep passes, NO IPA. Layout-guard cache re-aliased dxgi vertex bytes into abytes per element; alias removed exact, pure abytes expression with 16 fallback direct (e unchanged), append-next/order identical. Counter guardabytesalias1134 census part2p12 80/80. Every pass kept.

- Phase1135 local: View-len alias removal, keep passes, NO IPA. View-len-from-res re-aliased ac4_metal_view_len_bytes result into len per call; alias removed exact, pure len expression direct (gl/off/num/stride unchanged), clamp census/return/order identical. Counter viewlenalias1135 census part2p12 82/82. Every pass kept.

- Phase1136 local: View-len-clamped alias removal, keep passes, NO IPA. View-len-clamped re-aliased ac4_metal_view_len_bytes result into len per call; alias removed exact, pure len expression direct (gl/off/num/stride unchanged), clamp census/return/order identical. Counter viewlenclampalias1136 census part2p12 84/84. Every pass kept.

- Phase1137 local: Fx-att-width alias removal, keep passes, NO IPA. Apply-render-state re-aliased conditional fx_att.width into fx_att_w452 per draw; alias removed exact, conditional width direct at all plan/viewport/scissor sites (fx_att unchanged in block), verdicts/order identical. Counter fxattwalias1137 census part2p12 86/86. Every pass kept.

- Phase1138 local: Fx-att-height alias removal, keep passes, NO IPA. Apply-render-state re-aliased conditional fx_att.height into fx_att_h452 per draw; alias removed exact, conditional height direct at all plan/viewport/scissor sites (fx_att unchanged in block), verdicts/order identical. Counter fxatthalias1138 census part2p12 88/88. Every pass kept.

- Phase1139 local: Sample-mask-class alias removal, keep passes, NO IPA. Apply-render-state re-aliased ac4_metal_sample_mask_class result into smc per draw; alias removed exact, pure class expression direct (c.sample_mask unchanged), nonfull/zero census/order identical. Counter smcalias1139 census part2p12 90/90. Every pass kept.

- Phase1140 local: census part2p12 split, keep passes, NO IPA. Census part2p12 90 split into part2p12 42/42 + part2p13 50/50 before 91, identical counters/order plus split counter, logging only. Counter census2p12split1140 census part2p13 50/50. Every pass kept.

- Phase1141 local: Ph400-same alias removal, keep passes, NO IPA. Placeholder-14/15 re-aliased ph400_same verdict per draw; alias removed exact, verdict expression direct into ph1415 plan hit (inputs unchanged before the call, loop mutation untouched), placeholder binds/order identical. Counter ph400samealias1141 census part2p13 52/52. Every pass kept.

- Phase1142 local: Fx-att-same alias removal, keep passes, NO IPA. Apply-render-state re-aliased fx_att_same verdict per draw; alias removed exact, verdict expression direct into fx gen hit (plan/attachment unchanged before the call), fixed-state verdicts/order identical. Counter fxattsamealias1142 census part2p13 54/54. Every pass kept.

- Phase1143 local: Fx-gen-hit alias removal, keep passes, NO IPA. Apply-render-state re-aliased fx_gen_hit verdict per draw; alias removed exact, pure gen-hit expression direct at skip census and fx_same (inputs unchanged between sites, short-circuit order identical), fixed-state verdicts/order identical. Counter fxgenhitalias1143 census part2p13 56/56. Every pass kept.

- Phase1144 local: Fx-same alias removal, keep passes, NO IPA. Apply-render-state re-aliased fx_same verdict per draw; alias removed exact, verdict expression direct into fx plan hit (inputs unchanged, short-circuit order identical), fixed-state verdicts/order identical. Counter fxsamealias1144 census part2p13 58/58. Every pass kept.

- Phase1145 local: Depth-state alias removal, keep passes, NO IPA. Apply-render-state re-aliased chosen depth-stencil state into ds per draw; alias removed exact, state expression direct at compare/assign/bind (depth unchanged), depth binds/order identical. Counter dsalias1145 census part2p13 60/60. Every pass kept.

- Phase1146 local: Cull-mode alias removal, keep passes, NO IPA. Apply-render-state re-aliased cull mode into cull per draw; alias removed exact, cull expression direct at compare/assign/bind (rp unchanged), raster binds/order identical. Counter cullalias1146 census part2p13 62/62. Every pass kept.

- Phase1147 local: Winding alias removal, keep passes, NO IPA. Apply-render-state re-aliased winding into wind per draw; alias removed exact, winding expression direct at compare/assign/bind (rp unchanged), raster binds/order identical. Counter windalias1147 census part2p13 64/64. Every pass kept.

- Phase1148 local: Fill-mode alias removal, keep passes, NO IPA. Apply-render-state re-aliased fill mode into fill per draw; alias removed exact, fill expression direct at compare/assign/bind (rp unchanged), raster binds/order identical. Counter fillalias1148 census part2p13 66/66. Every pass kept.

- Phase1149 local: Depth-bias alias removal, keep passes, NO IPA. Apply-render-state re-aliased depth-bias/slope/clamp into db/sl/dc per draw; aliases removed exact, finite_or expressions direct at census/compare/assign/bind (rp unchanged, finite_or pure), depth-bias binds/order identical. Counter dbiasalias1149 census part2p13 68/68. Every pass kept.

- Phase1150 local: Viewport att0 alias removal, keep passes, NO IPA. Apply-render-state re-aliased eff_first_tex(eff_in) into att0 per draw; alias removed exact, pure eff_first_tex direct at viewport/scissor-off verdicts (eff_in unchanged in block), viewport/scissor binds/order identical. Counter att0alias1150 census part2p13 70/70. Every pass kept.

- Phase1151 local: Scissor rt0 alias removal, keep passes, NO IPA. Apply-render-state re-aliased eff_first_tex(eff) into rt0 per scissor draw; alias removed exact, pure eff_first_tex direct at scissor-clip verdict (eff const), scissor binds/order identical. Counter rt0alias1151 census part2p13 72/72. Every pass kept.

- Phase1152 local: Scissor eff alias removal, keep passes, NO IPA. Apply-render-state re-aliased eff_in into eff per scissor draw; alias removed exact, eff_in direct at scissor-clip verdict (eff_in const ref), scissor binds/order identical. Counter effalias1152 census part2p13 74/74. Every pass kept.

- Phase1153 local: Depth Res alias removal, keep passes, NO IPA. Apply-render-state re-aliased *depth_p into depth per draw; alias removed exact, (*depth_p) direct at stencil/depth-used/depth-state verdicts (depth_p unchanged in block), depth binds/order identical, phase356 guarded. Counter depthalias1153 census part2p13 76/76. Every pass kept.

- Phase1154 local: Raster Res alias removal, keep passes, NO IPA. Apply-render-state re-aliased *raster_p into raster per draw; alias removed exact, (*raster_p) direct at raster-parsed verdict (raster_p unchanged), raster binds/order identical. Counter rasteralias1154 census part2p13 78/78. Every pass kept.

- Phase1155 local: Raster-parsed alias removal, keep passes, NO IPA. Apply-render-state re-copied raster-parsed into rp per draw; alias removed exact, conditional parsed expression direct at depth-clip/cull/winding/fill/depth-bias/scissor verdicts (raster Res unchanged in block), raster/scissor binds/order identical. Counter rpalias1155 census part2p13 80/80. Every pass kept.

- Phase1156 local: Bind-plan stages alias removal, keep passes, NO IPA. Bind-plan hash re-aliased stage array into stages per draw; alias removed exact, conditional stage direct in hash loop (si unchanged), hash/bind-plan verdicts/order identical. Counter stagesalias1156 census part2p13 82/82. Every pass kept.

- Phase1157 local: CB stages alias removal, keep passes, NO IPA. CB bind re-aliased stage array into cb_stages per draw; alias removed exact, conditional stage direct at CB row sites (si unchanged), CB binds/order identical. Counter cbstagesalias1157 census part2p13 84/84. Every pass kept.

- Phase1158 local: SRV shader alias removal, keep passes, NO IPA. SRV/sampler bind re-aliased vsh_in/psh_in into vsh/psh per draw; aliases removed exact, inputs direct (unchanged in block), SRV/sampler binds/order identical. Counter vshpshalias1158 census part2p13 86/86. Every pass kept.

- Phase1159 local: Placeholder vertex alias removal, keep passes, NO IPA. Placeholder loop re-aliased stage_i==0 into vertex per draw; alias removed exact, expression direct at placeholder/lens sites (stage_i unchanged), placeholder binds/order identical. Counter vertexalias1159 census part2p13 88/88. Every pass kept.

- Phase1160 local: census part2p13 split, keep passes, NO IPA. Census part2p13 split first, before 91: part2p13 88 split into part2p13 42/42 + part2p14 48/48, identical counters/order plus split counter pair in part2p14, logging only. Counter census2p13split1160 census part2p14 48/48. Every pass kept.

- Phase1161 local: Placeholder stage alias removal, keep passes, NO IPA. Placeholder loop re-aliased stage_i conditional into stage per draw; alias removed exact, conditional direct at srv/sampler/lens sites (stage_i unchanged), placeholder binds/order identical. Counter stagealias1161 census part2p14 50/50. Every pass kept.

- Phase1162 local: Depth placeholder format alias removal, keep passes, NO IPA. Depth placeholder loop re-aliased conditional t.pixelFormat into t_fmt453 per slot; alias removed exact, conditional direct at depth-format verdict and log (t unchanged), placeholder binds/order identical. Counter dtfmt453alias1162 census part2p14 52/52. Every pass kept.

- Phase1163 local: Tex3d placeholder type alias removal, keep passes, NO IPA. Tex3d placeholder loop re-aliased conditional t.textureType into t_ty453 per slot; alias removed exact, conditional direct at class verdict and log (t unchanged), placeholder binds/order identical. Counter tty453alias1163 census part2p14 54/54. Every pass kept.

- Phase1164 local: Placeholder shader alias removal, keep passes, NO IPA. Placeholder loop re-aliased stage_i conditional shader into sh per stage; alias removed exact, conditional direct at placeholder/depth/cmp/tex3d/class/lens sites (stage_i/vsh_in/psh_in unchanged), placeholder binds/order identical. Counter shalias1164 census part2p14 56/56. Every pass kept.

- Phase1165 local: Lens index alias removal, keep passes, NO IPA. Placeholder lens block re-aliased stage index conditional into li per stage; alias removed exact, conditional direct at lens-cache valid/compare/copy sites (stage_i unchanged), lens binds/order identical. Counter lialias1165 census part2p14 58/58. Every pass kept.

- Phase1166 local: PS UAV shader alias removal, keep passes, NO IPA. PS UAV block re-aliased psh_in into psh per draw; alias removed exact, psh_in direct at UAV gen/plan/placeholder/class sites (psh_in unchanged), UAV binds/order identical. Counter pshalias1166 census part2p14 60/60. Every pass kept.

- Phase1167 local: PS UAV parsed alias removal, keep passes, NO IPA. PS UAV loop re-aliased parsed verdict into parsed per slot; alias removed exact, verdict expression direct at placeholder tex/buf sites (psh_in unchanged, slots_parsed set only at shader load), UAV placeholder binds/order identical. Counter parsedalias1167 census part2p14 62/62. Every pass kept.
- Hamza 2026-12-30 03:42 UTC "New ipa": private test 1.27/127 from phase1167 exactly (c05f08b), labelled private test NOT proven working, keep every pass, guard phase229/swap910/911/all fixes, census parts <=91 audit exact, part2p14 62/62.

- Phase1168 local: Typed UAV shader alias removal, keep passes, NO IPA. PS typed-UAV block re-aliased psh_in into sh per draw; alias removed exact, psh_in direct at placeholder/class slot sites (psh_in unchanged), UAV placeholder binds/order identical. Counter uavshalias1168 census part2p14 64/64. Every pass kept.

- Phase1169 local: VB used-mask alias removal, keep passes, NO IPA. VB plan block re-aliased layout guard used-mask into used380 per draw; alias removed exact, conditional mask direct at plan compare/store sites (layout380 unchanged after guard-cache ensure), VB binds/order identical. Counter used380alias1169 census part2p14 66/66. Every pass kept.

- Phase1170 local: VB gen-hit alias removal, keep passes, NO IPA. VB plan block re-aliased gen-hit verdict into vb_gen_hit per draw; alias removed exact, pure verdict expression direct at skip/miss/same sites (inputs unchanged, short-circuit order identical), VB binds/order identical. Counter vbgenhitalias1170 census part2p14 68/68. Every pass kept.

- Phase1171 local: VB compare res alias removal, keep passes, NO IPA. VB plan compare loop re-aliased c.vb[s380].res into vr380 per slot; alias removed exact, res direct at plan res/ring-offset compare sites (slot unchanged in loop), VB binds/order identical. Counter vr380alias1171 census part2p14 70/70. Every pass kept.

- Phase1172 local: VB gen-hit compile fix, keep passes, NO IPA. Phase1170 removed the vb_gen_hit definition but the VB compare-loop guard still used it, which would have broken the next Apple build; pure gen-hit expression direct exact at that guard (inputs unchanged), completing phase1170, VB binds/order identical. Counter vbgenhitfix1172 census part2p14 72/72. Every pass kept.

- Phase1173 local: VB bind res alias removal, keep passes, NO IPA. VB bind loop re-aliased c.vb[slot].res into vr per slot; alias removed exact, res direct at ring/cached/owner verdict sites (slot unchanged in loop, c.vb unchanged), VB binds/order identical. Counter vralias1173 census part2p14 74/74. Every pass kept.

- Phase1174 local: Pipeline VS alias removal, keep passes, NO IPA. Pipeline-for-ctx re-aliased vs_in into vs per draw; alias removed exact, vs_in direct at plan/fn/key/render sites (vs_in unchanged in function), pipeline/order identical. Counter vsalias1174 census part2p14 76/76. Every pass kept.

- Phase1175 local: Pipeline PS alias removal, keep passes, NO IPA. Pipeline-for-ctx re-aliased ps_in into ps per draw; alias removed exact, ps_in direct at plan/fn/key/render sites (ps_in unchanged in function), pipeline/order identical. Counter psalias1175 census part2p14 78/78. Every pass kept.

- Phase1176 local: Pipeline layout alias removal, keep passes, NO IPA. Pipeline-for-ctx re-aliased *layout_p into layout per draw; alias removed exact, (*layout_p) direct at key/elems/hash/need/render sites (layout_p unchanged after slot resolve), pipeline/order identical. Counter layoutalias1176 census part2p14 80/80. Every pass kept.

- Phase1177 local: Pipeline layout compile fix, keep passes, NO IPA. Phase1176 word-replace also hit c.layout member accesses, which would have broken the next Apple build; c.layout direct exact at plan/pso/resolve sites, completing phase1176, pipeline/order identical. Counter layoutfix1177 census part2p14 82/82. Every pass kept.

- Phase1178 local: Pipeline eff alias removal, keep passes, NO IPA. Pipeline-for-ctx re-aliased eff_in into eff per draw; alias removed exact, eff_in direct at nrtv/tex/dsv/ds_tex sites (eff_in const, local eff[16] array untouched), pipeline/order identical. Counter effalias1178 census part2p14 84/84. Every pass kept.

- Phase1179 local: Pipeline blend alias removal, keep passes, NO IPA. Pipeline-for-ctx re-aliased *blend_p into blend per draw; alias removed exact, (*blend_p) direct at eff-hit/hash/fill/render sites (blend_p unchanged after slot resolve, c.blend/member blend untouched), pipeline/order identical. Counter blendalias1179 census part2p14 86/86. Every pass kept.

- Phase1180 local: Pipeline need alias removal, keep passes, NO IPA. Pipeline-for-ctx re-aliased (*layout_p)->layout_need into need per draw; alias removed exact, layout_need direct at stride/eff sites (layout_p unchanged), pipeline/order identical. Counter needalias1180 census part2p14 88/88. Every pass kept.

- Phase1181 local: Pipeline tex shape alias removal, keep passes, NO IPA. Pipeline color loop re-aliased t.width/height/sampleCount into tw454/th454/tsc454 per slot; aliases removed exact, properties direct (t unchanged in loop, depth tsc454 untouched), pipeline/order identical. Counter pipetexalias1181 census part2p14 90/90. Every pass kept.

- Phase1182 local: census part2p14 split, keep passes, NO IPA. Census part2p14 split first, before 91: part2p14 90 split into part2p14 46/46 + part2p15 46/46, identical counters/order plus split counter pair in part2p15, logging only. Counter census2p14split1182 census part2p15 46/46. Every pass kept.

- Phase1183 local: Pipeline depth sample alias removal, keep passes, NO IPA. Pipeline depth block re-aliased t.sampleCount into tsc454 per draw; alias removed exact, property direct (t unchanged in depth block), pipeline/order identical. Counter pipedtscalias1183 census part2p15 48/48. Every pass kept.

- Phase1184 local: Pipeline color format alias removal, keep passes, NO IPA. Pipeline color loop re-aliased conditional t.pixelFormat into t_fmt454 per slot; alias removed exact, format direct at color verdict and key (t non-nil at key site), pipeline/order identical. Counter pipefmtalias1184 census part2p15 50/50. Every pass kept.

- Phase1185 local: Pipeline depth format alias removal, keep passes, NO IPA. Pipeline depth block re-aliased conditional t.pixelFormat into t_fmt454 per draw; alias removed exact, format direct at depth verdict and key (t non-nil at key site), pipeline/order identical. Counter pipedfmtalias1185 census part2p15 52/52. Every pass kept.

- Phase1186 local: Pipeline stride alias removal, keep passes, NO IPA. Pipeline eff loop re-aliased stride-or-need into st per slot; alias removed exact, expression direct in eff stride verdict (vl.strides/layout_need unchanged in loop), pipeline/order identical. Counter pipestalias1186 census part2p15 54/54. Every pass kept.

- Phase1187 local: Pipeline layout slot alias removal, keep passes, NO IPA. Pipeline layout-need loop re-aliased clamped e.slot into slot per elem; alias removed exact, clamped slot direct at layout_need read/write sites (e unchanged in loop), pipeline/order identical. Counter pipeslotalias1187 census part2p15 56/56. Every pass kept.

- Phase1188 local: Pipeline color tex alias removal, keep passes, NO IPA. Pipeline color loop re-aliased eff_in.tex[i] into t per slot; alias removed exact, eff_in.tex[i] direct at format/size/sample/key sites (eff_in const, i unchanged in loop), pipeline/order identical. Counter pipecolortexalias1188 census part2p15 58/58. Every pass kept.

- Phase1189 local: Pipeline depth tex alias removal, keep passes, NO IPA. Pipeline depth block re-aliased eff_in.ds_tex into t per draw; alias removed exact, eff_in.ds_tex direct at format/size/sample/key sites (eff_in const, ds_tex unchanged in block), pipeline/order identical. Counter pipedepthtexalias1189 census part2p15 60/60. Every pass kept.

- Phase1190 local: Record log alias removal, keep passes, NO IPA. record() re-aliased c.log into log501 per command; alias removed exact, c.log direct at size/clear/emplace/push sites (c unchanged in record), command/order identical. Counter logalias1190 census part2p15 62/62. Every pass kept.

- Phase1191 local: Pass-draw index alias removal, keep passes, NO IPA. note_pass_draw re-aliased verts*instances into idx482 per draw; alias removed exact, product direct at census/geo/indices sites (params unchanged), census/order identical. Counter idx482alias1191 census part2p15 64/64. Every pass kept.

- Phase1192 local: Pass size alias removal, keep passes, NO IPA. note_pass_draw re-aliased pass_w/pass_h into pw482/ph482 per first draw; aliases removed exact, g560.pass_w/pass_h direct at vp/scissor-full sites (pass size unchanged in block), census/order identical. Counter passwhalias1192 census part2p15 66/66. Every pass kept.

- Phase1193 local: Pass scissor alias removal, keep passes, NO IPA. note_pass_draw re-aliased raster scissor verdict into scissor per first draw; alias removed exact, verdict expression direct at scissor-full site (raster unchanged in block), census/order identical. Counter scissoralias1193 census part2p15 68/68. Every pass kept.

- Phase1194 local: Scene index alias removal, keep passes, NO IPA. note_scene_draw re-aliased verts*instances into idx per draw; alias removed exact, product direct at class/PS-index sites (params unchanged), census/order identical. Counter sceneidxalias1194 census part2p15 70/70. Every pass kept.

- Phase1195 local: Scene outputs alias removal, keep passes, NO IPA. note_scene_draw re-aliased PS color_outputs into outs per draw; alias removed exact, conditional expression direct at output/MRT sites (p482 unchanged), census/order identical. Counter outsalias1195 census part2p15 72/72. Every pass kept.

- Phase1196 local: Scene PS fnv alias removal, keep passes, NO IPA. note_scene_draw re-aliased PS fnv into pfnv482 per draw; alias removed exact, conditional expression direct at census-cache sites (p482 unchanged), census/order identical. Counter pfnvalias1196 census part2p15 74/74. Every pass kept.

- Phase1197 local: Quad pixels alias removal, keep passes, NO IPA. note_scene_draw re-aliased quad tex width*height into pix per quad draw; alias removed exact, product direct at quad/PS-pixel sites (qt unchanged), census/order identical. Counter pixalias1197 census part2p15 76/76. Every pass kept.

- Phase1198 local: Depth words alias removal, keep passes, NO IPA. note_scene_draw re-aliased depth words/defaults into den/dwr per draw; aliases removed exact, conditional expressions direct at depth-class site (depth unchanged), census/order identical. Counter dendwralias1198 census part2p15 78/78. Every pass kept.

- Phase1199 local: Quad tex alias removal, keep passes, NO IPA. note_scene_draw re-aliased eff_first_tex(eff) into qt per quad draw; alias removed exact, pure eff_first_tex(eff) direct at nil/size sites (eff const), census/order identical. Counter qtalias1199 census part2p15 80/80. Every pass kept.

- Phase1200 local: Guard cap alias removal, keep passes, NO IPA. fetch_oob_guard re-aliased guard_plan_cap_v into cap385 per plan-hit draw; alias removed exact, g557.guard_plan_cap_v direct at OOB/excess/log sites (cap unchanged in block), guard/order identical. Counter cap385alias1200 census part2p15 82/82. Every pass kept.

- Phase1201 local: Guard slot-cap alias removal, keep passes, NO IPA. fetch_oob_guard re-aliased guard_plan_cap_i[s385] into sc385 per slot; alias removed exact, g557.guard_plan_cap_i[s385] direct at unguarded/OOB/log sites (cap_i/s385 unchanged in loop), guard/order identical. Counter sc385alias1201 census part2p15 84/84. Every pass kept.

- Phase1202 local: Census part2p15 split, keep passes, NO IPA. Census part2p15 split first, before 91: part2p15 84 split into part2p15 42/42 + part2p16 44/44, identical counters/order plus split counter pair in part2p16, logging only, ahead of nowrite/910-cap diagnostic counters. Counters census part2p16 44/44. Every pass kept.

- Phase1203 local: Nowrite present diagnostic logging, keep passes, NO IPA. Logging only inside nowrite presents: decision snapshot (taint/holds/pd before 910/911) plus, at the swap415 class site, all passes0 presents and nowrite blits split by commit_state 0/1/2/other, taint, pd-before and holds, naming exactly why the 911 condition (pd, state1, passes0) missed; no behaviour change, 910/911/229 guarded. Counters census part2p16 58/58. Every pass kept.

- Phase1204 local: 910 cap expiry diagnostic logging, keep passes, NO IPA. Logging only inside 910 taint/cap presents: tainted presents split by commit_state, clear-pass presence and swap passes, cap expiries split by holds (3 vs more), swap passes (1 vs more), fault age (within 2 presents vs farther) and blit outcome, naming why recover never fired before the cap; no behaviour change, 910/911/229 guarded. Counters census part2p16 74/74. Every pass kept.

- Phase1205 local: Following-frame diagnostic logging, keep passes, NO IPA. Logging only for the 2 presents following a nowrite blit and a 910 cap expiry: swap passes (0 vs present), clear-pass vs load-only composite, and Load vs DontCare swap load actions (new per-frame load/dc tallies in the swap415 pass census, reset each present); no behaviour change, 910/911/229 guarded. Counters census part2p16 86/86. Every pass kept.

- Phase1206 local: Census part2p16 split, keep passes, NO IPA. Census part2p16 split first, before 91: part2p16 86 split into part2p16 42/42 + part2p17 46/46, identical counters/order plus split counter pair in part2p17, logging only, ahead of preceding-frame/taint-episode/outcome-sequence diagnostic counters. Counters census part2p17 46/46. Every pass kept.

- Phase1207 local: Preceding-frame diagnostic logging, keep passes, NO IPA. Logging only for the present immediately before a nowrite blit: previous swap passes (0 vs present), clear-pass vs load-only, Load vs DontCare load actions, previous commit_state 0/1/2/other and previous taint, naming what frame left the swap unwritten; previous-frame tallies stored at each present, no behaviour change, 910/911/229 guarded. Counters census part2p17 58/58. Every pass kept.

- Phase1208 local: Taint-episode diagnostic logging, keep passes, NO IPA. Logging only for 910 taint episodes: tainted-present age (first vs later), cap expiry by episode age (within 2 presents vs longer), cap within 2 presents after a nowrite blit, nowrite within 2 presents after a cap, cap swap passes (2 vs more) and cap clear-pass presence, naming whether cap expiries cluster with nowrite frames; no behaviour change, 910/911/229 guarded. Counters census part2p17 70/70. Every pass kept.

- Phase1209 local: Outcome-sequence diagnostic logging, keep passes, NO IPA. Logging only for present outcome sequences: nowrite blit after a blit, after a tornskip, and after another nowrite; cap expiry after a blit, after a hold, and after another cap, naming whether bad presents cluster consecutively or arrive isolated; previous outcome stored at each present, no behaviour change, 910/911/229 guarded. Counters census part2p17 82/82. Every pass kept.

- Phase1210 local: Census part2p17 split, keep passes, NO IPA. Census part2p17 split first, before 91: part2p17 82 split into part2p17 42/42 + part2p18 42/42, identical counters/order plus split counter pair in part2p18, logging only, ahead of gap/hold/blit-composition diagnostic counters. Counters census part2p18 42/42. Every pass kept.

- Phase1211 local: Event-gap diagnostic logging, keep passes, NO IPA. Logging only for presents since the last nowrite blit and 910 cap expiry: repeat gap within 2 presents vs farther, nowrite fault-near vs far, cross-event gap within 5 presents each way, and first-vs-repeat event, naming whether bad presents burst or arrive isolated over longer windows; last-event presents stored, no behaviour change, 910/911/229 guarded. Counters census part2p18 54/54. Every pass kept.

- Phase1212 local: Hold-outcome diagnostic logging, keep passes, NO IPA. Logging only inside faulthold, nowritehold and tornskip presents: faulthold by clear-pass presence, swap passes 1 vs more and commit_state 1 vs other, nowritehold after a blit vs other, tornskip by taint and swap passes 0 vs present, naming what held frames contain and why recover does not fire on them; no behaviour change, 910/911/229 guarded. Counters census part2p18 66/66. Every pass kept.

- Phase1213 local: Blit-composition diagnostic logging, keep passes, NO IPA. Logging only inside blit presents: clear-pass and load-only blits by taint, blits by commit_state 0 vs 1, after a hold vs other, fault-near vs far, and with holds outstanding vs none, naming which blits are clean rewrites and which carry tainted or stale swap contents; no behaviour change, 910/911/229 guarded. Counters census part2p18 78/78. Every pass kept.

- Phase1214 local: Non-blit outcome diagnostic logging, keep passes, NO IPA. Logging only inside non-blit presents: present-dirty before the hold checks, taint, commit_state 2 vs other, swap passes 0 vs present, clear-pass vs load-only, and previous outcome hold vs other, naming why the screen was not updated and what swap contents stayed on screen; no behaviour change, 910/911/229 guarded. Counters census part2p18 90/90. Every pass kept.

- Phase1215 local: Census part2p18 split, keep passes, NO IPA. Census part2p18 split first, before 91: part2p18 90 split into part2p18 44/44 + part2p19 48/48, identical counters/order plus split counter pair in part2p19, logging only, ahead of recover-miss/present-dirty-retry diagnostic counters. Counters census part2p19 48/48. Every pass kept.

- Phase1216 local: Recover-miss diagnostic logging, keep passes, NO IPA. Logging only inside tainted presents: clear-pass presence, commit_state 1 vs other, swap passes 0 vs present, holds outstanding vs none, blit vs other outcome, and previous-frame clear-pass presence, naming which recover condition (clear pass plus committed frame) keeps missing before the cap; no behaviour change, 910/911/229 guarded. Counters census part2p19 60/60. Every pass kept.

- Phase1217 local: Present-dirty retry diagnostic logging, keep passes, NO IPA. Logging only inside presents that end still present-dirty (retry pending: no drawable, no encoder, or inflight bound): taint, commit_state 0/1/2/other, swap passes 0 vs present, clear-pass vs load-only, and previous outcome hold vs other, naming what stale swap contents the retry will blit next present; no behaviour change, 910/911/229 guarded. Counters census part2p19 72/72. Every pass kept.

- Phase1218 local: Cap-load composition diagnostic logging, keep passes, NO IPA. Logging only inside 910 cap expiries: swap Load vs DontCare load actions, loads equal to swap passes vs other, previous-frame clear-pass and passes, and fault-near vs far, naming whether the cap blits a load-only frame with no clear rewrite ever arriving; no behaviour change, 910/911/229 guarded. Counters census part2p19 84/84. Every pass kept.

- Phase1219 local: Census part2p19 split, keep passes, NO IPA. Census part2p19 split first, before 91: part2p19 84 split into part2p19 42/42 + part2p20 44/44, identical counters/order plus split counter pair in part2p20, logging only, ahead of nowrite-load/recover-frame diagnostic counters. Counters census part2p20 44/44. Every pass kept.

- Phase1220 local: Nowrite-load composition diagnostic logging, keep passes, NO IPA. Logging only inside nowrite blits: previous-frame swap Load vs DontCare actions, previous commit_state 1 vs other, holds outstanding vs none, taint age zero vs present, and present-dirty before the hold checks, naming exactly which 911 condition missed on the frame that left the swap unwritten; no behaviour change, 910/911/229 guarded. Counters census part2p20 56/56. Every pass kept.

- Phase1221 local: Recover-frame composition diagnostic logging, keep passes, NO IPA. Logging only inside tainted presents: swap Load vs DontCare actions, loads equal to swap passes vs other, previous-frame Load vs DontCare, and holds at the cap bound vs below, naming whether any tainted frame ever carries the clear rewrite recover needs or only load-only frames until the cap; no behaviour change, 910/911/229 guarded. Counters census part2p20 68/68. Every pass kept.

- Phase1222 local: Nowrite-skip composition diagnostic logging, keep passes, NO IPA. Logging only inside nowrite blits: GPU-saturation skip-encode and skip-hold state, skip streak, present and frame command buffers inflight, and queue-poisoned flag, naming whether nowrite blits arrive on saturation-skip frames that never encoded a swap pass or on encoded frames; also fixes exactly the stray closing paren left by the phase1219 census split that orphaned the part2p20 tail arguments and would have broken the next Apple build; no behaviour change, 910/911/229 guarded. Counters census part2p20 80/80. Every pass kept.

- Phase1223 local: Census part2p20 split, keep passes, NO IPA. Census part2p20 split first, before 91: part2p20 80 split into part2p20 40/40 + part2p21 42/42, identical counters/order plus split counter pair in part2p21, logging only, ahead of cap-skip/taint-skip diagnostic counters. Counters census part2p21 42/42. Every pass kept.

- Phase1224 local: Cap-skip composition diagnostic logging, keep passes, NO IPA. Logging only inside 910 cap expiries: GPU-saturation skip-encode and skip-hold state, skip streak, present and frame command buffers inflight, and queue-poisoned flag, naming whether the cap blits stale contents because saturation skipping starved the clear rewrite or while frames were still encoding; no behaviour change, 910/911/229 guarded. Counters census part2p21 54/54. Every pass kept.

- Phase1225 local: Taint-skip composition diagnostic logging, keep passes, NO IPA. Logging only inside tainted presents: GPU-saturation skip-encode and skip-hold state, skip streak, present and frame command buffers inflight, and queue-poisoned flag, naming how much of each taint episode is spent saturation-skipping instead of encoding the clear rewrite recover needs; no behaviour change, 910/911/229 guarded. Counters census part2p21 66/66. Every pass kept.
- Phase1226 local: Torn-skip composition diagnostic logging, keep passes, NO IPA. Logging only: inside torn-skip presents: GPU-saturation skip-encode and skip-hold state, skip streak, present and frame command buffers inflight, and queue-poisoned flag, naming how much of each torn episode is saturation-skipping; no behaviour change, 910/911/229 guarded. Counters census part2p21 78/78. Every pass kept.
- Phase1227 local: Fault-hold-skip composition diagnostic logging, keep passes, NO IPA. Logging only: inside fault-hold presents: GPU-saturation skip-encode and skip-hold state, skip streak, present and frame command buffers inflight, and queue-poisoned flag, naming whether 910 holds coincide with saturation skipping; no behaviour change, 910/911/229 guarded. Counters census part2p21 90/90. Every pass kept.
- Phase1228 local: Census part2p21 split, keep passes, NO IPA. Census part2p21 44/44 + part2p22 48/48, identical counters/order plus census2p21split1228 pair, logging only. Every pass kept.
- Phase1229 local: Nowrite-hold-skip composition diagnostic logging, keep passes, NO IPA. Logging only: inside nowrite-hold presents (exact nowritehold outcome, not notex/noenc): GPU-saturation skip-encode and skip-hold state, skip streak, present and frame command buffers inflight, and queue-poisoned flag, naming whether the rare 911 holds coincide with saturation skipping; no behaviour change, 910/911/229 guarded. Counters census part2p22 60/60. Every pass kept.

- Phase1230 local: Blit-skip composition diagnostic logging, keep passes, NO IPA. Logging only inside blit presents: GPU-saturation skip-encode and skip-hold state, skip streak, present and frame command buffers inflight, and queue-poisoned flag, naming whether successful blits coincide with saturation skipping or only encoded frames reach the drawable; no behaviour change, 910/911/229 guarded. Counters census part2p22 72/72. Every pass kept.

- Phase1231 local: Retry-skip composition diagnostic logging, keep passes, NO IPA. Logging only inside retry (present-dirty, no blit encoded) presents: GPU-saturation skip-encode and skip-hold state, skip streak, present and frame command buffers inflight, and queue-poisoned flag, naming whether retries are saturation-bound or drawable/inflight-bound; no behaviour change, 910/911/229 guarded. Counters census part2p22 84/84. Every pass kept.

- Phase1232 local: Census part2p22 split, keep passes, NO IPA. Census part2p22 split first, before 91: part2p22 84 split into part2p22 42/42 + part2p23 44/44, identical counters/order plus census2p22split1232 pair in part2p23, logging only, ahead of nodrawable/noenc-skip diagnostic counters. Counters census part2p23 44/44. Every pass kept.

- Phase1233 local: Nodrawable-skip composition diagnostic logging, keep passes, NO IPA. Logging only inside nodrawable presents: GPU-saturation skip-encode and skip-hold state, skip streak, present and frame command buffers inflight, and queue-poisoned flag, naming whether drawable starvation coincides with saturation skipping; no behaviour change, 910/911/229 guarded. Counters census part2p23 56/56. Every pass kept.

- Phase1234 local: Noenc-skip composition diagnostic logging, keep passes, NO IPA. Logging only inside noenc (present encoder unavailable) presents: GPU-saturation skip-encode and skip-hold state, skip streak, present and frame command buffers inflight, and queue-poisoned flag, naming whether encoder failures coincide with saturation skipping or queue poisoning; no behaviour change, 910/911/229 guarded. Counters census part2p23 68/68. Every pass kept.

- Phase1235 local: Notex-skip composition diagnostic logging, keep passes, NO IPA. Logging only inside notex (no swap texture) presents: GPU-saturation skip-encode and skip-hold state, skip streak, present and frame command buffers inflight, and queue-poisoned flag, naming whether missing swap texture coincides with saturation skipping or queue poisoning; no behaviour change, 910/911/229 guarded. Counters census part2p23 0/0. Every pass kept.

- Phase1236 local: Census part2p23 split, keep passes, NO IPA. Census part2p23 split first, before 91: part2p23 80 split into part2p23 40/40 + part2p24 42/42, identical counters/order plus census2p23split1236 pair in part2p24, logging only, ahead of fmtmismatch/nonblit-skip diagnostic counters. Counters census part2p24 42/42. Every pass kept.

- Phase1237 local: Fmtmismatch-skip composition diagnostic logging, keep passes, NO IPA. Logging only inside fmtmismatch presents: GPU-saturation skip-encode and skip-hold state, skip streak, present and frame command buffers inflight, and queue-poisoned flag, naming whether drawable format mismatch coincides with saturation skipping or queue poisoning; no behaviour change, 910/911/229 guarded. Counters census part2p24 54/54. Every pass kept.

- Phase1238 local: Nonblit-skip composition diagnostic logging, keep passes, NO IPA. Logging only inside non-blit presents: GPU-saturation skip-encode and skip-hold state, skip streak, present and frame command buffers inflight, and queue-poisoned flag, naming how much of every non-updating present class is saturation-bound versus drawable, encoder or queue bound; no behaviour change, 910/911/229 guarded. Counters census part2p24 66/66. Every pass kept.

- Phase1239 local: Retry-frame composition diagnostic logging, keep passes, NO IPA. Logging only inside retry presents: taint, commit state, swap passes, clear-pass presence, holds outstanding and present-dirty before hold checks, naming whether retry presents carry a committed clear rewrite or stale load-only contents; no behaviour change, 910/911/229 guarded. Counters census 2p24 78/78. Every pass kept.

- Phase1240 local: Notex-frame composition diagnostic logging, keep passes, NO IPA. Logging only inside notex presents: taint, commit state, swap passes, clear-pass presence, holds outstanding and present-dirty before hold checks, naming whether missing swap texture coincides with taint or committed clear frames; no behaviour change, 910/911/229 guarded. Counters census 2p24 90/90. Every pass kept.

- Phase1241 local: Census 2p24 split, keep passes, NO IPA. Census 2p24 split first, before 91: 2p24 90 split into 2p24 46/46 + 2p25 46/46, identical counters/order plus census2p24split1241 pair in 2p25, logging only. Counters census 2p25 46/46. Every pass kept.

- Phase1242 local: Nodrawable-frame composition diagnostic logging, keep passes, NO IPA. Logging only inside nodrawable presents: taint, commit state, swap passes, clear-pass presence, holds outstanding and present-dirty before hold checks, naming whether drawable starvation coincides with taint or committed clear frames; no behaviour change, 910/911/229 guarded. Counters census 2p25 58/58. Every pass kept.

- Phase1243 local: Blit-frame composition diagnostic logging, keep passes, NO IPA. Logging only inside blit presents: taint, commit state, swap passes, clear-pass presence, holds outstanding and present-dirty before hold checks, naming whether blitted frames are committed clear rewrites or tainted load-only contents; no behaviour change, 910/911/229 guarded. Counters census part2p25 70/70. Every pass kept.

- Phase1244 local: Faulthold-frame composition diagnostic logging, keep passes, NO IPA. Logging only inside faulthold presents: taint, commit state, swap passes, clear-pass presence, holds outstanding and present-dirty before hold checks, naming whether held frames ever carry the committed clear rewrite recover needs; no behaviour change, 910/911/229 guarded. Counters census part2p25 82/82. Every pass kept.

- Phase1245 local: Census 2p25 split, keep passes, NO IPA. Census 2p25 split first, before 91: 2p25 82 split into 2p25 40/40 + 2p26 44/44, identical counters/order plus split counter pair in 2p26, logging only. Counters census part2p26 44/44. Every pass kept.

- Phase1246 local: Fmtmismatch-frame composition diagnostic logging, keep passes, NO IPA. Logging only inside fmtmismatch presents: taint, commit state, swap passes, clear-pass presence, holds outstanding and present-dirty before hold checks, naming whether format-mismatch presents coincide with taint or committed clear frames; no behaviour change, 910/911/229 guarded. Counters census part2p26 56/56. Every pass kept.

- Phase1247 local: Tornskip-frame composition diagnostic logging, keep passes, NO IPA. Logging only inside tornskip presents: taint, commit state, swap passes, clear-pass presence, holds outstanding and present-dirty before hold checks; no behaviour change, 910/911/229 guarded. Counters census part2p26 68/68. Every pass kept.

- Phase1248 local: Nowritehold-frame composition diagnostic logging, keep passes, NO IPA. Logging only inside nowritehold presents: taint, commit state, swap passes, clear-pass presence, holds outstanding and present-dirty before hold checks; no behaviour change, 910/911/229 guarded. Counters census part2p26 80/80. Every pass kept.

- Phase1249 local: Census 2p26 split, keep passes, NO IPA. Census 2p26 split first, before 91: 2p26 80 split into 2p26 40/40 + 2p27 42/42, identical counters/order plus split counter pair in 2p27, logging only. Counters census part2p27 42/42. Every pass kept.

- Phase1250 local: Noenc-frame composition diagnostic logging, keep passes, NO IPA. Logging only inside noenc presents: taint, commit state, swap passes, clear-pass presence, holds outstanding and present-dirty before hold checks; no behaviour change, 910/911/229 guarded. Counters census part2p27 54/54. Every pass kept.

- Phase1251 local: Blit-load composition diagnostic logging, keep passes, NO IPA. Logging only inside blit presents: swap Load/DontCare actions, loads/clears equal passes, fault-near and cap expiry; no behaviour change, 910/911/229 guarded. Counters census part2p27 66/66. Every pass kept.

- Phase1252 local: Faulthold-load composition diagnostic logging, keep passes, NO IPA. Logging only inside faulthold presents: swap Load/DontCare actions, loads/clears equal passes, fault-near and cap expiry; no behaviour change, 910/911/229 guarded. Counters census part2p27 78/78. Every pass kept.

- Phase1253 local: Tornskip-load composition diagnostic logging, keep passes, NO IPA. Logging only inside tornskip presents: swap Load/DontCare actions, loads/clears equal passes, fault-near and cap expiry; no behaviour change, 910/911/229 guarded. Counters census part2p27 90/90. Every pass kept.

- Phase1254 local: Census 2p27 split, keep passes, NO IPA. Census 2p27 split first, before 91: 2p27 90 split into 2p27 42/42 + 2p28 50/50, identical counters/order plus split counter pair in 2p28, logging only. Counters census part2p28 50/50. Every pass kept.

- Phase1255 local: Nowritehold-load composition diagnostic logging, keep passes, NO IPA. Logging only inside nowritehold presents: swap Load/DontCare actions, loads/clears equal passes, fault-near and cap expiry; no behaviour change, 910/911/229 guarded. Counters census part2p28 62/62. Every pass kept.

- Phase1256 local: Noenc-load composition diagnostic logging, keep passes, NO IPA. Logging only inside noenc presents: swap Load/DontCare actions, loads/clears equal passes, fault-near and cap expiry; no behaviour change, 910/911/229 guarded. Counters census part2p28 74/74. Every pass kept.

- Phase1257 local: Retry-load composition diagnostic logging, keep passes, NO IPA. Logging only inside retry presents: swap Load/DontCare actions, loads/clears equal passes, fault-near and cap expiry; no behaviour change, 910/911/229 guarded. Counters census part2p28 86/86. Every pass kept.

- Phase1258 local: Census 2p28 split, keep passes, NO IPA. Census 2p28 split first, before 91: 2p28 86 split into 2p28 42/42 + 2p29 46/46, identical counters/order plus census2p28split1258 pair in 2p29, logging only. Counters census part2p29 46/46. Every pass kept.

- Phase1259 local: Nodrawable-load composition diagnostic logging, keep passes, NO IPA. Logging only inside nodrawable presents: swap Load/DontCare actions, loads/clears equal passes, fault-near and cap expiry; no behaviour change, 910/911/229 guarded. Counters census part2p29 58/58. Every pass kept.

- Phase1260 local: Fmtmismatch-load composition diagnostic logging, keep passes, NO IPA. Logging only inside fmtmismatch presents: swap Load/DontCare actions, loads/clears equal passes, fault-near and cap expiry; no behaviour change, 910/911/229 guarded. Counters census part2p29 70/70. Every pass kept.

- Phase1261 local: Notex-load composition diagnostic logging, keep passes, NO IPA. Logging only inside notex presents: swap Load/DontCare actions, loads/clears equal passes, fault-near and cap expiry; no behaviour change, 910/911/229 guarded. Counters census part2p29 82/82. Every pass kept.

- Phase1262 local: Census 2p29 split, keep passes, NO IPA. Census 2p29 split first, before 91: 2p29 82 split into 2p29 42/42 + 2p30 42/42, identical counters/order plus census2p29split1262 pair in 2p30, logging only. Counters census part2p30 42/42. Every pass kept.

- Phase1263 local: Blit-passbucket composition diagnostic logging, keep passes, NO IPA. Logging only inside blit presents: swap-pass buckets 0/1/>1 and clear-pass buckets 0/1/>1; no behaviour change, 910/911/229 guarded. Counters in census part2p30 54/54. Every pass kept.

- Phase1264 local: Faulthold-passbucket composition diagnostic logging, keep passes, NO IPA. Logging only inside faulthold presents: swap-pass buckets 0/1/>1 and clear-pass buckets 0/1/>1; no behaviour change, 910/911/229 guarded. Counters in census part2p30 66/66. Every pass kept.

- Phase1265 local: Tornskip-passbucket composition diagnostic logging, keep passes, NO IPA. Logging only inside tornskip presents: swap-pass buckets 0/1/>1 and clear-pass buckets 0/1/>1; no behaviour change, 910/911/229 guarded. Counters in census part2p30 78/78. Every pass kept.

- Phase1266 local: Census 2p30 split, keep passes, NO IPA. Census repair plus split: phases1264-1265 counters were missing from part2p30 format/args (silent replace), restored exactly in order, then census 2p30 split first, before 91: 2p30 78 split into 2p30 40/40 + 2p31 40/40, identical counters/order plus census2p30split1266 pair in 2p31, logging only. Counters in census part2p31 40/40. Every pass kept.

- Phase1267 local: Nowritehold-passbucket composition diagnostic logging, keep passes, NO IPA. Logging only inside nowritehold presents: swap-pass buckets 0/1/>1 and clear-pass buckets 0/1/>1; no behaviour change, 910/911/229 guarded. Counters in census part2p31 52/52. Every pass kept.

- Phase1268 local: Noenc-passbucket composition diagnostic logging, keep passes, NO IPA. Logging only inside noenc presents: swap-pass buckets 0/1/>1 and clear-pass buckets 0/1/>1; no behaviour change, 910/911/229 guarded. Counters in census part2p31 64/64. Every pass kept.

- Phase1269 local: Retry-passbucket composition diagnostic logging, keep passes, NO IPA. Logging only inside retry presents: swap-pass buckets 0/1/>1 and clear-pass buckets 0/1/>1; no behaviour change, 910/911/229 guarded. Counters in census part2p31 76/76. Every pass kept.

- Phase1270 local: Nodrawable-passbucket composition diagnostic logging, keep passes, NO IPA. Logging only inside nodrawable presents: swap-pass buckets 0/1/>1 and clear-pass buckets 0/1/>1; no behaviour change, 910/911/229 guarded. Counters in census part2p31 88/88. Every pass kept.

- Phase1271 local: Census 2p31 split, keep passes, NO IPA. Census 2p31 split first, before 91: 2p31 88 split into 2p31 44/44 + 2p32 46/46, identical counters/order plus census2p31split1271 pair in 2p32, logging only; also removed two stray closing parens after census2p29split1262_miss and blitpass1263cgt_b left by phase1266 split (compile breakers in AC4Perf.m, no counter/order change). Counters in census part2p32 46/46. Every pass kept.

- Phase1272 local: Fmtmismatch-passbucket composition diagnostic logging, keep passes, NO IPA. Logging only inside fmtmismatch presents: swap-pass buckets 0/1/>1 and clear-pass buckets 0/1/>1; no behaviour change, 910/911/229 guarded. Counters in census part2p32 58/58. Every pass kept.

- Phase1273 local: Notex-passbucket composition diagnostic logging, keep passes, NO IPA. Logging only inside notex presents: swap-pass buckets 0/1/>1 and clear-pass buckets 0/1/>1; no behaviour change, 910/911/229 guarded. Counters in census part2p32 70/70. Every pass kept.

- Phase1274 local: Nonblit-passbucket composition diagnostic logging, keep passes, NO IPA. Logging only inside non-blit presents: swap-pass buckets 0/1/>1 and clear-pass buckets 0/1/>1; no behaviour change, 910/911/229 guarded. Counters in census part2p32 82/82. Every pass kept.

- Phase1275 local: Census 2p32 split, keep passes, NO IPA. Logging only: census part2p32 82 split into part2p32 42/42 + part2p33 42/42, identical counters/order plus census2p32split1275 pair in part2p33; no behaviour change, 910/911/229 guarded. Counters in census part2p33 42/42. Every pass kept.

- Phase1276 local: Blit-prevoutcome composition diagnostic logging, keep passes, NO IPA. Logging only inside blit presents: previous-outcome blit/torn/hold/other/nowrite/cap splits; no behaviour change, 910/911/229 guarded. Counters in census part2p33 54/54. Every pass kept.

- Phase1277 local: Faulthold-prevoutcome composition diagnostic logging, keep passes, NO IPA. Logging only inside faulthold presents: previous-outcome blit/torn/hold/other/nowrite/cap splits; no behaviour change, 910/911/229 guarded. Counters in census part2p33 66/66. Every pass kept.

- Phase1278 local: Tornskip-prevoutcome composition diagnostic logging, keep passes, NO IPA. Logging only inside tornskip presents: previous-outcome blit/torn/hold/other/nowrite/cap splits; no behaviour change, 910/911/229 guarded. Counters in census part2p33 78/78. Every pass kept.

- Phase1279 local: Nowritehold-prevoutcome composition diagnostic logging, keep passes, NO IPA. Logging only inside nowritehold presents: previous-outcome blit/torn/hold/other/nowrite/cap splits; no behaviour change, 910/911/229 guarded. Counters in census part2p33 90/90. Every pass kept.

- Phase1280 local: Census part2p33 split before 91 diagnostic logging, keep passes, NO IPA. Census part2p33 split before 91: 90 split into part2p33 44/44 + part2p34 48/48, identical counters/order plus census2p33split1280 pair in part2p34, logging only; no behaviour change, 910/911/229 guarded. Counters in census part2p34 48/48. Every pass kept.

- Phase1281 local: Noenc-prevoutcome composition diagnostic logging, keep passes, NO IPA. Logging only inside noenc presents: previous-outcome blit/torn/hold/other/nowrite/cap splits; no behaviour change, 910/911/229 guarded. Counters in census part2p34 60/60. Every pass kept.

- Phase1282 local: Retry-prevoutcome composition diagnostic logging, keep passes, NO IPA. Logging only inside retry presents: previous-outcome blit/torn/hold/other/nowrite/cap splits; no behaviour change, 910/911/229 guarded. Counters in census part2p34 72/72. Every pass kept.

- Phase1283 local: Nodrawable-prevoutcome composition diagnostic logging, keep passes, NO IPA. Logging only inside nodrawable presents: previous-outcome blit/torn/hold/other/nowrite/cap splits; no behaviour change, 910/911/229 guarded. Counters in census part2p34 84/84. Every pass kept.

- Phase1284 local: Census part2p34 split before 91 diagnostic logging, keep passes, NO IPA. Census part2p34 split before 91: 84 split into part2p34 42/42 + part2p35 44/44, identical counters/order plus census2p34split1284 pair in part2p35, logging only; no behaviour change, 910/911/229 guarded. Counters in census part2p35 44/44. Every pass kept.

- Phase1285 local: Fmtmismatch-prevoutcome composition diagnostic logging, keep passes, NO IPA. Logging only inside fmtmismatch presents: previous-outcome blit/torn/hold/other/nowrite/cap splits; no behaviour change, 910/911/229 guarded. Counters in census part2p35 56/56. Every pass kept.

- Phase1286 local: Notex-prevoutcome composition diagnostic logging, keep passes, NO IPA. Logging only inside notex presents: previous-outcome blit/torn/hold/other/nowrite/cap splits; no behaviour change, 910/911/229 guarded. Counters in census part2p35 68/68. Every pass kept.

- Phase1287 local: Nonblit-prevoutcome composition diagnostic logging, keep passes, NO IPA. Logging only inside non-blit presents: previous-outcome blit/torn/hold/other/nowrite/cap splits; no behaviour change, 910/911/229 guarded. Counters in census part2p35 80/80. Every pass kept.

- Phase1288 local: Census part2p35 split before 91 diagnostic logging, keep passes, NO IPA. Census part2p35 split before 91: 80 split into part2p35 40/40 + part2p36 42/42, identical counters/order plus census2p35split1288 pair in part2p36, logging only; no behaviour change, 910/911/229 guarded. Counters in census part2p36 42/42. Every pass kept.

- Phase1289 local: Blit-faultage composition diagnostic logging, keep passes, NO IPA. Logging only inside blit presents: fault-age none/near/mid/old plus taint/cap splits, naming stale-swap blits by fault recency; no behaviour change, 910/911/229 guarded. Counters in census part2p36 54/54. Every pass kept.

- Phase1290 local: Faulthold-faultage composition diagnostic logging, keep passes, NO IPA. Logging only inside faulthold presents: fault-age none/near/mid/old plus taint/cap splits; no behaviour change, 910/911/229 guarded. Counters in census part2p36 66/66. Every pass kept.

- Phase1291 local: Tornskip-faultage composition diagnostic logging, keep passes, NO IPA. Logging only inside tornskip presents: fault-age none/near/mid/old plus taint/cap splits; no behaviour change, 910/911/229 guarded. Counters in census part2p36 78/78. Every pass kept.

- Phase1292 local: Nowritehold-faultage composition diagnostic logging, keep passes, NO IPA. Logging only inside nowritehold presents: fault-age none/near/mid/old plus taint/cap splits; no behaviour change, 910/911/229 guarded. Counters in census part2p36 90/90. Every pass kept.

- Phase1293 local: Census part2p36 split before 91 diagnostic logging, keep passes, NO IPA. Census part2p36 split before 91: 90 split into part2p36 44/44 + part2p37 48/48, identical counters/order plus census2p36split1293 pair in part2p37, logging only; no behaviour change, 910/911/229 guarded. Counters in census part2p37 48/48. Every pass kept.

- Phase1294 local: Noenc-faultage composition diagnostic logging, keep passes, NO IPA. Logging only inside noenc presents: fault-age none/near/mid/old plus taint/cap splits; no behaviour change, 910/911/229 guarded. Counters in census part2p37 60/60. Every pass kept.

- Phase1295 local: Retry-faultage diagnostic logging, keep passes, NO IPA. Logging only inside retry presents: fault-age none/near/mid/old plus taint/cap splits; no behaviour change, 910/911/229 guarded. Also restored the missing comma after census2p35split1288_miss in AC4Perf.m left by phase1294, a real Apple compile breaker, no counter/order change. Counters in census part2p37 72/72. Every pass kept.

- Phase1296 local: Nodrawable-faultage diagnostic logging, keep passes, NO IPA. Logging only inside nodrawable presents: fault-age none/near/mid/old plus taint/cap splits; no behaviour change, 910/911/229 guarded. Counters in census part2p37 84/84. Every pass kept.

- Phase1297 local: Census part2p37 split before 91 diagnostic logging, keep passes, NO IPA. Census part2p37 split before 91: 84 split into part2p37 42/42 + part2p38 44/44, identical counters/order plus census2p37split1297 pair in part2p38, logging only; no behaviour change, 910/911/229 guarded. Counters in census part2p38 44/44. Every pass kept.

- Phase1298 local: Fmtmismatch-faultage diagnostic logging, keep passes, NO IPA. Logging only inside fmtmismatch presents: fault-age none/near/mid/old plus taint/cap splits; no behaviour change, 910/911/229 guarded. Counters in census part2p38 56/56. Every pass kept.

- Phase1299 local: Notex-faultage diagnostic logging, keep passes, NO IPA. Logging only inside notex presents: fault-age none/near/mid/old plus taint/cap splits; no behaviour change, 910/911/229 guarded. These complete faultage coverage for every individual present outcome. Counters in census part2p38 68/68. Every pass kept.

- Phase1300 local: Nonblit-faultage diagnostic logging, keep passes, NO IPA. Logging only inside non-blit presents: fault-age none/near/mid/old plus taint/cap splits; no behaviour change, 910/911/229 guarded. Counters in census part2p38 80/80. Every pass kept.

- Phase1301 local: Census part2p38 split before 91 diagnostic logging, keep passes, NO IPA. Logging only census split: part2p38 80 split into part2p38 40/40 + part2p39 42/42, identical counters/order plus census2p38split1301 pair in part2p39; no behaviour change, 910/911/229 guarded. Counters in census part2p38 40/40 + part2p39 42/42. Every pass kept.

- Phase1302 local: Blit-holdsbucket diagnostic logging, keep passes, NO IPA. Logging only inside blit presents: swap910 holds buckets 0/1/2/>=3 plus taint/cap splits, naming whether held/cap frames cluster by outstanding holds; no behaviour change, 910/911/229 guarded. Counters in census part2p39 54/54. Every pass kept.

- Phase1303 local: Faulthold-holdsbucket diagnostic logging, keep passes, NO IPA. Logging only inside faulthold presents: swap910 holds buckets 0/1/2/>=3 plus taint/cap splits, naming whether held/cap frames cluster by outstanding holds; no behaviour change, 910/911/229 guarded. Counters in census part2p39 66/66. Every pass kept.

- Phase1304 local: Tornskip-holdsbucket diagnostic logging, keep passes, NO IPA. Logging only inside tornskip presents: swap910 holds buckets 0/1/2/>=3 plus taint/cap splits, naming whether held/cap frames cluster by outstanding holds; no behaviour change, 910/911/229 guarded. Counters in census part2p39 78/78. Every pass kept.

- Phase1305 local: Nowritehold-holdsbucket composition diagnostic logging, keep passes, NO IPA. Logging only inside nowritehold presents: swap910 holds buckets 0/1/2/>=3 plus taint/cap splits, naming whether held/cap frames cluster by outstanding holds; no behaviour change, 910/911/229 guarded. Counters in census part2p39 90/90. Every pass kept.

- Phase1306 local: Census part2p39 split before 91 diagnostic logging, keep passes, NO IPA. Census part2p39 split before 91: 90 split into part2p39 44/44 + part2p40 48/48, identical counters/order plus census2p39split1306 pair in part2p40, logging only; no behaviour change, 910/911/229 guarded. Counters in census part2p40 48/48. Every pass kept.

- Phase1307 local: Noenc-holdsbucket composition diagnostic logging, keep passes, NO IPA. Logging only inside noenc presents: swap910 holds buckets 0/1/2/>=3 plus taint/cap splits, naming whether held/cap frames cluster by outstanding holds; no behaviour change, 910/911/229 guarded. Counters in census part2p40 60/60. Every pass kept.

- Phase1308 local: Retry-holdsbucket composition diagnostic logging, keep passes, NO IPA. Logging only inside retry presents: swap910 holds buckets 0/1/2/>=3 plus taint/cap splits, naming whether held/cap frames cluster by outstanding holds; no behaviour change, 910/911/229 guarded. Counters in census part2p40 72/72. Every pass kept.

- Phase1309 local: Nodrawable-holdsbucket diagnostic logging, keep passes, NO IPA. Logging only inside nodrawable presents: swap910 holds buckets 0/1/2/>=3 plus taint/cap splits, naming whether held/cap frames cluster by outstanding holds; no behaviour change, 910/911/229 guarded. Counters in census part2p40 84/84. Every pass kept.

- Phase1310 local: Census part2p40 split before 91 diagnostic logging, keep passes, NO IPA. Census part2p40 split before 91: 84 split into part2p40 42/42 + part2p41 44/44, identical counters/order plus census2p40split1310 pair in part2p41, logging only; no behaviour change, 910/911/229 guarded. Counters in census part2p41 44/44. Every pass kept.

- Phase1311 local: Fmtmismatch-holdsbucket diagnostic logging, keep passes, NO IPA. Logging only inside fmtmismatch presents: swap910 holds buckets 0/1/2/>=3 plus taint/cap splits, naming whether held/cap frames cluster by outstanding holds; no behaviour change, 910/911/229 guarded. Counters in census part2p41 56/56. Every pass kept.

- Phase1312 local: Notex-holdsbucket diagnostic logging, keep passes, NO IPA. Logging only inside notex presents: swap910 holds buckets 0/1/2/>=3 plus taint/cap splits, naming whether held/cap frames cluster by outstanding holds; no behaviour change, 910/911/229 guarded. Counters in census part2p41 68/68. Every pass kept.

- Phase1313 local: Nonblit-holdsbucket composition diagnostic logging, keep passes, NO IPA. Logging only inside all non-blit presents: swap910 holds buckets 0/1/2/>=3 plus taint/cap splits, completing holdsbucket coverage; no behaviour change, 910/911/229 guarded. Counters in census part2p41 80/80. Every pass kept.

- Phase1314 local: Census part2p41 split before 91 diagnostic logging, keep passes, NO IPA. Census part2p41 split before 91: 80 split into part2p41 40/40 + part2p42 42/42, identical counters/order plus census2p41split1314 pair in part2p42, logging only; no behaviour change, 910/911/229 guarded. Counters in census part2p42 42/42. Every pass kept.

- Phase1315 local: Blit-commitstate composition diagnostic logging, keep passes, NO IPA. Logging only inside blit presents: commit_state 0/1/2/other plus taint/cap splits, naming whether stale-swap blits are state0 keep-blits; no behaviour change, 910/911/229 guarded. Counters in census part2p42 54/54. Every pass kept.

- Phase1316 local: Faulthold-commitstate composition diagnostic logging, keep passes, NO IPA. Logging only inside faulthold presents: commit_state 0/1/2/other plus taint/cap splits, naming whether held frames carry committed state recover needs; no behaviour change, 910/911/229 guarded. Counters in census part2p42 66/66. Every pass kept.

- Phase1317 local: Tornskip-commitstate composition diagnostic logging, keep passes, NO IPA. Logging only inside tornskip presents: commit_state 0/1/2/other plus taint/cap splits, naming whether torn frames carry committed state; no behaviour change, 910/911/229 guarded. Counters in census part2p42 78/78. Every pass kept.

- Phase1318 local: Nowritehold-commitstate composition diagnostic logging, keep passes, NO IPA. Logging only inside nowritehold presents: commit_state 0/1/2/other plus taint/cap splits, naming whether held nowrite frames are state1 as 911 requires; no behaviour change, 910/911/229 guarded. Counters in census part2p42 90/90. Every pass kept.

- Phase1319 local: Census part2p42 split before 91 diagnostic logging, keep passes, NO IPA. Census part2p42 split before 91: 90 split into part2p42 44/44 + part2p43 48/48, identical counters/order plus census2p42split1319 pair in part2p43, logging only; no behaviour change, 910/911/229 guarded. Counters in census part2p43 48/48. Every pass kept.

- Phase1320 local: Noenc-commitstate composition diagnostic logging, keep passes, NO IPA. Logging only inside noenc presents: commit_state 0/1/2/other plus taint/cap splits; no behaviour change, 910/911/229 guarded. Counters in census part2p43 60/60. Every pass kept.

- Phase1321 local: Retry-commitstate composition diagnostic logging, keep passes, NO IPA. Logging only inside retry presents: commit_state 0/1/2/other plus taint/cap splits; no behaviour change, 910/911/229 guarded. Counters in census part2p43 72/72. Every pass kept.

- Phase1322 local: Nodrawable-commitstate composition diagnostic logging, keep passes, NO IPA. Logging only inside nodrawable presents: commit_state 0/1/2/other plus taint/cap splits; no behaviour change, 910/911/229 guarded. Counters in census part2p43 84/84. Every pass kept.

- Phase1323 local: Census part2p43 split before 91 diagnostic logging, keep passes, NO IPA. Census part2p43 split before 91: 84 split into part2p43 42/42 + part2p44 44/44, identical counters/order plus census2p43split1323 pair in part2p44, logging only; no behaviour change, 910/911/229 guarded. Counters in census part2p44 44/44. Every pass kept.

- Phase1324 local: Fmtmismatch-commitstate composition diagnostic logging, keep passes, NO IPA. Logging only inside fmtmismatch presents: commit_state 0/1/2/other plus taint/cap splits; no behaviour change, 910/911/229 guarded. Counters in census part2p44 56/56. Every pass kept.

- Phase1325 local: Notex-commitstate composition diagnostic logging, keep passes, NO IPA. Logging only inside notex presents: commit_state 0/1/2/other plus taint/cap splits; no behaviour change, 910/911/229 guarded. Counters in census part2p44/9 68/68. Every pass kept.

- Phase1326 local: Nonblit-commitstate composition diagnostic logging, keep passes, NO IPA. Logging only inside all non-blit presents: commit_state 0/1/2/other plus taint/cap splits, completing commitstate coverage for every present outcome; no behaviour change, 910/911/229 guarded. Counters in census part2p44/9 80/80. Every pass kept.

- Phase1327 local: Census part2p44 split before 91 diagnostic logging, keep passes, NO IPA. Census part2p44 split before 91: 80 split into part2p44 40/40 + part2p45 42/42, identical counters/order plus census2p44split1327 pair in part2p45, logging only; no behaviour change, 910/911/229 guarded. Counters in census part2p45 42/42. Every pass kept.

- Phase1328 local: Blit-pdclear composition diagnostic logging, keep passes, NO IPA. Logging only inside blit presents: present-dirty, swap passes0, clears0, loads0, DontCare passes and last-DontCare splits, naming stale-swap blits by write composition; no behaviour change, 910/911/229 guarded. Counters in census part2p45/9 54/54. Every pass kept.

- Phase1329 local: Faulthold-pdclear composition diagnostic logging, keep passes, NO IPA. Logging only inside faulthold presents: present-dirty, swap passes0, clears0, loads0, DontCare passes and last-DontCare splits; no behaviour change, 910/911/229 guarded. Counters in census part2p45/9 66/66. Every pass kept.

- Phase1330 local: Tornskip-pdclear composition diagnostic logging, keep passes, NO IPA. Logging only inside tornskip presents: present-dirty, swap passes0, clears0, loads0, DontCare passes and last-DontCare splits; no behaviour change, 910/911/229 guarded. Counters in census part2p45/9 78/78. Every pass kept.

- Phase1331 local: Nowritehold-pdclear composition diagnostic logging, keep passes, NO IPA. Logging only inside nowritehold presents: present-dirty, swap passes0, clears0, loads0, DontCare passes and last-DontCare splits; no behaviour change, 910/911/229 guarded. Counters in census part2p45/9 90/90. Every pass kept.

- Phase1332 local: Census part2p45 split before 91 diagnostic logging, keep passes, NO IPA. Census part2p45 split before 91: 90 split into part2p45 44/44 + part2p46 48/48, identical counters/order plus census2p45split1332 pair in part2p46, logging only; no behaviour change, 910/911/229 guarded. Counters in census part2p46 48/48. Every pass kept.

- Phase1333 local: Noenc-pdclear composition diagnostic logging, keep passes, NO IPA. Logging only inside noenc presents: present-dirty, swap passes0, clears0, loads0, DontCare passes and last-DontCare splits; no behaviour change, 910/911/229 guarded. Counters in census part2p46/9 60/60. Every pass kept.

- Phase1334 local: Retry-pdclear composition diagnostic logging, keep passes, NO IPA. Logging only inside retry presents: present-dirty, swap passes0, clears0, loads0, DontCare passes and last-DontCare splits; no behaviour change, 910/911/229 guarded. Counters in census part2p46/9 72/72. Every pass kept.

- Phase1335 local: Nodrawable-pdclear composition diagnostic logging, keep passes, NO IPA. Logging only inside nodrawable presents: present-dirty, swap passes0, clears0, loads0, DontCare passes and last-DontCare splits; no behaviour change, 910/911/229 guarded. Counters in census part2p46/9 84/84. Every pass kept.

- Phase1336 local: Census part2p46 split before 91 diagnostic logging, keep passes, NO IPA. Census part2p46 split before 91: 84 split into part2p46 42/42 + part2p47 44/44, identical counters/order plus census2p46split1336 pair in part2p47, logging only; no behaviour change, 910/911/229 guarded. Counters in census part2p47 44/44. Every pass kept.

- Phase1337 local: Fmtmismatch-pdclear composition diagnostic logging, keep passes, NO IPA. Logging only inside fmtmismatch presents: present-dirty, swap passes0, clears0, loads0, DontCare passes and last-DontCare splits; no behaviour change, 910/911/229 guarded. Counters in census part2p47/9 56/56. Every pass kept.

- Phase1338 local: Notex-pdclear composition diagnostic logging, keep passes, NO IPA. Logging only inside notex presents: present-dirty, swap passes0, clears0, loads0, DontCare passes and last-DontCare splits; no behaviour change, 910/911/229 guarded. Counters in census part2p47/9 68/68. Every pass kept.

- Phase1339 local: Nonblit-pdclear composition diagnostic logging, keep passes, NO IPA. Logging only inside non-blit presents: present-dirty, swap passes0, clears0, loads0, DontCare passes and last-DontCare splits, completing pdclear coverage for every present outcome; no behaviour change, 910/911/229 guarded. Counters in census part2p47/9 80/80. Every pass kept.

- Phase1340 local: Census part2p47 split before 91 diagnostic logging, keep passes, NO IPA. Census part2p47 split before 91: 80 split into part2p47 40/40 + part2p48 42/42, identical counters/order plus census2p47split1340 pair in part2p48, logging only; no behaviour change, 910/911/229 guarded. Counters in census part2p48 42/42. Every pass kept.

- Phase1341 local: Blit-errstate composition diagnostic logging, keep passes, NO IPA. Logging only inside blit presents: cb-errors, seg-discards, torn-skips, taint, cap and fault-near splits; no behaviour change, 910/911/229 guarded. Counters in census part2p48/9 54/54. Every pass kept.

- Phase1342 local: Faulthold-errstate composition diagnostic logging, keep passes, NO IPA. Logging only inside faulthold presents: cb-errors, seg-discards, torn-skips, taint, cap and fault-near splits; no behaviour change, 910/911/229 guarded. Counters in census part2p48/9 66/66. Every pass kept.

- Phase1343 local: Tornskip-errstate composition diagnostic logging, keep passes, NO IPA. Logging only inside tornskip presents: cb-errors, seg-discards, torn-skips, taint, cap and fault-near splits; no behaviour change, 910/911/229 guarded. Counters in census part2p48/9 78/78. Every pass kept.

- Phase1344 local: Nowritehold-errstate composition diagnostic logging, keep passes, NO IPA. Logging only inside nowritehold presents: cb-errors, seg-discards, torn-skips, taint, cap and fault-near splits; no behaviour change, 910/911/229 guarded. Counters in census part2p48/9 90/90. Every pass kept.

- Phase1345 local: Census part2p48 split before 91 diagnostic logging, NO IPA. Census part2p48 split before 91: 90 split into part2p48 44/44 + part2p49 48/48, identical counters/order plus census2p48split1345 pair in part2p49, logging only; no behaviour change, 910/911/229 guarded. Counters in census part2p49 48/48. Every pass kept.

- Phase1346 local: Noenc-errstate composition diagnostic logging, NO IPA. Logging only inside noenc presents: cb-errors, seg-discards, torn-skips, taint, cap and fault-near splits; no behaviour change, 910/911/229 guarded. Counters in census part2p49 60/60. Every pass kept.

- Phase1347 local: Retry-errstate composition diagnostic logging, NO IPA. Logging only inside retry presents: cb-errors, seg-discards, torn-skips, taint, cap and fault-near splits; no behaviour change, 910/911/229 guarded. Counters in census part2p49 72/72. Every pass kept.

- Phase1348 local: Nodrawable-errstate composition diagnostic logging, NO IPA. Logging only inside nodrawable presents: cb-errors, seg-discards, torn-skips, taint, cap and fault-near splits; no behaviour change, 910/911/229 guarded. Counters in census part2p49 84/84. Every pass kept.

- Phase1349 local: Census part2p49 split before 91 diagnostic logging, NO IPA. Census part2p49 split before 91: 84 split into part2p49 42/42 + part2p50 44/44, identical counters/order plus census2p49split1349 pair in part2p50, logging only; no behaviour change, 910/911/229 guarded. Counters in census part2p50 44/44. Every pass kept.

- Phase1350 local: Fmtmismatch-errstate composition diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: cb-errors, seg-discards, torn-skips, taint, cap and fault-near splits; no behaviour change, 910/911/229 guarded. Counters in census part2p50 56/56. Every pass kept.

- Phase1351 local: Notex-errstate composition diagnostic logging, NO IPA. Logging only inside notex presents: cb-errors, seg-discards, torn-skips, taint, cap and fault-near splits; no behaviour change, 910/911/229 guarded. Counters in census part2p50 68/68. Every pass kept.

- Phase1352 local: Nonblit-errstate composition diagnostic logging, NO IPA. Logging only inside all non-blit presents, completing errstate coverage for every present outcome: cb-errors, seg-discards, torn-skips, taint, cap and fault-near splits; no behaviour change, 910/911/229 guarded. Counters in census part2p50 80/80. Every pass kept.

- Phase1353 local: Census part2p50 split before 91 diagnostic logging, NO IPA. Logging only: part2p50 80 split into part2p50 40/40 + part2p51 42/42, identical counters/order plus census2p50split1353 pair in part2p51; no behaviour change, 910/911/229 guarded. Counters in census part2p50 40/40 + part2p51 42/42. Every pass kept.

- Phase1354 local: Blit-qstate composition diagnostic logging, NO IPA. Logging only inside blit presents: present-CB inflight, inflight-full, queue-poisoned, present-CB errors, drawable skips and fmt-mismatch splits; no behaviour change, 910/911/229 guarded. Counters in census part2p51 54/54. Every pass kept.

- Phase1355 local: Faulthold-qstate composition diagnostic logging, NO IPA. Logging only inside faulthold presents: present-CB inflight, inflight-full, queue-poisoned, present-CB errors, drawable skips and fmt-mismatch splits; no behaviour change, 910/911/229 guarded. Counters in census part2p51 66/66. Every pass kept.

- Phase1356 local: Tornskip-qstate composition diagnostic logging, NO IPA. Logging only inside tornskip presents: present-CB inflight, inflight-full, queue-poisoned, present-CB errors, drawable skips and fmt-mismatch splits; no behaviour change, 910/911/229 guarded. Counters in census part2p51 78/78. Every pass kept.

- Phase1357 local: Nowritehold-qstate composition diagnostic logging, NO IPA. Logging only inside nowritehold presents: present-CB inflight, inflight-full, queue-poisoned, present-CB errors, drawable skips and fmt-mismatch splits; no behaviour change, 910/911/229 guarded. Counters in census part2p51 90/90. Every pass kept.

- Phase1358 local: Census part2p51 split before 91 diagnostic logging, NO IPA. Logging only: part2p51 90 split into part2p51 44/44 + part2p52 48/48, identical counters/order plus census2p51split1358 pair in part2p52; no behaviour change, 910/911/229 guarded. Counters in census part2p51 44/44 + part2p52 48/48. Every pass kept.

- Phase1359 local: Noenc-qstate composition diagnostic logging, NO IPA. Logging only inside noenc presents: present-CB inflight, inflight-full, queue-poisoned, present-CB errors, drawable skips and fmt-mismatch splits; no behaviour change, 910/911/229 guarded. Counters in census part2p52 60/60. Every pass kept.

- Phase1360 local: Retry-qstate composition diagnostic logging, NO IPA. Logging only inside retry presents: present-CB inflight, inflight-full, queue-poisoned, present-CB errors, drawable skips and fmt-mismatch splits; no behaviour change, 910/911/229 guarded. Counters in census part2p52 72/72. Every pass kept.

- Phase1361 local: Nodrawable-qstate composition diagnostic logging, NO IPA. Logging only inside nodrawable presents: present-CB inflight, inflight-full, queue-poisoned, present-CB errors, drawable skips and fmt-mismatch splits; no behaviour change, 910/911/229 guarded. Counters in census part2p52 84/84. Every pass kept.

- Phase1362 local: Census part2p52 split before 91 diagnostic logging, NO IPA. Logging only: part2p52 84 split into part2p52 42/42 + part2p53 44/44, identical counters/order plus census2p52split1362 pair in part2p53; no behaviour change, 910/911/229 guarded. Counters in census part2p52 42/42 + part2p53 44/44. Every pass kept.

- Phase1363 local: Fmtmismatch-qstate composition diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: present-CB inflight, inflight-full, queue-poisoned, present-CB errors, drawable skips and fmt-mismatch splits; no behaviour change, 910/911/229 guarded. Counters in census part2p53 56/56. Every pass kept.

- Phase1364 local: Notex-qstate composition diagnostic logging, NO IPA. Logging only inside notex presents: present-CB inflight, inflight-full, queue-poisoned, present-CB errors, drawable skips and fmt-mismatch splits; no behaviour change, 910/911/229 guarded. Counters in census part2p53 68/68. Every pass kept.

- Phase1365 local: Nonblit-qstate composition diagnostic logging, NO IPA. Logging only inside all non-blit presents, completing qstate coverage for every present outcome: present-CB inflight, inflight-full, queue-poisoned, present-CB errors, drawable skips and fmt-mismatch splits; no behaviour change, 910/911/229 guarded. Counters in census part2p53 80/80. Every pass kept.

- Phase1366 local: Census part2p53 split before 91 diagnostic logging, NO IPA. Logging only: part2p53 80 split into part2p53 40/40 + part2p54 42/42, identical counters/order plus census2p53split1366 pair in part2p54; no behaviour change, 910/911/229 guarded. Counters in census part2p53 40/40 + part2p54 42/42. Every pass kept.

- Phase1367 local: Blit-mixstate composition diagnostic logging, NO IPA. Logging only inside blit presents: taint, present-dirty, holds, cap, nowrite and fault-near splits, naming stale-swap blits by hold/taint state; no behaviour change, 910/911/229 guarded. Counters in census part2p54 54/54. Every pass kept.

- Phase1368 local: Faulthold-mixstate composition diagnostic logging, NO IPA. Logging only inside faulthold presents: taint, present-dirty, holds, cap, nowrite and fault-near splits; no behaviour change, 910/911/229 guarded. Counters in census part2p54 66/66. Every pass kept.

- Phase1369 local: Tornskip-mixstate composition diagnostic logging, NO IPA. Logging only inside tornskip presents: taint, present-dirty, holds, cap, nowrite and fault-near splits; no behaviour change, 910/911/229 guarded. Counters in census part2p54 78/78. Every pass kept.

- Phase1370 local: Nowritehold-mixstate composition diagnostic logging, NO IPA. Logging only inside nowritehold presents: taint, present-dirty, holds, cap, nowrite and fault-near splits; no behaviour change, 910/911/229 guarded. Counters in census part2p54 90/90. Every pass kept.

- Phase1371 local: Census 2p54 split before 91 diagnostic logging, NO IPA. Logging only: 2p54 90 split into 2p54 44/44 + 2p55 48/48, identical counters/order plus census2p54split1371 pair in 2p55; no behaviour change, 910/911/229 guarded. Counters in census 2p54 44/44 + 2p55 48/48. Every pass kept.

- Phase1372 local: Noenc-mixstate composition diagnostic logging, NO IPA. Logging only inside noenc presents: taint, present-dirty, holds, cap, nowrite and fault-near splits; no behaviour change, 910/911/229 guarded. Counters in census part2p55 60/60. Every pass kept.

- Phase1373 local: Retry-mixstate diagnostic logging, NO IPA. Logging only inside retry presents: taint, present-dirty, holds, cap, nowrite and fault-near splits; no behaviour change, 910/911/229 guarded. Counters in census part2p55 72/72. Every pass kept.

- Phase1374 local: Nodrawable-mixstate diagnostic logging, NO IPA. Logging only inside nodrawable presents: taint, present-dirty, holds, cap, nowrite and fault-near splits; no behaviour change, 910/911/229 guarded. Counters in census part2p55 84/84. Every pass kept.

- Phase1375 local: Census 2p55 split before 91 diagnostic logging, NO IPA. Logging only: 2p55 84 split into 2p55 42/42 + 2p56 44/44, identical counters/order plus census2p55split1375 pair in 2p56; no behaviour change, 910/911/229 guarded. Counters in census 2p55 42/42 + 2p56 44/44. Every pass kept.

- Phase1376 local: Fmtmismatch-mixstate diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: taint, present-dirty, holds, cap, nowrite and fault-near splits; no behaviour change, 910/911/229 guarded. Counters in census part2p56 56/56. Every pass kept.

- Phase1377 local: Notex-mixstate diagnostic logging, NO IPA. Logging only inside notex presents: taint, present-dirty, holds, cap, nowrite and fault-near splits; no behaviour change, 910/911/229 guarded. Counters in census part2p56 68/68. Every pass kept.

- Phase1378 local: Nonblit-mixstate diagnostic logging, NO IPA. Logging only inside all non-blit presents: taint, present-dirty, holds, cap, nowrite and fault-near splits, completing mixstate coverage; no behaviour change, 910/911/229 guarded. Counters in census part2p56 80/80. Every pass kept.

- Phase1379 local: Census 2p56 split before 91 diagnostic logging, NO IPA. Logging only: 2p56 split into 2p56 40/40 + 2p57 42/42, identical counters/order plus census2p56split1379 pair in 2p57; no behaviour change, 910/911/229 guarded. Counters in census 2p56 40/40 + 2p57 42/42. Every pass kept.

- Phase1380 local: Blit-prevframe diagnostic logging, NO IPA. Logging only inside blit presents: previous-frame passes/clears/loads zero, DontCare, commit-state and taint splits; no behaviour change, 910/911/229 guarded. Counters in census part2p57 54/54. Every pass kept.

- Phase1381 local: Faulthold-prevframe diagnostic logging, NO IPA. Logging only inside faulthold presents: previous-frame passes/clears/loads zero, DontCare, commit-state and taint splits; no behaviour change, 910/911/229 guarded. Counters in census part2p57 66/66. Every pass kept.

- Phase1382 local: Tornskip-prevframe diagnostic logging, NO IPA. Logging only inside tornskip presents: previous-frame passes/clears/loads zero, DontCare, commit-state and taint splits; no behaviour change, 910/911/229 guarded. Counters in census part2p57 78/78. Every pass kept.

- Phase1383 local: Nowritehold-prevframe diagnostic logging, NO IPA. Logging only inside nowritehold presents: previous-frame passes/clears/loads zero, DontCare, commit-state and taint splits; no behaviour change, 910/911/229 guarded. Counters in census part2p57 90/90. Every pass kept.

- Phase1384 local: Census 2p57 split before 91 diagnostic logging, NO IPA. Logging only: 2p57 split into 2p57 44/44 + 2p58 48/48, identical counters/order plus census2p57split1384 pair in 2p58; no behaviour change, 910/911/229 guarded. Counters in census 2p57 44/44 + 2p58 48/48. Every pass kept.

- Phase1385 local: Noenc-prevframe diagnostic logging, NO IPA. Logging only inside noenc presents: previous-frame passes/clears/loads zero, DontCare, commit-state and taint splits; no behaviour change, 910/911/229 guarded. Counters in census part2p58 60/60. Every pass kept.

- Phase1386 local: Retry-prevframe diagnostic logging, NO IPA. Logging only inside retry presents: previous-frame passes/clears/loads zero, DontCare, commit-state and taint splits; no behaviour change, 910/911/229 guarded. Counters in census part2p58 72/72. Every pass kept.

- Phase1387 local: Nodrawable-prevframe diagnostic logging, NO IPA. Logging only inside nodrawable presents: previous-frame passes/clears/loads zero, DontCare, commit-state and taint splits; no behaviour change, 910/911/229 guarded. Counters in census part2p58 84/84. Every pass kept.

- Phase1388 local: Census 2p58 split before 91 diagnostic logging, NO IPA. Logging only: 2p58 split into 2p58 42/42 + 2p59 44/44, identical counters/order plus census2p58split1388 pair in 2p59; no behaviour change, 910/911/229 guarded. Counters in census 2p58 42/42 + 2p59 44/44. Every pass kept.

- Phase1389 local: Fmtmismatch-prevframe diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: previous-frame passes/clears/loads zero, DontCare, commit-state and taint splits; no behaviour change, 910/911/229 guarded. Counters in census part2p59 56/56. Every pass kept.

- Phase1390 local: Notex-prevframe diagnostic logging, NO IPA. Logging only inside notex presents: previous-frame passes/clears/loads zero, DontCare, commit-state and taint splits; no behaviour change, 910/911/229 guarded. Counters in census part2p59 68/68. Every pass kept.

- Phase1391 local: Nonblit-prevframe diagnostic logging, NO IPA. Logging only inside nonblit presents: previous-frame passes/clears/loads zero, DontCare, commit-state and taint splits; no behaviour change, 910/911/229 guarded. Counters in census part2p59 80/80. Every pass kept.

- Phase1392 local: Census 2p59 split before 91 diagnostic logging, NO IPA. Logging only: 2p59 split into 2p59 40/40 + 2p60 42/42, identical counters/order plus census2p59split1392 pair in 2p60; no behaviour change, 910/911/229 guarded. Counters in census 2p59 40/40 + 2p60 42/42. Every pass kept.

- Phase1393 local: Blit-seqstate diagnostic logging, NO IPA. Logging only inside blit presents: previous-outcome blit/torn/hold, previous nowrite/cap and previous taint-age splits; no behaviour change, 910/911/229 guarded. Counters in census part2p60 54/54. Every pass kept.

- Phase1394 local: Faulthold-seqstate diagnostic logging, NO IPA. Logging only inside faulthold presents: previous-outcome blit/torn/hold, previous nowrite/cap and previous taint-age splits; no behaviour change, 910/911/229 guarded. Counters in census part2p60 66/66. Every pass kept.

- Phase1395 local: Tornskip-seqstate diagnostic logging, NO IPA. Logging only inside tornskip presents: previous-outcome blit/torn/hold, previous nowrite/cap and previous taint-age splits; no behaviour change, 910/911/229 guarded. Counters in census part2p60 78/78. Every pass kept.

- Phase1396 local: Nowritehold-seqstate diagnostic logging, NO IPA. Logging only inside nowritehold presents: previous-outcome blit/torn/hold, previous nowrite/cap and previous taint-age splits; no behaviour change, 910/911/229 guarded. Counters in census part2p60 90/90. Every pass kept.

- Phase1397 local: Census 2p60 split before 91 diagnostic logging, NO IPA. Logging only: 2p60 split into 2p60 44/44 + 2p61 48/48, identical counters/order plus census2p60split1397 pair in 2p61; no behaviour change, 910/911/229 guarded. Counters in census 2p60 44/44 + 2p61 48/48. Every pass kept.

- Phase1398 local: Noenc-seqstate diagnostic logging, NO IPA. Logging only inside noenc presents: previous-outcome blit/torn/hold, previous nowrite/cap and previous taint-age splits; no behaviour change, 910/911/229 guarded. Counters in census part2p61 60/60. Every pass kept.

- Phase1399 local: Retry-seqstate diagnostic logging, NO IPA. Logging only inside retry presents: previous-outcome blit/torn/hold, previous nowrite/cap and previous taint-age splits; no behaviour change, 910/911/229 guarded. Counters in census part2p61 72/72. Every pass kept.

- Phase1400 local: Nodrawable-seqstate diagnostic logging, NO IPA. Logging only inside nodrawable presents: previous-outcome blit/torn/hold, previous nowrite/cap and previous taint-age splits; no behaviour change, 910/911/229 guarded. Counters in census part2p61 84/84. Every pass kept.

- Phase1401 local: Census 2p61 split before 91 diagnostic logging, NO IPA. Logging only census split: part2p61 84 split into part2p61 42/42 + part2p62 44/44, identical counters/order plus split pair; no behaviour change, 910/911/229 guarded. Counters in census part2p62 44/44. Every pass kept.

- Phase1402 local: Fmtmismatch-seqstate diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: previous-outcome blit/torn/hold, previous nowrite/cap and previous taint-age splits; no behaviour change, 910/911/229 guarded. Counters in census part2p62 56/56. Every pass kept.

- Phase1403 local: Notex-seqstate diagnostic logging, NO IPA. Logging only inside notex presents: previous-outcome blit/torn/hold, previous nowrite/cap and previous taint-age splits; no behaviour change, 910/911/229 guarded. Counters in census part2p62 68/68. Every pass kept.

- Phase1404 local: Nonblit-seqstate diagnostic logging, NO IPA. Logging only inside all non-blit presents: previous-outcome blit/torn/hold, previous nowrite/cap and previous taint-age splits, completing seqstate coverage for every present outcome; no behaviour change, 910/911/229 guarded. Counters in census part2p62 80/80. Every pass kept.

- Phase1405 local: Census 2p62 split before 91 diagnostic logging, NO IPA. Logging only census split: part2p62 80 split into part2p62 40/40 + part2p63 42/42, identical counters/order plus census2p62split1405 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p63 42/42. Every pass kept.

- Phase1406 local: Blit-agestate diagnostic logging, NO IPA. Logging only inside blit presents: taint-age 0/1/2/>=3 plus after-nowrite/after-cap splits, naming stale-swap presents by fault-episode age; no behaviour change, 910/911/229 guarded. Counters in census part2p63 54/54. Every pass kept.

- Phase1407 local: Faulthold-agestate diagnostic logging, NO IPA. Logging only inside faulthold presents: taint-age 0/1/2/>=3 plus after-nowrite/after-cap splits, naming stale-swap presents by fault-episode age; no behaviour change, 910/911/229 guarded. Counters in census part2p63 66/66. Every pass kept.

- Phase1408 local: Tornskip-agestate diagnostic logging, NO IPA. Logging only inside tornskip presents: taint-age 0/1/2/>=3 plus after-nowrite/after-cap splits, naming stale-swap presents by fault-episode age; no behaviour change, 910/911/229 guarded. Counters in census part2p63 78/78. Every pass kept.

- Phase1409 local: Nowritehold-agestate diagnostic logging, NO IPA. Logging only inside nowritehold presents: taint-age 0/1/2/>=3 plus after-nowrite/after-cap splits, naming stale-swap presents by fault-episode age; no behaviour change, 910/911/229 guarded. Counters in census part2p63 90/90. Every pass kept.

- Phase1410 local: Census 2p63 split before 91 diagnostic logging, NO IPA. Logging only: census part2p63 90 split into part2p63 44/44 + part2p64 48/48, identical counters/order plus census2p63split1410 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p63 44/44 + part2p64 48/48. Every pass kept.

- Phase1411 local: Noenc-agestate diagnostic logging, NO IPA. Logging only inside noenc presents: taint-age 0/1/2/>=3 plus after-nowrite/after-cap splits, naming stale-swap presents by fault-episode age; no behaviour change, 910/911/229 guarded. Counters in census part2p64 60/60. Every pass kept.

- Phase1412 local: Retry-agestate diagnostic logging, NO IPA. Logging only inside retry presents: taint-age 0/1/2/>=3 plus after-nowrite/after-cap splits, naming stale-swap presents by fault-episode age; no behaviour change, 910/911/229 guarded. Counters in census part2p64 72/72. Every pass kept.

- Phase1413 local: Nodrawable-agestate diagnostic logging, NO IPA. Logging only inside nodrawable presents: taint-age 0/1/2/>=3 plus after-nowrite/after-cap splits, naming stale-swap presents by fault-episode age; no behaviour change, 910/911/229 guarded. Counters in census part2p64 84/84. Every pass kept.

- Phase1414 local: Census 2p64 split before 91 diagnostic logging, NO IPA. Logging only : census part2p64 84 split into part2p64 42/42 + part2p65 44/44, identical counters/order plus census2p64split1414 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p64 42/42 + part2p65 44/44. Every pass kept.

- Phase1415 local: Fmtmismatch-agestate diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: taint-age 0/1/2/>=3 plus after-nowrite/after-cap splits, naming stale-swap presents by fault-episode age; no behaviour change, 910/911/229 guarded. Counters in census part2p65 56/56. Every pass kept.

- Phase1416 local: Notex-agestate diagnostic logging, NO IPA. Logging only inside notex presents: taint-age 0/1/2/>=3 plus after-nowrite/after-cap splits, naming stale-swap presents by fault-episode age; no behaviour change, 910/911/229 guarded. Counters in census part2p65 68/68. Every pass kept.

- Phase1417 local: Nonblit-agestate diagnostic logging, NO IPA. Logging only inside all non-blit presents: taint-age 0/1/2/>=3 plus after-nowrite/after-cap splits, naming stale-swap presents by fault-episode age, completing agestate coverage for every present outcome; no behaviour change, 910/911/229 guarded. Counters in census part2p65 80/80. Every pass kept.

- Phase1418 local: Census part2p65 split before 91 diagnostic logging, keep passes, NO IPA. Logging only census split: part2p65 80 split into part2p65 40/40 + part2p66 42/42, identical counters/order plus census2p65split1418 pair in part2p66; no behaviour change, 910/911/229 guarded. Counters in census part2p65 40/40 + part2p66 42/42. Every pass kept.

- Phase1419 local: Blit-gapstate diagnostic logging, keep passes, NO IPA. Logging only inside blit presents: nowrite-gap 0/1/2 plus cap-gap 0/1/2 splits since last nowrite/cap event, naming stale-swap presents by event clustering; no behaviour change, 910/911/229 guarded. Counters in census part2p66 54/54. Every pass kept.

- Phase1420 local: Faulthold-gapstate diagnostic logging, keep passes, NO IPA. Logging only inside faulthold presents: nowrite-gap 0/1/2 plus cap-gap 0/1/2 splits since last nowrite/cap event, naming stale-swap presents by event clustering; no behaviour change, 910/911/229 guarded. Counters in census part2p66 66/66. Every pass kept.

- Phase1421 local: Tornskip-gapstate diagnostic logging, keep passes, NO IPA. Logging only inside tornskip presents: nowrite-gap 0/1/2 plus cap-gap 0/1/2 splits since last nowrite/cap event, naming stale-swap presents by event clustering; no behaviour change, 910/911/229 guarded. Counters in census part2p66 78/78. Every pass kept.

- Phase1422 local: Nowritehold-gapstate diagnostic logging, keep passes, NO IPA. Logging only inside nowritehold presents: nowrite-gap 0/1/2 plus cap-gap 0/1/2 splits since last nowrite/cap event, naming stale-swap presents by event clustering; no behaviour change, 910/911/229 guarded. Counters in census part2p66 90/90. Every pass kept.

- Phase1423 local: Census part2p66 split before 91 diagnostic logging, NO IPA. Logging only: part2p66 90 split into part2p66 44/44 + part2p67 48/48, identical counters/order plus census2p66split1423 pair in part2p67; no behaviour change, 910/911/229 guarded. Counters in census part2p66 44/44 + part2p67 48/48. Every pass kept.

- Phase1424 local: Noenc-gapstate diagnostic logging, NO IPA. Logging only inside noenc presents: nowrite-gap 0/1/2 plus cap-gap 0/1/2 splits since last nowrite/cap event, naming stale-swap presents by event clustering; no behaviour change, 910/911/229 guarded. Counters in census part2p67 60/60. Every pass kept.

- Phase1425 local: Retry-gapstate diagnostic logging, NO IPA. Logging only inside retry presents: nowrite-gap 0/1/2 plus cap-gap 0/1/2 splits since last nowrite/cap event, naming stale-swap presents by event clustering; no behaviour change, 910/911/229 guarded. Counters in census part2p67 72/72. Every pass kept.

- Phase1426 local: Nodrawable-gapstate diagnostic logging, NO IPA. Logging only inside nodrawable presents: nowrite-gap 0/1/2 plus cap-gap 0/1/2 splits since last nowrite/cap event, naming stale-swap presents by event clustering; no behaviour change, 910/911/229 guarded. Counters in census part2p67 84/84. Every pass kept.

- Phase1427 local: Census part2p67 split before 91 diagnostic logging, NO IPA. Logging only: part2p67 84 split into part2p67 42/42 + part2p68 44/44, identical counters/order plus census2p67split1427 pair in part2p68; no behaviour change, 910/911/229 guarded. Counters in census part2p67 42/42 + part2p68 44/44. Every pass kept.

- Phase1428 local: Fmtmismatch-gapstate diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: nowrite-gap 0/1/2 plus cap-gap 0/1/2 splits since last nowrite/cap event, naming stale-swap presents by event clustering; no behaviour change, 910/911/229 guarded. Counters in census part2p68 56/56. Every pass kept.

- Phase1429 local: Notex-gapstate diagnostic logging, NO IPA. Logging only inside notex presents: nowrite-gap 0/1/2 plus cap-gap 0/1/2 splits since last nowrite/cap event, naming stale-swap presents by event clustering; no behaviour change, 910/911/229 guarded. Counters in census part2p68 68/68. Every pass kept.

- Phase1430 local: Nonblit-gapstate diagnostic logging, NO IPA. Logging only inside all non-blit presents: nowrite-gap 0/1/2 plus cap-gap 0/1/2 splits since last nowrite/cap event, completing gapstate coverage for every present outcome; no behaviour change, 910/911/229 guarded. Counters in census part2p68 80/80. Every pass kept.

- Phase1431 local: Census part2p68 split before 91 diagnostic logging, NO IPA. Logging only census split: part2p68 80 split into part2p68 40/40 + part2p69 42/42, identical counters/order plus split pair; no behaviour change, 910/911/229 guarded. Counters in census part2p69 42/42. Every pass kept.

- Phase1432 local: Blit-gapage diagnostic logging, NO IPA. Logging only inside blit presents: nowrite-gap>=3, cap-gap>=3, taint-age>=3, previous-nowrite, previous-cap and previous-taint splits, naming stale-swap blits by distant-event state; no behaviour change, 910/911/229 guarded. Counters in census part2p69 54/54. Every pass kept.

- Phase1433 local: Faulthold-gapage diagnostic logging, keep passes, NO IPA. Logging only inside faulthold presents: nowrite-gap>=3, cap-gap>=3, taint-age>=3, previous-nowrite, previous-cap and previous-taint splits, naming stale-swap presents by distant-event state; no behaviour change, 910/911/229 guarded. Counters in census part2p69 66/66. Every pass kept.

- Phase1434 local: Tornskip-gapage diagnostic logging, keep passes, NO IPA. Logging only inside tornskip presents: nowrite-gap>=3, cap-gap>=3, taint-age>=3, previous-nowrite, previous-cap and previous-taint splits, naming stale-swap presents by distant-event state; no behaviour change, 910/911/229 guarded. Counters in census part2p69 78/78. Every pass kept.

- Phase1435 local: Nowritehold-gapage diagnostic logging, keep passes, NO IPA. Logging only inside nowritehold presents: nowrite-gap>=3, cap-gap>=3, taint-age>=3, previous-nowrite, previous-cap and previous-taint splits, naming stale-swap presents by distant-event state; no behaviour change, 910/911/229 guarded. Counters in census part2p69 90/90. Every pass kept.

- Phase1436 local: Census part2p69 split before 91 diagnostic logging, keep passes, NO IPA. Logging only census split: part2p69 90 split into part2p69 44/44 + part2p70 48/48, identical counters/order plus census2p69split1436 pair in part2p70; no behaviour change, 910/911/229 guarded. Counters in census part2p69 44/44 + part2p70 48/48. Every pass kept.

- Phase1437 local: Noenc-gapage diagnostic logging, keep passes, NO IPA. Logging only inside noenc presents: nowrite-gap>=3, cap-gap>=3, taint-age>=3, previous-nowrite, previous-cap and previous-taint splits, naming stale-swap presents by distant-event state; no behaviour change, 910/911/229 guarded. Counters in census part2p70 60/60. Every pass kept.

- Phase1438 local: Retry-gapage diagnostic logging, keep passes, NO IPA. Logging only inside retry presents: nowrite-gap>=3, cap-gap>=3, taint-age>=3, previous-nowrite, previous-cap and previous-taint splits, naming stale-swap presents by distant-event state; no behaviour change, 910/911/229 guarded. Counters in census part2p70/9 72/72. Every pass kept.

- Phase1439 local: Nodrawable-gapage diagnostic logging, keep passes, NO IPA. Logging only inside nodrawable presents: nowrite-gap>=3, cap-gap>=3, taint-age>=3, previous-nowrite, previous-cap and previous-taint splits, naming stale-swap presents by distant-event state; no behaviour change, 910/911/229 guarded. Counters in census part2p70/9 84/84. Every pass kept.

- Phase1440 local: Census part2p70 split before 91 diagnostic logging, keep passes, NO IPA. Logging only census split: part2p70 84 split into part2p70 42/42 + part2p71 44/44, identical counters/order plus census2p70split1440 pair in part2p71; no behaviour change, 910/911/229 guarded. Counters in census part2p70 42/42 + part2p71 44/44. Every pass kept.

- Phase1441 local: Fmtmismatch-gapage diagnostic logging, keep passes, NO IPA. Logging only inside fmtmismatch presents: nowrite-gap>=3, cap-gap>=3, taint-age>=3, previous-nowrite, previous-cap and previous-taint splits, naming stale-swap presents by distant-event state; no behaviour change, 910/911/229 guarded. Counters in census part2p71/9 56/56. Every pass kept.

- Phase1442 local: Notex-gapage diagnostic logging, keep passes, NO IPA. Logging only inside notex presents: nowrite-gap>=3, cap-gap>=3, taint-age>=3, previous-nowrite, previous-cap and previous-taint splits, naming stale-swap presents by distant-event state; no behaviour change, 910/911/229 guarded. Counters in census part2p71/9 68/68. Every pass kept.

- Phase1443 local: Nonblit-gapage diagnostic logging, NO IPA. Logging only inside nonblit presents: nowrite-gap>=3, cap-gap>=3, taint-age>=3, previous-nowrite, previous-cap and previous-taint splits, naming stale-swap presents by distant-event state; no behaviour change, 910/911/229 guarded. Counters in census part2p71 80/80. Every pass kept.

- Phase1444 local: Census part2p71 split before 91 diagnostic logging, NO IPA. Logging only: part2p71 80 split into part2p71 40/40 + part2p72 42/42, identical counters/order plus census2p71split1444 pair in part2p72; no behaviour change, 910/911/229 guarded. Counters in census part2p71 40/40 + part2p72 42/42. Every pass kept.

- Phase1445 local: Blit-prevmix diagnostic logging, NO IPA. Logging only inside blit presents: previous-frame passes>1, clears>1, loads>1, DontCare passes, previous commit-state 2 and previous commit-state 0 splits, naming stale-swap presents by previous-frame rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p72 54/54. Every pass kept.

- Phase1446 local: Faulthold-prevmix diagnostic logging, NO IPA. Logging only inside faulthold presents: previous-frame passes>1, clears>1, loads>1, DontCare passes, previous commit-state 2 and previous commit-state 0 splits, naming stale-swap presents by previous-frame rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p72 66/66. Every pass kept.

- Phase1447 local: Tornskip-prevmix diagnostic logging, NO IPA. Logging only inside tornskip presents: previous-frame passes>1, clears>1, loads>1, DontCare passes, previous commit-state 2 and previous commit-state 0 splits, naming stale-swap presents by previous-frame rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p72 78/78. Every pass kept.

- Phase1448 local: Nowritehold-prevmix diagnostic logging, NO IPA. Logging only inside nowritehold presents: previous-frame passes>1, clears>1, loads>1, DontCare passes, previous commit-state 2 and previous commit-state 0 splits, naming stale-swap presents by previous-frame rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p72 90/90. Every pass kept.

- Phase1449 local: Census 2p72 split before 91 diagnostic logging, NO IPA. Logging only census split: part2p72 90 split into part2p72 44/44 + part2p73 48/48, identical counters/order plus split pair; no behaviour change, 910/911/229 guarded. Counters in census part2p73 48/48. Every pass kept.

- Phase1450 local: Noenc-prevmix diagnostic logging, NO IPA. Logging only inside noenc presents: previous-frame passes>1, clears>1, loads>1, DontCare passes, previous commit-state 2 and previous commit-state 0 splits, naming stale-swap presents by previous-frame rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p73 60/60. Every pass kept.

- Phase1451 local: Retry-prevmix diagnostic logging, NO IPA. Logging only inside retry presents: previous-frame passes>1, clears>1, loads>1, DontCare passes, previous commit-state 2 and previous commit-state 0 splits, naming stale-swap presents by previous-frame rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p73 72/72. Every pass kept.

- Phase1452 local: Nodrawable-prevmix diagnostic logging, NO IPA. Logging only inside nodrawable presents: previous-frame passes>1, clears>1, loads>1, DontCare passes, previous commit-state 2 and previous commit-state 0 splits, naming stale-swap presents by previous-frame rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p73 84/84. Every pass kept.

- Phase1453 local: Census 2p73 split before 91 diagnostic logging, NO IPA. Logging only census part2p73 split: 84 split into part2p73 42/42 + part2p74 44/44, identical counters/order plus census2p73split1453 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p74 44/44. Every pass kept.

- Phase1453 local: Census 2p74 split before 91 diagnostic logging, NO IPA. Logging only census part2p74 split: 44 split into part2p74 22/22 + part2p75 24/24, identical counters/order plus census2p74split1453 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p75 24/24. Every pass kept.

- Phase1454 local: Fmtmismatch-prevmix diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: previous-frame passes>1, clears>1, loads>1, DontCare passes, previous commit-state 2 and previous commit-state 0 splits, naming stale-swap presents by previous-frame rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p75 36/36. Every pass kept.

- Phase1455 local: Notex-prevmix diagnostic logging, NO IPA. Logging only inside notex presents: previous-frame passes>1, clears>1, loads>1, DontCare passes, previous commit-state 2 and previous commit-state 0 splits, naming stale-swap presents by previous-frame rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p75 48/48. Every pass kept.

- Phase1456 local: Nonblit-prevmix diagnostic logging, NO IPA. Logging only inside all non-blit presents: previous-frame passes>1, clears>1, loads>1, DontCare passes, previous commit-state 2 and previous commit-state 0 splits, naming stale-swap presents by previous-frame rewrite depth, completing prevmix coverage for every present outcome; no behaviour change, 910/911/229 guarded. Counters in census part2p75 60/60. Every pass kept.

- Phase1457 local: Blit-prevdepth diagnostic logging, NO IPA. Logging only inside blit presents: previous-frame passes==1, clears==1, loads==1, DontCare passes>1, previous commit-state 1 and previous taint splits, naming stale-swap presents by previous-frame single-rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p75 72/72. Every pass kept.

- Phase1458 local: Faulthold-prevdepth diagnostic logging, NO IPA. Logging only inside faulthold presents: previous-frame passes==1, clears==1, loads==1, DontCare passes>1, previous commit-state 1 and previous taint splits, naming stale-swap presents by previous-frame single-rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p75 84/84. Every pass kept.

- Phase1459 local: Census 2p75 split before 91 diagnostic logging, NO IPA. Logging only census part2p75 split: 84 split into part2p75 42/42 + part2p76 44/44, identical counters/order plus census2p75split1459 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p75 42/42 + part2p76 44/44. Every pass kept.

- Phase1460 local: Tornskip-prevdepth diagnostic logging, NO IPA. Logging only inside tornskip presents: previous-frame passes==1, clears==1, loads==1, DontCare passes>1, previous commit-state 1 and previous taint splits, naming stale-swap presents by previous-frame single-rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p76 56/56. Every pass kept.

- Phase1461 local: Nowritehold-prevdepth diagnostic logging, NO IPA. Logging only inside nowritehold presents: previous-frame passes==1, clears==1, loads==1, DontCare passes>1, previous commit-state 1 and previous taint splits, naming stale-swap presents by previous-frame single-rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p76 68/68. Every pass kept.

- Phase1462 local: Noenc-prevdepth diagnostic logging, NO IPA. Logging only inside noenc presents: previous-frame passes==1, clears==1, loads==1, DontCare passes>1, previous commit-state 1 and previous taint splits, naming stale-swap presents by previous-frame single-rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p76 80/80. Every pass kept.

- Phase1463 local: Census 2p76 split before 91 diagnostic logging, NO IPA. Logging only census part2p76 split: 80 split into part2p76 40/40 + part2p77 42/42, identical counters/order plus census2p76split1463 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p76 40/40 + part2p77 42/42. Every pass kept.

- Phase1464 local: Retry-prevdepth diagnostic logging, NO IPA. Logging only inside retry presents: previous-frame passes==1, clears==1, loads==1, DontCare passes>1, previous commit-state 1 and previous taint splits, naming stale-swap presents by previous-frame single-rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p77 54/54. Every pass kept.

- Phase1465 local: Nodrawable-prevdepth diagnostic logging, NO IPA. Logging only inside nodrawable presents: previous-frame passes==1, clears==1, loads==1, DontCare passes>1, previous commit-state 1 and previous taint splits, naming stale-swap presents by previous-frame single-rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p77 66/66. Every pass kept.

- Phase1466 local: Fmtmismatch-prevdepth diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: previous-frame passes==1, clears==1, loads==1, DontCare passes>1, previous commit-state 1 and previous taint splits, naming stale-swap presents by previous-frame single-rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p77 78/78. Every pass kept.

- Phase1467 local: Notex-prevdepth diagnostic logging, NO IPA. Logging only inside notex presents: previous-frame passes==1, clears==1, loads==1, DontCare passes>1, previous commit-state 1 and previous taint splits, naming stale-swap presents by previous-frame single-rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p77 90/90. Every pass kept.

- Phase1468 local: Census 2p77 split before 91 diagnostic logging, NO IPA. Logging only: census part2p77 split before 91 into part2p77 44/44 + part2p78 48/48, identical counters/order plus census2p77split1468 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p78 48/48. Every pass kept.

- Phase1469 local: Nonblit-prevdepth diagnostic logging, NO IPA. Logging only inside all non-blit presents: previous-frame passes==1, clears==1, loads==1, DontCare passes>1, previous commit-state 1 and previous taint splits, completing prevdepth coverage for every present outcome; no behaviour change, 910/911/229 guarded. Counters in census part2p78 60/60. Every pass kept.

- Phase1470 local: Blit-curdepth diagnostic logging, NO IPA. Logging only inside blit presents: current-frame swap passes==1, clears==1, loads==1, DontCare passes>1, commit-state 1 and taint splits, naming stale-swap blits by current-frame single-rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p78 72/72. Every pass kept.

- Phase1471 local: Faulthold-curdepth diagnostic logging, NO IPA. Logging only inside faulthold presents: current-frame swap passes==1, clears==1, loads==1, DontCare passes>1, commit-state 1 and taint splits, naming held frames by current-frame single-rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p78 84/84. Every pass kept.

- Phase1472 local: Census 2p78 split before 91 diagnostic logging, NO IPA. Logging only: census part2p78 split before 91 into part2p78 44/44 + part2p79 42/42, identical counters/order plus census2p78split1472 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p79 42/42. Every pass kept.

- Phase1473 local: Tornskip-curdepth diagnostic logging, NO IPA. Logging only inside tornskip presents: current-frame swap passes==1, clears==1, loads==1, DontCare passes>1, commit-state 1 and taint splits, naming torn presents by current-frame single-rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p79 54/54. Every pass kept.

- Phase1474 local: Nowritehold-curdepth diagnostic logging, NO IPA. Logging only inside nowritehold presents: current-frame swap passes==1, clears==1, loads==1, DontCare passes>1, commit-state 1 and taint splits, naming nowritehold presents by current-frame single-rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p79 66/66. Every pass kept.

- Phase1475 local: Noenc-curdepth diagnostic logging, NO IPA. Logging only inside noenc presents: current-frame swap passes==1, clears==1, loads==1, DontCare passes>1, commit-state 1 and taint splits, naming noenc presents by current-frame single-rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p79 78/78. Every pass kept.

- Phase1476 local: Retry-curdepth diagnostic logging, NO IPA. Logging only inside retry presents: current-frame swap passes==1, clears==1, loads==1, DontCare passes>1, commit-state 1 and taint splits, naming retry presents by current-frame single-rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p79 90/90. Every pass kept.

- Phase1477 local: Census 2p79 split before 91 diagnostic logging, NO IPA. Logging only: census part2p79 split before 91 into part2p79 44/44 + part2p80 48/48, identical counters/order plus census2p79split1477 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p80 48/48. Every pass kept.

- Phase1478 local: Nodrawable-curdepth diagnostic logging, NO IPA. Logging only inside nodrawable presents: current-frame swap passes==1, clears==1, loads==1, DontCare passes>1, commit-state 1 and taint splits, naming nodrawable presents by current-frame single-rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p80 60/60. Every pass kept.

- Phase1479 local: Fmtmismatch-curdepth diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current-frame swap passes==1, clears==1, loads==1, DontCare passes>1, commit-state 1 and taint splits, naming stale-swap presents by current-frame single-rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p80 72/72. Every pass kept.

- Phase1480 local: Notex-curdepth diagnostic logging, NO IPA. Logging only inside notex presents: current-frame swap passes==1, clears==1, loads==1, DontCare passes>1, commit-state 1 and taint splits, naming stale-swap presents by current-frame single-rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p80 84/84. Every pass kept.

- Phase1481 local: Census 2p80 split before 91 diagnostic logging, NO IPA. Logging only census part2p80 split: 84 split into part2p80 42/42 + part2p81 44/44, identical counters/order plus census2p80split1481 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p80 42/42 + part2p81 44/44. Every pass kept.

- Phase1482 local: Nonblit-curdepth diagnostic logging, NO IPA. Logging only inside all non-blit presents: current-frame swap passes==1, clears==1, loads==1, DontCare passes>1, commit-state 1 and taint splits, naming stale-swap presents by current-frame single-rewrite depth, completing curdepth coverage for every present outcome; no behaviour change, 910/911/229 guarded. Counters in census part2p81 56/56. Every pass kept.

- Phase1483 local: Blit-curmix diagnostic logging, NO IPA. Logging only inside blit presents: current-frame swap passes>1, clears>1, loads>1, DontCare passes, commit-state 2 and commit-state 0 splits, naming stale-swap presents by current-frame rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p81 68/68. Every pass kept.

- Phase1484 local: Faulthold-curmix diagnostic logging, NO IPA. Logging only inside faulthold presents: current-frame swap passes>1, clears>1, loads>1, DontCare passes, commit-state 2 and commit-state 0 splits, naming stale-swap presents by current-frame rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p81 80/80. Every pass kept.

- Phase1485 local: Census 2p81 split before 91 diagnostic logging, NO IPA. Logging only census part2p81 split: 80 split into part2p81 40/40 + part2p82 42/42, identical counters/order plus census2p81split1485 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p81 40/40 + part2p82 42/42. Every pass kept.

- Phase1486 local: Tornskip-curmix diagnostic logging, NO IPA. Logging only inside tornskip presents: current-frame swap passes>1, clears>1, loads>1, DontCare passes, commit-state 2 and commit-state 0 splits, naming stale-swap presents by current-frame rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p82 54/54. Every pass kept.

- Phase1487 local: Nowritehold-curmix diagnostic logging, NO IPA. Logging only inside nowritehold presents: current-frame swap passes>1, clears>1, loads>1, DontCare passes, commit-state 2 and commit-state 0 splits, naming stale-swap presents by current-frame rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p82 66/66. Every pass kept.

- Phase1488 local: Noenc-curmix diagnostic logging, NO IPA. Logging only inside noenc presents: current-frame swap passes>1, clears>1, loads>1, DontCare passes, commit-state 2 and commit-state 0 splits, naming stale-swap presents by current-frame rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p82 78/78. Every pass kept.

- Phase1489 local: Retry-curmix diagnostic logging, NO IPA. Logging only inside retry presents: current-frame swap passes>1, clears>1, loads>1, DontCare passes, commit-state 2 and commit-state 0 splits, naming stale-swap presents by current-frame rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p82 90/90. Every pass kept.

- Phase1490 local: Census 2p82 split before 91 diagnostic logging, NO IPA. Logging only census part2p82 split: 90 split into part2p82 44/44 + part2p83 48/48, identical counters/order plus census2p82split1490 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p82 44/44 + part2p83 48/48. Every pass kept.

- Phase1491 local: Nodrawable-curmix diagnostic logging, NO IPA. Logging only inside nodrawable presents: current-frame swap passes>1, clears>1, loads>1, DontCare passes, commit-state 2 and commit-state 0 splits, naming stale-swap presents by current-frame rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p83 60/60. Every pass kept.

- Phase1492 local: Fmtmismatch-curmix diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current-frame swap passes>1, clears>1, loads>1, DontCare passes, commit-state 2 and commit-state 0 splits, naming stale-swap presents by current-frame rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p83 72/72. Every pass kept.

- Phase1493 local: Notex-curmix diagnostic logging, NO IPA. Logging only inside notex presents: current-frame swap passes>1, clears>1, loads>1, DontCare passes, commit-state 2 and commit-state 0 splits, naming stale-swap presents by current-frame rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p83 84/84. Every pass kept.

- Phase1494 local: Census 2p83 split before 91 diagnostic logging, NO IPA. Logging only census part2p83 split: 84 split into part2p83 42/42 + part2p84 44/44, identical counters/order plus census2p83split1494 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p83 42/42 + part2p84 44/44. Every pass kept.

- Phase1495 local: Nonblit-curmix diagnostic logging, NO IPA. Logging only inside non-blit presents: current-frame swap passes>1, clears>1, loads>1, DontCare passes, commit-state 2 and commit-state 0 splits, naming stale-swap presents by current-frame rewrite depth; no behaviour change, 910/911/229 guarded. Counters in census part2p84 56/56. Every pass kept.

- Phase1496 local: Blit-curzero diagnostic logging, NO IPA. Logging only inside blit presents: current-frame swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by current-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p84 68/68. Every pass kept.

- Phase1497 local: Faulthold-curzero diagnostic logging, NO IPA. Logging only inside faulthold presents: current-frame swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by current-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p84 80/80. Every pass kept.

- Phase1498 local: Census 2p84 split before 91 diagnostic logging, NO IPA. Logging only census part2p84 split: 80 split into part2p84 40/40 + part2p85 42/42, identical counters/order plus census2p84split1498 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p84 40/40 + part2p85 42/42. Every pass kept.

- Phase1499 local: Tornskip-curzero diagnostic logging, NO IPA. Logging only inside tornskip presents: current-frame swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by current-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p85 54/54. Every pass kept.

- Phase1500 local: Nowritehold-curzero diagnostic logging, NO IPA. Logging only inside nowritehold presents: current-frame swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by current-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p85 66/66. Every pass kept.

- Phase1501 local: Noenc-curzero diagnostic logging, NO IPA. Logging only inside noenc presents: current-frame swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by current-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p85/9 78/78. Every pass kept.

- Phase1502 local: Retry-curzero diagnostic logging, NO IPA. Logging only inside retry presents: current-frame swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by current-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p85/9 90/90. Every pass kept.

- Phase1503 local: Census 2p85 split before 91 diagnostic logging, NO IPA. Logging only census part2p85 split: 90 split into part2p85 44/44 + part2p86 48/48, identical counters/order plus census2p85split1503 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p85 44/44 + part2p86 48/48. Every pass kept.

- Phase1504 local: Nodrawable-curzero diagnostic logging, NO IPA. Logging only inside nodrawable presents: current-frame swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by current-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p86/9 60/60. Every pass kept.

- Phase1505 local: Fmtmismatch-curzero diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current-frame swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by current-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p86/9 72/72. Every pass kept.

- Phase1506 local: Notex-curzero diagnostic logging, NO IPA. Logging only inside notex presents: current-frame swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by current-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p86/9 84/84. Every pass kept.

- Phase1507 local: Census 2p86 split before 91 diagnostic logging, NO IPA. Logging only census part2p86 split: 84 split into part2p86 42/42 + part2p87 44/44, identical counters/order plus census2p86split1507 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p86 42/42 + part2p87 44/44. Every pass kept.

- Phase1508 local: Nonblit-curzero diagnostic logging, NO IPA. Logging only inside nonblit presents: current-frame swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by current-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p87/9 56/56. Every pass kept.

- Phase1509 local: Blit-prevzero diagnostic logging, NO IPA. Logging only inside blit presents: previous-frame swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by previous-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p87/9 68/68. Every pass kept.

- Phase1510 local: Faulthold-prevzero diagnostic logging, NO IPA. Logging only inside faulthold presents: previous-frame swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by previous-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p87/9 80/80. Every pass kept.

- Phase1511 local: Census 2p87 split before 91 diagnostic logging, NO IPA. Logging only census part2p87 split: 80 split into part2p87 42/42 + part2p88 40/40, identical counters/order plus census2p87split1511 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p87 42/42 + part2p88 40/40. Every pass kept.

- Phase1512 local: Tornskip-prevzero diagnostic logging, NO IPA. Logging only inside tornskip presents: previous-frame swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by previous-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p88/9 52/52. Every pass kept.

- Phase1513 local: Nowritehold-prevzero diagnostic logging, NO IPA. Logging only inside nowritehold presents: previous-frame swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by previous-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p88/9 64/64. Every pass kept.

- Phase1514 local: Noenc-prevzero diagnostic logging, NO IPA. Logging only inside noenc presents: previous-frame swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by previous-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p88 76/76. Every pass kept.

- Phase1515 local: Retry-prevzero diagnostic logging, NO IPA. Logging only inside retry presents: previous-frame swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by previous-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p88 88/88. Every pass kept.

- Phase1516 local: Census 2p88 split before 91 diagnostic logging, NO IPA. Logging only census part2p88 split: 88 split into part2p88 44/44 + part2p89 46/46, identical counters/order plus census2p88split1516 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p88 44/44 + part2p89 46/46. Every pass kept.

- Phase1517 local: Nodrawable-prevzero diagnostic logging, NO IPA. Logging only inside nodrawable presents: previous-frame swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by previous-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p89 58/58. Every pass kept.

- Phase1518 local: Fmtmismatch-prevzero diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: previous-frame swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by previous-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p89 70/70. Every pass kept.

- Phase1519 local: Notex-prevzero diagnostic logging, NO IPA. Logging only inside notex presents: previous-frame swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by previous-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p89 82/82. Every pass kept.

- Phase1520 local: Census 2p89 split before 91 diagnostic logging, NO IPA. Logging only census part2p89 split: 82 split into part2p89 42/42 + part2p90 42/42, identical counters/order plus census2p89split1520 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p89 42/42 + part2p90 42/42. Every pass kept.

- Phase1521 local: Nonblit-prevzero diagnostic logging, NO IPA. Logging only inside nonblit presents: previous-frame swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by previous-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p90 54/54. Every pass kept.

- Phase1522 local: Blit-bothzero diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p90 66/66. Every pass kept.

- Phase1523 local: Faulthold-bothzero diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p90 78/78. Every pass kept.

- Phase1524 local: Tornskip-bothzero diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p90 90/90. Every pass kept.

- Phase1525 local: Census 2p90 split before 91 diagnostic logging, NO IPA. Logging only census part2p90 split: 90 split into part2p90 44/44 + part2p91 48/48, identical counters/order plus census2p90split1525 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p90 44/44 + part2p91 48/48. Every pass kept.

- Phase1526 local: Nowritehold-bothzero diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p91 60/60. Every pass kept.

- Phase1527 local: Noenc-bothzero diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p91 72/72. Every pass kept.

- Phase1528 local: Retry-bothzero diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p91 84/84. Every pass kept.

- Phase1529 local: Census 2p91 split before 91 diagnostic logging, NO IPA. Logging only census part2p91 split: 84 split into part2p91 42/42 + part2p92 44/44, identical counters/order plus census2p91split1529 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p91 42/42 + part2p92 44/44. Every pass kept.

- Phase1530 local: Nodrawable-bothzero diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p92 56/56. Every pass kept.

- Phase1531 local: Fmtmismatch-bothzero diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p92 68/68. Every pass kept.

- Phase1532 local: Notex-bothzero diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p92 80/80. Every pass kept.

- Phase1533 local: Census 2p92 split before 91 diagnostic logging, NO IPA. Logging only census part2p92 split: 80 split into part2p92 40/40 + part2p93 42/42, identical counters/order plus census2p92split1533 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p92 40/40 + part2p93 42/42. Every pass kept.

- Phase1534 local: Nonblit-bothzero diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes==0, clears==0, loads==0, DontCare passes==0, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame zero-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p93 54/54. Every pass kept.

- Phase1535 local: Blit-bothone diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes==1, clears==1, loads==1, DontCare passes==1, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame single-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p93 66/66. Every pass kept.

- Phase1536 local: Faulthold-bothone diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes==1, clears==1, loads==1, DontCare passes==1, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame single-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p93 78/78. Every pass kept.

- Phase1537 local: Tornskip-bothone diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes==1, clears==1, loads==1, DontCare passes==1, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame single-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p93 90/90. Every pass kept.

- Phase1538 local: Census 2p93 split before 91 diagnostic logging, NO IPA. Logging only census part2p93 split: 90 split into part2p93 46/46 + part2p94 46/46, identical counters/order plus census2p93split1538 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p93 46/46 + part2p94 46/46. Every pass kept.

- Phase1539 local: Nowritehold-bothone diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes==1, clears==1, loads==1, DontCare passes==1, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame single-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p94 58/58. Every pass kept.

- Phase1540 local: Noenc-bothone diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes==1, clears==1, loads==1, DontCare passes==1, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame single-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p94 70/70. Every pass kept.

- Phase1541 local: Retry-bothone diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes==1, clears==1, loads==1, DontCare passes==1, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame single-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p94 82/82. Every pass kept.

- Phase1542 local: Census 2p94 split before 91 diagnostic logging, NO IPA. Logging only census part2p94 split: 82 split into part2p94 40/40 + part2p95 44/44, identical counters/order plus census2p94split1542 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p94 40/40 + part2p95 44/44. Every pass kept.

- Phase1543 local: Nodrawable-bothone diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes==1, clears==1, loads==1, DontCare passes==1, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame single-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p95 56/56. Every pass kept.

- Phase1544 local: Fmtmismatch-bothone diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes==1, clears==1, loads==1, DontCare passes==1, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame single-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p95 68/68. Every pass kept.

- Phase1545 local: Notex-bothone diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes==1, clears==1, loads==1, DontCare passes==1, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame single-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p95 80/80. Every pass kept.

- Phase1546 local: Census 2p95 split before 91 diagnostic logging, NO IPA. Logging only census part2p95 split: 80 split into part2p95 40/40 + part2p96 42/42, identical counters/order plus census2p95split1546 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p95 40/40 + part2p96 42/42. Every pass kept.

- Phase1547 local: Nonblit-bothone diagnostic logging, NO IPA. Logging only inside nonblit presents: current+previous swap passes==1, clears==1, loads==1, DontCare passes==1, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame single-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p96 54/54. Every pass kept.

- Phase1548 local: Blit-bothmany diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes>1, clears>1, loads>1, DontCare passes>1, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame multi-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p96 66/66. Every pass kept.

- Phase1549 local: Faulthold-bothmany diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes>1, clears>1, loads>1, DontCare passes>1, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame multi-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p96 78/78. Every pass kept.

- Phase1550 local: Tornskip-bothmany diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes>1, clears>1, loads>1, DontCare passes>1, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame multi-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p96 90/90. Every pass kept.

- Phase1551 local: Census 2p96 split before 91 diagnostic logging, NO IPA. Logging only census part2p96 split: 90 split into part2p96 44/44 + part2p97 48/48, identical counters/order plus census2p96split1551 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p96 44/44 + part2p97 48/48. Every pass kept.

- Phase1552 local: Nowritehold-bothmany diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes>1, clears>1, loads>1, DontCare passes>1, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame multi-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p97 60/60. Every pass kept.

- Phase1553 local: Noenc-bothmany diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes>1, clears>1, loads>1, DontCare passes>1, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame multi-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p97 72/72. Every pass kept.

- Phase1554 local: Retry-bothmany diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes>1, clears>1, loads>1, DontCare passes>1, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame multi-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p97 84/84. Every pass kept.

- Phase1555 local: Census 2p97 split before 91 diagnostic logging, NO IPA. Logging only census part2p97 split: 84 split into part2p97 42/42 + part2p98 44/44, identical counters/order plus census2p97split1555 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p97 42/42 + part2p98 44/44. Every pass kept.

- Phase1556 local: Nodrawable-bothmany diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes>1, clears>1, loads>1, DontCare passes>1, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame multi-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p98 56/56. Every pass kept.

- Phase1557 local: Fmtmismatch-bothmany diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes>1, clears>1, loads>1, DontCare passes>1, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame multi-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p98 68/68. Every pass kept.

- Phase1558 local: Notex-bothmany diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes>1, clears>1, loads>1, DontCare passes>1, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame multi-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p98 80/80. Every pass kept.

- Phase1559 local: Census 2p98 split before 91 diagnostic logging, NO IPA. Logging only census part2p98 split: 80 split into part2p98 40/40 + part2p99 42/42, identical counters/order plus census2p98split1559 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p98 40/40 + part2p99 42/42. Every pass kept.

- Phase1560 local: Nonblit-bothmany diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes>1, clears>1, loads>1, DontCare passes>1, cap-expiry and present-dirty splits, naming stale-swap presents by two-frame multi-write state; no behaviour change, 910/911/229 guarded. Counters in census part2p99 54/54. Every pass kept.

- Phase1561 local: Blit-bothdelta diagnostic logging, NO IPA. Logging only inside blit presents: current-frame swap passes/clears/loads/DontCare greater than previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-rise state; no behaviour change, 910/911/229 guarded. Counters in census part2p99 66/66. Every pass kept.

- Phase1562 local: Faulthold-bothdelta diagnostic logging, NO IPA. Logging only inside faulthold presents: current-frame swap passes/clears/loads/DontCare greater than previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-rise state; no behaviour change, 910/911/229 guarded. Counters in census part2p99 78/78. Every pass kept.

- Phase1563 local: Tornskip-bothdelta diagnostic logging, NO IPA. Logging only inside tornskip presents: current-frame swap passes/clears/loads/DontCare greater than previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-rise state; no behaviour change, 910/911/229 guarded. Counters in census part2p99 90/90. Every pass kept.

- Phase1564 local: Census 2p99 split before 91 diagnostic logging, NO IPA. Logging only census part2p99 split: 90 split into part2p99 44/44 + part2p100 48/48, identical counters/order plus census2p99split1564 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p99 44/44 + part2p100 48/48. Every pass kept.

- Phase1565 local: Nowritehold-bothdelta diagnostic logging, NO IPA. Logging only inside nowritehold presents: current-frame swap passes/clears/loads/DontCare greater than previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-rise state; no behaviour change, 910/911/229 guarded. Counters in census part2p100 60/60. Every pass kept.

- Phase1566 local: Noenc-bothdelta diagnostic logging, NO IPA. Logging only inside noenc presents: current-frame swap passes/clears/loads/DontCare greater than previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-rise state; no behaviour change, 910/911/229 guarded. Counters in census part2p100 72/72. Every pass kept.

- Phase1567 local: Retry-bothdelta diagnostic logging, NO IPA. Logging only inside retry presents: current-frame swap passes/clears/loads/DontCare greater than previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-rise state; no behaviour change, 910/911/229 guarded. Counters in census part2p100 84/84. Every pass kept.

- Phase1568 local: Census 2p100 split before 91 diagnostic logging, NO IPA. Logging only census split part2p100 84 into part2p100 42/42 + part2p101 44/44, identical counters/order plus census2p100split1568 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p101 44/44. Every pass kept.

- Phase1569 local: Nodrawable-bothdelta diagnostic logging, NO IPA. Logging only inside nodrawable presents: current-frame swap passes/clears/loads/DontCare greater than previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-rise state; no behaviour change, 910/911/229 guarded. Counters in census part2p101 56/56. Every pass kept.

- Phase1570 local: Fmtmismatch-bothdelta diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current-frame swap passes/clears/loads/DontCare greater than previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-rise state; no behaviour change, 910/911/229 guarded. Counters in census part2p101 68/68. Every pass kept.

- Phase1571 local: Notex-bothdelta diagnostic logging, NO IPA. Logging only inside notex presents: current-frame swap passes/clears/loads/DontCare greater than previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-rise state; no behaviour change, 910/911/229 guarded. Counters in census part2p101 80/80. Every pass kept.

- Phase1572 local: Census 2p101 split before 91 diagnostic logging, NO IPA. Logging only census split part2p101 80 into part2p101 40/40 + part2p102 42/42, identical counters/order plus census2p101split1572 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p102 42/42. Every pass kept.

- Phase1573 local: Nonblit-bothdelta diagnostic logging, NO IPA. Logging only inside nonblit presents: current-frame swap passes/clears/loads/DontCare greater than previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-rise state; no behaviour change, 910/911/229 guarded. Counters in census part2p102 54/54. Every pass kept.

- Phase1574 local: Blit-bothlt diagnostic logging, NO IPA. Logging only inside blit presents: current-frame swap passes/clears/loads/DontCare less than previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-fall state; no behaviour change, 910/911/229 guarded. Counters in census part2p102 66/66. Every pass kept.

- Phase1575 local: Faulthold-bothlt diagnostic logging, NO IPA. Logging only inside faulthold presents: current-frame swap passes/clears/loads/DontCare less than previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-fall state; no behaviour change, 910/911/229 guarded. Counters in census part2p102 78/78. Every pass kept.

- Phase1576 local: Tornskip-bothlt diagnostic logging, NO IPA. Logging only inside tornskip presents: current-frame swap passes/clears/loads/DontCare less than previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-fall state; no behaviour change, 910/911/229 guarded. Counters in census part2p102 90/90. Every pass kept.

- Phase1577 local: Census 2p102 split before 91 diagnostic logging, NO IPA. Logging only census split part2p102 90 into part2p102 44/44 + part2p103 48/48, identical counters/order plus census2p102split1577 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p103 48/48. Every pass kept.

- Phase1578 local: Nowritehold-bothlt diagnostic logging, NO IPA. Logging only inside nowritehold presents: current-frame swap passes/clears/loads/DontCare less than previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-fall state; no behaviour change, 910/911/229 guarded. Counters in census part2p103 60/60. Every pass kept.

- Phase1579 local: Noenc-bothlt diagnostic logging, NO IPA. Logging only inside noenc presents: current-frame swap passes/clears/loads/DontCare less than previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-fall state; no behaviour change, 910/911/229 guarded. Counters in census part2p103 72/72. Every pass kept.

- Phase1580 local: Retry-bothlt diagnostic logging, NO IPA. Logging only inside retry presents: current-frame swap passes/clears/loads/DontCare less than previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-fall state; no behaviour change, 910/911/229 guarded. Counters in census part2p103 84/84. Every pass kept.

- Phase1581 local: Census 2p103 split before 91 diagnostic logging, NO IPA. Logging only census split part2p103 84 into part2p103 42/42 + part2p104 44/44, identical counters/order plus census2p103split1581 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p104 44/44. Every pass kept.

- Phase1582 local: Nodrawable-bothlt diagnostic logging, NO IPA. Logging only inside nodrawable presents: current-frame swap passes/clears/loads/DontCare less than previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-fall state; no behaviour change, 910/911/229 guarded. Counters in census part2p104 56/56. Every pass kept.

- Phase1583 local: Fmtmismatch-bothlt diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current-frame swap passes/clears/loads/DontCare less than previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-fall state; no behaviour change, 910/911/229 guarded. Counters in census part2p104 68/68. Every pass kept.

- Phase1584 local: Notex-bothlt diagnostic logging, NO IPA. Logging only inside notex presents: current-frame swap passes/clears/loads/DontCare less than previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-fall state; no behaviour change, 910/911/229 guarded. Counters in census part2p104 80/80. Every pass kept.

- Phase1585 local: Census 2p104 split before 91 diagnostic logging, NO IPA. Logging only census split part2p104 80 into part2p104 40/40 + part2p105 42/42, identical counters/order plus census2p104split1585 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p105 42/42. Every pass kept.

- Phase1586 local: Nonblit-bothlt diagnostic logging, NO IPA. Logging only inside non-blit presents: current-frame swap passes/clears/loads/DontCare less than previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-fall state; no behaviour change, 910/911/229 guarded. Counters in census part2p105 54/54. Every pass kept.

- Phase1587 local: Blit-botheq diagnostic logging, NO IPA. Logging only inside blit presents: current-frame swap passes/clears/loads/DontCare equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-equal state; no behaviour change, 910/911/229 guarded. Counters in census part2p105 66/66. Every pass kept.

- Phase1588 local: Faulthold-botheq diagnostic logging, NO IPA. Logging only inside faulthold presents: current-frame swap passes/clears/loads/DontCare equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-equal state; no behaviour change, 910/911/229 guarded. Counters in census part2p105 78/78. Every pass kept.

- Phase1589 local: Tornskip-botheq diagnostic logging, NO IPA. Logging only inside tornskip presents: current-frame swap passes/clears/loads/DontCare equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-equal state; no behaviour change, 910/911/229 guarded. Counters in census part2p105 90/90. Every pass kept.

- Phase1590 local: Census 2p105 split before 91 diagnostic logging, NO IPA. Logging only census split part2p105 90 into part2p105 44/44 + part2p106 48/48, identical counters/order plus census2p105split1590 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p106 48/48. Every pass kept.

- Phase1591 local: Nowritehold-botheq diagnostic logging, NO IPA. Logging only inside nowritehold presents: current-frame swap passes/clears/loads/DontCare equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-equal state; no behaviour change, 910/911/229 guarded. Counters in census part2p106 60/60. Every pass kept.

- Phase1592 local: Noenc-botheq diagnostic logging, NO IPA. Logging only inside noenc presents: current-frame swap passes/clears/loads/DontCare equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-equal state; no behaviour change, 910/911/229 guarded. Counters in census part2p106 72/72. Every pass kept.

- Phase1593 local: Retry-botheq diagnostic logging, NO IPA. Logging only inside retry presents: current-frame swap passes/clears/loads/DontCare equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-equal state; no behaviour change, 910/911/229 guarded. Counters in census part2p106 84/84. Every pass kept.

- Phase1594 local: Census 2p106 split before 91 diagnostic logging, NO IPA. Logging only census split part2p106 84 into part2p106 42/42 + part2p107 44/44, identical counters/order plus census2p106split1594 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p107 44/44. Every pass kept.

- Phase1595 local: Nodrawable-botheq diagnostic logging, NO IPA. Logging only inside nodrawable presents: current-frame swap passes/clears/loads/DontCare equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-equal state; no behaviour change, 910/911/229 guarded. Counters in census part2p107 56/56. Every pass kept.

- Phase1596 local: Fmtmismatch-botheq diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current-frame swap passes/clears/loads/DontCare equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-equal state; no behaviour change, 910/911/229 guarded. Counters in census part2p107 68/68. Every pass kept.

- Phase1597 local: Notex-botheq diagnostic logging, NO IPA. Logging only inside notex presents: current-frame swap passes/clears/loads/DontCare equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-equal state; no behaviour change, 910/911/229 guarded. Counters in census part2p107 80/80. Every pass kept.

- Phase1598 local: Census 2p107 split before 91 diagnostic logging, NO IPA. Logging only census split part2p107 80 into part2p107 40/40 + part2p108 42/42, identical counters/order plus census2p107split1598 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p108 42/42. Every pass kept.

- Phase1599 local: Nonblit-botheq diagnostic logging, NO IPA. Logging only inside non-blit presents: current-frame swap passes/clears/loads/DontCare equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-equal state; no behaviour change, 910/911/229 guarded. Counters in census part2p108 54/54. Every pass kept.

- Phase1600 local: Blit-bothne diagnostic logging, NO IPA. Logging only inside blit presents: current-frame swap passes/clears/loads/DontCare not equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-unequal state; no behaviour change, 910/911/229 guarded. Counters in census part2p108 66/66. Every pass kept.

- Phase1601 local: Faulthold-bothne diagnostic logging, NO IPA. Logging only inside faulthold presents: current-frame swap passes/clears/loads/DontCare not equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-unequal state; no behaviour change, 910/911/229 guarded. Counters in census part2p108 78/78. Every pass kept.

- Phase1602 local: Tornskip-bothne diagnostic logging, NO IPA. Logging only inside tornskip presents: current-frame swap passes/clears/loads/DontCare not equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-unequal state; no behaviour change, 910/911/229 guarded. Counters in census part2p108 90/90. Every pass kept.

- Phase1603 local: Census 2p108 split before 91 diagnostic logging, NO IPA. Logging only census split part2p108 90 into part2p108 44/44 + part2p109 48/48, identical counters/order plus census2p108split1603 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p109 48/48. Every pass kept.

- Phase1604 local: Nowritehold-bothne diagnostic logging, NO IPA. Logging only inside nowritehold presents: current-frame swap passes/clears/loads/DontCare not equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-unequal state; no behaviour change, 910/911/229 guarded. Counters in census part2p109 60/60. Every pass kept.

- Phase1605 local: Noenc-bothne diagnostic logging, NO IPA. Logging only inside noenc presents: current-frame swap passes/clears/loads/DontCare not equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-unequal state; no behaviour change, 910/911/229 guarded. Counters in census part2p109 72/72. Every pass kept.

- Phase1606 local: Retry-bothne diagnostic logging, NO IPA. Logging only inside retry presents: current-frame swap passes/clears/loads/DontCare not equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-unequal state; no behaviour change, 910/911/229 guarded. Counters in census part2p109 84/84. Every pass kept.

- Phase1607 local: Census 2p109 split before 91 diagnostic logging, NO IPA. Logging only census split part2p109 84 into part2p109 42/42 + part2p110 44/44, identical counters/order plus census2p109split1607 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p110 44/44. Every pass kept.

- Phase1608 local: Nodrawable-bothne diagnostic logging, NO IPA. Logging only inside nodrawable presents: current-frame swap passes/clears/loads/DontCare not equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-unequal state; no behaviour change, 910/911/229 guarded. Counters in census part2p110 56/56. Every pass kept.

- Phase1609 local: Fmtmismatch-bothne diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current-frame swap passes/clears/loads/DontCare not equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-unequal state; no behaviour change, 910/911/229 guarded. Counters in census part2p110 68/68. Every pass kept.

- Phase1610 local: Notex-bothne diagnostic logging, NO IPA. Logging only inside notex presents: current-frame swap passes/clears/loads/DontCare not equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-unequal state; no behaviour change, 910/911/229 guarded. Counters in census part2p110 80/80. Every pass kept.

- Phase1611 local: Census 2p110 split before 91 diagnostic logging, NO IPA. Logging only census split part2p110 80 into part2p110 40/40 + part2p111 42/42, identical counters/order plus census2p110split1611 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p111 42/42. Every pass kept.

- Phase1612 local: Nonblit-bothne diagnostic logging, NO IPA. Logging only inside all non-blit presents: current-frame swap passes/clears/loads/DontCare not equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-unequal state; no behaviour change, 910/911/229 guarded. Counters in census part2p111 54/54. Every pass kept.

- Phase1613 local: Blit-bothge diagnostic logging, NO IPA. Logging only inside blit presents: current-frame swap passes/clears/loads/DontCare greater-or-equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-ge state; no behaviour change, 910/911/229 guarded. Counters in census part2p111 66/66. Every pass kept.

- Phase1614 local: Faulthold-bothge diagnostic logging, NO IPA. Logging only inside faulthold presents: current-frame swap passes/clears/loads/DontCare greater-or-equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-ge state; no behaviour change, 910/911/229 guarded. Counters in census part2p111 78/78. Every pass kept.

- Phase1615 local: Tornskip-bothge diagnostic logging, NO IPA. Logging only inside tornskip presents: current-frame swap passes/clears/loads/DontCare greater-or-equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-ge state; no behaviour change, 910/911/229 guarded. Counters in census part2p111 90/90. Every pass kept.

- Phase1616 local: Census 2p111 split before 91 diagnostic logging, NO IPA. Logging only census split part2p111 90 into part2p111 44/44 + part2p112 48/48, identical counters/order plus census2p111split1616 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p112 48/48. Every pass kept.

- Phase1617 local: Nowritehold-bothge diagnostic logging, NO IPA. Logging only inside nowritehold presents: current-frame swap passes/clears/loads/DontCare greater-or-equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-ge state; no behaviour change, 910/911/229 guarded. Counters in census part2p112 60/60. Every pass kept.

- Phase1618 local: Noenc-bothge diagnostic logging, NO IPA. Logging only inside noenc presents: current-frame swap passes/clears/loads/DontCare greater-or-equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-ge state; no behaviour change, 910/911/229 guarded. Counters in census part2p112 72/72. Every pass kept.

- Phase1619 local: Retry-bothge diagnostic logging, NO IPA. Logging only inside retry presents: current-frame swap passes/clears/loads/DontCare greater-or-equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-ge state; no behaviour change, 910/911/229 guarded. Counters in census part2p112 84/84. Every pass kept.

- Phase1620 local: Census 2p112 split before 91 diagnostic logging, NO IPA. Logging only census split part2p112 84 into part2p112 42/42 + part2p113 44/44, identical counters/order plus census2p112split1620 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p113 44/44. Every pass kept.

- Phase1621 local: Nodrawable-bothge diagnostic logging, NO IPA. Logging only inside nodrawable presents: current-frame swap passes/clears/loads/DontCare greater-or-equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-ge state; no behaviour change, 910/911/229 guarded. Counters in census part2p113 56/56. Every pass kept.

- Phase1622 local: Fmtmismatch-bothge diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current-frame swap passes/clears/loads/DontCare greater-or-equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-ge state; no behaviour change, 910/911/229 guarded. Counters in census part2p113 68/68. Every pass kept.

- Phase1623 local: Notex-bothge diagnostic logging, NO IPA. Logging only inside notex presents: current-frame swap passes/clears/loads/DontCare greater-or-equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-ge state; no behaviour change, 910/911/229 guarded. Counters in census part2p113 80/80. Every pass kept.

- Phase1624 local: Census 2p113 split before 91 diagnostic logging, NO IPA. Logging only census split part2p113 80 into part2p113 40/40 + part2p114 42/42, identical counters/order plus census2p113split1624 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p114 42/42. Every pass kept.

- Phase1625 local: Nonblit-bothge diagnostic logging, NO IPA. Logging only inside all non-blit presents: current-frame swap passes/clears/loads/DontCare greater-or-equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-ge state; no behaviour change, 910/911/229 guarded. Counters in census part2p114 54/54. Every pass kept.

- Phase1626 local: Blit-bothle diagnostic logging, NO IPA. Logging only inside blit presents: current-frame swap passes/clears/loads/DontCare less-or-equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-le state; no behaviour change, 910/911/229 guarded. Counters in census part2p114 66/66. Every pass kept.

- Phase1627 local: Faulthold-bothle diagnostic logging, NO IPA. Logging only inside faulthold presents: current-frame swap passes/clears/loads/DontCare less-or-equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-le state; no behaviour change, 910/911/229 guarded. Counters in census part2p114 78/78. Every pass kept.

- Phase1628 local: Tornskip-bothle diagnostic logging, NO IPA. Logging only inside tornskip presents: current-frame swap passes/clears/loads/DontCare less-or-equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-le state; no behaviour change, 910/911/229 guarded. Counters in census part2p114 90/90. Every pass kept.

- Phase1629 local: Census 2p114 split before 91 diagnostic logging, NO IPA. Logging only census split part2p114 90 into part2p114 44/44 + part2p115 48/48, identical counters/order plus census2p114split1629 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p115 48/48. Every pass kept.

- Phase1630 local: Nowritehold-bothle diagnostic logging, NO IPA. Logging only inside nowritehold presents: current-frame swap passes/clears/loads/DontCare less-or-equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-le state; no behaviour change, 910/911/229 guarded. Counters in census part2p115 60/60. Every pass kept.

- Phase1631 local: Noenc-bothle diagnostic logging, NO IPA. Logging only inside noenc presents: current-frame swap passes/clears/loads/DontCare less-or-equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-le state; no behaviour change, 910/911/229 guarded. Counters in census part2p115 72/72. Every pass kept.

- Phase1632 local: Retry-bothle diagnostic logging, NO IPA. Logging only inside retry presents: current-frame swap passes/clears/loads/DontCare less-or-equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-le state; no behaviour change, 910/911/229 guarded. Counters in census part2p115 84/84. Every pass kept.

- Phase1633 local: Census 2p115 split before 91 diagnostic logging, NO IPA. Logging only census split part2p115 84 into part2p115 40/40 + part2p116 46/46, identical counters/order plus census2p115split1633 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p116 46/46. Every pass kept.

- Phase1634 local: Nodrawable-bothle diagnostic logging, NO IPA. Logging only inside nodrawable presents: current-frame swap passes/clears/loads/DontCare less-or-equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-le state; no behaviour change, 910/911/229 guarded. Counters in census part2p116 58/58. Every pass kept.

- Phase1635 local: Fmtmismatch-bothle diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current-frame swap passes/clears/loads/DontCare less-or-equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-le state; no behaviour change, 910/911/229 guarded. Counters in census part2p116 70/70. Every pass kept.

- Phase1636 local: Notex-bothle diagnostic logging, NO IPA. Logging only inside notex presents: current-frame swap passes/clears/loads/DontCare less-or-equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-le state; no behaviour change, 910/911/229 guarded. Counters in census part2p116 82/82. Every pass kept.

- Phase1637 local: Census 2p116 split before 91 diagnostic logging, NO IPA. Logging only census split part2p116 82 into part2p116 40/40 + part2p117 44/44, identical counters/order plus census2p116split1637 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p117 44/44. Every pass kept.

- Phase1638 local: Nonblit-bothle diagnostic logging, NO IPA. Logging only inside all non-blit presents: current-frame swap passes/clears/loads/DontCare less-or-equal to previous-frame, cap-expiry and present-dirty splits, naming stale-swap presents by write-le state; no behaviour change, 910/911/229 guarded. Counters in census part2p117 56/56. Every pass kept.

- Phase1639 local: Blit-bothsum1 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==1, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum1 state; no behaviour change, 910/911/229 guarded. Counters in census part2p117 68/68. Every pass kept.

- Phase1640 local: Faulthold-bothsum1 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==1, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum1 state; no behaviour change, 910/911/229 guarded. Counters in census part2p117 80/80. Every pass kept.

- Phase1641 local: Census 2p117 split before 91 diagnostic logging, NO IPA. Logging only census split part2p117 80 into part2p117 40/40 + part2p118 42/42, identical counters/order plus census2p117split1641 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p118 42/42. Every pass kept.

- Phase1642 local: Tornskip-bothsum1 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==1, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum1 state; no behaviour change, 910/911/229 guarded. Counters in census part2p118 54/54. Every pass kept.

- Phase1643 local: Nowritehold-bothsum1 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==1, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum1 state; no behaviour change, 910/911/229 guarded. Counters in census part2p118 66/66. Every pass kept.

- Phase1644 local: Noenc-bothsum1 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==1, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum1 state; no behaviour change, 910/911/229 guarded. Counters in census part2p118 78/78. Every pass kept.

- Phase1645 local: Retry-bothsum1 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==1, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum1 state; no behaviour change, 910/911/229 guarded. Counters in census part2p118 90/90. Every pass kept.

- Phase1646 local: Census 2p118 split before 91 diagnostic logging, NO IPA. Logging only census split part2p118 90 into part2p118 44/44 + part2p119 48/48, identical counters/order plus census2p118split1646 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p119 48/48. Every pass kept.

- Phase1647 local: Nodrawable-bothsum1 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==1, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum1 state; no behaviour change, 910/911/229 guarded. Counters in census part2p119 60/60. Every pass kept.

- Phase1648 local: Fmtmismatch-bothsum1 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==1, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum1 state; no behaviour change, 910/911/229 guarded. Counters in census part2p119 72/72. Every pass kept.

- Phase1649 local: Notex-bothsum1 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==1, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum1 state; no behaviour change, 910/911/229 guarded. Counters in census part2p119 84/84. Every pass kept.

- Phase1650 local: Census 2p119 split before 91 diagnostic logging, NO IPA. Logging only census split part2p119 84 into part2p119 42/42 + part2p120 44/44, identical counters/order plus census2p119split1650 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p119 42/42 + part2p120 44/44. Every pass kept.

- Phase1651 local: Nonblit-bothsum1 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==1, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum1 state; no behaviour change, 910/911/229 guarded. Counters in census part2p120 56/56. Every pass kept.

- Phase1652 local: Blit-bothsum2 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==2, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum2 state; no behaviour change, 910/911/229 guarded. Counters in census part2p120 68/68. Every pass kept.

- Phase1653 local: Faulthold-bothsum2 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==2, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum2 state; no behaviour change, 910/911/229 guarded. Counters in census part2p120 80/80. Every pass kept.

- Phase1654 local: Census 2p120 split before 91 diagnostic logging, NO IPA. Logging only census split part2p120 80 into part2p120 40/40 + part2p121 42/42, identical counters/order plus census2p120split1654 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p120 40/40 + part2p121 42/42. Every pass kept.

- Phase1655 local: Tornskip-bothsum2 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==2, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum2 state; no behaviour change, 910/911/229 guarded. Counters in census part2p121 54/54. Every pass kept.

- Phase1656 local: Nowritehold-bothsum2 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==2, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum2 state; no behaviour change, 910/911/229 guarded. Counters in census part2p121 66/66. Every pass kept.

- Phase1657 local: Noenc-bothsum2 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==2, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum2 state; no behaviour change, 910/911/229 guarded. Counters in census part2p121 78/78. Every pass kept.

- Phase1658 local: Retry-bothsum2 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==2, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum2 state; no behaviour change, 910/911/229 guarded. Counters in census part2p121 90/90. Every pass kept.

- Phase1659 local: Census 2p121 split before 91 diagnostic logging, NO IPA. Logging only census split part2p121 90 into part2p121 44/44 + part2p122 48/48, identical counters/order plus census2p121split1659 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p121 44/44 + part2p122 48/48. Every pass kept.

- Phase1660 local: Nodrawable-bothsum2 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==2, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum2 state; no behaviour change, 910/911/229 guarded. Counters in census part2p122 60/60. Every pass kept.

- Phase1661 local: Fmtmismatch-bothsum2 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==2, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum2 state; no behaviour change, 910/911/229 guarded. Counters in census part2p122 72/72. Every pass kept.

- Phase1662 local: Notex-bothsum2 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==2, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum2 state; no behaviour change, 910/911/229 guarded. Counters in census part2p122 84/84. Every pass kept.

- Phase1663 local: Census 2p122 split before 91 diagnostic logging, NO IPA. Logging only census split part2p122 84 into part2p122 42/42 + part2p123 44/44, identical counters/order plus census2p122split1663 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p122 42/42 + part2p123 44/44. Every pass kept.

- Phase1664 local: Nonblit-bothsum2 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==2, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum2 state; no behaviour change, 910/911/229 guarded. Counters in census part2p123 56/56. Every pass kept.

- Phase1665 local: Blit-bothsum3 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==3, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum3 state; no behaviour change, 910/911/229 guarded. Counters in census part2p123 68/68. Every pass kept.

- Phase1666 local: Faulthold-bothsum3 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==3, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum3 state; no behaviour change, 910/911/229 guarded. Counters in census part2p123 80/80. Every pass kept.

- Phase1667 local: Census 2p123 split before 91 diagnostic logging, NO IPA. Logging only census split part2p123 80 into part2p123 40/40 + part2p124 42/42, identical counters/order plus census2p123split1667 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p123 40/40 + part2p124 42/42. Every pass kept.

- Phase1668 local: Tornskip-bothsum3 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==3, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum3 state; no behaviour change, 910/911/229 guarded. Counters in census part2p124 54/54. Every pass kept.

- Phase1669 local: Nowritehold-bothsum3 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==3, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum3 state; no behaviour change, 910/911/229 guarded. Counters in census part2p124 66/66. Every pass kept.

- Phase1670 local: Noenc-bothsum3 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==3, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum3 state; no behaviour change, 910/911/229 guarded. Counters in census part2p124 78/78. Every pass kept.

- Phase1671 local: Retry-bothsum3 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==3, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum3 state; no behaviour change, 910/911/229 guarded. Counters in census part2p124 90/90. Every pass kept.

- Phase1672 local: Census 2p124 split before 91 diagnostic logging, NO IPA. Logging only census split part2p124 90 into part2p124 44/44 + part2p125 48/48, identical counters/order plus census2p124split1672 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p124 44/44 + part2p125 48/48. Every pass kept.

- Phase1673 local: Nodrawable-bothsum3 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==3, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum3 state; no behaviour change, 910/911/229 guarded. Counters in census part2p125 60/60. Every pass kept.

- Phase1674 local: Fmtmismatch-bothsum3 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==3, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum3 state; no behaviour change, 910/911/229 guarded. Counters in census part2p125 72/72. Every pass kept.

- Phase1675 local: Notex-bothsum3 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==3, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum3 state; no behaviour change, 910/911/229 guarded. Counters in census part2p125 84/84. Every pass kept.

- Phase1676 local: Census 2p125 split before 91 diagnostic logging, NO IPA. Logging only census split part2p125 84 into part2p125 42/42 + part2p126 44/44, identical counters/order plus census2p125split1676 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p125 42/42 + part2p126 44/44. Every pass kept.

- Phase1677 local: Nonblit-bothsum3 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==3, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum3 state; no behaviour change, 910/911/229 guarded. Counters in census part2p126 56/56. Every pass kept.

- Phase1678 local: Blit-bothsum4 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==4, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum4 state; no behaviour change, 910/911/229 guarded. Counters in census part2p126 68/68. Every pass kept.

- Phase1679 local: Faulthold-bothsum4 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==4, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum4 state; no behaviour change, 910/911/229 guarded. Counters in census part2p126 80/80. Every pass kept.

- Phase1680 local: Census 2p126 split before 91 diagnostic logging, NO IPA. Logging only census split part2p126 80 into part2p126 40/40 + part2p127 42/42, identical counters/order plus census2p126split1680 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p126 40/40 + part2p127 42/42. Every pass kept.

- Phase1681 local: Tornskip-bothsum4 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==4, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum4 state; no behaviour change, 910/911/229 guarded. Counters in census part2p127 54/54. Every pass kept.

- Phase1682 local: Nowritehold-bothsum4 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==4, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum4 state; no behaviour change, 910/911/229 guarded. Counters in census part2p127 66/66. Every pass kept.

- Phase1683 local: Noenc-bothsum4 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==4, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum4 state; no behaviour change, 910/911/229 guarded. Counters in census part2p127 78/78. Every pass kept.

- Phase1684 local: Retry-bothsum4 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==4, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum4 state; no behaviour change, 910/911/229 guarded. Counters in census part2p127 90/90. Every pass kept.

- Phase1685 local: Census 2p127 split before 91 diagnostic logging, NO IPA. Logging only census split part2p127 90 into part2p127 44/44 + part2p128 48/48, identical counters/order plus census2p127split1685 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p127 44/44 + part2p128 48/48. Every pass kept.

- Phase1686 local: Nodrawable-bothsum4 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==4, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum4 state; no behaviour change, 910/911/229 guarded. Counters in census part2p128 60/60. Every pass kept.

- Phase1687 local: Fmtmismatch-bothsum4 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==4, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum4 state; no behaviour change, 910/911/229 guarded. Counters in census part2p128 72/72. Every pass kept.

- Phase1688 local: Notex-bothsum4 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==4, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum4 state; no behaviour change, 910/911/229 guarded. Counters in census part2p128 84/84. Every pass kept.

- Phase1689 local: Census 2p128 split before 91 diagnostic logging, NO IPA. Logging only census split part2p128 84 into part2p128 42/42 + part2p129 44/44, identical counters/order plus census2p128split1689 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p128 42/42 + part2p129 44/44. Every pass kept.

- Phase1690 local: Nonblit-bothsum4 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==4, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum4 state; no behaviour change, 910/911/229 guarded. Counters in census part2p129 56/56. Every pass kept.

- Phase1691 local: Blit-bothsum5 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==5, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum5 state; no behaviour change, 910/911/229 guarded. Counters in census part2p129 68/68. Every pass kept.

- Phase1692 local: Faulthold-bothsum5 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==5, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum5 state; no behaviour change, 910/911/229 guarded. Counters in census part2p129 80/80. Every pass kept.

- Phase1693 local: Census 2p129 split before 91 diagnostic logging, NO IPA. Logging only census split part2p129 80 into part2p129 40/40 + part2p130 42/42, identical counters/order plus census2p129split1693 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p129 40/40 + part2p130 42/42. Every pass kept.

- Phase1694 local: Tornskip-bothsum5 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==5, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum5 state; no behaviour change, 910/911/229 guarded. Counters in census part2p130 54/54. Every pass kept.

- Phase1695 local: Nowritehold-bothsum5 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==5, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum5 state; no behaviour change, 910/911/229 guarded. Counters in census part2p130 66/66. Every pass kept.

- Phase1696 local: Noenc-bothsum5 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==5, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum5 state; no behaviour change, 910/911/229 guarded. Counters in census part2p130 78/78. Every pass kept.

- Phase1697 local: Retry-bothsum5 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==5, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum5 state; no behaviour change, 910/911/229 guarded. Counters in census part2p130 90/90. Every pass kept.

- Phase1698 local: Census 2p130 split before 91 diagnostic logging, NO IPA. Logging only census split part2p130 90 into part2p130 44/44 + part2p131 48/48, identical counters/order plus census2p130split1698 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p130 44/44 + part2p131 48/48. Every pass kept.

- Phase1699 local: Nodrawable-bothsum5 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==5, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum5 state; no behaviour change, 910/911/229 guarded. Counters in census part2p131 60/60. Every pass kept.

- Phase1700 local: Fmtmismatch-bothsum5 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==5, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum5 state; no behaviour change, 910/911/229 guarded. Counters in census part2p131 72/72. Every pass kept.

- Phase1701 local: Notex-bothsum5 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==5, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum5 state; no behaviour change, 910/911/229 guarded. Counters in census part2p131 84/84. Every pass kept.

- Phase1702 local: Census 2p131 split before 91 diagnostic logging, NO IPA. Logging only census split part2p131 84 into part2p131 42/42 + part2p132 44/44, identical counters/order plus census2p131split1702 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p131 42/42 + part2p132 44/44. Every pass kept.

- Phase1703 local: Nonblit-bothsum5 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==5, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum5 state; no behaviour change, 910/911/229 guarded. Counters in census part2p132 56/56. Every pass kept.

- Phase1704 local: Blit-bothsum6 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==6, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum6 state; no behaviour change, 910/911/229 guarded. Counters in census part2p132 68/68. Every pass kept.

- Phase1705 local: Faulthold-bothsum6 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==6, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum6 state; no behaviour change, 910/911/229 guarded. Counters in census part2p132 80/80. Every pass kept.

- Phase1706 local: Census 2p132 split before 91 diagnostic logging, NO IPA. Logging only census split part2p132 80 into part2p132 40/40 + part2p133 42/42, identical counters/order plus census2p132split1706 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p132 40/40 + part2p133 42/42. Every pass kept.

- Phase1707 local: Tornskip-bothsum6 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==6, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum6 state; no behaviour change, 910/911/229 guarded. Counters in census part2p133 54/54. Every pass kept.

- Phase1708 local: Nowritehold-bothsum6 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==6, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum6 state; no behaviour change, 910/911/229 guarded. Counters in census part2p133 66/66. Every pass kept.

- Phase1709 local: Noenc-bothsum6 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==6, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum6 state; no behaviour change, 910/911/229 guarded. Counters in census part2p133 78/78. Every pass kept.

- Phase1710 local: Retry-bothsum6 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==6, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum6 state; no behaviour change, 910/911/229 guarded. Counters in census part2p133 90/90. Every pass kept.

- Phase1711 local: Census 2p133 split before 91 diagnostic logging, NO IPA. Logging only census split part2p133 90 into part2p133 44/44 + part2p134 48/48, identical counters/order plus census2p133split1711 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p133 44/44 + part2p134 48/48. Every pass kept.

- Phase1712 local: Nodrawable-bothsum6 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==6, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum6 state; no behaviour change, 910/911/229 guarded. Counters in census part2p134 60/60. Every pass kept.

- Phase1713 local: Fmtmismatch-bothsum6 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==6, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum6 state; no behaviour change, 910/911/229 guarded. Counters in census part2p134 72/72. Every pass kept.

- Phase1714 local: Notex-bothsum6 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==6, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum6 state; no behaviour change, 910/911/229 guarded. Counters in census part2p134 84/84. Every pass kept.

- Phase1715 local: Census 2p134 split before 91 diagnostic logging, NO IPA. Logging only census split part2p134 84 into part2p134 42/42 + part2p135 44/44, identical counters/order plus census2p134split1715 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p134 42/42 + part2p135 44/44. Every pass kept.

- Phase1716 local: Nonblit-bothsum6 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==6, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum6 state; no behaviour change, 910/911/229 guarded. Counters in census part2p135 56/56. Every pass kept.

- Phase1717 local: Blit-bothsum7 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==7, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum7 state; no behaviour change, 910/911/229 guarded. Counters in census part2p135 68/68. Every pass kept.

- Phase1718 local: Faulthold-bothsum7 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==7, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum7 state; no behaviour change, 910/911/229 guarded. Counters in census part2p135 80/80. Every pass kept.

- Phase1719 local: Census 2p135 split before 91 diagnostic logging, NO IPA. Logging only census split part2p135 80 into part2p135 40/40 + part2p136 42/42, identical counters/order plus census2p135split1719 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p135 40/40 + part2p136 42/42. Every pass kept.

- Phase1720 local: Tornskip-bothsum7 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==7, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum7 state; no behaviour change, 910/911/229 guarded. Counters in census part2p136 54/54. Every pass kept.

- Phase1721 local: Nowritehold-bothsum7 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==7, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum7 state; no behaviour change, 910/911/229 guarded. Counters in census part2p136 66/66. Every pass kept.

- Phase1722 local: Noenc-bothsum7 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==7, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum7 state; no behaviour change, 910/911/229 guarded. Counters in census part2p136 78/78. Every pass kept.

- Phase1723 local: Retry-bothsum7 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==7, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum7 state; no behaviour change, 910/911/229 guarded. Counters in census part2p136 90/90. Every pass kept.

- Phase1724 local: Census 2p136 split before 91 diagnostic logging, NO IPA. Logging only census split part2p136 90 into part2p136 44/44 + part2p137 48/48, identical counters/order plus census2p136split1724 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p136 44/44 + part2p137 48/48. Every pass kept.

- Phase1725 local: Nodrawable-bothsum7 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==7, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum7 state; no behaviour change, 910/911/229 guarded. Counters in census part2p137 60/60. Every pass kept.

- Phase1726 local: Fmtmismatch-bothsum7 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==7, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum7 state; no behaviour change, 910/911/229 guarded. Counters in census part2p137 72/72. Every pass kept.

- Phase1727 local: Notex-bothsum7 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==7, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum7 state; no behaviour change, 910/911/229 guarded. Counters in census part2p137 84/84. Every pass kept.

- Phase1728 local: Census 2p137 split before 91 diagnostic logging, NO IPA. Logging only census split part2p137 84 into part2p137 42/42 + part2p138 44/44, identical counters/order plus census2p137split1728 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p137 42/42 + part2p138 44/44. Every pass kept.

- Phase1729 local: Nonblit-bothsum7 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==7, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum7 state; no behaviour change, 910/911/229 guarded. Counters in census part2p138 56/56. Every pass kept.

- Phase1730 local: Blit-bothsum8 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==8, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum8 state; no behaviour change, 910/911/229 guarded. Counters in census part2p138 68/68. Every pass kept.

- Phase1731 local: Faulthold-bothsum8 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==8, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum8 state; no behaviour change, 910/911/229 guarded. Counters in census part2p138 80/80. Every pass kept.

- Phase1732 local: Census 2p138 split before 91 diagnostic logging, NO IPA. Logging only census split part2p138 80 into part2p138 40/40 + part2p139 42/42, identical counters/order plus census2p138split1732 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p138 40/40 + part2p139 42/42. Every pass kept.

- Phase1733 local: Tornskip-bothsum8 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==8, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum8 state; no behaviour change, 910/911/229 guarded. Counters in census part2p139 54/54. Every pass kept.

- Phase1734 local: AC4Perf census part3 suffix restore, NO IPA. Proven defect: AC4Perf.m truncated at census part2p tail losing part3 through @end; exact suffix restored from 1.28 branch commit c619ef5f after current part2p139 tail, no counter/behaviour change, 910/911/229 guarded. Census audit exact, parts 3-9 present, ends @end. Every pass kept.

- Phase1735 local: Nowritehold-bothsum8 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==8, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum8 state; no behaviour change, 910/911/229 guarded. Counters in census part2p139 66/66. Every pass kept.

- Phase1736 local: Noenc-bothsum8 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==8, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum8 state; no behaviour change, 910/911/229 guarded. Counters in census part2p139 78/78. Every pass kept.

- Phase1737 local: Retry-bothsum8 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==8, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum8 state; no behaviour change, 910/911/229 guarded. Counters in census part2p139 90/90. Every pass kept.

- Phase1738 local: Census 2p139 split before 91 diagnostic logging, NO IPA. Logging only census split part2p139 90 into part2p139 44/44 + part2p140 48/48, identical counters/order plus census2p139split1738 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p139 44/44 + part2p140 48/48. Every pass kept.

- Phase1739 local: Nodrawable-bothsum8 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==8, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum8 state; no behaviour change, 910/911/229 guarded. Counters in census part2p140 60/60. Every pass kept.

- Phase1740 local: Fmtmismatch-bothsum8 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==8, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum8 state; no behaviour change, 910/911/229 guarded. Counters in census part2p140 72/72. Every pass kept.

- Phase1741 local: Notex-bothsum8 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==8, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum8 state; no behaviour change, 910/911/229 guarded. Counters in census part2p140 84/84. Every pass kept.

- Phase1742 local: Census 2p140 split before 91 diagnostic logging, NO IPA. Logging only census split part2p140 84 into part2p140 42/42 + part2p141 44/44, identical counters/order plus census2p140split1742 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p140 42/42 + part2p141 44/44. Every pass kept.

- Phase1743 local: Nonblit-bothsum8 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==8, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum8 state; no behaviour change, 910/911/229 guarded. Counters in census part2p141 56/56. Every pass kept.

- Phase1744 local: Blit-bothsum9 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==9, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum9 state; no behaviour change, 910/911/229 guarded. Counters in census part2p141 68/68. Every pass kept.

- Phase1745 local: Faulthold-bothsum9 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==9, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum9 state; no behaviour change, 910/911/229 guarded. Counters in census part2p141 80/80. Every pass kept.

- Phase1746 local: Census 2p141 split before 91 diagnostic logging, NO IPA. Logging only census split part2p141 80 into part2p141 40/40 + part2p142 42/42, identical counters/order plus census2p141split1746 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p141 40/40 + part2p142 42/42. Every pass kept.

- Phase1747 local: Tornskip-bothsum9 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==9, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum9 state; no behaviour change, 910/911/229 guarded. Counters in census part2p142 54/54. Every pass kept.

- Phase1748 local: Nowritehold-bothsum9 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==9, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum9 state; no behaviour change, 910/911/229 guarded. Counters in census part2p142 66/66. Every pass kept.

- Phase1749 local: Noenc-bothsum9 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==9, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum9 state; no behaviour change, 910/911/229 guarded. Counters in census part2p142 78/78. Every pass kept.

- Phase1750 local: Retry-bothsum9 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==9, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum9 state; no behaviour change, 910/911/229 guarded. Counters in census part2p142 90/90. Every pass kept.

- Phase1751 local: Census 2p142 split before 91 diagnostic logging, NO IPA. Logging only census split part2p142 90 into part2p142 44/44 + part2p143 48/48, identical counters/order plus census2p142split1751 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p142 44/44 + part2p143 48/48. Every pass kept.

- Phase1752 local: Nodrawable-bothsum9 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==9, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum9 state; no behaviour change, 910/911/229 guarded. Counters in census part2p143 60/60. Every pass kept.

- Phase1753 local: Fmtmismatch-bothsum9 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==9, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum9 state; no behaviour change, 910/911/229 guarded. Counters in census part2p143 72/72. Every pass kept.

- Phase1754 local: Notex-bothsum9 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==9, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum9 state; no behaviour change, 910/911/229 guarded. Counters in census part2p143 84/84. Every pass kept.

- Phase1755 local: Census 2p143 split before 91 diagnostic logging, NO IPA. Logging only census split part2p143 84 into part2p143 42/42 + part2p144 44/44, identical counters/order plus census2p143split1755 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p143 42/42 + part2p144 44/44. Every pass kept.

- Phase1756 local: Nonblit-bothsum9 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==9, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum9 state; no behaviour change, 910/911/229 guarded. Counters in census part2p144 56/56. Every pass kept.

- Phase1757 local: Blit-bothsum10 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==10, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum10 state; no behaviour change, 910/911/229 guarded. Counters in census part2p144 68/68. Every pass kept.

- Phase1758 local: Faulthold-bothsum10 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==10, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum10 state; no behaviour change, 910/911/229 guarded. Counters in census part2p144 80/80. Every pass kept.

- Phase1759 local: Census 2p144 split before 91 diagnostic logging, NO IPA. Logging only census split part2p144 80 into part2p144 40/40 + part2p145 42/42, identical counters/order plus census2p144split1759 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p144 40/40 + part2p145 42/42. Every pass kept.

- Phase1760 local: Tornskip-bothsum10 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==10, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum10 state; no behaviour change, 910/911/229 guarded. Counters in census part2p145 54/54. Every pass kept.

- Phase1761 local: Nowritehold-bothsum10 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==10, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum10 state; no behaviour change, 910/911/229 guarded. Counters in census part2p145 66/66. Every pass kept.

- Phase1762 local: Noenc-bothsum10 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==10, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum10 state; no behaviour change, 910/911/229 guarded. Counters in census part2p145 78/78. Every pass kept.

- Phase1763 local: Retry-bothsum10 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==10, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum10 state; no behaviour change, 910/911/229 guarded. Counters in census part2p145 90/90. Every pass kept.

- Phase1764 local: Census 2p145 split before 91 diagnostic logging, NO IPA. Logging only census split part2p145 90 into part2p145 44/44 + part2p146 48/48, identical counters/order plus census2p145split1764 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p145 44/44 + part2p146 48/48. Every pass kept.

- Phase1765 local: Nodrawable-bothsum10 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==10, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum10 state; no behaviour change, 910/911/229 guarded. Counters in census part2p146 60/60. Every pass kept.

- Phase1766 local: Fmtmismatch-bothsum10 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==10, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum10 state; no behaviour change, 910/911/229 guarded. Counters in census part2p146 72/72. Every pass kept.

- Phase1767 local: Notex-bothsum10 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==10, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum10 state; no behaviour change, 910/911/229 guarded. Counters in census part2p146 84/84. Every pass kept.

- Phase1768 local: Census 2p146 split before 91 diagnostic logging, NO IPA. Logging only census split part2p146 84 into part2p146 42/42 + part2p147 44/44, identical counters/order plus census2p146split1768 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p146 42/42 + part2p147 44/44. Every pass kept.

- Phase1769 local: Nonblit-bothsum10 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==10, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum10 state; no behaviour change, 910/911/229 guarded. Counters in census part2p147 56/56. Every pass kept.

- Phase1770 local: Blit-bothsum11 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==11, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum11 state; no behaviour change, 910/911/229 guarded. Counters in census part2p147 68/68. Every pass kept.

- Phase1771 local: Faulthold-bothsum11 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==11, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum11 state; no behaviour change, 910/911/229 guarded. Counters in census part2p147 80/80. Every pass kept.

- Phase1772 local: Census 2p147 split before 91 diagnostic logging, NO IPA. Logging only census split part2p147 80 into part2p147 40/40 + part2p148 42/42, identical counters/order plus census2p147split1772 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p147 40/40 + part2p148 42/42. Every pass kept.

- Phase1773 local: Tornskip-bothsum11 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==11, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum11 state; no behaviour change, 910/911/229 guarded. Counters in census part2p148 54/54. Every pass kept.

- Phase1774 local: Nowritehold-bothsum11 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==11, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum11 state; no behaviour change, 910/911/229 guarded. Counters in census part2p148 66/66. Every pass kept.

- Phase1775 local: Noenc-bothsum11 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==11, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum11 state; no behaviour change, 910/911/229 guarded. Counters in census part2p148 78/78. Every pass kept.

- Phase1776 local: Retry-bothsum11 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==11, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum11 state; no behaviour change, 910/911/229 guarded. Counters in census part2p148 90/90. Every pass kept.

- Phase1777 local: Census 2p148 split before 91 diagnostic logging, NO IPA. Logging only census split part2p148 90 into part2p148 44/44 + part2p149 48/48, identical counters/order plus census2p148split1777 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p148 44/44 + part2p149 48/48. Every pass kept.

- Phase1778 local: Nodrawable-bothsum11 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==11, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum11 state; no behaviour change, 910/911/229 guarded. Counters in census part2p149 60/60. Every pass kept.

- Phase1779 local: Fmtmismatch-bothsum11 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==11, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum11 state; no behaviour change, 910/911/229 guarded. Counters in census part2p149 72/72. Every pass kept.

- Phase1780 local: Notex-bothsum11 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==11, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum11 state; no behaviour change, 910/911/229 guarded. Counters in census part2p149 84/84. Every pass kept.

- Phase1781 local: Census 2p149 split before 91 diagnostic logging, NO IPA. Logging only census split part2p149 84 into part2p149 42/42 + part2p150 44/44, identical counters/order plus census2p149split1781 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p149 42/42 + part2p150 44/44. Every pass kept.

- Phase1782 local: Nonblit-bothsum11 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==11, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum11 state; no behaviour change, 910/911/229 guarded. Counters in census part2p150 56/56. Every pass kept.

- Phase1783 local: Blit-bothsum12 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==12, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum12 state; no behaviour change, 910/911/229 guarded. Counters in census part2p150 68/68. Every pass kept.

- Phase1784 local: Faulthold-bothsum12 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==12, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum12 state; no behaviour change, 910/911/229 guarded. Counters in census part2p150 80/80. Every pass kept.

- Phase1785 local: Census 2p150 split before 91 diagnostic logging, NO IPA. Logging only census split part2p150 80 into part2p150 40/40 + part2p151 42/42, identical counters/order plus census2p150split1785 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p150 40/40 + part2p151 42/42. Every pass kept.

- Phase1786 local: Tornskip-bothsum12 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==12, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum12 state; no behaviour change, 910/911/229 guarded. Counters in census part2p151 54/54. Every pass kept.

- Phase1787 local: Nowritehold-bothsum12 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==12, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum12 state; no behaviour change, 910/911/229 guarded. Counters in census part2p151 66/66. Every pass kept.

- Phase1788 local: Noenc-bothsum12 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==12, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum12 state; no behaviour change, 910/911/229 guarded. Counters in census part2p151 78/78. Every pass kept.

- Phase1789 local: Retry-bothsum12 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==12, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum12 state; no behaviour change, 910/911/229 guarded. Counters in census part2p151 90/90. Every pass kept.

- Phase1790 local: Census 2p151 split before 91 diagnostic logging, NO IPA. Logging only census split part2p151 90 into part2p151 44/44 + part2p152 48/48, identical counters/order plus census2p151split1790 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p151 44/44 + part2p152 48/48. Every pass kept.

- Phase1791 local: Nodrawable-bothsum12 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==12, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum12 state; no behaviour change, 910/911/229 guarded. Counters in census part2p152 60/60. Every pass kept.

- Phase1792 local: Fmtmismatch-bothsum12 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==12, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum12 state; no behaviour change, 910/911/229 guarded. Counters in census part2p152 72/72. Every pass kept.

- Phase1793 local: Notex-bothsum12 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==12, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum12 state; no behaviour change, 910/911/229 guarded. Counters in census part2p152 84/84. Every pass kept.

- Phase1794 local: Census 2p152 split before 91 diagnostic logging, NO IPA. Logging only census split part2p152 84 into part2p152 42/42 + part2p153 44/44, identical counters/order plus census2p152split1794 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p152 42/42 + part2p153 44/44. Every pass kept.

- Phase1795 local: Nonblit-bothsum12 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==12, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum12 state; no behaviour change, 910/911/229 guarded. Counters in census part2p153 56/56. Every pass kept.

- Phase1796 local: Blit-bothsum13 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==13, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum13 state; no behaviour change, 910/911/229 guarded. Counters in census part2p153 68/68. Every pass kept.

- Phase1797 local: Faulthold-bothsum13 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==13, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum13 state; no behaviour change, 910/911/229 guarded. Counters in census part2p153 80/80. Every pass kept.

- Phase1798 local: Census 2p153 split before 91 diagnostic logging, NO IPA. Logging only census split part2p153 80 into part2p153 40/40 + part2p154 42/42, identical counters/order plus census2p153split1798 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p153 40/40 + part2p154 42/42. Every pass kept.

- Phase1799 local: Tornskip-bothsum13 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==13, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum13 state; no behaviour change, 910/911/229 guarded. Counters in census part2p154 54/54. Every pass kept.

- Phase1800 local: Nowritehold-bothsum13 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==13, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum13 state; no behaviour change, 910/911/229 guarded. Counters in census part2p154 66/66. Every pass kept.

- Phase1801 local: Noenc-bothsum13 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==13, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum13 state; no behaviour change, 910/911/229 guarded. Counters in census part2p154 78/78. Every pass kept.

- Phase1802 local: Retry-bothsum13 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==13, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum13 state; no behaviour change, 910/911/229 guarded. Counters in census part2p154 90/90. Every pass kept.

- Phase1803 local: Census 2p154 split before 91 diagnostic logging, NO IPA. Logging only census split part2p154 90 into part2p154 44/44 + part2p155 48/48, identical counters/order plus census2p154split1803 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p154 44/44 + part2p155 48/48. Every pass kept.

- Phase1804 local: Nodrawable-bothsum13 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==13, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum13 state; no behaviour change, 910/911/229 guarded. Counters in census part2p155 60/60. Every pass kept.

- Phase1805 local: Fmtmismatch-bothsum13 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==13, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum13 state; no behaviour change, 910/911/229 guarded. Counters in census part2p155 72/72. Every pass kept.

- Phase1806 local: Notex-bothsum13 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==13, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum13 state; no behaviour change, 910/911/229 guarded. Counters in census part2p155 84/84. Every pass kept.

- Phase1807 local: Census 2p155 split before 91 diagnostic logging, NO IPA. Logging only census split part2p155 84 into part2p155 42/42 + part2p156 44/44, identical counters/order plus census2p155split1807 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p155 42/42 + part2p156 44/44. Every pass kept.

- Phase1808 local: Nonblit-bothsum13 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==13, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum13 state; no behaviour change, 910/911/229 guarded. Counters in census part2p156 56/56. Every pass kept.

- Phase1809 local: Blit-bothsum14 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==14, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum14 state; no behaviour change, 910/911/229 guarded. Counters in census part2p156 68/68. Every pass kept.

- Phase1810 local: Faulthold-bothsum14 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==14, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum14 state; no behaviour change, 910/911/229 guarded. Counters in census part2p156 80/80. Every pass kept.

- Phase1811 local: Census 2p156 split before 91 diagnostic logging, NO IPA. Logging only census split part2p156 80 into part2p156 40/40 + part2p157 42/42, identical counters/order plus census2p156split1811 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p156 40/40 + part2p157 42/42. Every pass kept.

- Phase1812 local: Tornskip-bothsum14 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==14, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum14 state; no behaviour change, 910/911/229 guarded. Counters in census part2p157 54/54. Every pass kept.

- Phase1813 local: Nowritehold-bothsum14 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==14, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum14 state; no behaviour change, 910/911/229 guarded. Counters in census part2p157 66/66. Every pass kept.

- Phase1814 local: Noenc-bothsum14 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==14, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum14 state; no behaviour change, 910/911/229 guarded. Counters in census part2p157 78/78. Every pass kept.

- Phase1815 local: Retry-bothsum14 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==14, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum14 state; no behaviour change, 910/911/229 guarded. Counters in census part2p157 90/90. Every pass kept.

- Phase1816 local: Census 2p157 split before 91 diagnostic logging, NO IPA. Logging only census split part2p157 90 into part2p157 44/44 + part2p158 48/48, identical counters/order plus census2p157split1816 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p157 44/44 + part2p158 48/48. Every pass kept.

- Phase1817 local: Nodrawable-bothsum14 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==14, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum14 state; no behaviour change, 910/911/229 guarded. Counters in census part2p158 60/60. Every pass kept.

- Phase1818 local: Fmtmismatch-bothsum14 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==14, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum14 state; no behaviour change, 910/911/229 guarded. Counters in census part2p158 72/72. Every pass kept.

- Phase1819 local: Notex-bothsum14 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==14, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum14 state; no behaviour change, 910/911/229 guarded. Counters in census part2p158 84/84. Every pass kept.

- Phase1820 local: Census 2p158 split before 91 diagnostic logging, NO IPA. Logging only census split part2p158 84 into part2p158 42/42 + part2p159 44/44, identical counters/order plus census2p158split1820 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p158 42/42 + part2p159 44/44. Every pass kept.

- Phase1821 local: Nonblit-bothsum14 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==14, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum14 state; no behaviour change, 910/911/229 guarded. Counters in census part2p159 56/56. Every pass kept.

- Phase1822 local: Blit-bothsum15 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==15, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum15 state; no behaviour change, 910/911/229 guarded. Counters in census part2p159 68/68. Every pass kept.

- Phase1823 local: Faulthold-bothsum15 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==15, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum15 state; no behaviour change, 910/911/229 guarded. Counters in census part2p159 80/80. Every pass kept.

- Phase1824 local: Census 2p159 split before 91 diagnostic logging, NO IPA. Logging only census split part2p159 80 into part2p159 40/40 + part2p160 42/42, identical counters/order plus census2p159split1824 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p159 40/40 + part2p160 42/42. Every pass kept.

- Phase1825 local: Tornskip-bothsum15 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==15, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum15 state; no behaviour change, 910/911/229 guarded. Counters in census part2p160 54/54. Every pass kept.

- Phase1826 local: Nowritehold-bothsum15 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==15, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum15 state; no behaviour change, 910/911/229 guarded. Counters in census part2p160 66/66. Every pass kept.

- Phase1827 local: Noenc-bothsum15 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==15, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum15 state; no behaviour change, 910/911/229 guarded. Counters in census part2p160 78/78. Every pass kept.

- Phase1828 local: Retry-bothsum15 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==15, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum15 state; no behaviour change, 910/911/229 guarded. Counters in census part2p160 90/90. Every pass kept.

- Phase1829 local: Census 2p160 split before 91 diagnostic logging, NO IPA. Logging only census split part2p160 90 into part2p160 44/44 + part2p161 48/48, identical counters/order plus census2p160split1829 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p160 44/44 + part2p161 48/48. Every pass kept.

- Phase1830 local: Nodrawable-bothsum15 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==15, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum15 state; no behaviour change, 910/911/229 guarded. Counters in census part2p161 60/60. Every pass kept.

- Phase1831 local: Fmtmismatch-bothsum15 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==15, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum15 state; no behaviour change, 910/911/229 guarded. Counters in census part2p161 72/72. Every pass kept.

- Phase1832 local: Notex-bothsum15 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==15, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum15 state; no behaviour change, 910/911/229 guarded. Counters in census part2p161 84/84. Every pass kept.

- Phase1833 local: Census 2p161 split before 91 diagnostic logging, NO IPA. Logging only census split part2p161 84 into part2p161 42/42 + part2p162 44/44, identical counters/order plus census2p161split1833 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p161 42/42 + part2p162 44/44. Every pass kept.

- Phase1834 local: Nonblit-bothsum15 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==15, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum15 state; no behaviour change, 910/911/229 guarded. Counters in census part2p162 56/56. Every pass kept.

- Phase1835 local: Blit-bothsum16 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==16, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum16 state; no behaviour change, 910/911/229 guarded. Counters in census part2p162 68/68. Every pass kept.

- Phase1836 local: Faulthold-bothsum16 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==16, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum16 state; no behaviour change, 910/911/229 guarded. Counters in census part2p162 80/80. Every pass kept.

- Phase1837 local: Census 2p162 split before 91 diagnostic logging, NO IPA. Logging only census split part2p162 80 into part2p162 40/40 + part2p163 42/42, identical counters/order plus census2p162split1837 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p162 40/40 + part2p163 42/42. Every pass kept.

- Phase1838 local: Tornskip-bothsum16 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==16, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum16 state; no behaviour change, 910/911/229 guarded. Counters in census part2p163 54/54. Every pass kept.

- Phase1839 local: Nowritehold-bothsum16 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==16, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum16 state; no behaviour change, 910/911/229 guarded. Counters in census part2p163 66/66. Every pass kept.

- Phase1840 local: Noenc-bothsum16 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==16, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum16 state; no behaviour change, 910/911/229 guarded. Counters in census part2p163 78/78. Every pass kept.

- Phase1841 local: Retry-bothsum16 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==16, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum16 state; no behaviour change, 910/911/229 guarded. Counters in census part2p163 90/90. Every pass kept.

- Phase1842 local: Census 2p163 split before 91 diagnostic logging, NO IPA. Logging only census split part2p163 90 into part2p163 44/44 + part2p164 48/48, identical counters/order plus census2p163split1842 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p163 44/44 + part2p164 48/48. Every pass kept.

- Phase1843 local: Nodrawable-bothsum16 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==16, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum16 state; no behaviour change, 910/911/229 guarded. Counters in census part2p164 60/60. Every pass kept.

- Phase1844 local: Fmtmismatch-bothsum16 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==16, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum16 state; no behaviour change, 910/911/229 guarded. Counters in census part2p164 72/72. Every pass kept.

- Phase1845 local: Notex-bothsum16 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==16, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum16 state; no behaviour change, 910/911/229 guarded. Counters in census part2p164 84/84. Every pass kept.

- Phase1846 local: Census 2p164 split before 91 diagnostic logging, NO IPA. Logging only census split part2p164 84 into part2p164 42/42 + part2p165 44/44, identical counters/order plus census2p164split1846 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p164 42/42 + part2p165 44/44. Every pass kept.

- Phase1847 local: Nonblit-bothsum16 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==16, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum16 state; no behaviour change, 910/911/229 guarded. Counters in census part2p165 56/56. Every pass kept.

- Phase1848 local: Blit-bothsum17 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==17, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum17 state; no behaviour change, 910/911/229 guarded. Counters in census part2p165 68/68. Every pass kept.

- Phase1849 local: Faulthold-bothsum17 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==17, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum17 state; no behaviour change, 910/911/229 guarded. Counters in census part2p165 80/80. Every pass kept.

- Phase1850 local: Census 2p165 split before 91 diagnostic logging, NO IPA. Logging only census split part2p165 80 into part2p165 40/40 + part2p166 42/42, identical counters/order plus census2p165split1850 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p165 40/40 + part2p166 42/42. Every pass kept.

- Phase1851 local: Tornskip-bothsum17 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==17, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum17 state; no behaviour change, 910/911/229 guarded. Counters in census part2p166 54/54. Every pass kept.

- Phase1852 local: Nowritehold-bothsum17 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==17, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum17 state; no behaviour change, 910/911/229 guarded. Counters in census part2p166 66/66. Every pass kept.

- Phase1853 local: Noenc-bothsum17 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==17, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum17 state; no behaviour change, 910/911/229 guarded. Counters in census part2p166 78/78. Every pass kept.

- Phase1854 local: Retry-bothsum17 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==17, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum17 state; no behaviour change, 910/911/229 guarded. Counters in census part2p166 90/90. Every pass kept.

- Phase1855 local: Census 2p166 split before 91 diagnostic logging, NO IPA. Logging only census split part2p166 90 into part2p166 44/44 + part2p167 48/48, identical counters/order plus census2p166split1855 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p166 44/44 + part2p167 48/48. Every pass kept.

- Phase1856 local: Nodrawable-bothsum17 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==17, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum17 state; no behaviour change, 910/911/229 guarded. Counters in census part2p167 60/60. Every pass kept.

- Phase1857 local: Fmtmismatch-bothsum17 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==17, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum17 state; no behaviour change, 910/911/229 guarded. Counters in census part2p167 72/72. Every pass kept.

- Phase1858 local: Notex-bothsum17 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==17, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum17 state; no behaviour change, 910/911/229 guarded. Counters in census part2p167 84/84. Every pass kept.

- Phase1859 local: Census 2p167 split before 91 diagnostic logging, NO IPA. Logging only census split part2p167 84 into part2p167 42/42 + part2p168 44/44, identical counters/order plus census2p167split1859 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p167 42/42 + part2p168 44/44. Every pass kept.

- Phase1860 local: Nonblit-bothsum17 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==17, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum17 state; no behaviour change, 910/911/229 guarded. Counters in census part2p168 56/56. Every pass kept.

- Phase1861 local: Blit-bothsum18 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==18, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum18 state; no behaviour change, 910/911/229 guarded. Counters in census part2p168 68/68. Every pass kept.

- Phase1862 local: Faulthold-bothsum18 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==18, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum18 state; no behaviour change, 910/911/229 guarded. Counters in census part2p168 80/80. Every pass kept.

- Phase1863 local: Census 2p168 split before 91 diagnostic logging, NO IPA. Logging only census split part2p168 80 into part2p168 40/40 + part2p169 42/42, identical counters/order plus census2p168split1863 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p168 40/40 + part2p169 42/42. Every pass kept.

- Phase1864 local: Tornskip-bothsum18 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==18, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum18 state; no behaviour change, 910/911/229 guarded. Counters in census part2p169 54/54. Every pass kept.

- Phase1865 local: Nowritehold-bothsum18 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==18, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum18 state; no behaviour change, 910/911/229 guarded. Counters in census part2p169 66/66. Every pass kept.

- Phase1866 local: Noenc-bothsum18 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==18, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum18 state; no behaviour change, 910/911/229 guarded. Counters in census part2p169 78/78. Every pass kept.

- Phase1867 local: Retry-bothsum18 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==18, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum18 state; no behaviour change, 910/911/229 guarded. Counters in census part2p169 90/90. Every pass kept.

- Phase1868 local: Census 2p169 split before 91 diagnostic logging, NO IPA. Logging only census split part2p169 90 into part2p169 44/44 + part2p170 48/48, identical counters/order plus census2p169split1868 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p169 44/44 + part2p170 48/48. Every pass kept.

- Phase1869 local: Nodrawable-bothsum18 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==18, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum18 state; no behaviour change, 910/911/229 guarded. Counters in census part2p170 60/60. Every pass kept.

- Phase1870 local: Fmtmismatch-bothsum18 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==18, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum18 state; no behaviour change, 910/911/229 guarded. Counters in census part2p170 72/72. Every pass kept.

- Phase1871 local: Notex-bothsum18 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==18, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum18 state; no behaviour change, 910/911/229 guarded. Counters in census part2p170 84/84. Every pass kept.

- Phase1872 local: Census 2p170 split before 91 diagnostic logging, NO IPA. Logging only census split part2p170 84 into part2p170 42/42 + part2p171 44/44, identical counters/order plus census2p170split1872 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p170 42/42 + part2p171 44/44. Every pass kept.

- Phase1873 local: Nonblit-bothsum18 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==18, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum18 state; no behaviour change, 910/911/229 guarded. Counters in census part2p171 56/56. Every pass kept.

- Phase1874 local: Blit-bothsum19 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==19, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum19 state; no behaviour change, 910/911/229 guarded. Counters in census part2p171 68/68. Every pass kept.

- Phase1875 local: Faulthold-bothsum19 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==19, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum19 state; no behaviour change, 910/911/229 guarded. Counters in census part2p171 80/80. Every pass kept.

- Phase1876 local: Census 2p171 split before 91 diagnostic logging, NO IPA. Logging only census split part2p171 80 into part2p171 40/40 + part2p172 42/42, identical counters/order plus census2p171split1876 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p171 40/40 + part2p172 42/42. Every pass kept.

- Phase1877 local: Tornskip-bothsum19 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==19, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum19 state; no behaviour change, 910/911/229 guarded. Counters in census part2p172 54/54. Every pass kept.

- Phase1878 local: Nowritehold-bothsum19 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==19, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum19 state; no behaviour change, 910/911/229 guarded. Counters in census part2p172 66/66. Every pass kept.

- Phase1879 local: Noenc-bothsum19 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==19, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum19 state; no behaviour change, 910/911/229 guarded. Counters in census part2p172 78/78. Every pass kept.

- Phase1880 local: Retry-bothsum19 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==19, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum19 state; no behaviour change, 910/911/229 guarded. Counters in census part2p172 90/90. Every pass kept.

- Phase1881 local: Census 2p172 split before 91 diagnostic logging, NO IPA. Logging only census split part2p172 90 into part2p172 44/44 + part2p173 48/48, identical counters/order plus census2p172split1881 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p172 44/44 + part2p173 48/48. Every pass kept.

- Phase1882 local: Nodrawable-bothsum19 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==19, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum19 state; no behaviour change, 910/911/229 guarded. Counters in census part2p173 60/60. Every pass kept.

- Phase1883 local: Fmtmismatch-bothsum19 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==19, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum19 state; no behaviour change, 910/911/229 guarded. Counters in census part2p173 72/72. Every pass kept.

- Phase1884 local: Notex-bothsum19 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==19, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum19 state; no behaviour change, 910/911/229 guarded. Counters in census part2p173 84/84. Every pass kept.

- Phase1885 local: Census 2p173 split before 91 diagnostic logging, NO IPA. Logging only census split part2p173 84 into part2p173 42/42 + part2p174 44/44, identical counters/order plus census2p173split1885 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p173 42/42 + part2p174 44/44. Every pass kept.

- Phase1886 local: Nonblit-bothsum19 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==19, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum19 state; no behaviour change, 910/911/229 guarded. Counters in census part2p174 56/56. Every pass kept.

- Phase1887 local: Blit-bothsum20 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==20, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum20 state; no behaviour change, 910/911/229 guarded. Counters in census part2p174 68/68. Every pass kept.

- Phase1888 local: Faulthold-bothsum20 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==20, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum20 state; no behaviour change, 910/911/229 guarded. Counters in census part2p174 80/80. Every pass kept.

- Phase1889 local: Census 2p174 split before 91 diagnostic logging, NO IPA. Logging only census split part2p174 80 into part2p174 40/40 + part2p175 42/42, identical counters/order plus census2p174split1889 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p174 40/40 + part2p175 42/42. Every pass kept.

- Phase1890 local: Tornskip-bothsum20 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==20, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum20 state; no behaviour change, 910/911/229 guarded. Counters in census part2p175 54/54. Every pass kept.

- Phase1891 local: Nowritehold-bothsum20 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==20, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum20 state; no behaviour change, 910/911/229 guarded. Counters in census part2p175 66/66. Every pass kept.

- Phase1892 local: Noenc-bothsum20 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==20, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum20 state; no behaviour change, 910/911/229 guarded. Counters in census part2p175 78/78. Every pass kept.

- Phase1893 local: Retry-bothsum20 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==20, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum20 state; no behaviour change, 910/911/229 guarded. Counters in census part2p175 90/90. Every pass kept.

- Phase1894 local: Census 2p175 split before 91 diagnostic logging, NO IPA. Logging only census split part2p175 90 into part2p175 44/44 + part2p176 48/48, identical counters/order plus census2p175split1894 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p175 44/44 + part2p176 48/48. Every pass kept.

- Phase1895 local: Nodrawable-bothsum20 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==20, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum20 state; no behaviour change, 910/911/229 guarded. Counters in census part2p176 60/60. Every pass kept.

- Phase1896 local: Fmtmismatch-bothsum20 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==20, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum20 state; no behaviour change, 910/911/229 guarded. Counters in census part2p176 72/72. Every pass kept.

- Phase1897 local: Notex-bothsum20 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==20, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum20 state; no behaviour change, 910/911/229 guarded. Counters in census part2p176 84/84. Every pass kept.

- Phase1898 local: Census 2p176 split before 91 diagnostic logging, NO IPA. Logging only census split part2p176 84 into part2p176 42/42 + part2p177 44/44, identical counters/order plus census2p176split1898 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p176 42/42 + part2p177 44/44. Every pass kept.

- Phase1899 local: Nonblit-bothsum20 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==20, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum20 state; no behaviour change, 910/911/229 guarded. Counters in census part2p177 56/56. Every pass kept.

- Phase1900 local: Blit-bothsum21 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==21, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum21 state; no behaviour change, 910/911/229 guarded. Counters in census part2p177 68/68. Every pass kept.

- Phase1901 local: Faulthold-bothsum21 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==21, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum21 state; no behaviour change, 910/911/229 guarded. Counters in census part2p177 80/80. Every pass kept.

- Phase1902 local: Census 2p177 split before 91 diagnostic logging, NO IPA. Logging only census split part2p177 80 into part2p177 40/40 + part2p178 42/42, identical counters/order plus census2p177split1902 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p177 40/40 + part2p178 42/42. Every pass kept.

- Phase1903 local: Tornskip-bothsum21 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==21, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum21 state; no behaviour change, 910/911/229 guarded. Counters in census part2p178 54/54. Every pass kept.

- Phase1904 local: Nowritehold-bothsum21 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==21, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum21 state; no behaviour change, 910/911/229 guarded. Counters in census part2p178 66/66. Every pass kept.

- Phase1905 local: Noenc-bothsum21 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==21, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum21 state; no behaviour change, 910/911/229 guarded. Counters in census part2p178 78/78. Every pass kept.

- Phase1906 local: Retry-bothsum21 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==21, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum21 state; no behaviour change, 910/911/229 guarded. Counters in census part2p178 90/90. Every pass kept.

- Phase1907 local: Census 2p178 split before 91 diagnostic logging, NO IPA. Logging only census split part2p178 90 into part2p178 44/44 + part2p179 48/48, identical counters/order plus census2p178split1907 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p178 44/44 + part2p179 48/48. Every pass kept.

- Phase1908 local: Nodrawable-bothsum21 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==21, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum21 state; no behaviour change, 910/911/229 guarded. Counters in census part2p179 60/60. Every pass kept.

- Phase1909 local: Fmtmismatch-bothsum21 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==21, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum21 state; no behaviour change, 910/911/229 guarded. Counters in census part2p179 72/72. Every pass kept.

- Phase1910 local: Notex-bothsum21 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==21, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum21 state; no behaviour change, 910/911/229 guarded. Counters in census part2p179 84/84. Every pass kept.

- Phase1911 local: Census 2p179 split before 91 diagnostic logging, NO IPA. Logging only census split part2p179 84 into part2p179 42/42 + part2p180 44/44, identical counters/order plus census2p179split1911 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p179 42/42 + part2p180 44/44. Every pass kept.

- Phase1912 local: Nonblit-bothsum21 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==21, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum21 state; no behaviour change, 910/911/229 guarded. Counters in census part2p180 56/56. Every pass kept.

- Phase1913 local: Blit-bothsum22 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==22, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum22 state; no behaviour change, 910/911/229 guarded. Counters in census part2p180 68/68. Every pass kept.

- Phase1914 local: Faulthold-bothsum22 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==22, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum22 state; no behaviour change, 910/911/229 guarded. Counters in census part2p180 80/80. Every pass kept.

- Phase1915 local: Census 2p180 split before 91 diagnostic logging, NO IPA. Logging only census split part2p180 80 into part2p180 40/40 + part2p181 42/42, identical counters/order plus census2p180split1915 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p180 40/40 + part2p181 42/42. Every pass kept.

- Phase1916 local: Tornskip-bothsum22 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==22, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum22 state; no behaviour change, 910/911/229 guarded. Counters in census part2p181 54/54. Every pass kept.

- Phase1917 local: Nowritehold-bothsum22 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==22, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum22 state; no behaviour change, 910/911/229 guarded. Counters in census part2p181 66/66. Every pass kept.

- Phase1918 local: Noenc-bothsum22 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==22, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum22 state; no behaviour change, 910/911/229 guarded. Counters in census part2p181 78/78. Every pass kept.

- Phase1919 local: Retry-bothsum22 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==22, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum22 state; no behaviour change, 910/911/229 guarded. Counters in census part2p181 90/90. Every pass kept.

- Phase1920 local: Census 2p181 split before 91 diagnostic logging, NO IPA. Logging only census split part2p181 90 into part2p181 44/44 + part2p182 48/48, identical counters/order plus census2p181split1920 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p181 44/44 + part2p182 48/48. Every pass kept.

- Phase1921 local: Nodrawable-bothsum22 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==22, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum22 state; no behaviour change, 910/911/229 guarded. Counters in census part2p182 60/60. Every pass kept.

- Phase1922 local: Fmtmismatch-bothsum22 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==22, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum22 state; no behaviour change, 910/911/229 guarded. Counters in census part2p182 72/72. Every pass kept.

- Phase1923 local: Notex-bothsum22 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==22, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum22 state; no behaviour change, 910/911/229 guarded. Counters in census part2p182 84/84. Every pass kept.

- Phase1924 local: Census 2p182 split before 91 diagnostic logging, NO IPA. Logging only census split part2p182 84 into part2p182 42/42 + part2p183 44/44, identical counters/order plus census2p182split1924 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p182 42/42 + part2p183 44/44. Every pass kept.

- Phase1925 local: Nonblit-bothsum22 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==22, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum22 state; no behaviour change, 910/911/229 guarded. Counters in census part2p183 56/56. Every pass kept.

- Phase1926 local: Blit-bothsum23 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==23, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum23 state; no behaviour change, 910/911/229 guarded. Counters in census part2p183 68/68. Every pass kept.

- Phase1927 local: Faulthold-bothsum23 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==23, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum23 state; no behaviour change, 910/911/229 guarded. Counters in census part2p183 80/80. Every pass kept.

- Phase1928 local: Census 2p183 split before 91 diagnostic logging, NO IPA. Logging only census split part2p183 80 into part2p183 40/40 + part2p184 42/42, identical counters/order plus census2p183split1928 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p183 40/40 + part2p184 42/42. Every pass kept.

- Phase1929 local: Tornskip-bothsum23 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==23, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum23 state; no behaviour change, 910/911/229 guarded. Counters in census part2p184 54/54. Every pass kept.

- Phase1930 local: Nowritehold-bothsum23 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==23, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum23 state; no behaviour change, 910/911/229 guarded. Counters in census part2p184 66/66. Every pass kept.

- Phase1931 local: Noenc-bothsum23 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==23, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum23 state; no behaviour change, 910/911/229 guarded. Counters in census part2p184 78/78. Every pass kept.

- Phase1932 local: Retry-bothsum23 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==23, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum23 state; no behaviour change, 910/911/229 guarded. Counters in census part2p184 90/90. Every pass kept.

- Phase1933 local: Census 2p184 split before 91 diagnostic logging, NO IPA. Logging only census split part2p184 90 into part2p184 44/44 + part2p185 48/48, identical counters/order plus census2p184split1933 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p184 44/44 + part2p185 48/48. Every pass kept.

- Phase1934 local: Nodrawable-bothsum23 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==23, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum23 state; no behaviour change, 910/911/229 guarded. Counters in census part2p185 60/60. Every pass kept.

- Phase1935 local: Fmtmismatch-bothsum23 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==23, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum23 state; no behaviour change, 910/911/229 guarded. Counters in census part2p185 72/72. Every pass kept.

- Phase1936 local: Notex-bothsum23 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==23, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum23 state; no behaviour change, 910/911/229 guarded. Counters in census part2p185 84/84. Every pass kept.

- Phase1937 local: Census 2p185 split before 91 diagnostic logging, NO IPA. Logging only census split part2p185 84 into part2p185 42/42 + part2p186 44/44, identical counters/order plus census2p185split1937 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p185 42/42 + part2p186 44/44. Every pass kept.

- Phase1938 local: Nonblit-bothsum23 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==23, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum23 state; no behaviour change, 910/911/229 guarded. Counters in census part2p186 56/56. Every pass kept.

- Phase1939 local: Blit-bothsum24 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==24, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum24 state; no behaviour change, 910/911/229 guarded. Counters in census part2p186 68/68. Every pass kept.

- Phase1940 local: Faulthold-bothsum24 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==24, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum24 state; no behaviour change, 910/911/229 guarded. Counters in census part2p186 80/80. Every pass kept.

- Phase1941 local: Census 2p186 split before 91 diagnostic logging, NO IPA. Logging only census split part2p186 80 into part2p186 40/40 + part2p187 42/42, identical counters/order plus census2p186split1941 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p186 40/40 + part2p187 42/42. Every pass kept.

- Phase1942 local: Tornskip-bothsum24 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==24, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum24 state; no behaviour change, 910/911/229 guarded. Counters in census part2p187 54/54. Every pass kept.

- Phase1943 local: Nowritehold-bothsum24 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==24, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum24 state; no behaviour change, 910/911/229 guarded. Counters in census part2p187 66/66. Every pass kept.

- Phase1944 local: Noenc-bothsum24 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==24, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum24 state; no behaviour change, 910/911/229 guarded. Counters in census part2p187 78/78. Every pass kept.

- Phase1945 local: Retry-bothsum24 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==24, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum24 state; no behaviour change, 910/911/229 guarded. Counters in census part2p187 90/90. Every pass kept.

- Phase1946 local: Census 2p187 split before 91 diagnostic logging, NO IPA. Logging only census split part2p187 90 into part2p187 44/44 + part2p188 48/48, identical counters/order plus census2p187split1946 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p187 44/44 + part2p188 48/48. Every pass kept.

- Phase1947 local: Nodrawable-bothsum24 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==24, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum24 state; no behaviour change, 910/911/229 guarded. Counters in census part2p188 60/60. Every pass kept.

- Phase1948 local: Fmtmismatch-bothsum24 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==24, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum24 state; no behaviour change, 910/911/229 guarded. Counters in census part2p188 72/72. Every pass kept.

- Phase1949 local: Notex-bothsum24 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==24, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum24 state; no behaviour change, 910/911/229 guarded. Counters in census part2p188 84/84. Every pass kept.

- Phase1950 local: Census 2p188 split before 91 diagnostic logging, NO IPA. Logging only census split part2p188 84 into part2p188 42/42 + part2p189 44/44, identical counters/order plus census2p188split1950 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p188 42/42 + part2p189 44/44. Every pass kept.

- Phase1951 local: Nonblit-bothsum24 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==24, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum24 state; no behaviour change, 910/911/229 guarded. Counters in census part2p189 56/56. Every pass kept.

- Phase1952 local: Blit-bothsum25 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==25, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum25 state; no behaviour change, 910/911/229 guarded. Counters in census part2p189 68/68. Every pass kept.

- Phase1953 local: Faulthold-bothsum25 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==25, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum25 state; no behaviour change, 910/911/229 guarded. Counters in census part2p189 80/80. Every pass kept.

- Phase1954 local: Census 2p189 split before 91 diagnostic logging, NO IPA. Logging only census split part2p189 80 into part2p189 40/40 + part2p190 42/42, identical counters/order plus census2p189split1954 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p189 40/40 + part2p190 42/42. Every pass kept.

- Phase1955 local: Tornskip-bothsum25 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==25, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum25 state; no behaviour change, 910/911/229 guarded. Counters in census part2p190 54/54. Every pass kept.

- Phase1956 local: Nowritehold-bothsum25 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==25, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum25 state; no behaviour change, 910/911/229 guarded. Counters in census part2p190 66/66. Every pass kept.

- Phase1957 local: Noenc-bothsum25 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==25, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum25 state; no behaviour change, 910/911/229 guarded. Counters in census part2p190 78/78. Every pass kept.

- Phase1958 local: Retry-bothsum25 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==25, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum25 state; no behaviour change, 910/911/229 guarded. Counters in census part2p190 90/90. Every pass kept.

- Phase1959 local: Census 2p190 split before 91 diagnostic logging, NO IPA. Logging only census split part2p190 90 into part2p190 44/44 + part2p191 48/48, identical counters/order plus census2p190split1959 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p190 44/44 + part2p191 48/48. Every pass kept.

- Phase1960 local: Nodrawable-bothsum25 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==25, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum25 state; no behaviour change, 910/911/229 guarded. Counters in census part2p191 60/60. Every pass kept.

- Phase1961 local: Fmtmismatch-bothsum25 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==25, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum25 state; no behaviour change, 910/911/229 guarded. Counters in census part2p191 72/72. Every pass kept.

- Phase1962 local: Notex-bothsum25 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==25, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum25 state; no behaviour change, 910/911/229 guarded. Counters in census part2p191 84/84. Every pass kept.

- Phase1963 local: Census 2p191 split before 91 diagnostic logging, NO IPA. Logging only census split part2p191 84 into part2p191 42/42 + part2p192 44/44, identical counters/order plus census2p191split1963 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p191 42/42 + part2p192 44/44. Every pass kept.

- Phase1964 local: Nonblit-bothsum25 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==25, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum25 state; no behaviour change, 910/911/229 guarded. Counters in census part2p192 56/56. Every pass kept.

- Phase1965 local: Blit-bothsum26 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==26, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum26 state; no behaviour change, 910/911/229 guarded. Counters in census part2p192 68/68. Every pass kept.

- Phase1966 local: Faulthold-bothsum26 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==26, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum26 state; no behaviour change, 910/911/229 guarded. Counters in census part2p192 80/80. Every pass kept.

- Phase1967 local: Census 2p192 split before 91 diagnostic logging, NO IPA. Logging only census split part2p192 80 into part2p192 40/40 + part2p193 42/42, identical counters/order plus census2p192split1967 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p192 40/40 + part2p193 42/42. Every pass kept.

- Phase1968 local: Tornskip-bothsum26 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==26, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum26 state; no behaviour change, 910/911/229 guarded. Counters in census part2p193 54/54. Every pass kept.

- Phase1969 local: Nowritehold-bothsum26 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==26, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum26 state; no behaviour change, 910/911/229 guarded. Counters in census part2p193 66/66. Every pass kept.

- Phase1970 local: Noenc-bothsum26 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==26, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum26 state; no behaviour change, 910/911/229 guarded. Counters in census part2p193 78/78. Every pass kept.

- Phase1971 local: Retry-bothsum26 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==26, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum26 state; no behaviour change, 910/911/229 guarded. Counters in census part2p193 90/90. Every pass kept.

- Phase1972 local: Census 2p193 split before 91 diagnostic logging, NO IPA. Logging only census split part2p193 90 into part2p193 44/44 + part2p194 48/48, identical counters/order plus census2p193split1972 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p193 44/44 + part2p194 48/48. Every pass kept.

- Phase1973 local: Nodrawable-bothsum26 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==26, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum26 state; no behaviour change, 910/911/229 guarded. Counters in census part2p194 60/60. Every pass kept.

- Phase1974 local: Fmtmismatch-bothsum26 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==26, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum26 state; no behaviour change, 910/911/229 guarded. Counters in census part2p194 72/72. Every pass kept.

- Phase1975 local: Notex-bothsum26 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==26, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum26 state; no behaviour change, 910/911/229 guarded. Counters in census part2p194 84/84. Every pass kept.

- Phase1976 local: Census 2p194 split before 91 diagnostic logging, NO IPA. Logging only census split part2p194 84 into part2p194 42/42 + part2p195 44/44, identical counters/order plus census2p194split1976 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p194 42/42 + part2p195 44/44. Every pass kept.

- Phase1977 local: Nonblit-bothsum26 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==26, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum26 state; no behaviour change, 910/911/229 guarded. Counters in census part2p195 56/56. Every pass kept.

- Phase1978 local: Blit-bothsum27 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==27, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum27 state; no behaviour change, 910/911/229 guarded. Counters in census part2p195 68/68. Every pass kept.

- Phase1979 local: Faulthold-bothsum27 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==27, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum27 state; no behaviour change, 910/911/229 guarded. Counters in census part2p195 80/80. Every pass kept.

- Phase1980 local: Census 2p195 split before 91 diagnostic logging, NO IPA. Logging only census split part2p195 80 into part2p195 40/40 + part2p196 42/42, identical counters/order plus census2p195split1980 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p195 40/40 + part2p196 42/42. Every pass kept.

- Phase1981 local: Tornskip-bothsum27 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==27, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum27 state; no behaviour change, 910/911/229 guarded. Counters in census part2p196 54/54. Every pass kept.

- Phase1982 local: Nowritehold-bothsum27 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==27, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum27 state; no behaviour change, 910/911/229 guarded. Counters in census part2p196 66/66. Every pass kept.

- Phase1983 local: Noenc-bothsum27 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==27, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum27 state; no behaviour change, 910/911/229 guarded. Counters in census part2p196 78/78. Every pass kept.

- Phase1984 local: Retry-bothsum27 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==27, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum27 state; no behaviour change, 910/911/229 guarded. Counters in census part2p196 90/90. Every pass kept.

- Phase1985 local: Census 2p196 split before 91 diagnostic logging, NO IPA. Logging only census split part2p196 90 into part2p196 44/44 + part2p197 48/48, identical counters/order plus census2p196split1985 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p196 44/44 + part2p197 48/48. Every pass kept.

- Phase1986 local: Nodrawable-bothsum27 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==27, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum27 state; no behaviour change, 910/911/229 guarded. Counters in census part2p197 60/60. Every pass kept.

- Phase1987 local: Fmtmismatch-bothsum27 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==27, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum27 state; no behaviour change, 910/911/229 guarded. Counters in census part2p197 72/72. Every pass kept.

- Phase1988 local: Notex-bothsum27 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==27, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum27 state; no behaviour change, 910/911/229 guarded. Counters in census part2p197 84/84. Every pass kept.

- Phase1989 local: Census 2p197 split before 91 diagnostic logging, NO IPA. Logging only census split part2p197 84 into part2p197 42/42 + part2p198 44/44, identical counters/order plus census2p197split1989 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p197 42/42 + part2p198 44/44. Every pass kept.

- Phase1990 local: Nonblit-bothsum27 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==27, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum27 state; no behaviour change, 910/911/229 guarded. Counters in census part2p198 56/56. Every pass kept.

- Phase1991 local: Blit-bothsum28 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==28, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum28 state; no behaviour change, 910/911/229 guarded. Counters in census part2p198 68/68. Every pass kept.

- Phase1992 local: Faulthold-bothsum28 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==28, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum28 state; no behaviour change, 910/911/229 guarded. Counters in census part2p198 80/80. Every pass kept.

- Phase1993 local: Census 2p198 split before 91 diagnostic logging, NO IPA. Logging only census split part2p198 80 into part2p198 40/40 + part2p199 42/42, identical counters/order plus census2p198split1993 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p198 40/40 + part2p199 42/42. Every pass kept.

- Phase1994 local: Tornskip-bothsum28 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==28, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum28 state; no behaviour change, 910/911/229 guarded. Counters in census part2p199 54/54. Every pass kept.

- Phase1995 local: Nowritehold-bothsum28 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==28, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum28 state; no behaviour change, 910/911/229 guarded. Counters in census part2p199 66/66. Every pass kept.

- Phase1996 local: Noenc-bothsum28 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==28, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum28 state; no behaviour change, 910/911/229 guarded. Counters in census part2p199 78/78. Every pass kept.

- Phase1997 local: Retry-bothsum28 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==28, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum28 state; no behaviour change, 910/911/229 guarded. Counters in census part2p199 90/90. Every pass kept.

- Phase1998 local: Census 2p199 split before 91 diagnostic logging, NO IPA. Logging only census split part2p199 90 into part2p199 44/44 + part2p200 48/48, identical counters/order plus census2p199split1998 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p199 44/44 + part2p200 48/48. Every pass kept.

- Phase1999 local: Nodrawable-bothsum28 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==28, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum28 state; no behaviour change, 910/911/229 guarded. Counters in census part2p200 60/60. Every pass kept.

- Phase2000 local: Fmtmismatch-bothsum28 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==28, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum28 state; no behaviour change, 910/911/229 guarded. Counters in census part2p200 72/72. Every pass kept.

- Phase2001 local: Notex-bothsum28 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==28, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum28 state; no behaviour change, 910/911/229 guarded. Counters in census part2p200 84/84. Every pass kept.

- Phase2002 local: Census 2p200 split before 91 diagnostic logging, NO IPA. Logging only census split part2p200 84 into part2p200 42/42 + part2p201 44/44, identical counters/order plus census2p200split2002 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p200 42/42 + part2p201 44/44. Every pass kept.

- Phase2003 local: Nonblit-bothsum28 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==28, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum28 state; no behaviour change, 910/911/229 guarded. Counters in census part2p201 56/56. Every pass kept.

- Phase2004 local: Blit-bothsum29 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==29, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum29 state; no behaviour change, 910/911/229 guarded. Counters in census part2p201 68/68. Every pass kept.

- Phase2005 local: Faulthold-bothsum29 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==29, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum29 state; no behaviour change, 910/911/229 guarded. Counters in census part2p201 80/80. Every pass kept.

- Phase2006 local: Census 2p201 split before 91 diagnostic logging, NO IPA. Logging only census split part2p201 80 into part2p201 40/40 + part2p202 42/42, identical counters/order plus census2p201split2006 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p201 40/40 + part2p202 42/42. Every pass kept.

- Phase2007 local: Tornskip-bothsum29 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==29, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum29 state; no behaviour change, 910/911/229 guarded. Counters in census part2p202 54/54. Every pass kept.

- Phase2008 local: Nowritehold-bothsum29 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==29, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum29 state; no behaviour change, 910/911/229 guarded. Counters in census part2p202 66/66. Every pass kept.

- Phase2009 local: Noenc-bothsum29 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==29, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum29 state; no behaviour change, 910/911/229 guarded. Counters in census part2p202 78/78. Every pass kept.

- Phase2010 local: Retry-bothsum29 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==29, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum29 state; no behaviour change, 910/911/229 guarded. Counters in census part2p202 90/90. Every pass kept.

- Phase2011 local: Census 2p202 split before 91 diagnostic logging, NO IPA. Logging only census split part2p202 90 into part2p202 44/44 + part2p203 48/48, identical counters/order plus census2p202split2011 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p202 44/44 + part2p203 48/48. Every pass kept.

- Phase2012 local: Nodrawable-bothsum29 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==29, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum29 state; no behaviour change, 910/911/229 guarded. Counters in census part2p203 60/60. Every pass kept.

- Phase2013 local: Fmtmismatch-bothsum29 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==29, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum29 state; no behaviour change, 910/911/229 guarded. Counters in census part2p203 72/72. Every pass kept.

- Phase2014 local: Notex-bothsum29 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==29, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum29 state; no behaviour change, 910/911/229 guarded. Counters in census part2p203 84/84. Every pass kept.

- Phase2015 local: Census 2p203 split before 91 diagnostic logging, NO IPA. Logging only census split part2p203 84 into part2p203 42/42 + part2p204 44/44, identical counters/order plus census2p203split2015 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p203 42/42 + part2p204 44/44. Every pass kept.

- Phase2016 local: Nonblit-bothsum29 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==29, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum29 state; no behaviour change, 910/911/229 guarded. Counters in census part2p204 56/56. Every pass kept.

- Phase2017 local: Blit-bothsum30 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==30, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum30 state; no behaviour change, 910/911/229 guarded. Counters in census part2p204 68/68. Every pass kept.

- Phase2018 local: Faulthold-bothsum30 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==30, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum30 state; no behaviour change, 910/911/229 guarded. Counters in census part2p204 80/80. Every pass kept.

- Phase2019 local: Census 2p204 split before 91 diagnostic logging, NO IPA. Logging only census split part2p204 80 into part2p204 40/40 + part2p205 42/42, identical counters/order plus census2p204split2019 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p204 40/40 + part2p205 42/42. Every pass kept.

- Phase2020 local: Tornskip-bothsum30 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==30, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum30 state; no behaviour change, 910/911/229 guarded. Counters in census part2p205 54/54. Every pass kept.

- Phase2021 local: Nowritehold-bothsum30 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==30, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum30 state; no behaviour change, 910/911/229 guarded. Counters in census part2p205 66/66. Every pass kept.

- Phase2022 local: Noenc-bothsum30 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==30, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum30 state; no behaviour change, 910/911/229 guarded. Counters in census part2p205 78/78. Every pass kept.

- Phase2023 local: Retry-bothsum30 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==30, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum30 state; no behaviour change, 910/911/229 guarded. Counters in census part2p205 90/90. Every pass kept.

- Phase2024 local: Census 2p205 split before 91 diagnostic logging, NO IPA. Logging only census split part2p205 90 into part2p205 44/44 + part2p206 48/48, identical counters/order plus census2p205split2024 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p205 44/44 + part2p206 48/48. Every pass kept.

- Phase2025 local: Nodrawable-bothsum30 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==30, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum30 state; no behaviour change, 910/911/229 guarded. Counters in census part2p206 60/60. Every pass kept.

- Phase2026 local: Fmtmismatch-bothsum30 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==30, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum30 state; no behaviour change, 910/911/229 guarded. Counters in census part2p206 72/72. Every pass kept.

- Phase2027 local: Notex-bothsum30 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==30, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum30 state; no behaviour change, 910/911/229 guarded. Counters in census part2p206 84/84. Every pass kept.

- Phase2028 local: Census 2p206 split before 91 diagnostic logging, NO IPA. Logging only census split part2p206 84 into part2p206 42/42 + part2p207 44/44, identical counters/order plus census2p206split2028 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p206 42/42 + part2p207 44/44. Every pass kept.

- Phase2029 local: Nonblit-bothsum30 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==30, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum30 state; no behaviour change, 910/911/229 guarded. Counters in census part2p207 56/56. Every pass kept.

- Phase2030 local: Blit-bothsum31 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==31, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum31 state; no behaviour change, 910/911/229 guarded. Counters in census part2p207 68/68. Every pass kept.

- Phase2031 local: Faulthold-bothsum31 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==31, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum31 state; no behaviour change, 910/911/229 guarded. Counters in census part2p207 80/80. Every pass kept.

- Phase2032 local: Census 2p207 split before 91 diagnostic logging, NO IPA. Logging only census split part2p207 80 into part2p207 40/40 + part2p208 42/42, identical counters/order plus census2p207split2032 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p207 40/40 + part2p208 42/42. Every pass kept.

- Phase2033 local: Tornskip-bothsum31 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==31, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum31 state; no behaviour change, 910/911/229 guarded. Counters in census part2p208 54/54. Every pass kept.

- Phase2034 local: Nowritehold-bothsum31 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==31, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum31 state; no behaviour change, 910/911/229 guarded. Counters in census part2p208 66/66. Every pass kept.

- Phase2035 local: Noenc-bothsum31 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==31, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum31 state; no behaviour change, 910/911/229 guarded. Counters in census part2p208 78/78. Every pass kept.

- Phase2036 local: Retry-bothsum31 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==31, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum31 state; no behaviour change, 910/911/229 guarded. Counters in census part2p208 90/90. Every pass kept.

- Phase2037 local: Census 2p208 split before 91 diagnostic logging, NO IPA. Logging only census split part2p208 90 into part2p208 44/44 + part2p209 48/48, identical counters/order plus census2p208split2037 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p208 44/44 + part2p209 48/48. Every pass kept.

- Phase2038 local: Nodrawable-bothsum31 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==31, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum31 state; no behaviour change, 910/911/229 guarded. Counters in census part2p209 60/60. Every pass kept.

- Phase2039 local: Fmtmismatch-bothsum31 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==31, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum31 state; no behaviour change, 910/911/229 guarded. Counters in census part2p209 72/72. Every pass kept.

- Phase2040 local: Notex-bothsum31 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==31, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum31 state; no behaviour change, 910/911/229 guarded. Counters in census part2p209 84/84. Every pass kept.

- Phase2041 local: Census 2p209 split before 91 diagnostic logging, NO IPA. Logging only census split part2p209 84 into part2p209 42/42 + part2p210 44/44, identical counters/order plus census2p209split2041 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p209 42/42 + part2p210 44/44. Every pass kept.

- Phase2042 local: Nonblit-bothsum31 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==31, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum31 state; no behaviour change, 910/911/229 guarded. Counters in census part2p210 56/56. Every pass kept.

- Phase2043 local: Blit-bothsum32 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==32, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum32 state; no behaviour change, 910/911/229 guarded. Counters in census part2p210 68/68. Every pass kept.

- Phase2044 local: Faulthold-bothsum32 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==32, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum32 state; no behaviour change, 910/911/229 guarded. Counters in census part2p210 80/80. Every pass kept.

- Phase2045 local: Census 2p210 split before 91 diagnostic logging, NO IPA. Logging only census split part2p210 80 into part2p210 40/40 + part2p211 42/42, identical counters/order plus census2p210split2045 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p210 40/40 + part2p211 42/42. Every pass kept.

- Phase2046 local: Tornskip-bothsum32 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==32, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum32 state; no behaviour change, 910/911/229 guarded. Counters in census part2p211 54/54. Every pass kept.

- Phase2047 local: Nowritehold-bothsum32 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==32, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum32 state; no behaviour change, 910/911/229 guarded. Counters in census part2p211 66/66. Every pass kept.

- Phase2048 local: Noenc-bothsum32 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==32, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum32 state; no behaviour change, 910/911/229 guarded. Counters in census part2p211 78/78. Every pass kept.

- Phase2049 local: Retry-bothsum32 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==32, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum32 state; no behaviour change, 910/911/229 guarded. Counters in census part2p211 90/90. Every pass kept.

- Phase2050 local: Census 2p211 split before 91 diagnostic logging, NO IPA. Logging only census split part2p211 90 into part2p211 44/44 + part2p212 48/48, identical counters/order plus census2p211split2050 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p211 44/44 + part2p212 48/48. Every pass kept.

- Phase2051 local: Nodrawable-bothsum32 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==32, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum32 state; no behaviour change, 910/911/229 guarded. Counters in census part2p212 60/60. Every pass kept.

- Phase2052 local: Fmtmismatch-bothsum32 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==32, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum32 state; no behaviour change, 910/911/229 guarded. Counters in census part2p212 72/72. Every pass kept.

- Phase2053 local: Notex-bothsum32 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==32, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum32 state; no behaviour change, 910/911/229 guarded. Counters in census part2p212 84/84. Every pass kept.

- Phase2054 local: Census 2p212 split before 91 diagnostic logging, NO IPA. Logging only census split part2p212 84 into part2p212 42/42 + part2p213 44/44, identical counters/order plus census2p212split2054 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p212 42/42 + part2p213 44/44. Every pass kept.

- Phase2055 local: Nonblit-bothsum32 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==32, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum32 state; no behaviour change, 910/911/229 guarded. Counters in census part2p213 56/56. Every pass kept.

- Phase2056 local: Blit-bothsum33 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==33, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum33 state; no behaviour change, 910/911/229 guarded. Counters in census part2p213 68/68. Every pass kept.

- Phase2057 local: Faulthold-bothsum33 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==33, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum33 state; no behaviour change, 910/911/229 guarded. Counters in census part2p213 80/80. Every pass kept.

- Phase2058 local: Census 2p213 split before 91 diagnostic logging, NO IPA. Logging only census split part2p213 80 into part2p213 40/40 + part2p214 42/42, identical counters/order plus census2p213split2058 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p213 40/40 + part2p214 42/42. Every pass kept.

- Phase2059 local: Tornskip-bothsum33 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==33, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum33 state; no behaviour change, 910/911/229 guarded. Counters in census part2p214 54/54. Every pass kept.

- Phase2060 local: Nowritehold-bothsum33 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==33, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum33 state; no behaviour change, 910/911/229 guarded. Counters in census part2p214 66/66. Every pass kept.

- Phase2061 local: Noenc-bothsum33 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==33, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum33 state; no behaviour change, 910/911/229 guarded. Counters in census part2p214 78/78. Every pass kept.

- Phase2062 local: Retry-bothsum33 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==33, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum33 state; no behaviour change, 910/911/229 guarded. Counters in census part2p214 90/90. Every pass kept.

- Phase2063 local: Census 2p214 split before 91 diagnostic logging, NO IPA. Logging only census split part2p214 90 into part2p214 44/44 + part2p215 48/48, identical counters/order plus census2p214split2063 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p214 44/44 + part2p215 48/48. Every pass kept.

- Phase2064 local: Nodrawable-bothsum33 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==33, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum33 state; no behaviour change, 910/911/229 guarded. Counters in census part2p215 60/60. Every pass kept.

- Phase2065 local: Fmtmismatch-bothsum33 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==33, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum33 state; no behaviour change, 910/911/229 guarded. Counters in census part2p215 72/72. Every pass kept.

- Phase2066 local: Notex-bothsum33 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==33, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum33 state; no behaviour change, 910/911/229 guarded. Counters in census part2p215 84/84. Every pass kept.

- Phase2067 local: Census 2p215 split before 91 diagnostic logging, NO IPA. Logging only census split part2p215 84 into part2p215 42/42 + part2p216 44/44, identical counters/order plus census2p215split2067 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p215 42/42 + part2p216 44/44. Every pass kept.

- Phase2068 local: Nonblit-bothsum33 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==33, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum33 state; no behaviour change, 910/911/229 guarded. Counters in census part2p216 56/56. Every pass kept.

- Phase2069 local: Blit-bothsum34 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==34, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum34 state; no behaviour change, 910/911/229 guarded. Counters in census part2p216 68/68. Every pass kept.

- Phase2070 local: Faulthold-bothsum34 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==34, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum34 state; no behaviour change, 910/911/229 guarded. Counters in census part2p216 80/80. Every pass kept.

- Phase2071 local: Census 2p216 split before 91 diagnostic logging, NO IPA. Logging only census split part2p216 80 into part2p216 40/40 + part2p217 42/42, identical counters/order plus census2p216split2071 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p216 40/40 + part2p217 42/42. Every pass kept.

- Phase2072 local: Tornskip-bothsum34 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==34, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum34 state; no behaviour change, 910/911/229 guarded. Counters in census part2p217 54/54. Every pass kept.

- Phase2073 local: Nowritehold-bothsum34 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==34, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum34 state; no behaviour change, 910/911/229 guarded. Counters in census part2p217 66/66. Every pass kept.

- Phase2074 local: Noenc-bothsum34 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==34, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum34 state; no behaviour change, 910/911/229 guarded. Counters in census part2p217 78/78. Every pass kept.

- Phase2075 local: Retry-bothsum34 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==34, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum34 state; no behaviour change, 910/911/229 guarded. Counters in census part2p217 90/90. Every pass kept.

- Phase2076 local: Census 2p217 split before 91 diagnostic logging, NO IPA. Logging only census split part2p217 90 into part2p217 44/44 + part2p218 48/48, identical counters/order plus census2p217split2076 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p217 44/44 + part2p218 48/48. Every pass kept.

- Phase2077 local: Nodrawable-bothsum34 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==34, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum34 state; no behaviour change, 910/911/229 guarded. Counters in census part2p218 60/60. Every pass kept.

- Phase2078 local: Fmtmismatch-bothsum34 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==34, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum34 state; no behaviour change, 910/911/229 guarded. Counters in census part2p218 72/72. Every pass kept.

- Phase2079 local: Notex-bothsum34 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==34, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum34 state; no behaviour change, 910/911/229 guarded. Counters in census part2p218 84/84. Every pass kept.

- Phase2080 local: Census 2p218 split before 91 diagnostic logging, NO IPA. Logging only census split part2p218 84 into part2p218 42/42 + part2p219 44/44, identical counters/order plus census2p218split2080 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p218 42/42 + part2p219 44/44. Every pass kept.

- Phase2081 local: Nonblit-bothsum34 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==34, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum34 state; no behaviour change, 910/911/229 guarded. Counters in census part2p219 56/56. Every pass kept.

- Phase2082 local: Blit-bothsum35 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==35, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum35 state; no behaviour change, 910/911/229 guarded. Counters in census part2p219 68/68. Every pass kept.

- Phase2083 local: Faulthold-bothsum35 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==35, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum35 state; no behaviour change, 910/911/229 guarded. Counters in census part2p219 80/80. Every pass kept.

- Phase2084 local: Census 2p219 split before 91 diagnostic logging, NO IPA. Logging only census split part2p219 80 into part2p219 40/40 + part2p220 42/42, identical counters/order plus census2p219split2084 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p219 40/40 + part2p220 42/42. Every pass kept.

- Phase2085 local: Tornskip-bothsum35 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==35, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum35 state; no behaviour change, 910/911/229 guarded. Counters in census part2p220 54/54. Every pass kept.

- Phase2086 local: Nowritehold-bothsum35 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==35, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum35 state; no behaviour change, 910/911/229 guarded. Counters in census part2p220 66/66. Every pass kept.

- Phase2087 local: Noenc-bothsum35 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==35, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum35 state; no behaviour change, 910/911/229 guarded. Counters in census part2p220 78/78. Every pass kept.

- Phase2088 local: Retry-bothsum35 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==35, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum35 state; no behaviour change, 910/911/229 guarded. Counters in census part2p220 90/90. Every pass kept.

- Phase2089 local: Census 2p220 split before 91 diagnostic logging, NO IPA. Logging only census split part2p220 90 into part2p220 44/44 + part2p221 48/48, identical counters/order plus census2p220split2089 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p220 44/44 + part2p221 48/48. Every pass kept.

- Phase2090 local: Nodrawable-bothsum35 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==35, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum35 state; no behaviour change, 910/911/229 guarded. Counters in census part2p221 60/60. Every pass kept.

- Phase2091 local: Fmtmismatch-bothsum35 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==35, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum35 state; no behaviour change, 910/911/229 guarded. Counters in census part2p221 72/72. Every pass kept.

- Phase2092 local: Notex-bothsum35 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==35, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum35 state; no behaviour change, 910/911/229 guarded. Counters in census part2p221 84/84. Every pass kept.

- Phase2093 local: Census 2p221 split before 91 diagnostic logging, NO IPA. Logging only census split part2p221 84 into part2p221 42/42 + part2p222 44/44, identical counters/order plus census2p221split2093 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p221 42/42 + part2p222 44/44. Every pass kept.

- Phase2094 local: Nonblit-bothsum35 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==35, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum35 state; no behaviour change, 910/911/229 guarded. Counters in census part2p222 56/56. Every pass kept.

- Phase2095 local: Blit-bothsum36 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==36, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum36 state; no behaviour change, 910/911/229 guarded. Counters in census part2p222 68/68. Every pass kept.

- Phase2096 local: Faulthold-bothsum36 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==36, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum36 state; no behaviour change, 910/911/229 guarded. Counters in census part2p222 80/80. Every pass kept.

- Phase2097 local: Census 2p222 split before 91 diagnostic logging, NO IPA. Logging only census split part2p222 80 into part2p222 40/40 + part2p223 42/42, identical counters/order plus census2p222split2097 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p222 40/40 + part2p223 42/42. Every pass kept.

- Phase2098 local: Tornskip-bothsum36 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==36, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum36 state; no behaviour change, 910/911/229 guarded. Counters in census part2p223 54/54. Every pass kept.

- Phase2099 local: Nowritehold-bothsum36 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==36, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum36 state; no behaviour change, 910/911/229 guarded. Counters in census part2p223 66/66. Every pass kept.

- Phase2100 local: Noenc-bothsum36 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==36, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum36 state; no behaviour change, 910/911/229 guarded. Counters in census part2p223 78/78. Every pass kept.

- Phase2101 local: Retry-bothsum36 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==36, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum36 state; no behaviour change, 910/911/229 guarded. Counters in census part2p223 90/90. Every pass kept.

- Phase2102 local: Census 2p223 split before 91 diagnostic logging, NO IPA. Logging only census split part2p223 90 into part2p223 44/44 + part2p224 48/48, identical counters/order plus census2p223split2102 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p223 44/44 + part2p224 48/48. Every pass kept.

- Phase2103 local: Nodrawable-bothsum36 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==36, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum36 state; no behaviour change, 910/911/229 guarded. Counters in census part2p224 60/60. Every pass kept.

- Phase2104 local: Fmtmismatch-bothsum36 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==36, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum36 state; no behaviour change, 910/911/229 guarded. Counters in census part2p224 72/72. Every pass kept.

- Phase2105 local: Notex-bothsum36 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==36, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum36 state; no behaviour change, 910/911/229 guarded. Counters in census part2p224 84/84. Every pass kept.

- Phase2106 local: Census 2p224 split before 91 diagnostic logging, NO IPA. Logging only census split part2p224 84 into part2p224 42/42 + part2p225 44/44, identical counters/order plus census2p224split2106 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p224 42/42 + part2p225 44/44. Every pass kept.

- Phase2107 local: Nonblit-bothsum36 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==36, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum36 state; no behaviour change, 910/911/229 guarded. Counters in census part2p225 56/56. Every pass kept.

- Phase2108 local: Blit-bothsum37 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==37, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum37 state; no behaviour change, 910/911/229 guarded. Counters in census part2p225 68/68. Every pass kept.

- Phase2109 local: Faulthold-bothsum37 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==37, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum37 state; no behaviour change, 910/911/229 guarded. Counters in census part2p225 80/80. Every pass kept.

- Phase2110 local: Census 2p225 split before 91 diagnostic logging, NO IPA. Logging only census split part2p225 80 into part2p225 40/40 + part2p226 42/42, identical counters/order plus census2p225split2110 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p225 40/40 + part2p226 42/42. Every pass kept.

- Phase2111 local: Tornskip-bothsum37 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==37, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum37 state; no behaviour change, 910/911/229 guarded. Counters in census part2p226 54/54. Every pass kept.

- Phase2112 local: Nowritehold-bothsum37 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==37, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum37 state; no behaviour change, 910/911/229 guarded. Counters in census part2p226 66/66. Every pass kept.

- Phase2113 local: Noenc-bothsum37 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==37, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum37 state; no behaviour change, 910/911/229 guarded. Counters in census part2p226 78/78. Every pass kept.

- Phase2114 local: Retry-bothsum37 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==37, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum37 state; no behaviour change, 910/911/229 guarded. Counters in census part2p226 90/90. Every pass kept.

- Phase2115 local: Census 2p226 split before 91 diagnostic logging, NO IPA. Logging only census split part2p226 90 into part2p226 44/44 + part2p227 48/48, identical counters/order plus census2p226split2115 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p226 44/44 + part2p227 48/48. Every pass kept.

- Phase2116 local: Nodrawable-bothsum37 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==37, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum37 state; no behaviour change, 910/911/229 guarded. Counters in census part2p227 60/60. Every pass kept.

- Phase2117 local: Fmtmismatch-bothsum37 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==37, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum37 state; no behaviour change, 910/911/229 guarded. Counters in census part2p227 72/72. Every pass kept.

- Phase2118 local: Notex-bothsum37 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==37, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum37 state; no behaviour change, 910/911/229 guarded. Counters in census part2p227 84/84. Every pass kept.

- Phase2119 local: Census 2p227 split before 91 diagnostic logging, NO IPA. Logging only census split part2p227 84 into part2p227 42/42 + part2p228 44/44, identical counters/order plus census2p227split2119 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p227 42/42 + part2p228 44/44. Every pass kept.

- Phase2120 local: Nonblit-bothsum37 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==37, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum37 state; no behaviour change, 910/911/229 guarded. Counters in census part2p228 56/56. Every pass kept.

- Phase2121 local: Blit-bothsum38 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==38, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum38 state; no behaviour change, 910/911/229 guarded. Counters in census part2p228 68/68. Every pass kept.

- Phase2122 local: Faulthold-bothsum38 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==38, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum38 state; no behaviour change, 910/911/229 guarded. Counters in census part2p228 80/80. Every pass kept.

- Phase2123 local: Census 2p228 split before 91 diagnostic logging, NO IPA. Logging only census split part2p228 80 into part2p228 40/40 + part2p229 42/42, identical counters/order plus census2p228split2123 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p228 40/40 + part2p229 42/42. Every pass kept.

- Phase2124 local: Tornskip-bothsum38 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==38, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum38 state; no behaviour change, 910/911/229 guarded. Counters in census part2p229 54/54. Every pass kept.

- Phase2125 local: Nowritehold-bothsum38 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==38, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum38 state; no behaviour change, 910/911/229 guarded. Counters in census part2p229 66/66. Every pass kept.

- Phase2126 local: Noenc-bothsum38 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==38, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum38 state; no behaviour change, 910/911/229 guarded. Counters in census part2p229 78/78. Every pass kept.

- Phase2127 local: Retry-bothsum38 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==38, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum38 state; no behaviour change, 910/911/229 guarded. Counters in census part2p229 90/90. Every pass kept.

- Phase2128 local: Census 2p229 split before 91 diagnostic logging, NO IPA. Logging only census split part2p229 90 into part2p229 44/44 + part2p230 48/48, identical counters/order plus census2p229split2128 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p229 44/44 + part2p230 48/48. Every pass kept.

- Phase2129 local: Nodrawable-bothsum38 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==38, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum38 state; no behaviour change, 910/911/229 guarded. Counters in census part2p230 60/60. Every pass kept.

- Phase2130 local: Fmtmismatch-bothsum38 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==38, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum38 state; no behaviour change, 910/911/229 guarded. Counters in census part2p230 72/72. Every pass kept.

- Phase2131 local: Notex-bothsum38 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==38, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum38 state; no behaviour change, 910/911/229 guarded. Counters in census part2p230 84/84. Every pass kept.

- Phase2132 local: Census 2p230 split before 91 diagnostic logging, NO IPA. Logging only census split part2p230 84 into part2p230 42/42 + part2p231 44/44, identical counters/order plus census2p230split2132 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p230 42/42 + part2p231 44/44. Every pass kept.

- Phase2133 local: Nonblit-bothsum38 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==38, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum38 state; no behaviour change, 910/911/229 guarded. Counters in census part2p231 56/56. Every pass kept.

- Phase2134 local: Blit-bothsum39 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==39, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum39 state; no behaviour change, 910/911/229 guarded. Counters in census part2p231 68/68. Every pass kept.

- Phase2135 local: Faulthold-bothsum39 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==39, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum39 state; no behaviour change, 910/911/229 guarded. Counters in census part2p231 80/80. Every pass kept.

- Phase2136 local: Census 2p231 split before 91 diagnostic logging, NO IPA. Logging only census split part2p231 80 into part2p231 40/40 + part2p232 42/42, identical counters/order plus census2p231split2136 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p231 40/40 + part2p232 42/42. Every pass kept.

- Phase2137 local: Tornskip-bothsum39 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==39, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum39 state; no behaviour change, 910/911/229 guarded. Counters in census part2p232 54/54. Every pass kept.

- Phase2138 local: Nowritehold-bothsum39 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==39, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum39 state; no behaviour change, 910/911/229 guarded. Counters in census part2p232 66/66. Every pass kept.

- Phase2139 local: Noenc-bothsum39 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==39, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum39 state; no behaviour change, 910/911/229 guarded. Counters in census part2p232 78/78. Every pass kept.

- Phase2140 local: Retry-bothsum39 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==39, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum39 state; no behaviour change, 910/911/229 guarded. Counters in census part2p232 90/90. Every pass kept.

- Phase2141 local: Census 2p232 split before 91 diagnostic logging, NO IPA. Logging only census split part2p232 90 into part2p232 44/44 + part2p233 48/48, identical counters/order plus census2p232split2141 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p232 44/44 + part2p233 48/48. Every pass kept.

- Phase2142 local: Nodrawable-bothsum39 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==39, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum39 state; no behaviour change, 910/911/229 guarded. Counters in census part2p233 60/60. Every pass kept.

- Phase2143 local: Fmtmismatch-bothsum39 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==39, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum39 state; no behaviour change, 910/911/229 guarded. Counters in census part2p233 72/72. Every pass kept.

- Phase2144 local: Notex-bothsum39 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==39, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum39 state; no behaviour change, 910/911/229 guarded. Counters in census part2p233 84/84. Every pass kept.

- Phase2145 local: Census 2p233 split before 91 diagnostic logging, NO IPA. Logging only census split part2p233 84 into part2p233 42/42 + part2p234 44/44, identical counters/order plus census2p233split2145 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p233 42/42 + part2p234 44/44. Every pass kept.

- Phase2146 local: Nonblit-bothsum39 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==39, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum39 state; no behaviour change, 910/911/229 guarded. Counters in census part2p234 56/56. Every pass kept.

- Phase2147 local: Blit-bothsum40 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==40, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum40 state; no behaviour change, 910/911/229 guarded. Counters in census part2p234 68/68. Every pass kept.

- Phase2148 local: Faulthold-bothsum40 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==40, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum40 state; no behaviour change, 910/911/229 guarded. Counters in census part2p234 80/80. Every pass kept.

- Phase2149 local: Census 2p234 split before 91 diagnostic logging, NO IPA. Logging only census split part2p234 80 into part2p234 40/40 + part2p235 42/42, identical counters/order plus census2p234split2149 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p234 40/40 + part2p235 42/42. Every pass kept.

- Phase2150 local: Tornskip-bothsum40 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==40, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum40 state; no behaviour change, 910/911/229 guarded. Counters in census part2p235 54/54. Every pass kept.

- Phase2151 local: Nowritehold-bothsum40 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==40, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum40 state; no behaviour change, 910/911/229 guarded. Counters in census part2p235 66/66. Every pass kept.

- Phase2152 local: Noenc-bothsum40 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==40, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum40 state; no behaviour change, 910/911/229 guarded. Counters in census part2p235 78/78. Every pass kept.

- Phase2153 local: Retry-bothsum40 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==40, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum40 state; no behaviour change, 910/911/229 guarded. Counters in census part2p235 90/90. Every pass kept.

- Phase2154 local: Census 2p235 split before 91 diagnostic logging, NO IPA. Logging only census split part2p235 90 into part2p235 44/44 + part2p236 48/48, identical counters/order plus census2p235split2154 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p235 44/44 + part2p236 48/48. Every pass kept.

- Phase2155 local: Nodrawable-bothsum40 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==40, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum40 state; no behaviour change, 910/911/229 guarded. Counters in census part2p236 60/60. Every pass kept.

- Phase2156 local: Fmtmismatch-bothsum40 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==40, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum40 state; no behaviour change, 910/911/229 guarded. Counters in census part2p236 72/72. Every pass kept.

- Phase2157 local: Notex-bothsum40 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==40, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum40 state; no behaviour change, 910/911/229 guarded. Counters in census part2p236 84/84. Every pass kept.

- Phase2158 local: Census 2p236 split before 91 diagnostic logging, NO IPA. Logging only census split part2p236 84 into part2p236 42/42 + part2p237 44/44, identical counters/order plus census2p236split2158 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p236 42/42 + part2p237 44/44. Every pass kept.

- Phase2159 local: Nonblit-bothsum40 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==40, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum40 state; no behaviour change, 910/911/229 guarded. Counters in census part2p237 56/56. Every pass kept.

- Phase2160 local: Blit-bothsum41 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==41, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum41 state; no behaviour change, 910/911/229 guarded. Counters in census part2p237 68/68. Every pass kept.

- Phase2161 local: Faulthold-bothsum41 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==41, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum41 state; no behaviour change, 910/911/229 guarded. Counters in census part2p237 80/80. Every pass kept.

- Phase2162 local: Census 2p237 split before 91 diagnostic logging, NO IPA. Logging only census split part2p237 80 into part2p237 40/40 + part2p238 42/42, identical counters/order plus census2p237split2162 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p237 40/40 + part2p238 42/42. Every pass kept.

- Phase2163 local: Tornskip-bothsum41 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==41, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum41 state; no behaviour change, 910/911/229 guarded. Counters in census part2p238 54/54. Every pass kept.

- Phase2164 local: Nowritehold-bothsum41 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==41, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum41 state; no behaviour change, 910/911/229 guarded. Counters in census part2p238 66/66. Every pass kept.

- Phase2165 local: Noenc-bothsum41 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==41, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum41 state; no behaviour change, 910/911/229 guarded. Counters in census part2p238 78/78. Every pass kept.

- Phase2166 local: Retry-bothsum41 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==41, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum41 state; no behaviour change, 910/911/229 guarded. Counters in census part2p238 90/90. Every pass kept.

- Phase2167 local: Census 2p238 split before 91 diagnostic logging, NO IPA. Logging only census split part2p238 90 into part2p238 44/44 + part2p239 48/48, identical counters/order plus census2p238split2167 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p238 44/44 + part2p239 48/48. Every pass kept.

- Phase2168 local: Nodrawable-bothsum41 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==41, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum41 state; no behaviour change, 910/911/229 guarded. Counters in census part2p239 60/60. Every pass kept.

- Phase2169 local: Fmtmismatch-bothsum41 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==41, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum41 state; no behaviour change, 910/911/229 guarded. Counters in census part2p239 72/72. Every pass kept.

- Phase2170 local: Notex-bothsum41 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==41, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum41 state; no behaviour change, 910/911/229 guarded. Counters in census part2p239 84/84. Every pass kept.

- Phase2171 local: Census 2p239 split before 91 diagnostic logging, NO IPA. Logging only census split part2p239 84 into part2p239 42/42 + part2p240 44/44, identical counters/order plus census2p239split2171 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p239 42/42 + part2p240 44/44. Every pass kept.

- Phase2172 local: Nonblit-bothsum41 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==41, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum41 state; no behaviour change, 910/911/229 guarded. Counters in census part2p240 56/56. Every pass kept.

- Phase2173 local: Blit-bothsum42 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==42, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum42 state; no behaviour change, 910/911/229 guarded. Counters in census part2p240 68/68. Every pass kept.

- Phase2174 local: Faulthold-bothsum42 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==42, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum42 state; no behaviour change, 910/911/229 guarded. Counters in census part2p240 80/80. Every pass kept.

- Phase2175 local: Census 2p240 split before 91 diagnostic logging, NO IPA. Logging only census split part2p240 80 into part2p240 40/40 + part2p241 42/42, identical counters/order plus census2p240split2175 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p240 40/40 + part2p241 42/42. Every pass kept.

- Phase2176 local: Tornskip-bothsum42 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==42, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum42 state; no behaviour change, 910/911/229 guarded. Counters in census part2p241 54/54. Every pass kept.

- Phase2177 local: Nowritehold-bothsum42 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==42, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum42 state; no behaviour change, 910/911/229 guarded. Counters in census part2p241 66/66. Every pass kept.

- Phase2178 local: Noenc-bothsum42 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==42, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum42 state; no behaviour change, 910/911/229 guarded. Counters in census part2p241 78/78. Every pass kept.

- Phase2179 local: Retry-bothsum42 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==42, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum42 state; no behaviour change, 910/911/229 guarded. Counters in census part2p241 90/90. Every pass kept.

- Phase2180 local: Census 2p241 split before 91 diagnostic logging, NO IPA. Logging only census split part2p241 90 into part2p241 44/44 + part2p242 48/48, identical counters/order plus census2p241split2180 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p241 44/44 + part2p242 48/48. Every pass kept.

- Phase2181 local: Nodrawable-bothsum42 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==42, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum42 state; no behaviour change, 910/911/229 guarded. Counters in census part2p242 60/60. Every pass kept.

- Phase2182 local: Fmtmismatch-bothsum42 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==42, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum42 state; no behaviour change, 910/911/229 guarded. Counters in census part2p242 72/72. Every pass kept.

- Phase2183 local: Notex-bothsum42 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==42, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum42 state; no behaviour change, 910/911/229 guarded. Counters in census part2p242 84/84. Every pass kept.

- Phase2184 local: Census 2p242 split before 91 diagnostic logging, NO IPA. Logging only census split part2p242 84 into part2p242 42/42 + part2p243 44/44, identical counters/order plus census2p242split2184 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p242 42/42 + part2p243 44/44. Every pass kept.

- Phase2185 local: Nonblit-bothsum42 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==42, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum42 state; no behaviour change, 910/911/229 guarded. Counters in census part2p243 56/56. Every pass kept.

- Phase2186 local: Blit-bothsum43 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==43, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum43 state; no behaviour change, 910/911/229 guarded. Counters in census part2p243 68/68. Every pass kept.

- Phase2187 local: Faulthold-bothsum43 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==43, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum43 state; no behaviour change, 910/911/229 guarded. Counters in census part2p243 80/80. Every pass kept.

- Phase2188 local: Census 2p243 split before 91 diagnostic logging, NO IPA. Logging only census split part2p243 80 into part2p243 40/40 + part2p244 42/42, identical counters/order plus census2p243split2188 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p243 40/40 + part2p244 42/42. Every pass kept.

- Phase2189 local: Tornskip-bothsum43 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==43, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum43 state; no behaviour change, 910/911/229 guarded. Counters in census part2p244 54/54. Every pass kept.

- Phase2190 local: Nowritehold-bothsum43 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==43, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum43 state; no behaviour change, 910/911/229 guarded. Counters in census part2p244 66/66. Every pass kept.

- Phase2191 local: Noenc-bothsum43 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==43, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum43 state; no behaviour change, 910/911/229 guarded. Counters in census part2p244 78/78. Every pass kept.

- Phase2192 local: Retry-bothsum43 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==43, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum43 state; no behaviour change, 910/911/229 guarded. Counters in census part2p244 90/90. Every pass kept.

- Phase2193 local: Census 2p244 split before 91 diagnostic logging, NO IPA. Logging only census split part2p244 90 into part2p244 44/44 + part2p245 48/48, identical counters/order plus census2p244split2193 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p244 44/44 + part2p245 48/48. Every pass kept.

- Phase2194 local: Nodrawable-bothsum43 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==43, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum43 state; no behaviour change, 910/911/229 guarded. Counters in census part2p245 60/60. Every pass kept.

- Phase2195 local: Fmtmismatch-bothsum43 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==43, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum43 state; no behaviour change, 910/911/229 guarded. Counters in census part2p245 72/72. Every pass kept.

- Phase2196 local: Notex-bothsum43 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==43, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum43 state; no behaviour change, 910/911/229 guarded. Counters in census part2p245 84/84. Every pass kept.

- Phase2197 local: Census 2p245 split before 91 diagnostic logging, NO IPA. Logging only census split part2p245 84 into part2p245 42/42 + part2p246 44/44, identical counters/order plus census2p245split2197 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p245 42/42 + part2p246 44/44. Every pass kept.

- Phase2198 local: Nonblit-bothsum43 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==43, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum43 state; no behaviour change, 910/911/229 guarded. Counters in census part2p246 56/56. Every pass kept.

- Phase2199 local: Blit-bothsum44 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==44, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum44 state; no behaviour change, 910/911/229 guarded. Counters in census part2p246 68/68. Every pass kept.

- Phase2200 local: Faulthold-bothsum44 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==44, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum44 state; no behaviour change, 910/911/229 guarded. Counters in census part2p246 80/80. Every pass kept.

- Phase2201 local: Census 2p246 split before 91 diagnostic logging, NO IPA. Logging only census split part2p246 80 into part2p246 40/40 + part2p247 42/42, identical counters/order plus census2p246split2201 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p246 40/40 + part2p247 42/42. Every pass kept.

- Phase2202 local: Tornskip-bothsum44 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==44, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum44 state; no behaviour change, 910/911/229 guarded. Counters in census part2p247 54/54. Every pass kept.

- Phase2203 local: Nowritehold-bothsum44 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==44, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum44 state; no behaviour change, 910/911/229 guarded. Counters in census part2p247 66/66. Every pass kept.

- Phase2204 local: Noenc-bothsum44 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==44, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum44 state; no behaviour change, 910/911/229 guarded. Counters in census part2p247 78/78. Every pass kept.

- Phase2205 local: Retry-bothsum44 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==44, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum44 state; no behaviour change, 910/911/229 guarded. Counters in census part2p247 90/90. Every pass kept.

- Phase2206 local: Census 2p247 split before 91 diagnostic logging, NO IPA. Logging only census split part2p247 90 into part2p247 44/44 + part2p248 48/48, identical counters/order plus census2p247split2206 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p247 44/44 + part2p248 48/48. Every pass kept.

- Phase2207 local: Nodrawable-bothsum44 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==44, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum44 state; no behaviour change, 910/911/229 guarded. Counters in census part2p248 60/60. Every pass kept.

- Phase2208 local: Fmtmismatch-bothsum44 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==44, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum44 state; no behaviour change, 910/911/229 guarded. Counters in census part2p248 72/72. Every pass kept.

- Phase2209 local: Notex-bothsum44 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==44, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum44 state; no behaviour change, 910/911/229 guarded. Counters in census part2p248 84/84. Every pass kept.

- Phase2210 local: Census 2p248 split before 91 diagnostic logging, NO IPA. Logging only census split part2p248 84 into part2p248 42/42 + part2p249 44/44, identical counters/order plus census2p248split2210 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p248 42/42 + part2p249 44/44. Every pass kept.

- Phase2211 local: Nonblit-bothsum44 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==44, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum44 state; no behaviour change, 910/911/229 guarded. Counters in census part2p249 56/56. Every pass kept.

- Phase2212 local: Blit-bothsum45 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==45, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum45 state; no behaviour change, 910/911/229 guarded. Counters in census part2p249 68/68. Every pass kept.

- Phase2213 local: Faulthold-bothsum45 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==45, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum45 state; no behaviour change, 910/911/229 guarded. Counters in census part2p249 80/80. Every pass kept.

- Phase2214 local: Census 2p249 split before 91 diagnostic logging, NO IPA. Logging only census split part2p249 80 into part2p249 40/40 + part2p250 42/42, identical counters/order plus census2p249split2214 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p249 40/40 + part2p250 42/42. Every pass kept.

- Phase2215 local: Tornskip-bothsum45 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==45, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum45 state; no behaviour change, 910/911/229 guarded. Counters in census part2p250 54/54. Every pass kept.

- Phase2216 local: Nowritehold-bothsum45 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==45, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum45 state; no behaviour change, 910/911/229 guarded. Counters in census part2p250 66/66. Every pass kept.

- Phase2217 local: Noenc-bothsum45 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==45, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum45 state; no behaviour change, 910/911/229 guarded. Counters in census part2p250 78/78. Every pass kept.

- Phase2218 local: Retry-bothsum45 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==45, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum45 state; no behaviour change, 910/911/229 guarded. Counters in census part2p250 90/90. Every pass kept.

- Phase2219 local: Census 2p250 split before 91 diagnostic logging, NO IPA. Logging only census split part2p250 90 into part2p250 44/44 + part2p251 48/48, identical counters/order plus census2p250split2219 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p250 44/44 + part2p251 48/48. Every pass kept.

- Phase2220 local: Nodrawable-bothsum45 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==45, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum45 state; no behaviour change, 910/911/229 guarded. Counters in census part2p251 60/60. Every pass kept.

- Phase2221 local: Fmtmismatch-bothsum45 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==45, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum45 state; no behaviour change, 910/911/229 guarded. Counters in census part2p251 72/72. Every pass kept.

- Phase2222 local: Notex-bothsum45 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==45, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum45 state; no behaviour change, 910/911/229 guarded. Counters in census part2p251 84/84. Every pass kept.

- Phase2223 local: Census 2p251 split before 91 diagnostic logging, NO IPA. Logging only census split part2p251 84 into part2p251 42/42 + part2p252 44/44, identical counters/order plus census2p251split2223 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p251 42/42 + part2p252 44/44. Every pass kept.

- Phase2224 local: Nonblit-bothsum45 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==45, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum45 state; no behaviour change, 910/911/229 guarded. Counters in census part2p252 56/56. Every pass kept.

- Phase2225 local: Blit-bothsum46 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==46, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum46 state; no behaviour change, 910/911/229 guarded. Counters in census part2p252 68/68. Every pass kept.

- Phase2226 local: Faulthold-bothsum46 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==46, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum46 state; no behaviour change, 910/911/229 guarded. Counters in census part2p252 80/80. Every pass kept.

- Phase2227 local: Census 2p252 split before 91 diagnostic logging, NO IPA. Logging only census split part2p252 80 into part2p252 40/40 + part2p253 42/42, identical counters/order plus census2p252split2227 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p252 40/40 + part2p253 42/42. Every pass kept.

- Phase2228 local: Tornskip-bothsum46 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==46, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum46 state; no behaviour change, 910/911/229 guarded. Counters in census part2p253 54/54. Every pass kept.

- Phase2229 local: Nowritehold-bothsum46 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==46, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum46 state; no behaviour change, 910/911/229 guarded. Counters in census part2p253 66/66. Every pass kept.

- Phase2230 local: Noenc-bothsum46 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==46, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum46 state; no behaviour change, 910/911/229 guarded. Counters in census part2p253 78/78. Every pass kept.

- Phase2231 local: Retry-bothsum46 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==46, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum46 state; no behaviour change, 910/911/229 guarded. Counters in census part2p253 90/90. Every pass kept.

- Phase2232 local: Census 2p253 split before 91 diagnostic logging, NO IPA. Logging only census split part2p253 90 into part2p253 44/44 + part2p254 48/48, identical counters/order plus census2p253split2232 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p253 44/44 + part2p254 48/48. Every pass kept.

- Phase2233 local: Nodrawable-bothsum46 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==46, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum46 state; no behaviour change, 910/911/229 guarded. Counters in census part2p254 60/60. Every pass kept.

- Phase2234 local: Fmtmismatch-bothsum46 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==46, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum46 state; no behaviour change, 910/911/229 guarded. Counters in census part2p254 72/72. Every pass kept.

- Phase2235 local: Notex-bothsum46 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==46, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum46 state; no behaviour change, 910/911/229 guarded. Counters in census part2p254 84/84. Every pass kept.

- Phase2236 local: Census 2p254 split before 91 diagnostic logging, NO IPA. Logging only census split part2p254 84 into part2p254 42/42 + part2p255 44/44, identical counters/order plus census2p254split2236 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p254 42/42 + part2p255 44/44. Every pass kept.

- Phase2237 local: Nonblit-bothsum46 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==46, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum46 state; no behaviour change, 910/911/229 guarded. Counters in census part2p255 56/56. Every pass kept.

- Phase2238 local: Blit-bothsum47 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==47, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum47 state; no behaviour change, 910/911/229 guarded. Counters in census part2p255 68/68. Every pass kept.

- Phase2239 local: Faulthold-bothsum47 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==47, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum47 state; no behaviour change, 910/911/229 guarded. Counters in census part2p255 80/80. Every pass kept.

- Phase2240 local: Census 2p255 split before 91 diagnostic logging, NO IPA. Logging only census split part2p255 80 into part2p255 40/40 + part2p256 42/42, identical counters/order plus census2p255split2240 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p255 40/40 + part2p256 42/42. Every pass kept.

- Phase2241 local: Tornskip-bothsum47 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==47, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum47 state; no behaviour change, 910/911/229 guarded. Counters in census part2p256 54/54. Every pass kept.

- Phase2242 local: Nowritehold-bothsum47 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==47, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum47 state; no behaviour change, 910/911/229 guarded. Counters in census part2p256 66/66. Every pass kept.

- Phase2243 local: Noenc-bothsum47 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==47, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum47 state; no behaviour change, 910/911/229 guarded. Counters in census part2p256 78/78. Every pass kept.

- Phase2244 local: Retry-bothsum47 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==47, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum47 state; no behaviour change, 910/911/229 guarded. Counters in census part2p256 90/90. Every pass kept.

- Phase2245 local: Census 2p256 split before 91 diagnostic logging, NO IPA. Logging only census split part2p256 90 into part2p256 44/44 + part2p257 48/48, identical counters/order plus census2p256split2245 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p256 44/44 + part2p257 48/48. Every pass kept.

- Phase2246 local: Nodrawable-bothsum47 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==47, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum47 state; no behaviour change, 910/911/229 guarded. Counters in census part2p257 60/60. Every pass kept.

- Phase2247 local: Fmtmismatch-bothsum47 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==47, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum47 state; no behaviour change, 910/911/229 guarded. Counters in census part2p257 72/72. Every pass kept.

- Phase2248 local: Notex-bothsum47 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==47, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum47 state; no behaviour change, 910/911/229 guarded. Counters in census part2p257 84/84. Every pass kept.

- Phase2249 local: Census 2p257 split before 91 diagnostic logging, NO IPA. Logging only census split part2p257 84 into part2p257 42/42 + part2p258 44/44, identical counters/order plus census2p257split2249 pair; no behaviour change, 910/911/229 guarded. Counters in census part2p257 42/42 + part2p258 44/44. Every pass kept.

- Phase2250 local: Nonblit-bothsum47 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==47, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum47 state; no behaviour change, 910/911/229 guarded. Counters in census part2p258 56/56. Every pass kept.

- Phase2251 local: Blit-bothsum48 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==48, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum48 state; no behaviour change, 910/911/229 guarded. Counters in census 2p258 68/68. Every pass kept.

- Phase2252 local: Faulthold-bothsum48 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==48, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum48 state; no behaviour change, 910/911/229 guarded. Counters in census 2p258 80/80. Every pass kept.

- Phase2253 local: Census 2p258 split before 91 diagnostic logging, NO IPA. Logging only census split 2p258 80 into 2p258 40/40 + 2p259 42/42, identical counters/order plus census2p258split2253 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p258 40/40 + 2p259 42/42. Every pass kept.

- Phase2254 local: Tornskip-bothsum48 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==48, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum48 state; no behaviour change, 910/911/229 guarded. Counters in census 2p259 54/54. Every pass kept.

- Phase2255 local: Nowritehold-bothsum48 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==48, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum48 state; no behaviour change, 910/911/229 guarded. Counters in census 2p259 66/66. Every pass kept.

- Phase2256 local: Noenc-bothsum48 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==48, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum48 state; no behaviour change, 910/911/229 guarded. Counters in census 2p259 78/78. Every pass kept.

- Phase2257 local: Retry-bothsum48 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==48, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum48 state; no behaviour change, 910/911/229 guarded. Counters in census 2p259 90/90. Every pass kept.

- Phase2258 local: Census 2p259 split before 91 diagnostic logging, NO IPA. Logging only census split 2p259 90 into 2p259 44/44 + 2p260 48/48, identical counters/order plus census2p259split2258 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p259 44/44 + 2p260 48/48. Every pass kept.

- Phase2259 local: Nodrawable-bothsum48 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==48, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum48 state; no behaviour change, 910/911/229 guarded. Counters in census 2p260 60/60. Every pass kept.

- Phase2260 local: Fmtmismatch-bothsum48 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==48, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum48 state; no behaviour change, 910/911/229 guarded. Counters in census 2p260 72/72. Every pass kept.

- Phase2261 local: Notex-bothsum48 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==48, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum48 state; no behaviour change, 910/911/229 guarded. Counters in census 2p260 84/84. Every pass kept.

- Phase2262 local: Census 2p260 split before 91 diagnostic logging, NO IPA. Logging only census split 2p260 84 into 2p260 42/42 + 2p261 44/44, identical counters/order plus census2p260split2262 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p260 42/42 + 2p261 44/44. Every pass kept.

- Phase2263 local: Nonblit-bothsum48 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==48, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum48 state; no behaviour change, 910/911/229 guarded. Counters in census 2p261 56/56. Every pass kept.

- Phase2264 local: Blit-bothsum49 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==49, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum49 state; no behaviour change, 910/911/229 guarded. Counters in census 2p261 68/68. Every pass kept.

- Phase2265 local: Faulthold-bothsum49 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==49, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum49 state; no behaviour change, 910/911/229 guarded. Counters in census 2p261 80/80. Every pass kept.

- Phase2266 local: Census 2p261 split before 91 diagnostic logging, NO IPA. Logging only census split 2p261 80 into 2p261 40/40 + 2p262 42/42, identical counters/order plus census2p261split2266 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p261 40/40 + 2p262 42/42. Every pass kept.

- Phase2267 local: Tornskip-bothsum49 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==49, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum49 state; no behaviour change, 910/911/229 guarded. Counters in census 2p262 54/54. Every pass kept.

- Phase2268 local: Nowritehold-bothsum49 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==49, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum49 state; no behaviour change, 910/911/229 guarded. Counters in census 2p262 66/66. Every pass kept.

- Phase2269 local: Noenc-bothsum49 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==49, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum49 state; no behaviour change, 910/911/229 guarded. Counters in census 2p262 78/78. Every pass kept.

- Phase2270 local: Retry-bothsum49 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==49, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum49 state; no behaviour change, 910/911/229 guarded. Counters in census 2p262 90/90. Every pass kept.

- Phase2271 local: Census 2p262 split before 91 diagnostic logging, NO IPA. Logging only census split 2p262 90 into 2p262 44/44 + 2p263 48/48, identical counters/order plus census2p262split2271 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p262 44/44 + 2p263 48/48. Every pass kept.

- Phase2272 local: Nodrawable-bothsum49 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==49, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum49 state; no behaviour change, 910/911/229 guarded. Counters in census 2p263 60/60. Every pass kept.

- Phase2273 local: Fmtmismatch-bothsum49 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==49, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum49 state; no behaviour change, 910/911/229 guarded. Counters in census 2p263 72/72. Every pass kept.

- Phase2274 local: Notex-bothsum49 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==49, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum49 state; no behaviour change, 910/911/229 guarded. Counters in census 2p263 84/84. Every pass kept.

- Phase2275 local: Census 2p263 split before 91 diagnostic logging, NO IPA. Logging only census split 2p263 84 into 2p263 42/42 + 2p264 44/44, identical counters/order plus census2p263split2275 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p263 42/42 + 2p264 44/44. Every pass kept.

- Phase2276 local: Nonblit-bothsum49 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==49, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum49 state; no behaviour change, 910/911/229 guarded. Counters in census 2p264 56/56. Every pass kept.

- Phase2277 local: Blit-bothsum50 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==50, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum50 state; no behaviour change, 910/911/229 guarded. Counters in census 2p264 68/68. Every pass kept.

- Phase2278 local: Faulthold-bothsum50 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==50, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum50 state; no behaviour change, 910/911/229 guarded. Counters in census 2p264 80/80. Every pass kept.

- Phase2279 local: Census 2p264 split before 91 diagnostic logging, NO IPA. Logging only census split 2p264 80 into 2p264 40/40 + 2p265 42/42, identical counters/order plus census2p264split2279 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p264 40/40 + 2p265 42/42. Every pass kept.

- Phase2280 local: Tornskip-bothsum50 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==50, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum50 state; no behaviour change, 910/911/229 guarded. Counters in census 2p265 54/54. Every pass kept.

- Phase2281 local: Nowritehold-bothsum50 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==50, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum50 state; no behaviour change, 910/911/229 guarded. Counters in census 2p265 66/66. Every pass kept.

- Phase2282 local: Noenc-bothsum50 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==50, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum50 state; no behaviour change, 910/911/229 guarded. Counters in census 2p265 78/78. Every pass kept.

- Phase2283 local: Retry-bothsum50 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==50, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum50 state; no behaviour change, 910/911/229 guarded. Counters in census 2p265 90/90. Every pass kept.

- Phase2284 local: Census 2p265 split before 91 diagnostic logging, NO IPA. Logging only census split 2p265 90 into 2p265 44/44 + 2p266 48/48, identical counters/order plus census2p265split2284 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p265 44/44 + 2p266 48/48. Every pass kept.

- Phase2285 local: Nodrawable-bothsum50 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==50, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum50 state; no behaviour change, 910/911/229 guarded. Counters in census 2p266 60/60. Every pass kept.

- Phase2286 local: Fmtmismatch-bothsum50 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==50, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum50 state; no behaviour change, 910/911/229 guarded. Counters in census 2p266 72/72. Every pass kept.

- Phase2287 local: Notex-bothsum50 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==50, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum50 state; no behaviour change, 910/911/229 guarded. Counters in census 2p266 84/84. Every pass kept.

- Phase2288 local: Census 2p266 split before 91 diagnostic logging, NO IPA. Logging only census split 2p266 84 into 2p266 42/42 + 2p267 44/44, identical counters/order plus census2p266split2288 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p266 42/42 + 2p267 44/44. Every pass kept.

- Phase2289 local: Nonblit-bothsum50 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==50, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum50 state; no behaviour change, 910/911/229 guarded. Counters in census 2p267 56/56. Every pass kept.

- Phase2290 local: Blit-bothsum51 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==51, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum51 state; no behaviour change, 910/911/229 guarded. Counters in census 2p267 68/68. Every pass kept.

- Phase2291 local: Faulthold-bothsum51 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==51, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum51 state; no behaviour change, 910/911/229 guarded. Counters in census 2p267 80/80. Every pass kept.

- Phase2292 local: Census 2p267 split before 91 diagnostic logging, NO IPA. Logging only census split 2p267 80 into 2p267 40/40 + 2p268 42/42, identical counters/order plus census2p267split2292 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p267 40/40 + 2p268 42/42. Every pass kept.

- Phase2293 local: Tornskip-bothsum51 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==51, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum51 state; no behaviour change, 910/911/229 guarded. Counters in census 2p268 54/54. Every pass kept.

- Phase2294 local: Nowritehold-bothsum51 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==51, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum51 state; no behaviour change, 910/911/229 guarded. Counters in census 2p268 66/66. Every pass kept.

- Phase2295 local: Noenc-bothsum51 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==51, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum51 state; no behaviour change, 910/911/229 guarded. Counters in census 2p268 78/78. Every pass kept.

- Phase2296 local: Retry-bothsum51 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==51, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum51 state; no behaviour change, 910/911/229 guarded. Counters in census 2p268 90/90. Every pass kept.

- Phase2297 local: Census 2p268 split before 91 diagnostic logging, NO IPA. Logging only census split 2p268 90 into 2p268 44/44 + 2p269 48/48, identical counters/order plus census2p268split2297 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p268 44/44 + 2p269 48/48. Every pass kept.

- Phase2298 local: Nodrawable-bothsum51 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==51, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum51 state; no behaviour change, 910/911/229 guarded. Counters in census 2p269 60/60. Every pass kept.

- Phase2299 local: Fmtmismatch-bothsum51 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==51, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum51 state; no behaviour change, 910/911/229 guarded. Counters in census 2p269 72/72. Every pass kept.

- Phase2300 local: Notex-bothsum51 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==51, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum51 state; no behaviour change, 910/911/229 guarded. Counters in census 2p269 84/84. Every pass kept.

- Phase2301 local: Census 2p269 split before 91 diagnostic logging, NO IPA. Logging only census split 2p269 84 into 2p269 42/42 + 2p270 44/44, identical counters/order plus census2p269split2301 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p269 42/42 + 2p270 44/44. Every pass kept.

- Phase2302 local: Nonblit-bothsum51 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==51, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum51 state; no behaviour change, 910/911/229 guarded. Counters in census 2p270 56/56. Every pass kept.

- Phase2303 local: Blit-bothsum52 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==52, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum52 state; no behaviour change, 910/911/229 guarded. Counters in census 2p270 68/68. Every pass kept.

- Phase2304 local: Faulthold-bothsum52 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==52, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum52 state; no behaviour change, 910/911/229 guarded. Counters in census 2p270 80/80. Every pass kept.

- Phase2305 local: Census 2p270 split before 91 diagnostic logging, NO IPA. Logging only census split 2p270 80 into 2p270 40/40 + 2p271 42/42, identical counters/order plus census2p270split2305 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p270 40/40 + 2p271 42/42. Every pass kept.

- Phase2306 local: Tornskip-bothsum52 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==52, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum52 state; no behaviour change, 910/911/229 guarded. Counters in census 2p271 54/54. Every pass kept.

- Phase2307 local: Nowritehold-bothsum52 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==52, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum52 state; no behaviour change, 910/911/229 guarded. Counters in census 2p271 66/66. Every pass kept.

- Phase2308 local: Noenc-bothsum52 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==52, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum52 state; no behaviour change, 910/911/229 guarded. Counters in census 2p271 78/78. Every pass kept.

- Phase2309 local: Retry-bothsum52 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==52, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum52 state; no behaviour change, 910/911/229 guarded. Counters in census 2p271 90/90. Every pass kept.

- Phase2310 local: Census 2p271 split before 91 diagnostic logging, NO IPA. Logging only census split 2p271 90 into 2p271 44/44 + 2p272 48/48, identical counters/order plus census2p271split2310 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p271 44/44 + 2p272 48/48. Every pass kept.

- Phase2311 local: Nodrawable-bothsum52 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==52, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum52 state; no behaviour change, 910/911/229 guarded. Counters in census 2p272 60/60. Every pass kept.

- Phase2312 local: Fmtmismatch-bothsum52 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==52, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum52 state; no behaviour change, 910/911/229 guarded. Counters in census 2p272 72/72. Every pass kept.

- Phase2313 local: Notex-bothsum52 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==52, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum52 state; no behaviour change, 910/911/229 guarded. Counters in census 2p272 84/84. Every pass kept.

- Phase2314 local: Census 2p272 split before 91 diagnostic logging, NO IPA. Logging only census split 2p272 84 into 2p272 42/42 + 2p273 44/44, identical counters/order plus census2p272split2314 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p272 42/42 + 2p273 44/44. Every pass kept.

- Phase2315 local: Nonblit-bothsum52 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==52, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum52 state; no behaviour change, 910/911/229 guarded. Counters in census 2p273 56/56. Every pass kept.

- Phase2316 local: Blit-bothsum53 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==53, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum53 state; no behaviour change, 910/911/229 guarded. Counters in census 2p273 68/68. Every pass kept.

- Phase2317 local: Faulthold-bothsum53 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==53, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum53 state; no behaviour change, 910/911/229 guarded. Counters in census 2p273 80/80. Every pass kept.

- Phase2318 local: Census 2p273 split before 91 diagnostic logging, NO IPA. Logging only census split 2p273 80 into 2p273 40/40 + 2p274 42/42, identical counters/order plus census2p273split2318 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p273 40/40 + 2p274 42/42. Every pass kept.

- Phase2319 local: Tornskip-bothsum53 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==53, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum53 state; no behaviour change, 910/911/229 guarded. Counters in census 2p274 54/54. Every pass kept.

- Phase2320 local: Nowritehold-bothsum53 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==53, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum53 state; no behaviour change, 910/911/229 guarded. Counters in census 2p274 66/66. Every pass kept.

- Phase2321 local: Noenc-bothsum53 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==53, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum53 state; no behaviour change, 910/911/229 guarded. Counters in census 2p274 78/78. Every pass kept.

- Phase2322 local: Retry-bothsum53 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==53, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum53 state; no behaviour change, 910/911/229 guarded. Counters in census 2p274 90/90. Every pass kept.

- Phase2323 local: Census 2p274 split before 91 diagnostic logging, NO IPA. Logging only census split 2p274 90 into 2p274 44/44 + 2p275 48/48, identical counters/order plus census2p274split2323 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p274 44/44 + 2p275 48/48. Every pass kept.

- Phase2324 local: Nodrawable-bothsum53 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==53, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum53 state; no behaviour change, 910/911/229 guarded. Counters in census 2p275 60/60. Every pass kept.

- Phase2325 local: Fmtmismatch-bothsum53 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==53, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum53 state; no behaviour change, 910/911/229 guarded. Counters in census 2p275 72/72. Every pass kept.

- Phase2326 local: Notex-bothsum53 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==53, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum53 state; no behaviour change, 910/911/229 guarded. Counters in census 2p275 84/84. Every pass kept.

- Phase2327 local: Census 2p275 split before 91 diagnostic logging, NO IPA. Logging only census split 2p275 84 into 2p275 42/42 + 2p276 44/44, identical counters/order plus census2p275split2327 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p275 42/42 + 2p276 44/44. Every pass kept.

- Phase2328 local: Nonblit-bothsum53 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==53, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum53 state; no behaviour change, 910/911/229 guarded. Counters in census 2p276 56/56. Every pass kept.

- Phase2329 local: Blit-bothsum54 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==54, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum54 state; no behaviour change, 910/911/229 guarded. Counters in census 2p276 68/68. Every pass kept.

- Phase2330 local: Faulthold-bothsum54 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==54, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum54 state; no behaviour change, 910/911/229 guarded. Counters in census 2p276 80/80. Every pass kept.

- Phase2331 local: Census 2p276 split before 91 diagnostic logging, NO IPA. Logging only census split 2p276 80 into 2p276 40/40 + 2p277 42/42, identical counters/order plus census2p276split2331 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p276 40/40 + 2p277 42/42. Every pass kept.

- Phase2332 local: Tornskip-bothsum54 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==54, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum54 state; no behaviour change, 910/911/229 guarded. Counters in census 2p277 54/54. Every pass kept.

- Phase2333 local: Nowritehold-bothsum54 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==54, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum54 state; no behaviour change, 910/911/229 guarded. Counters in census 2p277 66/66. Every pass kept.

- Phase2334 local: Noenc-bothsum54 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==54, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum54 state; no behaviour change, 910/911/229 guarded. Counters in census 2p277 78/78. Every pass kept.

- Phase2335 local: Retry-bothsum54 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==54, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum54 state; no behaviour change, 910/911/229 guarded. Counters in census 2p277 90/90. Every pass kept.

- Phase2336 local: Census 2p277 split before 91 diagnostic logging, NO IPA. Logging only census split 2p277 90 into 2p277 44/44 + 2p278 48/48, identical counters/order plus census2p277split2336 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p277 44/44 + 2p278 48/48. Every pass kept.

- Phase2337 local: Nodrawable-bothsum54 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==54, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum54 state; no behaviour change, 910/911/229 guarded. Counters in census 2p278 60/60. Every pass kept.

- Phase2338 local: Fmtmismatch-bothsum54 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==54, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum54 state; no behaviour change, 910/911/229 guarded. Counters in census 2p278 72/72. Every pass kept.

- Phase2339 local: Notex-bothsum54 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==54, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum54 state; no behaviour change, 910/911/229 guarded. Counters in census 2p278 84/84. Every pass kept.

- Phase2340 local: Census 2p278 split before 91 diagnostic logging, NO IPA. Logging only census split 2p278 84 into 2p278 42/42 + 2p279 44/44, identical counters/order plus census2p278split2340 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p278 42/42 + 2p279 44/44. Every pass kept.

- Phase2341 local: Nonblit-bothsum54 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==54, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum54 state; no behaviour change, 910/911/229 guarded. Counters in census 2p279 56/56. Every pass kept.

- Phase2342 local: Blit-bothsum55 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==55, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum55 state; no behaviour change, 910/911/229 guarded. Counters in census 2p279 68/68. Every pass kept.

- Phase2343 local: Faulthold-bothsum55 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==55, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum55 state; no behaviour change, 910/911/229 guarded. Counters in census 2p279 80/80. Every pass kept.

- Phase2344 local: Census 2p279 split before 91 diagnostic logging, NO IPA. Logging only census split 2p279 80 into 2p279 40/40 + 2p280 42/42, identical counters/order plus census2p279split2344 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p279 40/40 + 2p280 42/42. Every pass kept.

- Phase2345 local: Tornskip-bothsum55 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==55, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum55 state; no behaviour change, 910/911/229 guarded. Counters in census 2p280 54/54. Every pass kept.

- Phase2346 local: Nowritehold-bothsum55 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==55, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum55 state; no behaviour change, 910/911/229 guarded. Counters in census 2p280 66/66. Every pass kept.

- Phase2347 local: Noenc-bothsum55 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==55, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum55 state; no behaviour change, 910/911/229 guarded. Counters in census 2p280 78/78. Every pass kept.

- Phase2348 local: Retry-bothsum55 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==55, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum55 state; no behaviour change, 910/911/229 guarded. Counters in census 2p280 90/90. Every pass kept.

- Phase2349 local: Census 2p280 split before 91 diagnostic logging, NO IPA. Logging only census split 2p280 90 into 2p280 44/44 + 2p281 48/48, identical counters/order plus census2p280split2349 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p280 44/44 + 2p281 48/48. Every pass kept.

- Phase2350 local: Nodrawable-bothsum55 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==55, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum55 state; no behaviour change, 910/911/229 guarded. Counters in census 2p281 60/60. Every pass kept.

- Phase2351 local: Fmtmismatch-bothsum55 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==55, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum55 state; no behaviour change, 910/911/229 guarded. Counters in census 2p281 72/72. Every pass kept.

- Phase2352 local: Notex-bothsum55 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==55, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum55 state; no behaviour change, 910/911/229 guarded. Counters in census 2p281 84/84. Every pass kept.

- Phase2353 local: Census 2p281 split before 91 diagnostic logging, NO IPA. Logging only census split 2p281 84 into 2p281 42/42 + 2p282 44/44, identical counters/order plus census2p281split2353 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p281 42/42 + 2p282 44/44. Every pass kept.

- Phase2354 local: Nonblit-bothsum55 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==55, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum55 state; no behaviour change, 910/911/229 guarded. Counters in census 2p282 56/56. Every pass kept.

- Phase2355 local: Blit-bothsum56 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==56, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum56 state; no behaviour change, 910/911/229 guarded. Counters in census 2p282 68/68. Every pass kept.

- Phase2356 local: Faulthold-bothsum56 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==56, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum56 state; no behaviour change, 910/911/229 guarded. Counters in census 2p282 80/80. Every pass kept.

- Phase2357 local: Census 2p282 split before 91 diagnostic logging, NO IPA. Logging only census split 2p282 80 into 2p282 40/40 + 2p283 42/42, identical counters/order plus census2p282split2357 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p282 40/40 + 2p283 42/42. Every pass kept.

- Phase2358 local: Tornskip-bothsum56 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==56, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum56 state; no behaviour change, 910/911/229 guarded. Counters in census 2p283 54/54. Every pass kept.

- Phase2359 local: Nowritehold-bothsum56 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==56, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum56 state; no behaviour change, 910/911/229 guarded. Counters in census 2p283 66/66. Every pass kept.

- Phase2360 local: Noenc-bothsum56 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==56, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum56 state; no behaviour change, 910/911/229 guarded. Counters in census 2p283 78/78. Every pass kept.

- Phase2361 local: Retry-bothsum56 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==56, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum56 state; no behaviour change, 910/911/229 guarded. Counters in census 2p283 90/90. Every pass kept.

- Phase2362 local: Census 2p283 split before 91 diagnostic logging, NO IPA. Logging only census split 2p283 90 into 2p283 44/44 + 2p284 48/48, identical counters/order plus census2p283split2362 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p283 44/44 + 2p284 48/48. Every pass kept.

- Phase2363 local: Nodrawable-bothsum56 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==56, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum56 state; no behaviour change, 910/911/229 guarded. Counters in census 2p284 60/60. Every pass kept.

- Phase2364 local: Fmtmismatch-bothsum56 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==56, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum56 state; no behaviour change, 910/911/229 guarded. Counters in census 2p284 72/72. Every pass kept.

- Phase2365 local: Notex-bothsum56 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==56, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum56 state; no behaviour change, 910/911/229 guarded. Counters in census 2p284 84/84. Every pass kept.

- Phase2366 local: Census 2p284 split before 91 diagnostic logging, NO IPA. Logging only census split 2p284 84 into 2p284 42/42 + 2p285 44/44, identical counters/order plus census2p284split2366 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p284 42/42 + 2p285 44/44. Every pass kept.

- Phase2367 local: Nonblit-bothsum56 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==56, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum56 state; no behaviour change, 910/911/229 guarded. Counters in census 2p285 56/56. Every pass kept.

- Phase2368 local: Blit-bothsum57 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==57, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum57 state; no behaviour change, 910/911/229 guarded. Counters in census 2p285 68/68. Every pass kept.

- Phase2369 local: Faulthold-bothsum57 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==57, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum57 state; no behaviour change, 910/911/229 guarded. Counters in census 2p285 80/80. Every pass kept.

- Phase2370 local: Census 2p285 split before 91 diagnostic logging, NO IPA. Logging only census split 2p285 80 into 2p285 40/40 + 2p286 42/42, identical counters/order plus census2p285split2370 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p285 40/40 + 2p286 42/42. Every pass kept.

- Phase2371 local: Tornskip-bothsum57 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==57, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum57 state; no behaviour change, 910/911/229 guarded. Counters in census 2p286 54/54. Every pass kept.

- Phase2372 local: Nowritehold-bothsum57 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==57, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum57 state; no behaviour change, 910/911/229 guarded. Counters in census 2p286 66/66. Every pass kept.

- Phase2373 local: Noenc-bothsum57 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==57, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum57 state; no behaviour change, 910/911/229 guarded. Counters in census 2p286 78/78. Every pass kept.

- Phase2374 local: Retry-bothsum57 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==57, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum57 state; no behaviour change, 910/911/229 guarded. Counters in census 2p286 90/90. Every pass kept.

- Phase2375 local: Census 2p286 split before 91 diagnostic logging, NO IPA. Logging only census split 2p286 90 into 2p286 44/44 + 2p287 48/48, identical counters/order plus census2p286split2375 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p286 44/44 + 2p287 48/48. Every pass kept.

- Phase2376 local: Nodrawable-bothsum57 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==57, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum57 state; no behaviour change, 910/911/229 guarded. Counters in census 2p287 60/60. Every pass kept.

- Phase2377 local: Fmtmismatch-bothsum57 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==57, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum57 state; no behaviour change, 910/911/229 guarded. Counters in census 2p287 72/72. Every pass kept.

- Phase2378 local: Notex-bothsum57 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==57, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum57 state; no behaviour change, 910/911/229 guarded. Counters in census 2p287 84/84. Every pass kept.

- Phase2379 local: Census 2p287 split before 91 diagnostic logging, NO IPA. Logging only census split 2p287 84 into 2p287 42/42 + 2p288 44/44, identical counters/order plus census2p287split2379 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p287 42/42 + 2p288 44/44. Every pass kept.

- Phase2380 local: Nonblit-bothsum57 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==57, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum57 state; no behaviour change, 910/911/229 guarded. Counters in census 2p288 56/56. Every pass kept.

- Phase2381 local: Blit-bothsum58 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==58, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum58 state; no behaviour change, 910/911/229 guarded. Counters in census 2p288 68/68. Every pass kept.

- Phase2382 local: Faulthold-bothsum58 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==58, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum58 state; no behaviour change, 910/911/229 guarded. Counters in census 2p288 80/80. Every pass kept.

- Phase2383 local: Census 2p288 split before 91 diagnostic logging, NO IPA. Logging only census split 2p288 80 into 2p288 40/40 + 2p289 42/42, identical counters/order plus census2p288split2383 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p288 40/40 + 2p289 42/42. Every pass kept.

- Phase2384 local: Tornskip-bothsum58 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==58, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum58 state; no behaviour change, 910/911/229 guarded. Counters in census 2p289 54/54. Every pass kept.

- Phase2385 local: Nowritehold-bothsum58 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==58, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum58 state; no behaviour change, 910/911/229 guarded. Counters in census 2p289 66/66. Every pass kept.

- Phase2386 local: Noenc-bothsum58 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==58, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum58 state; no behaviour change, 910/911/229 guarded. Counters in census 2p289 78/78. Every pass kept.

- Phase2387 local: Retry-bothsum58 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==58, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum58 state; no behaviour change, 910/911/229 guarded. Counters in census 2p289 90/90. Every pass kept.

- Phase2388 local: Census 2p289 split before 91 diagnostic logging, NO IPA. Logging only census split 2p289 90 into 2p289 44/44 + 2p290 48/48, identical counters/order plus census2p289split2388 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p289 44/44 + 2p290 48/48. Every pass kept.

- Phase2389 local: Nodrawable-bothsum58 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==58, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum58 state; no behaviour change, 910/911/229 guarded. Counters in census 2p290 60/60. Every pass kept.

- Phase2390 local: Fmtmismatch-bothsum58 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==58, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum58 state; no behaviour change, 910/911/229 guarded. Counters in census 2p290 72/72. Every pass kept.

- Phase2391 local: Notex-bothsum58 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==58, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum58 state; no behaviour change, 910/911/229 guarded. Counters in census 2p290 84/84. Every pass kept.

- Phase2392 local: Census 2p290 split before 91 diagnostic logging, NO IPA. Logging only census split 2p290 84 into 2p290 42/42 + 2p291 44/44, identical counters/order plus census2p290split2392 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p290 42/42 + 2p291 44/44. Every pass kept.

- Phase2393 local: Nonblit-bothsum58 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==58, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum58 state; no behaviour change, 910/911/229 guarded. Counters in census 2p291 56/56. Every pass kept.

- Phase2394 local: Blit-bothsum59 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==59, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum59 state; no behaviour change, 910/911/229 guarded. Counters in census 2p291 68/68. Every pass kept.

- Phase2395 local: Faulthold-bothsum59 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==59, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum59 state; no behaviour change, 910/911/229 guarded. Counters in census 2p291 80/80. Every pass kept.

- Phase2396 local: Census 2p291 split before 91 diagnostic logging, NO IPA. Logging only census split 2p291 80 into 2p291 40/40 + 2p292 42/42, identical counters/order plus census2p291split2396 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p291 40/40 + 2p292 42/42. Every pass kept.

- Phase2397 local: Tornskip-bothsum59 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==59, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum59 state; no behaviour change, 910/911/229 guarded. Counters in census 2p292 54/54. Every pass kept.

- Phase2398 local: Nowritehold-bothsum59 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==59, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum59 state; no behaviour change, 910/911/229 guarded. Counters in census 2p292 66/66. Every pass kept.

- Phase2399 local: Noenc-bothsum59 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==59, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum59 state; no behaviour change, 910/911/229 guarded. Counters in census 2p292 78/78. Every pass kept.

- Phase2400 local: Retry-bothsum59 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==59, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum59 state; no behaviour change, 910/911/229 guarded. Counters in census 2p292 90/90. Every pass kept.

- Phase2401 local: Census 2p292 split before 91 diagnostic logging, NO IPA. Logging only census split 2p292 90 into 2p292 44/44 + 2p293 48/48, identical counters/order plus census2p292split2401 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p292 44/44 + 2p293 48/48. Every pass kept.

- Phase2402 local: Nodrawable-bothsum59 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==59, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum59 state; no behaviour change, 910/911/229 guarded. Counters in census 2p293 60/60. Every pass kept.

- Phase2403 local: Fmtmismatch-bothsum59 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==59, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum59 state; no behaviour change, 910/911/229 guarded. Counters in census 2p293 72/72. Every pass kept.

- Phase2404 local: Notex-bothsum59 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==59, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum59 state; no behaviour change, 910/911/229 guarded. Counters in census 2p293 84/84. Every pass kept.

- Phase2405 local: Census 2p293 split before 91 diagnostic logging, NO IPA. Logging only census split 2p293 84 into 2p293 42/42 + 2p294 44/44, identical counters/order plus census2p293split2405 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p293 42/42 + 2p294 44/44. Every pass kept.

- Phase2406 local: Nonblit-bothsum59 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==59, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum59 state; no behaviour change, 910/911/229 guarded. Counters in census 2p294 56/56. Every pass kept.

- Phase2407 local: Blit-bothsum60 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==60, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum60 state; no behaviour change, 910/911/229 guarded. Counters in census 2p294 68/68. Every pass kept.

- Phase2408 local: Faulthold-bothsum60 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==60, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum60 state; no behaviour change, 910/911/229 guarded. Counters in census 2p294 80/80. Every pass kept.

- Phase2409 local: Census 2p294 split before 91 diagnostic logging, NO IPA. Logging only census split 2p294 80 into 2p294 40/40 + 2p295 42/42, identical counters/order plus census2p294split2409 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p294 40/40 + 2p295 42/42. Every pass kept.

- Phase2410 local: Tornskip-bothsum60 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==60, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum60 state; no behaviour change, 910/911/229 guarded. Counters in census 2p295 54/54. Every pass kept.

- Phase2411 local: Nowritehold-bothsum60 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==60, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum60 state; no behaviour change, 910/911/229 guarded. Counters in census 2p295 66/66. Every pass kept.

- Phase2412 local: Noenc-bothsum60 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==60, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum60 state; no behaviour change, 910/911/229 guarded. Counters in census 2p295 78/78. Every pass kept.

- Phase2413 local: Retry-bothsum60 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==60, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum60 state; no behaviour change, 910/911/229 guarded. Counters in census 2p295 90/90. Every pass kept.

- Phase2414 local: Census 2p295 split before 91 diagnostic logging, NO IPA. Logging only census split 2p295 90 into 2p295 44/44 + 2p296 48/48, identical counters/order plus census2p295split2414 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p295 44/44 + 2p296 48/48. Every pass kept.

- Phase2415 local: Nodrawable-bothsum60 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==60, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum60 state; no behaviour change, 910/911/229 guarded. Counters in census 2p296 60/60. Every pass kept.

- Phase2416 local: Fmtmismatch-bothsum60 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==60, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum60 state; no behaviour change, 910/911/229 guarded. Counters in census 2p296 72/72. Every pass kept.

- Phase2417 local: Notex-bothsum60 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==60, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum60 state; no behaviour change, 910/911/229 guarded. Counters in census 2p296 84/84. Every pass kept.

- Phase2418 local: Census 2p296 split before 91 diagnostic logging, NO IPA. Logging only census split 2p296 84 into 2p296 42/42 + 2p297 44/44, identical counters/order plus census2p296split2418 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p296 42/42 + 2p297 44/44. Every pass kept.

- Phase2419 local: Nonblit-bothsum60 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==60, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum60 state; no behaviour change, 910/911/229 guarded. Counters in census 2p297 56/56. Every pass kept.

- Phase2420 local: Blit bothsum61 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==61, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum61 state; no behaviour change, 910/911/229 guarded. Counters in census 2p297 68/68. Every pass kept.

- Phase2421 local: Faulthold bothsum61 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==61, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum61 state; no behaviour change, 910/911/229 guarded. Counters in census 2p297 80/80. Every pass kept.

- Phase2422 local: Census 2p297 split before 91 diagnostic logging, NO IPA. Logging only census split 2p297 80 into 2p297 40/40 + 2p298 42/42, identical counters/order plus census2p297split2422 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p297 40/40 + 2p298 42/42. Every pass kept.

- Phase2423 local: Tornskip bothsum61 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==61, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum61 state; no behaviour change, 910/911/229 guarded. Counters in census 2p298 54/54. Every pass kept.

- Phase2424 local: Nowritehold bothsum61 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==61, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum61 state; no behaviour change, 910/911/229 guarded. Counters in census 2p298 66/66. Every pass kept.

- Phase2425 local: Noenc bothsum61 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==61, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum61 state; no behaviour change, 910/911/229 guarded. Counters in census 2p298 78/78. Every pass kept.

- Phase2426 local: Retry bothsum61 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==61, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum61 state; no behaviour change, 910/911/229 guarded. Counters in census 2p298 90/90. Every pass kept.

- Phase2427 local: Census 2p298 split before 91 diagnostic logging, NO IPA. Logging only census split 2p298 90 into 2p298 44/44 + 2p299 48/48, identical counters/order plus census2p298split2427 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p298 44/44 + 2p299 48/48. Every pass kept.

- Phase2428 local: Nodrawable bothsum61 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==61, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum61 state; no behaviour change, 910/911/229 guarded. Counters in census 2p299 60/60. Every pass kept.

- Phase2429 local: Fmtmismatch bothsum61 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==61, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum61 state; no behaviour change, 910/911/229 guarded. Counters in census 2p299 72/72. Every pass kept.

- Phase2430 local: Notex bothsum61 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==61, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum61 state; no behaviour change, 910/911/229 guarded. Counters in census 2p299 84/84. Every pass kept.

- Phase2431 local: Census 2p299 split before 91 diagnostic logging, NO IPA. Logging only census split 2p299 84 into 2p299 42/42 + 2p300 44/44, identical counters/order plus census2p299split2431 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p299 42/42 + 2p300 44/44. Every pass kept.

- Phase2432 local: Nonblit bothsum61 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==61, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum61 state; no behaviour change, 910/911/229 guarded. Counters in census 2p300 56/56. Every pass kept.

- Phase2433 local: Blit-bothsum62 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==62, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum62 state; no behaviour change, 910/911/229 guarded. Counters in census 2p300 68/68. Every pass kept.

- Phase2434 local: Faulthold-bothsum62 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==62, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum62 state; no behaviour change, 910/911/229 guarded. Counters in census 2p300 80/80. Every pass kept.

- Phase2435 local: Census 2p300 split before 91 diagnostic logging, NO IPA. Logging only census split 2p300 80 into 2p300 40/40 + 2p301 42/42, identical counters/order plus census2p300split2435 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p300 40/40 + 2p301 42/42. Every pass kept.

- Phase2436 local: Tornskip-bothsum62 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==62, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum62 state; no behaviour change, 910/911/229 guarded. Counters in census 2p301 54/54. Every pass kept.

- Phase2437 local: Nowritehold-bothsum62 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==62, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum62 state; no behaviour change, 910/911/229 guarded. Counters in census 2p301 66/66. Every pass kept.

- Phase2438 local: Noenc-bothsum62 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==62, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum62 state; no behaviour change, 910/911/229 guarded. Counters in census 2p301 78/78. Every pass kept.

- Phase2439 local: Retry-bothsum62 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==62, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum62 state; no behaviour change, 910/911/229 guarded. Counters in census 2p301 90/90. Every pass kept.

- Phase2440 local: Census 2p301 split before 91 diagnostic logging, NO IPA. Logging only census split 2p301 90 into 2p301 44/44 + 2p302 48/48, identical counters/order plus census2p301split2440 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p301 44/44 + 2p302 48/48. Every pass kept.

- Phase2441 local: Nodrawable-bothsum62 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==62, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum62 state; no behaviour change, 910/911/229 guarded. Counters in census 2p302 60/60. Every pass kept.

- Phase2442 local: Fmtmismatch-bothsum62 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==62, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum62 state; no behaviour change, 910/911/229 guarded. Counters in census 2p302 72/72. Every pass kept.

- Phase2443 local: Notex-bothsum62 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==62, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum62 state; no behaviour change, 910/911/229 guarded. Counters in census 2p302 84/84. Every pass kept.

- Phase2444 local: Census 2p302 split before 91 diagnostic logging, NO IPA. Logging only census split 2p302 84 into 2p302 42/42 + 2p303 44/44, identical counters/order plus census2p302split2444 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p302 42/42 + 2p303 44/44. Every pass kept.

- Phase2445 local: Nonblit-bothsum62 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==62, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum62 state; no behaviour change, 910/911/229 guarded. Counters in census 2p303 56/56. Every pass kept.

- Phase2446 local: Blit-bothsum63 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==63, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum63 state; no behaviour change, 910/911/229 guarded. Counters in census 2p303 68/68. Every pass kept.

- Phase2447 local: Faulthold-bothsum63 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==63, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum63 state; no behaviour change, 910/911/229 guarded. Counters in census 2p303 80/80. Every pass kept.

- Phase2448 local: Census 2p303 split before 91 diagnostic logging, NO IPA. Logging only census split 2p303 80 into 2p303 40/40 + 2p304 42/42, identical counters/order plus census2p303split2448 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p303 40/40 + 2p304 42/42. Every pass kept.

- Phase2449 local: Tornskip-bothsum63 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==63, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum63 state; no behaviour change, 910/911/229 guarded. Counters in census 2p304 54/54. Every pass kept.

- Phase2450 local: Nowritehold-bothsum63 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==63, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum63 state; no behaviour change, 910/911/229 guarded. Counters in census 2p304 66/66. Every pass kept.

- Phase2451 local: Noenc-bothsum63 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==63, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum63 state; no behaviour change, 910/911/229 guarded. Counters in census 2p304 78/78. Every pass kept.

- Phase2452 local: Retry-bothsum63 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==63, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum63 state; no behaviour change, 910/911/229 guarded. Counters in census 2p304 90/90. Every pass kept.

- Phase2453 local: Census 2p304 split before 91 diagnostic logging, NO IPA. Logging only census split 2p304 90 into 2p304 44/44 + 2p305 48/48, identical counters/order plus census2p304split2453 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p304 44/44 + 2p305 48/48. Every pass kept.

- Phase2454 local: Nodrawable-bothsum63 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==63, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum63 state; no behaviour change, 910/911/229 guarded. Counters in census 2p305 60/60. Every pass kept.

- Phase2455 local: Fmtmismatch-bothsum63 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==63, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum63 state; no behaviour change, 910/911/229 guarded. Counters in census 2p305 72/72. Every pass kept.

- Phase2456 local: Notex-bothsum63 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==63, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum63 state; no behaviour change, 910/911/229 guarded. Counters in census 2p305 84/84. Every pass kept.

- Phase2457 local: Census 2p305 split before 91 diagnostic logging, NO IPA. Logging only census split 2p305 84 into 2p305 42/42 + 2p306 44/44, identical counters/order plus census2p305split2457 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p305 42/42 + 2p306 44/44. Every pass kept.

- Phase2458 local: Nonblit-bothsum63 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==63, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum63 state; no behaviour change, 910/911/229 guarded. Counters in census 2p306 56/56. Every pass kept.

- Phase2459 local: Blit-bothsum64 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==64, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum64 state; no behaviour change, 910/911/229 guarded. Counters in census 2p306 68/68. Every pass kept.

- Phase2460 local: Faulthold-bothsum64 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==64, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum64 state; no behaviour change, 910/911/229 guarded. Counters in census 2p306 80/80. Every pass kept.

- Phase2461 local: Census 2p306 split before 91 diagnostic logging, NO IPA. Logging only census split 2p306 80 into 2p306 40/40 + 2p307 42/42, identical counters/order plus census2p306split2461 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p306 40/40 + 2p307 42/42. Every pass kept.

- Phase2462 local: Tornskip-bothsum64 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==64, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum64 state; no behaviour change, 910/911/229 guarded. Counters in census 2p307 54/54. Every pass kept.

- Phase2463 local: Nowritehold-bothsum64 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==64, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum64 state; no behaviour change, 910/911/229 guarded. Counters in census 2p307 66/66. Every pass kept.

- Phase2464 local: Noenc-bothsum64 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==64, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum64 state; no behaviour change, 910/911/229 guarded. Counters in census 2p307 78/78. Every pass kept.

- Phase2465 local: Retry-bothsum64 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==64, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum64 state; no behaviour change, 910/911/229 guarded. Counters in census 2p307 90/90. Every pass kept.

- Phase2466 local: Census 2p307 split before 91 diagnostic logging, NO IPA. Logging only census split 2p307 90 into 2p307 44/44 + 2p308 48/48, identical counters/order plus census2p307split2466 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p307 44/44 + 2p308 48/48. Every pass kept.

- Phase2467 local: Nodrawable-bothsum64 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==64, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum64 state; no behaviour change, 910/911/229 guarded. Counters in census 2p308 60/60. Every pass kept.

- Phase2468 local: Fmtmismatch-bothsum64 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==64, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum64 state; no behaviour change, 910/911/229 guarded. Counters in census 2p308 72/72. Every pass kept.

- Phase2469 local: Notex-bothsum64 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==64, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum64 state; no behaviour change, 910/911/229 guarded. Counters in census 2p308 84/84. Every pass kept.

- Phase2470 local: Census 2p308 split before 91 diagnostic logging, NO IPA. Logging only census split 2p308 84 into 2p308 42/42 + 2p309 44/44, identical counters/order plus census2p308split2470 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p308 42/42 + 2p309 44/44. Every pass kept.

- Phase2471 local: Nonblit-bothsum64 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==64, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum64 state; no behaviour change, 910/911/229 guarded. Counters in census 2p309 56/56. Every pass kept.

- Phase2472 local: Blit-bothsum65 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==65, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum65 state; no behaviour change, 910/911/229 guarded. Counters in census 2p309 68/68. Every pass kept.

- Phase2473 local: Faulthold-bothsum65 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==65, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum65 state; no behaviour change, 910/911/229 guarded. Counters in census 2p309 80/80. Every pass kept.

- Phase2474 local: Census 2p309 split before 91 diagnostic logging, NO IPA. Logging only census split 2p309 80 into 2p309 40/40 + 2p310 42/42, identical counters/order plus census2p309split2474 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p309 40/40 + 2p310 42/42. Every pass kept.

- Phase2475 local: Tornskip-bothsum65 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==65, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum65 state; no behaviour change, 910/911/229 guarded. Counters in census 2p310 54/54. Every pass kept.

- Phase2476 local: Nowritehold-bothsum65 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==65, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum65 state; no behaviour change, 910/911/229 guarded. Counters in census 2p310 66/66. Every pass kept.

- Phase2477 local: Noenc-bothsum65 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==65, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum65 state; no behaviour change, 910/911/229 guarded. Counters in census 2p310 78/78. Every pass kept.

- Phase2478 local: Retry-bothsum65 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==65, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum65 state; no behaviour change, 910/911/229 guarded. Counters in census 2p310 90/90. Every pass kept.

- Phase2479 local: Census 2p310 split before 91 diagnostic logging, NO IPA. Logging only census split 2p310 90 into 2p310 44/44 + 2p311 48/48, identical counters/order plus census2p310split2479 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p310 44/44 + 2p311 48/48. Every pass kept.

- Phase2480 local: Nodrawable-bothsum65 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==65, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum65 state; no behaviour change, 910/911/229 guarded. Counters in census 2p311 60/60. Every pass kept.

- Phase2481 local: Fmtmismatch-bothsum65 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==65, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum65 state; no behaviour change, 910/911/229 guarded. Counters in census 2p311 72/72. Every pass kept.

- Phase2482 local: Notex-bothsum65 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==65, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum65 state; no behaviour change, 910/911/229 guarded. Counters in census 2p311 84/84. Every pass kept.

- Phase2483 local: Census 2p311 split before 91 diagnostic logging, NO IPA. Logging only census split 2p311 84 into 2p311 42/42 + 2p312 44/44, identical counters/order plus census2p311split2483 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p311 42/42 + 2p312 44/44. Every pass kept.

- Phase2484 local: Nonblit-bothsum65 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==65, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum65 state; no behaviour change, 910/911/229 guarded. Counters in census 2p312 56/56. Every pass kept.

- Phase2485 local: Blit-bothsum66 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==66, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum66 state; no behaviour change, 910/911/229 guarded. Counters in census 2p312 68/68. Every pass kept.

- Phase2486 local: Faulthold-bothsum66 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==66, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum66 state; no behaviour change, 910/911/229 guarded. Counters in census 2p312 80/80. Every pass kept.

- Phase2487 local: Census 2p312 split before 91 diagnostic logging, NO IPA. Logging only census split 2p312 80 into 2p312 40/40 + 2p313 42/42, identical counters/order plus census2p312split2487 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p312 40/40 + 2p313 42/42. Every pass kept.

- Phase2488 local: Tornskip-bothsum66 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==66, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum66 state; no behaviour change, 910/911/229 guarded. Counters in census 2p313 54/54. Every pass kept.

- Phase2489 local: Nowritehold-bothsum66 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==66, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum66 state; no behaviour change, 910/911/229 guarded. Counters in census 2p313 66/66. Every pass kept.

- Phase2490 local: Noenc-bothsum66 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==66, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum66 state; no behaviour change, 910/911/229 guarded. Counters in census 2p313 78/78. Every pass kept.

- Phase2491 local: Retry-bothsum66 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==66, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum66 state; no behaviour change, 910/911/229 guarded. Counters in census 2p313 90/90. Every pass kept.

- Phase2492 local: Census 2p313 split before 91 diagnostic logging, NO IPA. Logging only census split 2p313 90 into 2p313 44/44 + 2p314 48/48, identical counters/order plus census2p313split2492 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p313 44/44 + 2p314 48/48. Every pass kept.

- Phase2493 local: Nodrawable-bothsum66 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==66, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum66 state; no behaviour change, 910/911/229 guarded. Counters in census 2p314 60/60. Every pass kept.

- Phase2494 local: Fmtmismatch-bothsum66 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==66, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum66 state; no behaviour change, 910/911/229 guarded. Counters in census 2p314 72/72. Every pass kept.

- Phase2495 local: Notex-bothsum66 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==66, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum66 state; no behaviour change, 910/911/229 guarded. Counters in census 2p314 84/84. Every pass kept.

- Phase2496 local: Census 2p314 split before 91 diagnostic logging, NO IPA. Logging only census split 2p314 84 into 2p314 42/42 + 2p315 44/44, identical counters/order plus census2p314split2496 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p314 42/42 + 2p315 44/44. Every pass kept.

- Phase2497 local: Nonblit-bothsum66 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==66, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum66 state; no behaviour change, 910/911/229 guarded. Counters in census 2p315 56/56. Every pass kept.

- Phase2498 local: Blit-bothsum67 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==67, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum67 state; no behaviour change, 910/911/229 guarded. Counters in census 2p315 68/68. Every pass kept.

- Phase2499 local: Faulthold-bothsum67 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==67, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum67 state; no behaviour change, 910/911/229 guarded. Counters in census 2p315 80/80. Every pass kept.

- Phase2500 local: Census 2p315 split before 91 diagnostic logging, NO IPA. Logging only census split 2p315 80 into 2p315 40/40 + 2p316 42/42, identical counters/order plus census2p315split2500 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p315 40/40 + 2p316 42/42. Every pass kept.

- Phase2501 local: Tornskip-bothsum67 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==67, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum67 state; no behaviour change, 910/911/229 guarded. Counters in census 2p316 54/54. Every pass kept.

- Phase2502 local: Nowritehold-bothsum67 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==67, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum67 state; no behaviour change, 910/911/229 guarded. Counters in census 2p316 66/66. Every pass kept.

- Phase2503 local: Noenc-bothsum67 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==67, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum67 state; no behaviour change, 910/911/229 guarded. Counters in census 2p316 78/78. Every pass kept.

- Phase2504 local: Retry-bothsum67 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==67, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum67 state; no behaviour change, 910/911/229 guarded. Counters in census 2p316 90/90. Every pass kept.

- Phase2505 local: Census 2p316 split before 91 diagnostic logging, NO IPA. Logging only census split 2p316 90 into 2p316 44/44 + 2p317 48/48, identical counters/order plus census2p316split2505 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p316 44/44 + 2p317 48/48. Every pass kept.

- Phase2506 local: Nodrawable-bothsum67 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==67, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum67 state; no behaviour change, 910/911/229 guarded. Counters in census 2p317 60/60. Every pass kept.

- Phase2507 local: Fmtmismatch-bothsum67 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==67, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum67 state; no behaviour change, 910/911/229 guarded. Counters in census 2p317 72/72. Every pass kept.

- Phase2508 local: Notex-bothsum67 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==67, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum67 state; no behaviour change, 910/911/229 guarded. Counters in census 2p317 84/84. Every pass kept.

- Phase2509 local: Census 2p317 split before 91 diagnostic logging, NO IPA. Logging only census split 2p317 84 into 2p317 42/42 + 2p318 44/44, identical counters/order plus census2p317split2509 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p317 42/42 + 2p318 44/44. Every pass kept.

- Phase2510 local: Nonblit-bothsum67 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==67, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum67 state; no behaviour change, 910/911/229 guarded. Counters in census 2p318 56/56. Every pass kept.

- Phase2511 local: Blit-bothsum68 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==68, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum68 state; no behaviour change, 910/911/229 guarded. Counters in census 2p318 68/68. Every pass kept.

- Phase2512 local: Faulthold-bothsum68 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==68, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum68 state; no behaviour change, 910/911/229 guarded. Counters in census 2p318 80/80. Every pass kept.

- Phase2513 local: Census 2p318 split before 91 diagnostic logging, NO IPA. Logging only census split 2p318 80 into 2p318 40/40 + 2p319 42/42, identical counters/order plus census2p318split2513 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p318 40/40 + 2p319 42/42. Every pass kept.

- Phase2514 local: Tornskip-bothsum68 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==68, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum68 state; no behaviour change, 910/911/229 guarded. Counters in census 2p319 54/54. Every pass kept.

- Phase2515 local: Nowritehold-bothsum68 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==68, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum68 state; no behaviour change, 910/911/229 guarded. Counters in census 2p319 66/66. Every pass kept.

- Phase2516 local: Noenc-bothsum68 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==68, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum68 state; no behaviour change, 910/911/229 guarded. Counters in census 2p319 78/78. Every pass kept.

- Phase2517 local: Retry-bothsum68 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==68, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum68 state; no behaviour change, 910/911/229 guarded. Counters in census 2p319 90/90. Every pass kept.

- Phase2518 local: Census 2p319 split before 91 diagnostic logging, NO IPA. Logging only census split 2p319 90 into 2p319 44/44 + 2p320 48/48, identical counters/order plus census2p319split2518 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p319 44/44 + 2p320 48/48. Every pass kept.

- Phase2519 local: Nodrawable-bothsum68 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==68, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum68 state; no behaviour change, 910/911/229 guarded. Counters in census 2p320 60/60. Every pass kept.

- Phase2520 local: Fmtmismatch-bothsum68 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==68, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum68 state; no behaviour change, 910/911/229 guarded. Counters in census 2p320 72/72. Every pass kept.

- Phase2521 local: Notex-bothsum68 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==68, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum68 state; no behaviour change, 910/911/229 guarded. Counters in census 2p320 84/84. Every pass kept.

- Phase2522 local: Census 2p320 split before 91 diagnostic logging, NO IPA. Logging only census split 2p320 84 into 2p320 42/42 + 2p321 44/44, identical counters/order plus census2p320split2522 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p320 42/42 + 2p321 44/44. Every pass kept.

- Phase2523 local: Nonblit-bothsum68 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==68, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum68 state; no behaviour change, 910/911/229 guarded. Counters in census 2p321 56/56. Every pass kept.

- Phase2524 local: Blit-bothsum69 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==69, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum69 state; no behaviour change, 910/911/229 guarded. Counters in census 2p321 68/68. Every pass kept.

- Phase2525 local: Faulthold-bothsum69 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==69, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum69 state; no behaviour change, 910/911/229 guarded. Counters in census 2p321 80/80. Every pass kept.

- Phase2526 local: Census 2p321 split before 91 diagnostic logging, NO IPA. Logging only census split 2p321 80 into 2p321 40/40 + 2p322 42/42, identical counters/order plus census2p321split2526 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p321 40/40 + 2p322 42/42. Every pass kept.

- Phase2527 local: Tornskip-bothsum69 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==69, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum69 state; no behaviour change, 910/911/229 guarded. Counters in census 2p322 54/54. Every pass kept.

- Phase2528 local: Nowritehold-bothsum69 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==69, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum69 state; no behaviour change, 910/911/229 guarded. Counters in census 2p322 66/66. Every pass kept.

- Phase2529 local: Noenc-bothsum69 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==69, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum69 state; no behaviour change, 910/911/229 guarded. Counters in census 2p322 78/78. Every pass kept.

- Phase2530 local: Retry-bothsum69 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==69, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum69 state; no behaviour change, 910/911/229 guarded. Counters in census 2p322 90/90. Every pass kept.

- Phase2531 local: Census 2p322 split before 91 diagnostic logging, NO IPA. Logging only census split 2p322 90 into 2p322 44/44 + 2p323 48/48, identical counters/order plus census2p322split2531 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p322 44/44 + 2p323 48/48. Every pass kept.

- Phase2532 local: Nodrawable-bothsum69 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==69, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum69 state; no behaviour change, 910/911/229 guarded. Counters in census 2p323 60/60. Every pass kept.

- Phase2533 local: Fmtmismatch-bothsum69 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==69, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum69 state; no behaviour change, 910/911/229 guarded. Counters in census 2p323 72/72. Every pass kept.

- Phase2534 local: Notex-bothsum69 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==69, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum69 state; no behaviour change, 910/911/229 guarded. Counters in census 2p323 84/84. Every pass kept.

- Phase2535 local: Census 2p323 split before 91 diagnostic logging, NO IPA. Logging only census split 2p323 84 into 2p323 42/42 + 2p324 44/44, identical counters/order plus census2p323split2535 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p323 42/42 + 2p324 44/44. Every pass kept.

- Phase2536 local: Nonblit-bothsum69 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==69, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum69 state; no behaviour change, 910/911/229 guarded. Counters in census 2p324 56/56. Every pass kept.

- Phase2537 local: Blit-bothsum70 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==70, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum70 state; no behaviour change, 910/911/229 guarded. Counters in census 2p324 68/68. Every pass kept.

- Phase2538 local: Faulthold-bothsum70 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==70, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum70 state; no behaviour change, 910/911/229 guarded. Counters in census 2p324 80/80. Every pass kept.

- Phase2539 local: Census 2p324 split before 91 diagnostic logging, NO IPA. Logging only census split 2p324 80 into 2p324 40/40 + 2p325 42/42, identical counters/order plus census2p324split2539 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p324 40/40 + 2p325 42/42. Every pass kept.

- Phase2540 local: Tornskip-bothsum70 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==70, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum70 state; no behaviour change, 910/911/229 guarded. Counters in census 2p325 54/54. Every pass kept.

- Phase2541 local: Nowritehold-bothsum70 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==70, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum70 state; no behaviour change, 910/911/229 guarded. Counters in census 2p325 66/66. Every pass kept.

- Phase2542 local: Noenc-bothsum70 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==70, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum70 state; no behaviour change, 910/911/229 guarded. Counters in census 2p325 78/78. Every pass kept.

- Phase2543 local: Retry-bothsum70 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==70, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum70 state; no behaviour change, 910/911/229 guarded. Counters in census 2p325 90/90. Every pass kept.

- Phase2544 local: Census 2p325 split before 91 diagnostic logging, NO IPA. Logging only census split 2p325 90 into 2p325 44/44 + 2p326 48/48, identical counters/order plus census2p325split2544 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p325 44/44 + 2p326 48/48. Every pass kept.

- Phase2545 local: Nodrawable-bothsum70 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==70, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum70 state; no behaviour change, 910/911/229 guarded. Counters in census 2p326 60/60. Every pass kept.

- Phase2546 local: Fmtmismatch-bothsum70 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==70, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum70 state; no behaviour change, 910/911/229 guarded. Counters in census 2p326 72/72. Every pass kept.

- Phase2547 local: Notex-bothsum70 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==70, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum70 state; no behaviour change, 910/911/229 guarded. Counters in census 2p326 84/84. Every pass kept.

- Phase2548 local: Census 2p326 split before 91 diagnostic logging, NO IPA. Logging only census split 2p326 84 into 2p326 42/42 + 2p327 44/44, identical counters/order plus census2p326split2548 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p326 42/42 + 2p327 44/44. Every pass kept.

- Phase2549 local: Nonblit-bothsum70 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==70, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum70 state; no behaviour change, 910/911/229 guarded. Counters in census 2p327 56/56. Every pass kept.

- Phase2550 local: Blit-bothsum71 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==71, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum71 state; no behaviour change, 910/911/229 guarded. Counters in census 2p327 68/68. Every pass kept.

- Phase2551 local: Faulthold-bothsum71 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==71, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum71 state; no behaviour change, 910/911/229 guarded. Counters in census 2p327 80/80. Every pass kept.

- Phase2552 local: Census 2p327 split before 91 diagnostic logging, NO IPA. Logging only census split 2p327 80 into 2p327 40/40 + 2p328 42/42, identical counters/order plus census2p327split2552 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p327 40/40 + 2p328 42/42. Every pass kept.

- Phase2553 local: Tornskip-bothsum71 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==71, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum71 state; no behaviour change, 910/911/229 guarded. Counters in census 2p328 54/54. Every pass kept.

- Phase2554 local: Nowritehold-bothsum71 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==71, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum71 state; no behaviour change, 910/911/229 guarded. Counters in census 2p328 66/66. Every pass kept.

- Phase2555 local: Noenc-bothsum71 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==71, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum71 state; no behaviour change, 910/911/229 guarded. Counters in census 2p328 78/78. Every pass kept.

- Phase2556 local: Retry-bothsum71 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==71, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum71 state; no behaviour change, 910/911/229 guarded. Counters in census 2p328 90/90. Every pass kept.

- Phase2557 local: Census 2p328 split before 91 diagnostic logging, NO IPA. Logging only census split 2p328 90 into 2p328 44/44 + 2p329 48/48, identical counters/order plus census2p328split2557 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p328 44/44 + 2p329 48/48. Every pass kept.

- Phase2558 local: Nodrawable-bothsum71 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==71, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum71 state; no behaviour change, 910/911/229 guarded. Counters in census 2p329 60/60. Every pass kept.

- Phase2559 local: Fmtmismatch-bothsum71 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==71, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum71 state; no behaviour change, 910/911/229 guarded. Counters in census 2p329 72/72. Every pass kept.

- Phase2560 local: Notex-bothsum71 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==71, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum71 state; no behaviour change, 910/911/229 guarded. Counters in census 2p329 84/84. Every pass kept.

- Phase2561 local: Census 2p329 split before 91 diagnostic logging, NO IPA. Logging only census split 2p329 84 into 2p329 42/42 + 2p330 44/44, identical counters/order plus census2p329split2561 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p329 42/42 + 2p330 44/44. Every pass kept.

- Phase2562 local: Nonblit-bothsum71 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==71, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum71 state; no behaviour change, 910/911/229 guarded. Counters in census 2p330 56/56. Every pass kept.

- Phase2563 local: Blit-bothsum72 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==72, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum72 state; no behaviour change, 910/911/229 guarded. Counters in census 2p330 68/68. Every pass kept.

- Phase2564 local: Faulthold-bothsum72 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==72, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum72 state; no behaviour change, 910/911/229 guarded. Counters in census 2p330 80/80. Every pass kept.

- Phase2565 local: Census 2p330 split before 91 diagnostic logging, NO IPA. Logging only census split 2p330 80 into 2p330 40/40 + 2p331 42/42, identical counters/order plus census2p330split2565 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p330 40/40 + 2p331 42/42. Every pass kept.

- Phase2566 local: Tornskip-bothsum72 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==72, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum72 state; no behaviour change, 910/911/229 guarded. Counters in census 2p331 54/54. Every pass kept.

- Phase2567 local: Nowritehold-bothsum72 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==72, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum72 state; no behaviour change, 910/911/229 guarded. Counters in census 2p331 66/66. Every pass kept.

- Phase2568 local: Noenc-bothsum72 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==72, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum72 state; no behaviour change, 910/911/229 guarded. Counters in census 2p331 78/78. Every pass kept.

- Phase2569 local: Retry-bothsum72 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==72, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum72 state; no behaviour change, 910/911/229 guarded. Counters in census 2p331 90/90. Every pass kept.

- Phase2570 local: Census 2p331 split before 91 diagnostic logging, NO IPA. Logging only census split 2p331 90 into 2p331 44/44 + 2p332 48/48, identical counters/order plus census2p331split2570 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p331 44/44 + 2p332 48/48. Every pass kept.

- Phase2571 local: Nodrawable-bothsum72 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==72, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum72 state; no behaviour change, 910/911/229 guarded. Counters in census 2p332 60/60. Every pass kept.

- Phase2572 local: Fmtmismatch-bothsum72 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==72, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum72 state; no behaviour change, 910/911/229 guarded. Counters in census 2p332 72/72. Every pass kept.

- Phase2573 local: Notex-bothsum72 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==72, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum72 state; no behaviour change, 910/911/229 guarded. Counters in census 2p332 84/84. Every pass kept.

- Phase2574 local: Census 2p332 split before 91 diagnostic logging, NO IPA. Logging only census split 2p332 84 into 2p332 42/42 + 2p333 44/44, identical counters/order plus census2p332split2574 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p332 42/42 + 2p333 44/44. Every pass kept.

- Phase2575 local: Nonblit-bothsum72 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==72, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum72 state; no behaviour change, 910/911/229 guarded. Counters in census 2p333 56/56. Every pass kept.

- Phase2576 local: Blit-bothsum73 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==73, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum73 state; no behaviour change, 910/911/229 guarded. Counters in census 2p333 68/68. Every pass kept.

- Phase2577 local: Faulthold-bothsum73 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==73, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum73 state; no behaviour change, 910/911/229 guarded. Counters in census 2p333 80/80. Every pass kept.

- Phase2578 local: Census 2p333 split before 91 diagnostic logging, NO IPA. Logging only census split 2p333 80 into 2p333 40/40 + 2p334 42/42, identical counters/order plus census2p333split2578 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p333 40/40 + 2p334 42/42. Every pass kept.

- Phase2579 local: Tornskip-bothsum73 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==73, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum73 state; no behaviour change, 910/911/229 guarded. Counters in census 2p334 54/54. Every pass kept.

- Phase2580 local: Nowritehold-bothsum73 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==73, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum73 state; no behaviour change, 910/911/229 guarded. Counters in census 2p334 66/66. Every pass kept.

- Phase2581 local: Noenc-bothsum73 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==73, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum73 state; no behaviour change, 910/911/229 guarded. Counters in census 2p334 78/78. Every pass kept.

- Phase2582 local: Retry-bothsum73 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==73, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum73 state; no behaviour change, 910/911/229 guarded. Counters in census 2p334 90/90. Every pass kept.

- Phase2583 local: Census 2p334 split before 91 diagnostic logging, NO IPA. Logging only census split 2p334 90 into 2p334 44/44 + 2p335 48/48, identical counters/order plus census2p334split2583 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p334 44/44 + 2p335 48/48. Every pass kept.

- Phase2584 local: Nodrawable-bothsum73 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==73, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum73 state; no behaviour change, 910/911/229 guarded. Counters in census 2p335 60/60. Every pass kept.

- Phase2585 local: Fmtmismatch-bothsum73 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==73, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum73 state; no behaviour change, 910/911/229 guarded. Counters in census 2p335 72/72. Every pass kept.

- Phase2586 local: Notex-bothsum73 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==73, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum73 state; no behaviour change, 910/911/229 guarded. Counters in census 2p335 84/84. Every pass kept.

- Phase2587 local: Census 2p335 split before 91 diagnostic logging, NO IPA. Logging only census split 2p335 84 into 2p335 42/42 + 2p336 44/44, identical counters/order plus census2p335split2587 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p335 42/42 + 2p336 44/44. Every pass kept.

- Phase2588 local: Nonblit-bothsum73 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==73, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum73 state; no behaviour change, 910/911/229 guarded. Counters in census 2p336 56/56. Every pass kept.

- Phase2589 local: Blit-bothsum74 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==74, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum74 state; no behaviour change, 910/911/229 guarded. Counters in census 2p336 68/68. Every pass kept.

- Phase2590 local: Faulthold-bothsum74 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==74, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum74 state; no behaviour change, 910/911/229 guarded. Counters in census 2p336 80/80. Every pass kept.

- Phase2591 local: Census 2p336 split before 91 diagnostic logging, NO IPA. Logging only census split 2p336 80 into 2p336 40/40 + 2p337 42/42, identical counters/order plus census2p336split2591 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p336 40/40 + 2p337 42/42. Every pass kept.

- Phase2592 local: Tornskip-bothsum74 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==74, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum74 state; no behaviour change, 910/911/229 guarded. Counters in census 2p337 54/54. Every pass kept.

- Phase2593 local: Nowritehold-bothsum74 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==74, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum74 state; no behaviour change, 910/911/229 guarded. Counters in census 2p337 66/66. Every pass kept.

- Phase2594 local: Noenc-bothsum74 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==74, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum74 state; no behaviour change, 910/911/229 guarded. Counters in census 2p337 78/78. Every pass kept.

- Phase2595 local: Retry-bothsum74 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==74, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum74 state; no behaviour change, 910/911/229 guarded. Counters in census 2p337 90/90. Every pass kept.

- Phase2596 local: Census 2p337 split before 91 diagnostic logging, NO IPA. Logging only census split 2p337 90 into 2p337 44/44 + 2p338 48/48, identical counters/order plus census2p337split2596 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p337 44/44 + 2p338 48/48. Every pass kept.

- Phase2597 local: Nodrawable-bothsum74 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==74, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum74 state; no behaviour change, 910/911/229 guarded. Counters in census 2p338 60/60. Every pass kept.

- Phase2598 local: Fmtmismatch-bothsum74 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==74, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum74 state; no behaviour change, 910/911/229 guarded. Counters in census 2p338 72/72. Every pass kept.

- Phase2599 local: Notex-bothsum74 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==74, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum74 state; no behaviour change, 910/911/229 guarded. Counters in census 2p338 84/84. Every pass kept.

- Phase2600 local: Census 2p338 split before 91 diagnostic logging, NO IPA. Logging only census split 2p338 84 into 2p338 42/42 + 2p339 44/44, identical counters/order plus census2p338split2600 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p338 42/42 + 2p339 44/44. Every pass kept.

- Phase2601 local: Nonblit-bothsum74 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==74, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum74 state; no behaviour change, 910/911/229 guarded. Counters in census 2p339 56/56. Every pass kept.

- Phase2602 local: Blit-bothsum75 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==75, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum75 state; no behaviour change, 910/911/229 guarded. Counters in census 2p339 68/68. Every pass kept.

- Phase2603 local: Faulthold-bothsum75 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==75, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum75 state; no behaviour change, 910/911/229 guarded. Counters in census 2p339 80/80. Every pass kept.

- Phase2604 local: Census 2p339 split before 91 diagnostic logging, NO IPA. Logging only census split 2p339 80 into 2p339 40/40 + 2p340 42/42, identical counters/order plus census2p339split2604 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p339 40/40 + 2p340 42/42. Every pass kept.

- Phase2605 local: Tornskip-bothsum75 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==75, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum75 state; no behaviour change, 910/911/229 guarded. Counters in census 2p340 54/54. Every pass kept.

- Phase2606 local: Nowritehold-bothsum75 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==75, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum75 state; no behaviour change, 910/911/229 guarded. Counters in census 2p340 66/66. Every pass kept.

- Phase2607 local: Noenc-bothsum75 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==75, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum75 state; no behaviour change, 910/911/229 guarded. Counters in census 2p340 78/78. Every pass kept.

- Phase2608 local: Retry-bothsum75 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==75, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum75 state; no behaviour change, 910/911/229 guarded. Counters in census 2p340 90/90. Every pass kept.

- Phase2609 local: Census 2p340 split before 91 diagnostic logging, NO IPA. Logging only census split 2p340 90 into 2p340 44/44 + 2p341 48/48, identical counters/order plus census2p340split2609 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p340 44/44 + 2p341 48/48. Every pass kept.

- Phase2610 local: Nodrawable-bothsum75 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==75, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum75 state; no behaviour change, 910/911/229 guarded. Counters in census 2p341 60/60. Every pass kept.

- Phase2611 local: Fmtmismatch-bothsum75 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==75, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum75 state; no behaviour change, 910/911/229 guarded. Counters in census 2p341 72/72. Every pass kept.

- Phase2612 local: Notex-bothsum75 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==75, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum75 state; no behaviour change, 910/911/229 guarded. Counters in census 2p341 84/84. Every pass kept.

- Phase2613 local: Census 2p341 split before 91 diagnostic logging, NO IPA. Logging only census split 2p341 84 into 2p341 42/42 + 2p342 44/44, identical counters/order plus census2p341split2613 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p341 42/42 + 2p342 44/44. Every pass kept.

- Phase2614 local: Nonblit-bothsum75 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==75, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum75 state; no behaviour change, 910/911/229 guarded. Counters in census 2p342 56/56. Every pass kept.

- Phase2615 local: Blit-bothsum76 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==76, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum76 state; no behaviour change, 910/911/229 guarded. Counters in census 2p342 68/68. Every pass kept.

- Phase2616 local: Faulthold-bothsum76 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==76, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum76 state; no behaviour change, 910/911/229 guarded. Counters in census 2p342 80/80. Every pass kept.

- Phase2617 local: Census 2p342 split before 91 diagnostic logging, NO IPA. Logging only census split 2p342 80 into 2p342 40/40 + 2p343 42/42, identical counters/order plus census2p342split2617 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p342 40/40 + 2p343 42/42. Every pass kept.

- Phase2618 local: Tornskip-bothsum76 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==76, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum76 state; no behaviour change, 910/911/229 guarded. Counters in census 2p343 54/54. Every pass kept.

- Phase2619 local: Nowritehold-bothsum76 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==76, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum76 state; no behaviour change, 910/911/229 guarded. Counters in census 2p343 66/66. Every pass kept.

- Phase2620 local: Noenc-bothsum76 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==76, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum76 state; no behaviour change, 910/911/229 guarded. Counters in census 2p343 78/78. Every pass kept.

- Phase2621 local: Retry-bothsum76 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==76, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum76 state; no behaviour change, 910/911/229 guarded. Counters in census 2p343 90/90. Every pass kept.

- Phase2622 local: Census 2p343 split before 91 diagnostic logging, NO IPA. Logging only census split 2p343 90 into 2p343 44/44 + 2p344 48/48, identical counters/order plus census2p343split2622 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p343 44/44 + 2p344 48/48. Every pass kept.

- Phase2623 local: Nodrawable-bothsum76 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==76, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum76 state; no behaviour change, 910/911/229 guarded. Counters in census 2p344 60/60. Every pass kept.

- Phase2624 local: Fmtmismatch-bothsum76 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==76, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum76 state; no behaviour change, 910/911/229 guarded. Counters in census 2p344 72/72. Every pass kept.

- Phase2625 local: Notex-bothsum76 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==76, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum76 state; no behaviour change, 910/911/229 guarded. Counters in census 2p344 84/84. Every pass kept.

- Phase2626 local: Census 2p344 split before 91 diagnostic logging, NO IPA. Logging only census split 2p344 84 into 2p344 42/42 + 2p345 44/44, identical counters/order plus census2p344split2626 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p344 42/42 + 2p345 44/44. Every pass kept.

- Phase2627 local: Nonblit-bothsum76 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==76, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum76 state; no behaviour change, 910/911/229 guarded. Counters in census 2p345 56/56. Every pass kept.

- Phase2628 local: Blit-bothsum77 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==77, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum77 state; no behaviour change, 910/911/229 guarded. Counters in census 2p345 68/68. Every pass kept.

- Phase2629 local: Faulthold-bothsum77 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==77, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum77 state; no behaviour change, 910/911/229 guarded. Counters in census 2p345 80/80. Every pass kept.

- Phase2630 local: Census 2p345 split before 91 diagnostic logging, NO IPA. Logging only census split 2p345 80 into 2p345 40/40 + 2p346 42/42, identical counters/order plus census2p345split2630 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p345 40/40 + 2p346 42/42. Every pass kept.

- Phase2631 local: Tornskip-bothsum77 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==77, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum77 state; no behaviour change, 910/911/229 guarded. Counters in census 2p346 54/54. Every pass kept.

- Phase2632 local: Nowritehold-bothsum77 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==77, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum77 state; no behaviour change, 910/911/229 guarded. Counters in census 2p346 66/66. Every pass kept.

- Phase2633 local: Noenc-bothsum77 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==77, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum77 state; no behaviour change, 910/911/229 guarded. Counters in census 2p346 78/78. Every pass kept.

- Phase2634 local: Retry-bothsum77 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==77, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum77 state; no behaviour change, 910/911/229 guarded. Counters in census 2p346 90/90. Every pass kept.

- Phase2635 local: Census 2p346 split before 91 diagnostic logging, NO IPA. Logging only census split 2p346 90 into 2p346 44/44 + 2p347 48/48, identical counters/order plus census2p346split2635 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p346 44/44 + 2p347 48/48. Every pass kept.

- Phase2636 local: Nodrawable-bothsum77 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==77, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum77 state; no behaviour change, 910/911/229 guarded. Counters in census 2p347 60/60. Every pass kept.

- Phase2637 local: Fmtmismatch-bothsum77 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==77, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum77 state; no behaviour change, 910/911/229 guarded. Counters in census 2p347 72/72. Every pass kept.

- Phase2638 local: Notex-bothsum77 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==77, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum77 state; no behaviour change, 910/911/229 guarded. Counters in census 2p347 84/84. Every pass kept.

- Phase2639 local: Census 2p347 split before 91 diagnostic logging, NO IPA. Logging only census split 2p347 84 into 2p347 42/42 + 2p348 44/44, identical counters/order plus census2p347split2639 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p347 42/42 + 2p348 44/44. Every pass kept.

- Phase2640 local: Nonblit-bothsum77 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==77, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum77 state; no behaviour change, 910/911/229 guarded. Counters in census 2p348 56/56. Every pass kept.

- Phase2641 local: Blit-bothsum78 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==78, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum78 state; no behaviour change, 910/911/229 guarded. Counters in census 2p348 68/68. Every pass kept.

- Phase2642 local: Faulthold-bothsum78 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==78, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum78 state; no behaviour change, 910/911/229 guarded. Counters in census 2p348 80/80. Every pass kept.

- Phase2643 local: Census 2p348 split before 91 diagnostic logging, NO IPA. Logging only census split 2p348 80 into 2p348 40/40 + 2p349 42/42, identical counters/order plus census2p348split2643 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p348 40/40 + 2p349 42/42. Every pass kept.

- Phase2644 local: Tornskip-bothsum78 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==78, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum78 state; no behaviour change, 910/911/229 guarded. Counters in census 2p349 54/54. Every pass kept.

- Phase2645 local: Nowritehold-bothsum78 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==78, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum78 state; no behaviour change, 910/911/229 guarded. Counters in census 2p349 66/66. Every pass kept.

- Phase2646 local: Noenc-bothsum78 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==78, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum78 state; no behaviour change, 910/911/229 guarded. Counters in census 2p349 78/78. Every pass kept.

- Phase2647 local: Retry-bothsum78 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==78, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum78 state; no behaviour change, 910/911/229 guarded. Counters in census 2p349 90/90. Every pass kept.

- Phase2648 local: Census 2p349 split before 91 diagnostic logging, NO IPA. Logging only census split 2p349 90 into 2p349 44/44 + 2p350 48/48, identical counters/order plus census2p349split2648 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p349 44/44 + 2p350 48/48. Every pass kept.

- Phase2649 local: Nodrawable-bothsum78 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==78, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum78 state; no behaviour change, 910/911/229 guarded. Counters in census 2p350 60/60. Every pass kept.

- Phase2650 local: Fmtmismatch-bothsum78 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==78, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum78 state; no behaviour change, 910/911/229 guarded. Counters in census 2p350 72/72. Every pass kept.

- Phase2651 local: Notex-bothsum78 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==78, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum78 state; no behaviour change, 910/911/229 guarded. Counters in census 2p350 84/84. Every pass kept.

- Phase2652 local: Census 2p350 split before 91 diagnostic logging, NO IPA. Logging only census split 2p350 84 into 2p350 42/42 + 2p351 44/44, identical counters/order plus census2p350split2652 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p350 42/42 + 2p351 44/44. Every pass kept.

- Phase2653 local: Nonblit-bothsum78 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==78, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum78 state; no behaviour change, 910/911/229 guarded. Counters in census 2p351 56/56. Every pass kept.

- Phase2654 local: Blit-bothsum79 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==79, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum79 state; no behaviour change, 910/911/229 guarded. Counters in census 2p351 68/68. Every pass kept.

- Phase2655 local: Faulthold-bothsum79 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==79, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum79 state; no behaviour change, 910/911/229 guarded. Counters in census 2p351 80/80. Every pass kept.

- Phase2656 local: Census 2p351 split before 91 diagnostic logging, NO IPA. Logging only census split 2p351 80 into 2p351 40/40 + 2p352 42/42, identical counters/order plus census2p351split2656 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p351 40/40 + 2p352 42/42. Every pass kept.

- Phase2657 local: Tornskip-bothsum79 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==79, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum79 state; no behaviour change, 910/911/229 guarded. Counters in census 2p352 54/54. Every pass kept.

- Phase2658 local: Nowritehold-bothsum79 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==79, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum79 state; no behaviour change, 910/911/229 guarded. Counters in census 2p352 66/66. Every pass kept.

- Phase2659 local: Noenc-bothsum79 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==79, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum79 state; no behaviour change, 910/911/229 guarded. Counters in census 2p352 78/78. Every pass kept.

- Phase2660 local: Retry-bothsum79 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==79, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum79 state; no behaviour change, 910/911/229 guarded. Counters in census 2p352 90/90. Every pass kept.

- Phase2661 local: Census 2p352 split before 91 diagnostic logging, NO IPA. Logging only census split 2p352 90 into 2p352 44/44 + 2p353 48/48, identical counters/order plus census2p352split2661 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p352 44/44 + 2p353 48/48. Every pass kept.

- Phase2662 local: Nodrawable-bothsum79 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==79, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum79 state; no behaviour change, 910/911/229 guarded. Counters in census 2p353 60/60. Every pass kept.

- Phase2663 local: Fmtmismatch-bothsum79 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==79, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum79 state; no behaviour change, 910/911/229 guarded. Counters in census 2p353 72/72. Every pass kept.

- Phase2664 local: Notex-bothsum79 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==79, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum79 state; no behaviour change, 910/911/229 guarded. Counters in census 2p353 84/84. Every pass kept.

- Phase2665 local: Census 2p353 split before 91 diagnostic logging, NO IPA. Logging only census split 2p353 84 into 2p353 42/42 + 2p354 44/44, identical counters/order plus census2p353split2665 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p353 42/42 + 2p354 44/44. Every pass kept.

- Phase2666 local: Nonblit-bothsum79 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==79, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum79 state; no behaviour change, 910/911/229 guarded. Counters in census 2p354 56/56. Every pass kept.

- Phase2667 local: Blit-bothsum80 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==80, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum80 state; no behaviour change, 910/911/229 guarded. Counters in census 2p354 68/68. Every pass kept.

- Phase2668 local: Faulthold-bothsum80 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==80, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum80 state; no behaviour change, 910/911/229 guarded. Counters in census 2p354 80/80. Every pass kept.

- Phase2669 local: Census 2p354 split before 91 diagnostic logging, NO IPA. Logging only census split 2p354 80 into 2p354 40/40 + 2p355 42/42, identical counters/order plus census2p354split2669 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p354 40/40 + 2p355 42/42. Every pass kept.

- Phase2670 local: Tornskip-bothsum80 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==80, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum80 state; no behaviour change, 910/911/229 guarded. Counters in census 2p355 54/54. Every pass kept.

- Phase2671 local: Nowritehold-bothsum80 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==80, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum80 state; no behaviour change, 910/911/229 guarded. Counters in census 2p355 66/66. Every pass kept.

- Phase2672 local: Noenc-bothsum80 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==80, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum80 state; no behaviour change, 910/911/229 guarded. Counters in census 2p355 78/78. Every pass kept.

- Phase2673 local: Retry-bothsum80 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==80, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum80 state; no behaviour change, 910/911/229 guarded. Counters in census 2p355 90/90. Every pass kept.

- Phase2674 local: Census 2p355 split before 91 diagnostic logging, NO IPA. Logging only census split 2p355 90 into 2p355 44/44 + 2p356 48/48, identical counters/order plus census2p355split2674 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p355 44/44 + 2p356 48/48. Every pass kept.

- Phase2675 local: Nodrawable-bothsum80 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==80, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum80 state; no behaviour change, 910/911/229 guarded. Counters in census 2p356 60/60. Every pass kept.

- Phase2676 local: Fmtmismatch-bothsum80 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==80, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum80 state; no behaviour change, 910/911/229 guarded. Counters in census 2p356 72/72. Every pass kept.

- Phase2677 local: Notex-bothsum80 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==80, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum80 state; no behaviour change, 910/911/229 guarded. Counters in census 2p356 84/84. Every pass kept.

- Phase2678 local: Census 2p356 split before 91 diagnostic logging, NO IPA. Logging only census split 2p356 84 into 2p356 42/42 + 2p357 44/44, identical counters/order plus census2p356split2678 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p356 42/42 + 2p357 44/44. Every pass kept.

- Phase2679 local: Nonblit-bothsum80 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==80, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum80 state; no behaviour change, 910/911/229 guarded. Counters in census 2p357 56/56. Every pass kept.

- Phase2680 local: Blit-bothsum81 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==81, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum81 state; no behaviour change, 910/911/229 guarded. Counters in census 2p357 68/68. Every pass kept.

- Phase2681 local: Faulthold-bothsum81 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==81, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum81 state; no behaviour change, 910/911/229 guarded. Counters in census 2p357 80/80. Every pass kept.

- Phase2682 local: Census 2p357 split before 91 diagnostic logging, NO IPA. Logging only census split 2p357 80 into 2p357 40/40 + 2p358 42/42, identical counters/order plus census2p357split2682 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p357 40/40 + 2p358 42/42. Every pass kept.

- Phase2683 local: Tornskip-bothsum81 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==81, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum81 state; no behaviour change, 910/911/229 guarded. Counters in census 2p358 54/54. Every pass kept.

- Phase2684 local: Nowritehold-bothsum81 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==81, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum81 state; no behaviour change, 910/911/229 guarded. Counters in census 2p358 66/66. Every pass kept.

- Phase2685 local: Noenc-bothsum81 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==81, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum81 state; no behaviour change, 910/911/229 guarded. Counters in census 2p358 78/78. Every pass kept.

- Phase2686 local: Retry-bothsum81 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==81, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum81 state; no behaviour change, 910/911/229 guarded. Counters in census 2p358 90/90. Every pass kept.

- Phase2687 local: Census 2p358 split before 91 diagnostic logging, NO IPA. Logging only census split 2p358 90 into 2p358 44/44 + 2p359 48/48, identical counters/order plus census2p358split2687 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p358 44/44 + 2p359 48/48. Every pass kept.

- Phase2688 local: Nodrawable-bothsum81 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==81, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum81 state; no behaviour change, 910/911/229 guarded. Counters in census 2p359 60/60. Every pass kept.

- Phase2689 local: Fmtmismatch-bothsum81 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==81, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum81 state; no behaviour change, 910/911/229 guarded. Counters in census 2p359 72/72. Every pass kept.

- Phase2690 local: Notex-bothsum81 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==81, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum81 state; no behaviour change, 910/911/229 guarded. Counters in census 2p359 84/84. Every pass kept.

- Phase2691 local: Census 2p359 split before 91 diagnostic logging, NO IPA. Logging only census split 2p359 84 into 2p359 42/42 + 2p360 44/44, identical counters/order plus census2p359split2691 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p359 42/42 + 2p360 44/44. Every pass kept.

- Phase2692 local: Nonblit-bothsum81 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==81, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum81 state; no behaviour change, 910/911/229 guarded. Counters in census 2p360 56/56. Every pass kept.

- Phase2693 local: Blit-bothsum82 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==82, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum82 state; no behaviour change, 910/911/229 guarded. Counters in census 2p360 68/68. Every pass kept.

- Phase2694 local: Faulthold-bothsum82 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==82, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum82 state; no behaviour change, 910/911/229 guarded. Counters in census 2p360 80/80. Every pass kept.

- Phase2695 local: Census 2p360 split before 91 diagnostic logging, NO IPA. Logging only census split 2p360 80 into 2p360 40/40 + 2p361 42/42, identical counters/order plus census2p360split2695 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p360 40/40 + 2p361 42/42. Every pass kept.

- Phase2696 local: Tornskip-bothsum82 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==82, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum82 state; no behaviour change, 910/911/229 guarded. Counters in census 2p361 54/54. Every pass kept.

- Phase2697 local: Nowritehold-bothsum82 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==82, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum82 state; no behaviour change, 910/911/229 guarded. Counters in census 2p361 66/66. Every pass kept.

- Phase2698 local: Noenc-bothsum82 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==82, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum82 state; no behaviour change, 910/911/229 guarded. Counters in census 2p361 78/78. Every pass kept.

- Phase2699 local: Retry-bothsum82 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==82, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum82 state; no behaviour change, 910/911/229 guarded. Counters in census 2p361 90/90. Every pass kept.

- Phase2700 local: Census 2p361 split before 91 diagnostic logging, NO IPA. Logging only census split 2p361 90 into 2p361 44/44 + 2p362 48/48, identical counters/order plus census2p361split2700 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p361 44/44 + 2p362 48/48. Every pass kept.

- Phase2701 local: Nodrawable-bothsum82 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==82, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum82 state; no behaviour change, 910/911/229 guarded. Counters in census 2p362 60/60. Every pass kept.

- Phase2702 local: Fmtmismatch-bothsum82 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==82, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum82 state; no behaviour change, 910/911/229 guarded. Counters in census 2p362 72/72. Every pass kept.

- Phase2703 local: Notex-bothsum82 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==82, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum82 state; no behaviour change, 910/911/229 guarded. Counters in census 2p362 84/84. Every pass kept.

- Phase2704 local: Census 2p362 split before 91 diagnostic logging, NO IPA. Logging only census split 2p362 84 into 2p362 42/42 + 2p363 44/44, identical counters/order plus census2p362split2704 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p362 42/42 + 2p363 44/44. Every pass kept.

- Phase2705 local: Nonblit-bothsum82 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==82, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum82 state; no behaviour change, 910/911/229 guarded. Counters in census 2p363 56/56. Every pass kept.

- Phase2706 local: Blit-bothsum83 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==83, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum83 state; no behaviour change, 910/911/229 guarded. Counters in census 2p363 68/68. Every pass kept.

- Phase2707 local: Faulthold-bothsum83 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==83, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum83 state; no behaviour change, 910/911/229 guarded. Counters in census 2p363 80/80. Every pass kept.

- Phase2708 local: Census 2p363 split before 91 diagnostic logging, NO IPA. Logging only census split 2p363 80 into 2p363 40/40 + 2p364 42/42, identical counters/order plus census2p363split2708 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p363 40/40 + 2p364 42/42. Every pass kept.

- Phase2709 local: Tornskip-bothsum83 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==83, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum83 state; no behaviour change, 910/911/229 guarded. Counters in census 2p364 54/54. Every pass kept.

- Phase2710 local: Nowritehold-bothsum83 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==83, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum83 state; no behaviour change, 910/911/229 guarded. Counters in census 2p364 66/66. Every pass kept.

- Phase2711 local: Noenc-bothsum83 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==83, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum83 state; no behaviour change, 910/911/229 guarded. Counters in census 2p364 78/78. Every pass kept.

- Phase2712 local: Retry-bothsum83 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==83, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum83 state; no behaviour change, 910/911/229 guarded. Counters in census 2p364 90/90. Every pass kept.

- Phase2713 local: Census 2p364 split before 91 diagnostic logging, NO IPA. Logging only census split 2p364 90 into 2p364 44/44 + 2p365 48/48, identical counters/order plus census2p364split2713 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p364 44/44 + 2p365 48/48. Every pass kept.

- Phase2714 local: Nodrawable-bothsum83 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==83, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum83 state; no behaviour change, 910/911/229 guarded. Counters in census 2p365 60/60. Every pass kept.

- Phase2715 local: Fmtmismatch-bothsum83 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==83, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum83 state; no behaviour change, 910/911/229 guarded. Counters in census 2p365 72/72. Every pass kept.

- Phase2716 local: Notex-bothsum83 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==83, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum83 state; no behaviour change, 910/911/229 guarded. Counters in census 2p365 84/84. Every pass kept.

- Phase2717 local: Census 2p365 split before 91 diagnostic logging, NO IPA. Logging only census split 2p365 84 into 2p365 42/42 + 2p366 44/44, identical counters/order plus census2p365split2717 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p365 42/42 + 2p366 44/44. Every pass kept.

- Phase2718 local: Nonblit-bothsum83 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==83, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum83 state; no behaviour change, 910/911/229 guarded. Counters in census 2p366 56/56. Every pass kept.

- Phase2719 local: Blit-bothsum84 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==84, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum84 state; no behaviour change, 910/911/229 guarded. Counters in census 2p366 68/68. Every pass kept.

- Phase2720 local: Faulthold-bothsum84 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==84, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum84 state; no behaviour change, 910/911/229 guarded. Counters in census 2p366 80/80. Every pass kept.

- Phase2721 local: Census 2p366 split before 91 diagnostic logging, NO IPA. Logging only census split 2p366 80 into 2p366 40/40 + 2p367 42/42, identical counters/order plus census2p366split2721 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p366 40/40 + 2p367 42/42. Every pass kept.

- Phase2722 local: Tornskip-bothsum84 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==84, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum84 state; no behaviour change, 910/911/229 guarded. Counters in census 2p367 54/54. Every pass kept.

- Phase2723 local: Nowritehold-bothsum84 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==84, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum84 state; no behaviour change, 910/911/229 guarded. Counters in census 2p367 66/66. Every pass kept.

- Phase2724 local: Noenc-bothsum84 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==84, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum84 state; no behaviour change, 910/911/229 guarded. Counters in census 2p367 78/78. Every pass kept.

- Phase2725 local: Retry-bothsum84 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==84, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum84 state; no behaviour change, 910/911/229 guarded. Counters in census 2p367 90/90. Every pass kept.

- Phase2726 local: Census 2p367 split before 91 diagnostic logging, NO IPA. Logging only census split 2p367 90 into 2p367 44/44 + 2p368 48/48, identical counters/order plus census2p367split2726 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p367 44/44 + 2p368 48/48. Every pass kept.

- Phase2727 local: Nodrawable-bothsum84 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==84, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum84 state; no behaviour change, 910/911/229 guarded. Counters in census 2p368 60/60. Every pass kept.

- Phase2728 local: Fmtmismatch-bothsum84 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==84, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum84 state; no behaviour change, 910/911/229 guarded. Counters in census 2p368 72/72. Every pass kept.

- Phase2729 local: Notex-bothsum84 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==84, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum84 state; no behaviour change, 910/911/229 guarded. Counters in census 2p368 84/84. Every pass kept.

- Phase2730 local: Census 2p368 split before 91 diagnostic logging, NO IPA. Logging only census split 2p368 84 into 2p368 42/42 + 2p369 44/44, identical counters/order plus census2p368split2730 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p368 42/42 + 2p369 44/44. Every pass kept.

- Phase2731 local: Nonblit-bothsum84 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==84, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum84 state; no behaviour change, 910/911/229 guarded. Counters in census 2p369 56/56. Every pass kept.

- Phase2732 local: Blit-bothsum85 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==85, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum85 state; no behaviour change, 910/911/229 guarded. Counters in census 2p369 68/68. Every pass kept.

- Phase2733 local: Faulthold-bothsum85 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==85, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum85 state; no behaviour change, 910/911/229 guarded. Counters in census 2p369 80/80. Every pass kept.

- Phase2734 local: Census 2p369 split before 91 diagnostic logging, NO IPA. Logging only census split 2p369 80 into 2p369 40/40 + 2p370 42/42, identical counters/order plus census2p369split2734 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p369 40/40 + 2p370 42/42. Every pass kept.

- Phase2735 local: Tornskip-bothsum85 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==85, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum85 state; no behaviour change, 910/911/229 guarded. Counters in census 2p370 54/54. Every pass kept.

- Phase2736 local: Nowritehold-bothsum85 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==85, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum85 state; no behaviour change, 910/911/229 guarded. Counters in census 2p370 66/66. Every pass kept.

- Phase2737 local: Noenc-bothsum85 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==85, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum85 state; no behaviour change, 910/911/229 guarded. Counters in census 2p370 78/78. Every pass kept.

- Phase2738 local: Retry-bothsum85 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==85, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum85 state; no behaviour change, 910/911/229 guarded. Counters in census 2p370 90/90. Every pass kept.

- Phase2739 local: Census 2p370 split before 91 diagnostic logging, NO IPA. Logging only census split 2p370 90 into 2p370 44/44 + 2p371 48/48, identical counters/order plus census2p370split2739 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p370 44/44 + 2p371 48/48. Every pass kept.

- Phase2740 local: Nodrawable-bothsum85 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==85, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum85 state; no behaviour change, 910/911/229 guarded. Counters in census 2p371 60/60. Every pass kept.

- Phase2741 local: Fmtmismatch-bothsum85 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==85, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum85 state; no behaviour change, 910/911/229 guarded. Counters in census 2p371 72/72. Every pass kept.

- Phase2742 local: Notex-bothsum85 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==85, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum85 state; no behaviour change, 910/911/229 guarded. Counters in census 2p371 84/84. Every pass kept.

- Phase2743 local: Census 2p371 split before 91 diagnostic logging, NO IPA. Logging only census split 2p371 84 into 2p371 42/42 + 2p372 44/44, identical counters/order plus census2p371split2743 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p371 42/42 + 2p372 44/44. Every pass kept.

- Phase2744 local: Nonblit-bothsum85 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==85, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum85 state; no behaviour change, 910/911/229 guarded. Counters in census 2p372 56/56. Every pass kept.

- Phase2745 local: Blit-bothsum86 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==86, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum86 state; no behaviour change, 910/911/229 guarded. Counters in census 2p372 68/68. Every pass kept.

- Phase2746 local: Faulthold-bothsum86 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==86, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum86 state; no behaviour change, 910/911/229 guarded. Counters in census 2p372 80/80. Every pass kept.

- Phase2747 local: Census 2p372 split before 91 diagnostic logging, NO IPA. Logging only census split 2p372 80 into 2p372 40/40 + 2p373 42/42, identical counters/order plus census2p372split2747 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p372 40/40 + 2p373 42/42. Every pass kept.

- Phase2748 local: Tornskip-bothsum86 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==86, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum86 state; no behaviour change, 910/911/229 guarded. Counters in census 2p373 54/54. Every pass kept.

- Phase2749 local: Nowritehold-bothsum86 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==86, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum86 state; no behaviour change, 910/911/229 guarded. Counters in census 2p373 66/66. Every pass kept.

- Phase2750 local: Noenc-bothsum86 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==86, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum86 state; no behaviour change, 910/911/229 guarded. Counters in census 2p373 78/78. Every pass kept.

- Phase2751 local: Retry-bothsum86 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==86, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum86 state; no behaviour change, 910/911/229 guarded. Counters in census 2p373 90/90. Every pass kept.

- Phase2752 local: Census 2p373 split before 91 diagnostic logging, NO IPA. Logging only census split 2p373 90 into 2p373 44/44 + 2p374 48/48, identical counters/order plus census2p373split2752 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p373 44/44 + 2p374 48/48. Every pass kept.

- Phase2753 local: Nodrawable-bothsum86 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==86, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum86 state; no behaviour change, 910/911/229 guarded. Counters in census 2p374 60/60. Every pass kept.

- Phase2754 local: Fmtmismatch-bothsum86 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==86, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum86 state; no behaviour change, 910/911/229 guarded. Counters in census 2p374 72/72. Every pass kept.

- Phase2755 local: Notex-bothsum86 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==86, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum86 state; no behaviour change, 910/911/229 guarded. Counters in census 2p374 84/84. Every pass kept.

- Phase2756 local: Census 2p374 split before 91 diagnostic logging, NO IPA. Logging only census split 2p374 84 into 2p374 42/42 + 2p375 44/44, identical counters/order plus census2p374split2756 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p374 42/42 + 2p375 44/44. Every pass kept.

- Phase2757 local: Nonblit-bothsum86 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==86, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum86 state; no behaviour change, 910/911/229 guarded. Counters in census 2p375 56/56. Every pass kept.

- Phase2758 local: Blit-bothsum87 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==87, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum87 state; no behaviour change, 910/911/229 guarded. Counters in census 2p375 68/68. Every pass kept.

- Phase2759 local: Faulthold-bothsum87 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==87, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum87 state; no behaviour change, 910/911/229 guarded. Counters in census 2p375 80/80. Every pass kept.

- Phase2760 local: Census 2p375 split before 91 diagnostic logging, NO IPA. Logging only census split 2p375 80 into 2p375 40/40 + 2p376 42/42, identical counters/order plus census2p375split2760 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p375 40/40 + 2p376 42/42. Every pass kept.

- Phase2761 local: Tornskip-bothsum87 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==87, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum87 state; no behaviour change, 910/911/229 guarded. Counters in census 2p376 54/54. Every pass kept.

- Phase2762 local: Nowritehold-bothsum87 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==87, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum87 state; no behaviour change, 910/911/229 guarded. Counters in census 2p376 66/66. Every pass kept.

- Phase2763 local: Noenc-bothsum87 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==87, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum87 state; no behaviour change, 910/911/229 guarded. Counters in census 2p376 78/78. Every pass kept.

- Phase2764 local: Retry-bothsum87 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==87, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum87 state; no behaviour change, 910/911/229 guarded. Counters in census 2p376 90/90. Every pass kept.

- Phase2765 local: Census 2p376 split before 91 diagnostic logging, NO IPA. Logging only census split 2p376 90 into 2p376 44/44 + 2p377 48/48, identical counters/order plus census2p376split2765 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p376 44/44 + 2p377 48/48. Every pass kept.

- Phase2766 local: Nodrawable-bothsum87 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==87, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum87 state; no behaviour change, 910/911/229 guarded. Counters in census 2p377 60/60. Every pass kept.

- Phase2767 local: Fmtmismatch-bothsum87 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==87, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum87 state; no behaviour change, 910/911/229 guarded. Counters in census 2p377 72/72. Every pass kept.

- Phase2768 local: Notex-bothsum87 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==87, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum87 state; no behaviour change, 910/911/229 guarded. Counters in census 2p377 84/84. Every pass kept.

- Phase2769 local: Census 2p377 split before 91 diagnostic logging, NO IPA. Logging only census split 2p377 84 into 2p377 42/42 + 2p378 44/44, identical counters/order plus census2p377split2769 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p377 42/42 + 2p378 44/44. Every pass kept.

- Phase2770 local: Nonblit-bothsum87 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==87, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum87 state; no behaviour change, 910/911/229 guarded. Counters in census 2p378 56/56. Every pass kept.

- Phase2771 local: Blit-bothsum88 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==88, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum88 state; no behaviour change, 910/911/229 guarded. Counters in census 2p378 68/68. Every pass kept.

- Phase2772 local: Faulthold-bothsum88 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==88, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum88 state; no behaviour change, 910/911/229 guarded. Counters in census 2p378 80/80. Every pass kept.

- Phase2773 local: Census 2p378 split before 91 diagnostic logging, NO IPA. Logging only census split 2p378 80 into 2p378 40/40 + 2p379 42/42, identical counters/order plus census2p378split2773 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p378 40/40 + 2p379 42/42. Every pass kept.

- Phase2774 local: Tornskip-bothsum88 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==88, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum88 state; no behaviour change, 910/911/229 guarded. Counters in census 2p379 54/54. Every pass kept.

- Phase2775 local: Nowritehold-bothsum88 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==88, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum88 state; no behaviour change, 910/911/229 guarded. Counters in census 2p379 66/66. Every pass kept.

- Phase2776 local: Noenc-bothsum88 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==88, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum88 state; no behaviour change, 910/911/229 guarded. Counters in census 2p379 78/78. Every pass kept.

- Phase2777 local: Retry-bothsum88 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==88, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum88 state; no behaviour change, 910/911/229 guarded. Counters in census 2p379 90/90. Every pass kept.

- Phase2778 local: Census 2p379 split before 91 diagnostic logging, NO IPA. Logging only census split 2p379 90 into 2p379 44/44 + 2p380 48/48, identical counters/order plus census2p379split2778 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p379 44/44 + 2p380 48/48. Every pass kept.

- Phase2779 local: Nodrawable-bothsum88 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==88, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum88 state; no behaviour change, 910/911/229 guarded. Counters in census 2p380 60/60. Every pass kept.

- Phase2780 local: Fmtmismatch-bothsum88 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==88, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum88 state; no behaviour change, 910/911/229 guarded. Counters in census 2p380 72/72. Every pass kept.

- Phase2781 local: Notex-bothsum88 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==88, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum88 state; no behaviour change, 910/911/229 guarded. Counters in census 2p380 84/84. Every pass kept.

- Phase2782 local: Census 2p380 split before 91 diagnostic logging, NO IPA. Logging only census split 2p380 84 into 2p380 42/42 + 2p381 44/44, identical counters/order plus census2p380split2782 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p380 42/42 + 2p381 44/44. Every pass kept.

- Phase2783 local: Nonblit-bothsum88 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==88, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum88 state; no behaviour change, 910/911/229 guarded. Counters in census 2p381 56/56. Every pass kept.

- Phase2784 local: Blit-bothsum89 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==89, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum89 state; no behaviour change, 910/911/229 guarded. Counters in census 2p381 68/68. Every pass kept.

- Phase2785 local: Faulthold-bothsum89 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==89, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum89 state; no behaviour change, 910/911/229 guarded. Counters in census 2p381 80/80. Every pass kept.

- Phase2786 local: Census 2p381 split before 91 diagnostic logging, NO IPA. Logging only census split 2p381 80 into 2p381 40/40 + 2p382 42/42, identical counters/order plus census2p381split2786 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p381 40/40 + 2p382 42/42. Every pass kept.

- Phase2787 local: Tornskip-bothsum89 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==89, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum89 state; no behaviour change, 910/911/229 guarded. Counters in census 2p382 54/54. Every pass kept.

- Phase2788 local: Nowritehold-bothsum89 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==89, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum89 state; no behaviour change, 910/911/229 guarded. Counters in census 2p382 66/66. Every pass kept.

- Phase2789 local: Noenc-bothsum89 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==89, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum89 state; no behaviour change, 910/911/229 guarded. Counters in census 2p382 78/78. Every pass kept.

- Phase2790 local: Retry-bothsum89 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==89, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum89 state; no behaviour change, 910/911/229 guarded. Counters in census 2p382 90/90. Every pass kept.

- Phase2791 local: Census 2p382 split before 91 diagnostic logging, NO IPA. Logging only census split 2p382 90 into 2p382 44/44 + 2p383 48/48, identical counters/order plus census2p382split2791 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p382 44/44 + 2p383 48/48. Every pass kept.

- Phase2792 local: Nodrawable-bothsum89 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==89, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum89 state; no behaviour change, 910/911/229 guarded. Counters in census 2p383 60/60. Every pass kept.

- Phase2793 local: Fmtmismatch-bothsum89 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==89, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum89 state; no behaviour change, 910/911/229 guarded. Counters in census 2p383 72/72. Every pass kept.

- Phase2794 local: Notex-bothsum89 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==89, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum89 state; no behaviour change, 910/911/229 guarded. Counters in census 2p383 84/84. Every pass kept.

- Phase2795 local: Census 2p383 split before 91 diagnostic logging, NO IPA. Logging only census split 2p383 84 into 2p383 42/42 + 2p384 44/44, identical counters/order plus census2p383split2795 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p383 42/42 + 2p384 44/44. Every pass kept.

- Phase2796 local: Nonblit-bothsum89 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==89, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum89 state; no behaviour change, 910/911/229 guarded. Counters in census 2p384 56/56. Every pass kept.

- Phase2797 local: Blit-bothsum90 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==90, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum90 state; no behaviour change, 910/911/229 guarded. Counters in census 2p384 68/68. Every pass kept.

- Phase2798 local: Faulthold-bothsum90 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==90, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum90 state; no behaviour change, 910/911/229 guarded. Counters in census 2p384 80/80. Every pass kept.

- Phase2799 local: Census 2p384 split before 91 diagnostic logging, NO IPA. Logging only census split 2p384 80 into 2p384 40/40 + 2p385 42/42, identical counters/order plus census2p384split2799 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p384 40/40 + 2p385 42/42. Every pass kept.

- Phase2800 local: Tornskip-bothsum90 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==90, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum90 state; no behaviour change, 910/911/229 guarded. Counters in census 2p385 54/54. Every pass kept.

- Phase2801 local: Nowritehold-bothsum90 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==90, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum90 state; no behaviour change, 910/911/229 guarded. Counters in census 2p385 66/66. Every pass kept.

- Phase2802 local: Noenc-bothsum90 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==90, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum90 state; no behaviour change, 910/911/229 guarded. Counters in census 2p385 78/78. Every pass kept.

- Phase2803 local: Retry-bothsum90 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==90, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum90 state; no behaviour change, 910/911/229 guarded. Counters in census 2p385 90/90. Every pass kept.

- Phase2804 local: Census 2p385 split before 91 diagnostic logging, NO IPA. Logging only census split 2p385 90 into 2p385 44/44 + 2p386 48/48, identical counters/order plus census2p385split2804 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p385 44/44 + 2p386 48/48. Every pass kept.

- Phase2805 local: Nodrawable-bothsum90 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==90, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum90 state; no behaviour change, 910/911/229 guarded. Counters in census 2p386 60/60. Every pass kept.

- Phase2806 local: Fmtmismatch-bothsum90 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==90, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum90 state; no behaviour change, 910/911/229 guarded. Counters in census 2p386 72/72. Every pass kept.

- Phase2807 local: Notex-bothsum90 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==90, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum90 state; no behaviour change, 910/911/229 guarded. Counters in census 2p386 84/84. Every pass kept.

- Phase2808 local: Census 2p386 split before 91 diagnostic logging, NO IPA. Logging only census split 2p386 84 into 2p386 42/42 + 2p387 44/44, identical counters/order plus census2p386split2808 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p386 42/42 + 2p387 44/44. Every pass kept.

- Phase2809 local: Nonblit-bothsum90 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==90, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum90 state; no behaviour change, 910/911/229 guarded. Counters in census 2p387 56/56. Every pass kept.

- Phase2810 local: Blit-bothsum91 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==91, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum91 state; no behaviour change, 910/911/229 guarded. Counters in census 2p387 68/68. Every pass kept.

- Phase2811 local: Faulthold-bothsum91 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==91, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum91 state; no behaviour change, 910/911/229 guarded. Counters in census 2p387 80/80. Every pass kept.

- Phase2812 local: Census 2p387 split before 91 diagnostic logging, NO IPA. Logging only census split 2p387 80 into 2p387 40/40 + 2p388 42/42, identical counters/order plus census2p387split2812 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p387 40/40 + 2p388 42/42. Every pass kept.

- Phase2813 local: Tornskip-bothsum91 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==91, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum91 state; no behaviour change, 910/911/229 guarded. Counters in census 2p388 54/54. Every pass kept.

- Phase2814 local: Nowritehold-bothsum91 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==91, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum91 state; no behaviour change, 910/911/229 guarded. Counters in census 2p388 66/66. Every pass kept.

- Phase2815 local: Noenc-bothsum91 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==91, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum91 state; no behaviour change, 910/911/229 guarded. Counters in census 2p388 78/78. Every pass kept.

- Phase2816 local: Retry-bothsum91 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==91, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum91 state; no behaviour change, 910/911/229 guarded. Counters in census 2p388 90/90. Every pass kept.

- Phase2817 local: Census 2p388 split before 91 diagnostic logging, NO IPA. Logging only census split 2p388 90 into 2p388 44/44 + 2p389 48/48, identical counters/order plus census2p388split2817 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p388 44/44 + 2p389 48/48. Every pass kept.

- Phase2818 local: Nodrawable-bothsum91 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==91, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum91 state; no behaviour change, 910/911/229 guarded. Counters in census 2p389 60/60. Every pass kept.

- Phase2819 local: Fmtmismatch-bothsum91 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==91, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum91 state; no behaviour change, 910/911/229 guarded. Counters in census 2p389 72/72. Every pass kept.

- Phase2820 local: Notex-bothsum91 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==91, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum91 state; no behaviour change, 910/911/229 guarded. Counters in census 2p389 84/84. Every pass kept.

- Phase2821 local: Census 2p389 split before 91 diagnostic logging, NO IPA. Logging only census split 2p389 84 into 2p389 42/42 + 2p390 44/44, identical counters/order plus census2p389split2821 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p389 42/42 + 2p390 44/44. Every pass kept.

- Phase2822 local: Nonblit-bothsum91 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==91, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum91 state; no behaviour change, 910/911/229 guarded. Counters in census 2p390 56/56. Every pass kept.

- Phase2823 local: Blit-bothsum92 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==92, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum92 state; no behaviour change, 910/911/229 guarded. Counters in census 2p390 68/68. Every pass kept.

- Phase2824 local: Faulthold-bothsum92 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==92, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum92 state; no behaviour change, 910/911/229 guarded. Counters in census 2p390 80/80. Every pass kept.

- Phase2825 local: Census 2p390 split before 91 diagnostic logging, NO IPA. Logging only census split 2p390 80 into 2p390 40/40 + 2p391 42/42, identical counters/order plus census2p390split2825 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p390 40/40 + 2p391 42/42. Every pass kept.

- Phase2826 local: Tornskip-bothsum92 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==92, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum92 state; no behaviour change, 910/911/229 guarded. Counters in census 2p391 54/54. Every pass kept.

- Phase2827 local: Nowritehold-bothsum92 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==92, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum92 state; no behaviour change, 910/911/229 guarded. Counters in census 2p391 66/66. Every pass kept.

- Phase2828 local: Noenc-bothsum92 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==92, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum92 state; no behaviour change, 910/911/229 guarded. Counters in census 2p391 78/78. Every pass kept.

- Phase2829 local: Retry-bothsum92 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==92, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum92 state; no behaviour change, 910/911/229 guarded. Counters in census 2p391 90/90. Every pass kept.

- Phase2830 local: Census 2p391 split before 91 diagnostic logging, NO IPA. Logging only census split 2p391 90 into 2p391 44/44 + 2p392 48/48, identical counters/order plus census2p391split2830 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p391 44/44 + 2p392 48/48. Every pass kept.

- Phase2831 local: Nodrawable-bothsum92 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==92, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum92 state; no behaviour change, 910/911/229 guarded. Counters in census 2p392 60/60. Every pass kept.

- Phase2832 local: Fmtmismatch-bothsum92 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==92, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum92 state; no behaviour change, 910/911/229 guarded. Counters in census 2p392 72/72. Every pass kept.

- Phase2833 local: Notex-bothsum92 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==92, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum92 state; no behaviour change, 910/911/229 guarded. Counters in census 2p392 84/84. Every pass kept.

- Phase2834 local: Census 2p392 split before 91 diagnostic logging, NO IPA. Logging only census split 2p392 84 into 2p392 42/42 + 2p393 44/44, identical counters/order plus census2p392split2834 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p392 42/42 + 2p393 44/44. Every pass kept.

- Phase2835 local: Nonblit-bothsum92 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==92, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum92 state; no behaviour change, 910/911/229 guarded. Counters in census 2p393 56/56. Every pass kept.

- Phase2836 local: Blit-bothsum93 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==93, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum93 state; no behaviour change, 910/911/229 guarded. Counters in census 2p393 68/68. Every pass kept.

- Phase2837 local: Faulthold-bothsum93 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==93, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum93 state; no behaviour change, 910/911/229 guarded. Counters in census 2p393 80/80. Every pass kept.

- Phase2838 local: Census 2p393 split before 91 diagnostic logging, NO IPA. Logging only census split 2p393 80 into 2p393 40/40 + 2p394 42/42, identical counters/order plus census2p393split2838 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p393 40/40 + 2p394 42/42. Every pass kept.

- Phase2839 local: Tornskip-bothsum93 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==93, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum93 state; no behaviour change, 910/911/229 guarded. Counters in census 2p394 54/54. Every pass kept.

- Phase2840 local: Nowritehold-bothsum93 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==93, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum93 state; no behaviour change, 910/911/229 guarded. Counters in census 2p394 66/66. Every pass kept.

- Phase2841 local: Noenc-bothsum93 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==93, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum93 state; no behaviour change, 910/911/229 guarded. Counters in census 2p394 78/78. Every pass kept.

- Phase2842 local: Retry-bothsum93 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==93, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum93 state; no behaviour change, 910/911/229 guarded. Counters in census 2p394 90/90. Every pass kept.

- Phase2843 local: Census 2p394 split before 91 diagnostic logging, NO IPA. Logging only census split 2p394 90 into 2p394 44/44 + 2p395 48/48, identical counters/order plus census2p394split2843 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p394 44/44 + 2p395 48/48. Every pass kept.

- Phase2844 local: Nodrawable-bothsum93 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==93, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum93 state; no behaviour change, 910/911/229 guarded. Counters in census 2p395 60/60. Every pass kept.

- Phase2845 local: Fmtmismatch-bothsum93 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==93, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum93 state; no behaviour change, 910/911/229 guarded. Counters in census 2p395 72/72. Every pass kept.

- Phase2846 local: Notex-bothsum93 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==93, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum93 state; no behaviour change, 910/911/229 guarded. Counters in census 2p395 84/84. Every pass kept.

- Phase2847 local: Census 2p395 split before 91 diagnostic logging, NO IPA. Logging only census split 2p395 84 into 2p395 42/42 + 2p396 44/44, identical counters/order plus census2p395split2847 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p395 42/42 + 2p396 44/44. Every pass kept.

- Phase2848 local: Nonblit-bothsum93 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==93, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum93 state; no behaviour change, 910/911/229 guarded. Counters in census 2p396 56/56. Every pass kept.

- Phase2849 local: Blit-bothsum94 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==94, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum94 state; no behaviour change, 910/911/229 guarded. Counters in census 2p396 68/68. Every pass kept.

- Phase2850 local: Faulthold-bothsum94 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==94, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum94 state; no behaviour change, 910/911/229 guarded. Counters in census 2p396 80/80. Every pass kept.

- Phase2851 local: Census 2p396 split before 91 diagnostic logging, NO IPA. Logging only census split 2p396 80 into 2p396 40/40 + 2p397 42/42, identical counters/order plus census2p396split2851 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p396 40/40 + 2p397 42/42. Every pass kept.

- Phase2852 local: Tornskip-bothsum94 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==94, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum94 state; no behaviour change, 910/911/229 guarded. Counters in census 2p397 54/54. Every pass kept.

- Phase2853 local: Nowritehold-bothsum94 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==94, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum94 state; no behaviour change, 910/911/229 guarded. Counters in census 2p397 66/66. Every pass kept.

- Phase2854 local: Noenc-bothsum94 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==94, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum94 state; no behaviour change, 910/911/229 guarded. Counters in census 2p397 78/78. Every pass kept.

- Phase2855 local: Retry-bothsum94 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==94, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum94 state; no behaviour change, 910/911/229 guarded. Counters in census 2p397 90/90. Every pass kept.

- Phase2856 local: Census 2p397 split before 91 diagnostic logging, NO IPA. Logging only census split 2p397 90 into 2p397 44/44 + 2p398 48/48, identical counters/order plus census2p397split2856 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p397 44/44 + 2p398 48/48. Every pass kept.

- Phase2857 local: Nodrawable-bothsum94 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==94, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum94 state; no behaviour change, 910/911/229 guarded. Counters in census 2p398 60/60. Every pass kept.

- Phase2858 local: Fmtmismatch-bothsum94 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==94, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum94 state; no behaviour change, 910/911/229 guarded. Counters in census 2p398 72/72. Every pass kept.

- Phase2859 local: Notex-bothsum94 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==94, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum94 state; no behaviour change, 910/911/229 guarded. Counters in census 2p398 84/84. Every pass kept.

- Phase2860 local: Census 2p398 split before 91 diagnostic logging, NO IPA. Logging only census split 2p398 84 into 2p398 42/42 + 2p399 44/44, identical counters/order plus census2p398split2860 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p398 42/42 + 2p399 44/44. Every pass kept.

- Phase2861 local: Nonblit-bothsum94 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==94, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum94 state; no behaviour change, 910/911/229 guarded. Counters in census 2p399 56/56. Every pass kept.

- Phase2862 local: Blit-bothsum95 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==95, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum95 state; no behaviour change, 910/911/229 guarded. Counters in census 2p399 68/68. Every pass kept.

- Phase2863 local: Faulthold-bothsum95 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==95, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum95 state; no behaviour change, 910/911/229 guarded. Counters in census 2p399 80/80. Every pass kept.

- Phase2864 local: Census 2p399 split before 91 diagnostic logging, NO IPA. Logging only census split 2p399 80 into 2p399 40/40 + 2p400 42/42, identical counters/order plus census2p399split2864 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p399 40/40 + 2p400 42/42. Every pass kept.

- Phase2865 local: Tornskip-bothsum95 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==95, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum95 state; no behaviour change, 910/911/229 guarded. Counters in census 2p400 54/54. Every pass kept.

- Phase2866 local: Nowritehold-bothsum95 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==95, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum95 state; no behaviour change, 910/911/229 guarded. Counters in census 2p400 66/66. Every pass kept.

- Phase2867 local: Noenc-bothsum95 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==95, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum95 state; no behaviour change, 910/911/229 guarded. Counters in census 2p400 78/78. Every pass kept.

- Phase2868 local: Retry-bothsum95 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==95, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum95 state; no behaviour change, 910/911/229 guarded. Counters in census 2p400 90/90. Every pass kept.

- Phase2869 local: Census 2p400 split before 91 diagnostic logging, NO IPA. Logging only census split 2p400 90 into 2p400 44/44 + 2p401 48/48, identical counters/order plus census2p400split2869 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p400 44/44 + 2p401 48/48. Every pass kept.

- Phase2870 local: Nodrawable-bothsum95 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==95, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum95 state; no behaviour change, 910/911/229 guarded. Counters in census 2p401 60/60. Every pass kept.

- Phase2871 local: Fmtmismatch-bothsum95 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==95, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum95 state; no behaviour change, 910/911/229 guarded. Counters in census 2p401 72/72. Every pass kept.

- Phase2872 local: Notex-bothsum95 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==95, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum95 state; no behaviour change, 910/911/229 guarded. Counters in census 2p401 84/84. Every pass kept.

- Phase2873 local: Census 2p401 split before 91 diagnostic logging, NO IPA. Logging only census split 2p401 84 into 2p401 42/42 + 2p402 44/44, identical counters/order plus census2p401split2873 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p401 42/42 + 2p402 44/44. Every pass kept.

- Phase2874 local: Nonblit-bothsum95 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==95, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum95 state; no behaviour change, 910/911/229 guarded. Counters in census 2p402 56/56. Every pass kept.

- Phase2875 local: Blit-bothsum96 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==96, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum96 state; no behaviour change, 910/911/229 guarded. Counters in census 2p402 68/68. Every pass kept.

- Phase2876 local: Faulthold-bothsum96 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==96, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum96 state; no behaviour change, 910/911/229 guarded. Counters in census 2p402 80/80. Every pass kept.

- Phase2877 local: Census 2p402 split before 91 diagnostic logging, NO IPA. Logging only census split 2p402 80 into 2p402 40/40 + 2p403 42/42, identical counters/order plus census2p402split2877 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p402 40/40 + 2p403 42/42. Every pass kept.

- Phase2878 local: Tornskip-bothsum96 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==96, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum96 state; no behaviour change, 910/911/229 guarded. Counters in census 2p403 54/54. Every pass kept.

- Phase2879 local: Nowritehold-bothsum96 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==96, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum96 state; no behaviour change, 910/911/229 guarded. Counters in census 2p403 66/66. Every pass kept.

- Phase2880 local: Noenc-bothsum96 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==96, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum96 state; no behaviour change, 910/911/229 guarded. Counters in census 2p403 78/78. Every pass kept.

- Phase2881 local: Retry-bothsum96 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==96, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum96 state; no behaviour change, 910/911/229 guarded. Counters in census 2p403 90/90. Every pass kept.

- Phase2882 local: Census 2p403 split before 91 diagnostic logging, NO IPA. Logging only census split 2p403 90 into 2p403 44/44 + 2p404 48/48, identical counters/order plus census2p403split2882 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p403 44/44 + 2p404 48/48. Every pass kept.

- Phase2883 local: Nodrawable-bothsum96 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==96, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum96 state; no behaviour change, 910/911/229 guarded. Counters in census 2p404 60/60. Every pass kept.

- Phase2884 local: Fmtmismatch-bothsum96 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==96, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum96 state; no behaviour change, 910/911/229 guarded. Counters in census 2p404 72/72. Every pass kept.

- Phase2885 local: Notex-bothsum96 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==96, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum96 state; no behaviour change, 910/911/229 guarded. Counters in census 2p404 84/84. Every pass kept.

- Phase2886 local: Census 2p404 split before 91 diagnostic logging, NO IPA. Logging only census split 2p404 84 into 2p404 42/42 + 2p405 44/44, identical counters/order plus census2p404split2886 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p404 42/42 + 2p405 44/44. Every pass kept.

- Phase2887 local: Nonblit-bothsum96 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==96, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum96 state; no behaviour change, 910/911/229 guarded. Counters in census 2p405 56/56. Every pass kept.

- Phase2888 local: Blit-bothsum97 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==97, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum97 state; no behaviour change, 910/911/229 guarded. Counters in census 2p405 68/68. Every pass kept.

- Phase2889 local: Faulthold-bothsum97 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==97, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum97 state; no behaviour change, 910/911/229 guarded. Counters in census 2p405 80/80. Every pass kept.

- Phase2890 local: Census 2p405 split before 91 diagnostic logging, NO IPA. Logging only census split 2p405 80 into 2p405 40/40 + 2p406 42/42, identical counters/order plus census2p405split2890 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p405 40/40 + 2p406 42/42. Every pass kept.

- Phase2891 local: Tornskip-bothsum97 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==97, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum97 state; no behaviour change, 910/911/229 guarded. Counters in census 2p406 54/54. Every pass kept.

- Phase2892 local: Nowritehold-bothsum97 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==97, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum97 state; no behaviour change, 910/911/229 guarded. Counters in census 2p406 66/66. Every pass kept.

- Phase2893 local: Noenc-bothsum97 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==97, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum97 state; no behaviour change, 910/911/229 guarded. Counters in census 2p406 78/78. Every pass kept.

- Phase2894 local: Retry-bothsum97 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==97, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum97 state; no behaviour change, 910/911/229 guarded. Counters in census 2p406 90/90. Every pass kept.

- Phase2895 local: Census 2p406 split before 91 diagnostic logging, NO IPA. Logging only census split 2p406 90 into 2p406 44/44 + 2p407 48/48, identical counters/order plus census2p406split2895 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p406 44/44 + 2p407 48/48. Every pass kept.

- Phase2896 local: Nodrawable-bothsum97 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==97, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum97 state; no behaviour change, 910/911/229 guarded. Counters in census 2p407 60/60. Every pass kept.

- Phase2897 local: Fmtmismatch-bothsum97 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==97, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum97 state; no behaviour change, 910/911/229 guarded. Counters in census 2p407 72/72. Every pass kept.

- Phase2898 local: Notex-bothsum97 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==97, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum97 state; no behaviour change, 910/911/229 guarded. Counters in census 2p407 84/84. Every pass kept.

- Phase2899 local: Census 2p407 split before 91 diagnostic logging, NO IPA. Logging only census split 2p407 84 into 2p407 42/42 + 2p408 44/44, identical counters/order plus census2p407split2899 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p407 42/42 + 2p408 44/44. Every pass kept.

- Phase2900 local: Nonblit-bothsum97 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==97, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum97 state; no behaviour change, 910/911/229 guarded. Counters in census 2p408 56/56. Every pass kept.

- Phase2901 local: Blit-bothsum98 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==98, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum98 state; no behaviour change, 910/911/229 guarded. Counters in census 2p408 68/68. Every pass kept.

- Phase2902 local: Faulthold-bothsum98 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==98, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum98 state; no behaviour change, 910/911/229 guarded. Counters in census 2p408 80/80. Every pass kept.

- Phase2903 local: Census 2p408 split before 91 diagnostic logging, NO IPA. Logging only census split 2p408 80 into 2p408 40/40 + 2p409 42/42, identical counters/order plus census2p408split2903 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p408 40/40 + 2p409 42/42. Every pass kept.

- Phase2904 local: Tornskip-bothsum98 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==98, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum98 state; no behaviour change, 910/911/229 guarded. Counters in census 2p409 54/54. Every pass kept.

- Phase2905 local: Nowritehold-bothsum98 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==98, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum98 state; no behaviour change, 910/911/229 guarded. Counters in census 2p409 66/66. Every pass kept.

- Phase2906 local: Noenc-bothsum98 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==98, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum98 state; no behaviour change, 910/911/229 guarded. Counters in census 2p409 78/78. Every pass kept.

- Phase2907 local: Retry-bothsum98 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==98, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum98 state; no behaviour change, 910/911/229 guarded. Counters in census 2p409 90/90. Every pass kept.

- Phase2908 local: Census 2p409 split before 91 diagnostic logging, NO IPA. Logging only census split 2p409 90 into 2p409 44/44 + 2p410 48/48, identical counters/order plus census2p409split2908 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p409 44/44 + 2p410 48/48. Every pass kept.

- Phase2909 local: Nodrawable-bothsum98 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==98, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum98 state; no behaviour change, 910/911/229 guarded. Counters in census 2p410 60/60. Every pass kept.

- Phase2910 local: Fmtmismatch-bothsum98 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==98, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum98 state; no behaviour change, 910/911/229 guarded. Counters in census 2p410 72/72. Every pass kept.

- Phase2911 local: Notex-bothsum98 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==98, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum98 state; no behaviour change, 910/911/229 guarded. Counters in census 2p410 84/84. Every pass kept.

- Phase2912 local: Census 2p410 split before 91 diagnostic logging, NO IPA. Logging only census split 2p410 84 into 2p410 42/42 + 2p411 44/44, identical counters/order plus census2p410split2912 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p410 42/42 + 2p411 44/44. Every pass kept.

- Phase2913 local: Nonblit-bothsum98 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==98, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum98 state; no behaviour change, 910/911/229 guarded. Counters in census 2p411 56/56. Every pass kept.

- Phase2914 local: Blit-bothsum99 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==99, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum99 state; no behaviour change, 910/911/229 guarded. Counters in census 2p411 68/68. Every pass kept.

- Phase2915 local: Faulthold-bothsum99 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==99, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum99 state; no behaviour change, 910/911/229 guarded. Counters in census 2p411 80/80. Every pass kept.

- Phase2916 local: Census 2p411 split before 91 diagnostic logging, NO IPA. Logging only census split 2p411 80 into 2p411 40/40 + 2p412 42/42, identical counters/order plus census2p411split2916 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p411 40/40 + 2p412 42/42. Every pass kept.

- Phase2917 local: Tornskip-bothsum99 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==99, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum99 state; no behaviour change, 910/911/229 guarded. Counters in census 2p412 54/54. Every pass kept.

- Phase2918 local: Nowritehold-bothsum99 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==99, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum99 state; no behaviour change, 910/911/229 guarded. Counters in census 2p412 66/66. Every pass kept.

- Phase2919 local: Noenc-bothsum99 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==99, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum99 state; no behaviour change, 910/911/229 guarded. Counters in census 2p412 78/78. Every pass kept.

- Phase2920 local: Retry-bothsum99 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==99, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum99 state; no behaviour change, 910/911/229 guarded. Counters in census 2p412 90/90. Every pass kept.

- Phase2921 local: Census 2p412 split before 91 diagnostic logging, NO IPA. Logging only census split 2p412 90 into 2p412 44/44 + 2p413 48/48, identical counters/order plus census2p412split2921 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p412 44/44 + 2p413 48/48. Every pass kept.

- Phase2922 local: Nodrawable-bothsum99 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==99, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum99 state; no behaviour change, 910/911/229 guarded. Counters in census 2p413 60/60. Every pass kept.

- Phase2923 local: Fmtmismatch-bothsum99 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==99, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum99 state; no behaviour change, 910/911/229 guarded. Counters in census 2p413 72/72. Every pass kept.

- Phase2924 local: Notex-bothsum99 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==99, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum99 state; no behaviour change, 910/911/229 guarded. Counters in census 2p413 84/84. Every pass kept.

- Phase2925 local: Census 2p413 split before 91 diagnostic logging, NO IPA. Logging only census split 2p413 84 into 2p413 42/42 + 2p414 44/44, identical counters/order plus census2p413split2925 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p413 42/42 + 2p414 44/44. Every pass kept.

- Phase2926 local: Nonblit-bothsum99 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==99, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum99 state; no behaviour change, 910/911/229 guarded. Counters in census 2p414 56/56. Every pass kept.

- Phase2927 local: Blit-bothsum100 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==100, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum100 state; no behaviour change, 910/911/229 guarded. Counters in census 2p414 68/68. Every pass kept.

- Phase2928 local: Faulthold-bothsum100 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==100, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum100 state; no behaviour change, 910/911/229 guarded. Counters in census 2p414 80/80. Every pass kept.

- Phase2929 local: Census 2p414 split before 91 diagnostic logging, NO IPA. Logging only census split 2p414 80 into 2p414 40/40 + 2p415 42/42, identical counters/order plus census2p414split2929 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p414 40/40 + 2p415 42/42. Every pass kept.

- Phase2930 local: Tornskip-bothsum100 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==100, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum100 state; no behaviour change, 910/911/229 guarded. Counters in census 2p415 54/54. Every pass kept.

- Phase2931 local: Nowritehold-bothsum100 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==100, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum100 state; no behaviour change, 910/911/229 guarded. Counters in census 2p415 66/66. Every pass kept.

- Phase2932 local: Noenc-bothsum100 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==100, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum100 state; no behaviour change, 910/911/229 guarded. Counters in census 2p415 78/78. Every pass kept.

- Phase2933 local: Retry-bothsum100 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==100, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum100 state; no behaviour change, 910/911/229 guarded. Counters in census 2p415 90/90. Every pass kept.

- Phase2934 local: Census 2p415 split before 91 diagnostic logging, NO IPA. Logging only census split 2p415 90 into 2p415 44/44 + 2p416 48/48, identical counters/order plus census2p415split2934 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p415 44/44 + 2p416 48/48. Every pass kept.

- Phase2935 local: Nodrawable-bothsum100 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==100, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum100 state; no behaviour change, 910/911/229 guarded. Counters in census 2p416 60/60. Every pass kept.

- Phase2936 local: Fmtmismatch-bothsum100 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==100, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum100 state; no behaviour change, 910/911/229 guarded. Counters in census 2p416 72/72. Every pass kept.

- Phase2937 local: Notex-bothsum100 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==100, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum100 state; no behaviour change, 910/911/229 guarded. Counters in census 2p416 84/84. Every pass kept.

- Phase2938 local: Census 2p416 split before 91 diagnostic logging, NO IPA. Logging only census split 2p416 84 into 2p416 42/42 + 2p417 44/44, identical counters/order plus census2p416split2938 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p416 42/42 + 2p417 44/44. Every pass kept.

- Phase2939 local: Nonblit-bothsum100 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==100, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum100 state; no behaviour change, 910/911/229 guarded. Counters in census 2p417 56/56. Every pass kept.

- Phase2940 local: Blit-bothsum101 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==101, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum101 state; no behaviour change, 910/911/229 guarded. Counters in census 2p417 68/68. Every pass kept.

- Phase2941 local: Faulthold-bothsum101 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==101, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum101 state; no behaviour change, 910/911/229 guarded. Counters in census 2p417 80/80. Every pass kept.

- Phase2942 local: Census 2p417 split before 91 diagnostic logging, NO IPA. Logging only census split 2p417 80 into 2p417 40/40 + 2p418 42/42, identical counters/order plus census2p417split2942 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p417 40/40 + 2p418 42/42. Every pass kept.

- Phase2943 local: Tornskip-bothsum101 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==101, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum101 state; no behaviour change, 910/911/229 guarded. Counters in census 2p418 54/54. Every pass kept.

- Phase2944 local: Nowritehold-bothsum101 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==101, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum101 state; no behaviour change, 910/911/229 guarded. Counters in census 2p418 66/66. Every pass kept.

- Phase2945 local: Noenc-bothsum101 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==101, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum101 state; no behaviour change, 910/911/229 guarded. Counters in census 2p418 78/78. Every pass kept.

- Phase2946 local: Retry-bothsum101 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==101, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum101 state; no behaviour change, 910/911/229 guarded. Counters in census 2p418 90/90. Every pass kept.

- Phase2947 local: Census 2p418 split before 91 diagnostic logging, NO IPA. Logging only census split 2p418 90 into 2p418 44/44 + 2p419 48/48, identical counters/order plus census2p418split2947 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p418 44/44 + 2p419 48/48. Every pass kept.

- Phase2948 local: Nodrawable-bothsum101 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==101, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum101 state; no behaviour change, 910/911/229 guarded. Counters in census 2p419 60/60. Every pass kept.

- Phase2949 local: Fmtmismatch-bothsum101 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==101, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum101 state; no behaviour change, 910/911/229 guarded. Counters in census 2p419 72/72. Every pass kept.

- Phase2950 local: Notex-bothsum101 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==101, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum101 state; no behaviour change, 910/911/229 guarded. Counters in census 2p419 84/84. Every pass kept.

- Phase2951 local: Census 2p419 split before 91 diagnostic logging, NO IPA. Logging only census split 2p419 84 into 2p419 42/42 + 2p420 44/44, identical counters/order plus census2p419split2951 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p419 42/42 + 2p420 44/44. Every pass kept.

- Phase2952 local: Nonblit-bothsum101 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==101, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum101 state; no behaviour change, 910/911/229 guarded. Counters in census 2p420 56/56. Every pass kept.

- Phase2953 local: Blit-bothsum102 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==102, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum102 state; no behaviour change, 910/911/229 guarded. Counters in census 2p420 68/68. Every pass kept.

- Phase2954 local: Faulthold-bothsum102 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==102, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum102 state; no behaviour change, 910/911/229 guarded. Counters in census 2p420 80/80. Every pass kept.

- Phase2955 local: Census 2p420 split before 91 diagnostic logging, NO IPA. Logging only census split 2p420 80 into 2p420 40/40 + 2p421 42/42, identical counters/order plus census2p420split2955 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p420 40/40 + 2p421 42/42. Every pass kept.

- Phase2956 local: Tornskip-bothsum102 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==102, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum102 state; no behaviour change, 910/911/229 guarded. Counters in census 2p421 54/54. Every pass kept.

- Phase2957 local: Nowritehold-bothsum102 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==102, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum102 state; no behaviour change, 910/911/229 guarded. Counters in census 2p421 66/66. Every pass kept.

- Phase2958 local: Noenc-bothsum102 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==102, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum102 state; no behaviour change, 910/911/229 guarded. Counters in census 2p421 78/78. Every pass kept.

- Phase2959 local: Retry-bothsum102 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==102, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum102 state; no behaviour change, 910/911/229 guarded. Counters in census 2p421 90/90. Every pass kept.

- Phase2960 local: Census 2p421 split before 91 diagnostic logging, NO IPA. Logging only census split 2p421 90 into 2p421 44/44 + 2p422 48/48, identical counters/order plus census2p421split2960 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p421 44/44 + 2p422 48/48. Every pass kept.

- Phase2961 local: Nodrawable-bothsum102 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==102, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum102 state; no behaviour change, 910/911/229 guarded. Counters in census 2p422 60/60. Every pass kept.

- Phase2962 local: Fmtmismatch-bothsum102 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==102, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum102 state; no behaviour change, 910/911/229 guarded. Counters in census 2p422 72/72. Every pass kept.

- Phase2963 local: Notex-bothsum102 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==102, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum102 state; no behaviour change, 910/911/229 guarded. Counters in census 2p422 84/84. Every pass kept.

- Phase2964 local: Census 2p422 split before 91 diagnostic logging, NO IPA. Logging only census split 2p422 84 into 2p422 42/42 + 2p423 44/44, identical counters/order plus census2p422split2964 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p422 42/42 + 2p423 44/44. Every pass kept.

- Phase2965 local: Nonblit-bothsum102 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==102, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum102 state; no behaviour change, 910/911/229 guarded. Counters in census 2p423 56/56. Every pass kept.

- Phase2966 local: Blit-bothsum103 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==103, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum103 state; no behaviour change, 910/911/229 guarded. Counters in census 2p423 68/68. Every pass kept.

- Phase2967 local: Faulthold-bothsum103 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==103, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum103 state; no behaviour change, 910/911/229 guarded. Counters in census 2p423 80/80. Every pass kept.

- Phase2968 local: Census 2p423 split before 91 diagnostic logging, NO IPA. Logging only census split 2p423 80 into 2p423 40/40 + 2p424 42/42, identical counters/order plus census2p423split2968 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p423 40/40 + 2p424 42/42. Every pass kept.

- Phase2969 local: Tornskip-bothsum103 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==103, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum103 state; no behaviour change, 910/911/229 guarded. Counters in census 2p424 54/54. Every pass kept.

- Phase2970 local: Nowritehold-bothsum103 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==103, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum103 state; no behaviour change, 910/911/229 guarded. Counters in census 2p424 66/66. Every pass kept.

- Phase2971 local: Noenc-bothsum103 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==103, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum103 state; no behaviour change, 910/911/229 guarded. Counters in census 2p424 78/78. Every pass kept.

- Phase2972 local: Retry-bothsum103 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==103, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum103 state; no behaviour change, 910/911/229 guarded. Counters in census 2p424 90/90. Every pass kept.

- Phase2973 local: Census 2p424 split before 91 diagnostic logging, NO IPA. Logging only census split 2p424 90 into 2p424 44/44 + 2p425 48/48, identical counters/order plus census2p424split2973 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p424 44/44 + 2p425 48/48. Every pass kept.

- Phase2974 local: Nodrawable-bothsum103 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==103, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum103 state; no behaviour change, 910/911/229 guarded. Counters in census 2p425 60/60. Every pass kept.

- Phase2975 local: Fmtmismatch-bothsum103 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==103, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum103 state; no behaviour change, 910/911/229 guarded. Counters in census 2p425 72/72. Every pass kept.

- Phase2976 local: Notex-bothsum103 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==103, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum103 state; no behaviour change, 910/911/229 guarded. Counters in census 2p425 84/84. Every pass kept.

- Phase2977 local: Census 2p425 split before 91 diagnostic logging, NO IPA. Logging only census split 2p425 84 into 2p425 42/42 + 2p426 44/44, identical counters/order plus census2p425split2977 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p425 42/42 + 2p426 44/44. Every pass kept.

- Phase2978 local: Nonblit-bothsum103 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==103, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum103 state; no behaviour change, 910/911/229 guarded. Counters in census 2p426 56/56. Every pass kept.

- Phase2979 local: Blit-bothsum104 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==104, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum104 state; no behaviour change, 910/911/229 guarded. Counters in census 2p426 68/68. Every pass kept.

- Phase2980 local: Faulthold-bothsum104 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==104, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum104 state; no behaviour change, 910/911/229 guarded. Counters in census 2p426 80/80. Every pass kept.

- Phase2981 local: Census 2p426 split before 91 diagnostic logging, NO IPA. Logging only census split 2p426 80 into 2p426 40/40 + 2p427 42/42, identical counters/order plus census2p426split2981 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p426 40/40 + 2p427 42/42. Every pass kept.

- Phase2982 local: Tornskip-bothsum104 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==104, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum104 state; no behaviour change, 910/911/229 guarded. Counters in census 2p427 54/54. Every pass kept.

- Phase2983 local: Nowritehold-bothsum104 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==104, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum104 state; no behaviour change, 910/911/229 guarded. Counters in census 2p427 66/66. Every pass kept.

- Phase2984 local: Noenc-bothsum104 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==104, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum104 state; no behaviour change, 910/911/229 guarded. Counters in census 2p427 78/78. Every pass kept.

- Phase2985 local: Retry-bothsum104 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==104, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum104 state; no behaviour change, 910/911/229 guarded. Counters in census 2p427 90/90. Every pass kept.

- Phase2986 local: Census 2p427 split before 91 diagnostic logging, NO IPA. Logging only census split 2p427 90 into 2p427 44/44 + 2p428 48/48, identical counters/order plus census2p427split2986 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p427 44/44 + 2p428 48/48. Every pass kept.

- Phase2987 local: Nodrawable-bothsum104 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==104, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum104 state; no behaviour change, 910/911/229 guarded. Counters in census 2p428 60/60. Every pass kept.

- Phase2988 local: Fmtmismatch-bothsum104 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==104, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum104 state; no behaviour change, 910/911/229 guarded. Counters in census 2p428 72/72. Every pass kept.

- Phase2989 local: Notex-bothsum104 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==104, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum104 state; no behaviour change, 910/911/229 guarded. Counters in census 2p428 84/84. Every pass kept.

- Phase2990 local: Census 2p428 split before 91 diagnostic logging, NO IPA. Logging only census split 2p428 84 into 2p428 42/42 + 2p429 44/44, identical counters/order plus census2p428split2990 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p428 42/42 + 2p429 44/44. Every pass kept.

- Phase2991 local: Nonblit-bothsum104 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==104, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum104 state; no behaviour change, 910/911/229 guarded. Counters in census 2p429 56/56. Every pass kept.

- Phase2992 local: Blit-bothsum105 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==105, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum105 state; no behaviour change, 910/911/229 guarded. Counters in census 2p429 68/68. Every pass kept.

- Phase2993 local: Faulthold-bothsum105 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==105, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum105 state; no behaviour change, 910/911/229 guarded. Counters in census 2p429 80/80. Every pass kept.

- Phase2994 local: Census 2p429 split before 91 diagnostic logging, NO IPA. Logging only census split 2p429 80 into 2p429 40/40 + 2p430 42/42, identical counters/order plus census2p429split2994 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p429 40/40 + 2p430 42/42. Every pass kept.

- Phase2995 local: Tornskip-bothsum105 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==105, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum105 state; no behaviour change, 910/911/229 guarded. Counters in census 2p430 54/54. Every pass kept.

- Phase2996 local: Nowritehold-bothsum105 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==105, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum105 state; no behaviour change, 910/911/229 guarded. Counters in census 2p430 66/66. Every pass kept.

- Phase2997 local: Noenc-bothsum105 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==105, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum105 state; no behaviour change, 910/911/229 guarded. Counters in census 2p430 78/78. Every pass kept.

- Phase2998 local: Retry-bothsum105 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==105, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum105 state; no behaviour change, 910/911/229 guarded. Counters in census 2p430 90/90. Every pass kept.

- Phase2999 local: Census 2p430 split before 91 diagnostic logging, NO IPA. Logging only census split 2p430 90 into 2p430 44/44 + 2p431 48/48, identical counters/order plus census2p430split2999 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p430 44/44 + 2p431 48/48. Every pass kept.

- Phase3000 local: Nodrawable-bothsum105 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==105, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum105 state; no behaviour change, 910/911/229 guarded. Counters in census 2p431 60/60. Every pass kept.

- Phase3001 local: Fmtmismatch-bothsum105 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==105, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum105 state; no behaviour change, 910/911/229 guarded. Counters in census 2p431 72/72. Every pass kept.

- Phase3002 local: Notex-bothsum105 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==105, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum105 state; no behaviour change, 910/911/229 guarded. Counters in census 2p431 84/84. Every pass kept.

- Phase3003 local: Census 2p431 split before 91 diagnostic logging, NO IPA. Logging only census split 2p431 84 into 2p431 42/42 + 2p432 44/44, identical counters/order plus census2p431split3003 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p431 42/42 + 2p432 44/44. Every pass kept.

- Phase3004 local: Nonblit-bothsum105 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==105, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum105 state; no behaviour change, 910/911/229 guarded. Counters in census 2p432 56/56. Every pass kept.

- Phase3005 local: Blit-bothsum106 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==106, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum106 state; no behaviour change, 910/911/229 guarded. Counters in census 2p432 68/68. Every pass kept.

- Phase3006 local: Faulthold-bothsum106 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==106, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum106 state; no behaviour change, 910/911/229 guarded. Counters in census 2p432 80/80. Every pass kept.

- Phase3007 local: Census 2p432 split before 91 diagnostic logging, NO IPA. Logging only census split 2p432 80 into 2p432 40/40 + 2p433 42/42, identical counters/order plus census2p432split3007 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p432 40/40 + 2p433 42/42. Every pass kept.

- Phase3008 local: Tornskip-bothsum106 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==106, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum106 state; no behaviour change, 910/911/229 guarded. Counters in census 2p433 54/54. Every pass kept.

- Phase3009 local: Nowritehold-bothsum106 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==106, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum106 state; no behaviour change, 910/911/229 guarded. Counters in census 2p433 66/66. Every pass kept.

- Phase3010 local: Noenc-bothsum106 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==106, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum106 state; no behaviour change, 910/911/229 guarded. Counters in census 2p433 78/78. Every pass kept.

- Phase3011 local: Retry-bothsum106 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==106, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum106 state; no behaviour change, 910/911/229 guarded. Counters in census 2p433 90/90. Every pass kept.

- Phase3012 local: Census 2p433 split before 91 diagnostic logging, NO IPA. Logging only census split 2p433 90 into 2p433 44/44 + 2p434 48/48, identical counters/order plus census2p433split3012 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p433 44/44 + 2p434 48/48. Every pass kept.

- Phase3013 local: Nodrawable-bothsum106 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==106, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum106 state; no behaviour change, 910/911/229 guarded. Counters in census 2p434 60/60. Every pass kept.

- Phase3014 local: Fmtmismatch-bothsum106 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==106, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum106 state; no behaviour change, 910/911/229 guarded. Counters in census 2p434 72/72. Every pass kept.

- Phase3015 local: Notex-bothsum106 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==106, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum106 state; no behaviour change, 910/911/229 guarded. Counters in census 2p434 84/84. Every pass kept.

- Phase3016 local: Census 2p434 split before 91 diagnostic logging, NO IPA. Logging only census split 2p434 84 into 2p434 42/42 + 2p435 44/44, identical counters/order plus census2p434split3016 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p434 42/42 + 2p435 44/44. Every pass kept.

- Phase3017 local: Nonblit-bothsum106 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==106, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum106 state; no behaviour change, 910/911/229 guarded. Counters in census 2p435 56/56. Every pass kept.

- Phase3018 local: Blit-bothsum107 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==107, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum107 state; no behaviour change, 910/911/229 guarded. Counters in census 2p435 68/68. Every pass kept.

- Phase3019 local: Faulthold-bothsum107 diagnostic logging, NO IPA. Logging only inside faulthold presents: current+previous swap passes/clears/loads/DontCare sum==107, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum107 state; no behaviour change, 910/911/229 guarded. Counters in census 2p435 80/80. Every pass kept.

- Phase3020 local: Census 2p435 split before 91 diagnostic logging, NO IPA. Logging only census split 2p435 80 into 2p435 40/40 + 2p436 42/42, identical counters/order plus census2p435split3020 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p435 40/40 + 2p436 42/42. Every pass kept.

- Phase3021 local: Tornskip-bothsum107 diagnostic logging, NO IPA. Logging only inside tornskip presents: current+previous swap passes/clears/loads/DontCare sum==107, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum107 state; no behaviour change, 910/911/229 guarded. Counters in census 2p436 54/54. Every pass kept.

- Phase3022 local: Nowritehold-bothsum107 diagnostic logging, NO IPA. Logging only inside nowritehold presents: current+previous swap passes/clears/loads/DontCare sum==107, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum107 state; no behaviour change, 910/911/229 guarded. Counters in census 2p436 66/66. Every pass kept.

- Phase3023 local: Noenc-bothsum107 diagnostic logging, NO IPA. Logging only inside noenc presents: current+previous swap passes/clears/loads/DontCare sum==107, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum107 state; no behaviour change, 910/911/229 guarded. Counters in census 2p436 78/78. Every pass kept.

- Phase3024 local: Retry-bothsum107 diagnostic logging, NO IPA. Logging only inside retry presents: current+previous swap passes/clears/loads/DontCare sum==107, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum107 state; no behaviour change, 910/911/229 guarded. Counters in census 2p436 90/90. Every pass kept.

- Phase3025 local: Census 2p436 split before 91 diagnostic logging, NO IPA. Logging only census split 2p436 90 into 2p436 44/44 + 2p437 48/48, identical counters/order plus census2p436split3025 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p436 44/44 + 2p437 48/48. Every pass kept.

- Phase3026 local: Nodrawable-bothsum107 diagnostic logging, NO IPA. Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==107, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum107 state; no behaviour change, 910/911/229 guarded. Counters in census 2p437 60/60. Every pass kept.

- Phase3027 local: Fmtmismatch-bothsum107 diagnostic logging, NO IPA. Logging only inside fmtmismatch presents: current+previous swap passes/clears/loads/DontCare sum==107, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum107 state; no behaviour change, 910/911/229 guarded. Counters in census 2p437 72/72. Every pass kept.

- Phase3028 local: Notex-bothsum107 diagnostic logging, NO IPA. Logging only inside notex presents: current+previous swap passes/clears/loads/DontCare sum==107, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum107 state; no behaviour change, 910/911/229 guarded. Counters in census 2p437 84/84. Every pass kept.

- Phase3029 local: Census 2p437 split before 91 diagnostic logging, NO IPA. Logging only census split 2p437 84 into 2p437 42/42 + 2p438 44/44, identical counters/order plus census2p437split3029 pair; no behaviour change, 910/911/229 guarded. Counters in census 2p437 42/42 + 2p438 44/44. Every pass kept.

- Phase3030 local: Nonblit-bothsum107 diagnostic logging, NO IPA. Logging only inside all non-blit presents: current+previous swap passes/clears/loads/DontCare sum==107, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum107 state; no behaviour change, 910/911/229 guarded. Counters in census 2p438 56/56. Every pass kept.
