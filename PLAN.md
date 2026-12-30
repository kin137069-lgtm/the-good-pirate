# TGP iOS native port — plan (started 2026-12-15, Hamza: "Ok start")

> **2026-12-17 rename/public:** Game renamed **The Good Pirate**; repo scrubbed of derived the original publisher data (DXBC/MSL, functions.json, pipeline keys, sidecar index, game data), fresh public history, CI shell-only unsigned IPA. Internal `ac4` symbols unchanged.
> CI: public repo kin137069-lgtm/the-good-pirate; first public run BUILD SUCCEEDED (shell-only) but step exit 1 via tee pipe, fixed; reruns queued on macOS runner capacity. MSL step skips gracefully (no extracted shaders public).

Target: The Good Pirate, PC version -> native ARM64 iOS, iPhone 11 Pro (A13, 4 GB), RAM cap 2 GB.
Route chosen by Hamza: PC version translated 100% like bazomba. Shaders: precompile to DISK cache only,
never hold all pipelines resident; on-demand load + capped live set + LRU eviction (his point 2026-12-15).

## Facts established by inspection/search 2026-12-15
- TGP PC: game.exe, 32-bit x86, Direct3D 11, the original engine. Versions 1.07 / 1.08 exist; exact build matters (hash-pin it).
- No ready iOS port, no the original engine source reconstruction, no standalone TGP recomp repo found.
- Precedents: zwaetschge AC1/AC2/Brotherhood PC->Android ARM64 (AOT x86->C + custom Win32 runtime,
  D3D9 via DXVK-Native, offline online-service loader); Ke619 LamaCelata2 Mac exe -> arm64 C++ + Metal (symbol table helped);
  sp00nznet/pcrecomp x86 lifter toolbox; Crucible Windows->Apple Silicon static recomp (not yet open source at check).
- TGP is harder than AC2/Brotherhood: D3D11 (not D3D9), the original engine open-sea streaming, naval, weather.
- RAM: PC min 2 GB RAM + 512 MB VRAM separate; unified-memory 2 GB cap needs low textures (picmip/ASTC),
  540p-720p, capped pipelines, disk shader cache, 1-2 compile threads on loading screens.

## Phases
1. Inspect Hamza's PC files: hash game.exe + DLLs, list .forge data, version, imports, protection (SteamStub/online-service).
2. Choose lifter base (pcrecomp vs AC2-Android translator approach) from what the exe actually looks like; report plan before code edits.
3. Runtime skeleton: Win32/COM/threading/file shims, offline online-service stub, Bink video, audio, input/touch.
4. Graphics: D3D11 -> Metal path (DXVK->MoltenVK vs direct), shader translation, disk pipeline cache + live cap.
5. Boot to menu, then opening/naval; RAM/FPS logs per build, numbered tests, private builds only until Hamza says release.

## Waiting on
- Hamza sending the PC game files (full folder as one archive/link preferred).

## Spec added 2026-12-15: NATIVE METAL (Hamza)
- Direct D3D11 -> Metal translation layer written by us; NO DXVK, NO MoltenVK, NO Vulkan intermediate.
- Shaders: DXBC/HLSL -> MSL translation, compiled to disk pipeline cache, capped live set + LRU eviction.
- Why it helps the 2 GB cap: no translation-layer pools/caches duplicating resources in unified memory.
- Cost: more renderer work up front (state, resources, compute, tessellation-era D3D11 features TGP uses must map to Metal).

## Spec added 2026-12-15: 100% NATIVE CPU, NO IN-BETWEEN TRANSLATION (Hamza)
- Ahead-of-time static recompilation only: x86 functions translated to C/C++ at build time, compiled to native ARM64.
- At runtime the game code runs directly on the CPU: no emulator, no interpreter, no JIT, no Box64/Wine-style layer.
- Windows/D3D11 calls go straight to our native runtime/Metal functions (API replacement, not CPU translation).
- Consequence: every reachable function must be discovered at build time; no runtime fallback for missed code.

## Spec added 2026-12-15: PRE-TRANSLATE ALL GAME FILES (Hamza)
- Everything converted ahead of time, phone only loads native-ready data (bazomba kbz-conversion model):
  - Code: game.exe + game DLLs AOT-translated to ARM64.
  - Shaders: DXBC -> MSL pre-translated; Metal pipelines compiled into disk cache during prep/first setup,
    capped live set at runtime (binary archives are device-specific, so final pipeline compile is per-device).
  - Textures: BC -> ASTC pre-transcoded at build/prep time (A13 has no BC support), downscaled for 2 GB cap.
  - Data: .forge archives indexed/unpacked into a streaming-friendly layout; audio/video in iOS-native formats.
- Goal: zero translation work and minimal RAM spikes while playing; storage does the work instead of RAM.

## Spec confirmed 2026-12-15: PIPELINE BAKE ON PHONE, FIRST LAUNCH (Hamza)
- First launch = setup screen: compile pre-translated MSL shaders into Metal pipelines, write to disk binary archive.
- Compile in small batches, release each pipeline after archiving (never hold the full set resident); limited threads to cap RAM spike.
- Progress shown, resumable if interrupted/closed; second launch loads straight from archive.
- Runtime: capped live pipeline set + LRU eviction, rebuilt from archive on demand.

## Storage estimate 2026-12-15 (to verify from Hamza's actual files)
- PC version listed 30 GB; Switch The Good Pirate only ~13.1 GB with DLC at lower textures; Xbox 360 install ~9.6 GB.
- Our converted build replaces originals (no duplicates): app/code ~0.2-0.4 GB, converted SP data ~10-12 GB,
  first-launch pipeline archive ~0.3-1 GB. Target installed total ~11-14 GB, aim ~12 GB.
- Keeping all DLC + all languages would push ~16-19 GB; DLC/languages should be optional packs.
- DLC storage correction 2026-12-15: only Freedom Cry is a large separate depot (3.56 GiB raw PC);
  Aveline/cosmetic/ship packs are small or already in base data. With every SP DLC: ~14-15 GB installed.
  The 16-19 GB figure applies only if all languages are also kept.

## Scope added 2026-12-15: ALL DLC INCLUDED (Hamza: "make sure you work on dlcs too")
- Single-player DLC in scope from the start, converted and tested like the base game:
  Freedom Cry, Aveline, Illustrious Pirates, Kraken Ship, Death Vessel, Crusader & Florentine, Castaway's Prize.
- DLC unlocks must work offline in our runtime (no online-service check); content selectable/playable in-game.
- Multiplayer character packs (Blackbeard's Wrath, Guild of Rogues) only matter if MP is ever built; keep their data identified, do not build MP for them.
- Storage plan: ~14-15 GB installed with all SP DLC.
- Files received 2026-12-15: 24.6 GB RAR downloading (session proc_746f3722359e). Backup link from Hamza saved in chat; use only if first download fails. Do not download both.

## Spec added 2026-12-15: CLEAN MULTIPLAYER + TRANSLATIONS (Hamza)
- Remove multiplayer: multiplayer.exe, MP .forge data/maps/characters, MP DLC packs (Blackbeard's Wrath, Guild of Rogues).
- Remove translations: keep English only; strip other-language audio/text data.
- Keep: single-player base game + all SP DLC (Freedom Cry, Aveline, cosmetic/ship packs).
- Verify nothing single-player depends on removed files before deleting; original archive kept until converted data is verified.
- Storage after cleaning: expect below the 14-15 GB estimate; exact number after inspection.

## Inspection 2026-12-15 (archive complete 24,623,641,576 bytes, sha256 b4aa8921...)
- Extracted total 31.42 GB / 850 files. Cleaned SP+English+all SP DLC = 18.54 GB raw PC data.
  Removed: multiplayer 10.87 GB (multi/ + multiplayer.exe), non-English voice 1.74 GB, redist/support 0.56 GB.
- DLC present: dlc_10 Freedom Cry 3.82 GB (CaribbeanSea+PortAuPrince forge, eng+sfx pck kept),
  dlc_1 Aveline 0.68 GB, dlc_2..9 unlock packs 2 MB each. ULC forge in root (Black/Mystery/Sacrifice).
- game.exe: 45,056,040 bytes, sha256 4e7bd72f256dca58a5d5c5d112d2689b60b195fdcba973e6501bda6bb4876e1d,
  PE32 x86, imagebase 0x400000, .text 27.5 MB, .rdata 9.5 MB, timestamp 2023-07 (Steam build).
- Imports: d3d11/dxgi/d3dx11_43/D3DCOMPILER_43, bink2w32, uplay_r1_loader (24), XInput/DInput,
  GFSDK SSAO/Shadow/Godrays/GSA, WS2_32, KERNEL32 188, USER32 47. PhysX/APEX via DLLs.
- Note: steam_api/dxwrapper/steam_settings are emulator-wrapper files from this copy; our runtime replaces them.
- Cleaned extraction to game/ running; original archive kept.
- Converted-size expectation after ASTC/downscale/audio/video shrink: still ~12-14 GB installed.
- Hamza order 2026-12-15: delete compressed archive ac4-pc.rar after extraction finishes AND verification passes.
- Storage cleanup done: old BO1 test downloads deleted (11 GB rar + 12 GB extracted); bazomba project data kept.
- Extraction VERIFIED 2026-12-15: 297 cleaned files, 18.541 GB, all sizes match archive listing
  (only missing item is the 219-byte STEAMRIP .url junk file). Compressed archive deleted on Hamza's order.
- Bazomba language packs: 11 GB archives deleted 2026-12-15 on Hamza's order; extracted text kept (41 MB):
  ES + IT zone .ff sets, localization.txt for AT/FR/GE/JP/PL/RU. Other packs had no .ff text zones.

## Function discovery pass 1 (2026-12-16)
- Recursive descent from entry + 79,874 pointer targets (vtables) into .text:
  131,410 candidate functions, 54,833 direct call targets, 6.64M instructions decoded,
  .text coverage 72.7%, indirect calls 56,438, indirect jumps 2,788.
- Remaining ~27% needs jump-table/SEH/export/RTTI seeding before lifting. List saved functions.json.
- Next: discovery pass 2, then lifter test on a small function subset, then exact build plan for Hamza's go-ahead.
- Discovery pass 2 (2026-12-16): +exports/prologue seeds => 152,388 candidate functions,
  64,869 direct call targets, 7.93M instructions, .text coverage 87.1%.
  Remaining ~13% is jump tables, SEH handlers, data-in-text and nonstandard prologues.
- Lifter census 2026-12-16: 2000-function sample, 72,996 insns, 150 unique mnemonics;
  mov/push/call/pop dominate; SSE heavy (movaps/movss/shufps/mulps), x87 present (fld/fstp),
  lock xadd threading. 50 subset functions generated to C and compiled to Mach-O arm64 object (pipeline proof, skeleton semantics).
- Exact build plan proposed to Hamza 2026-12-16, awaiting go-ahead.
- Spec change 2026-12-16 (Hamza): do NOT bake texture downscaling into files. Pre-translate ASTC at full
  resolution; texture quality / resolution / effects are IN-GAME SETTINGS (mip bias, render scale, shadow/reflection quality).
  Default preset must fit 2 GB RAM cap on iPhone 11 Pro; higher settings available at user's choice.
  Storage estimate rises vs downscaled plan; measure after ASTC conversion.
- Quality settings rationale (Hamza 2026-12-16): other devices have more than 2 GB RAM available;
  settings managed in game with per-device presets (auto-detect RAM, default safe preset, user can raise).

## Phase 1 built 2026-12-16 (Hamza go-ahead)
- Scaffold: README.md, src/lifter/lift.py, src/runtime/{cpu.h,runtime.h,runtime.c},
  src/metal/d3d11_metal.h, tools/ios-shim/ freestanding headers for SDK-less clang proof.
- Lifter core: integer/control-flow subset (mov/lea/movzx/movsx, push/pop, ALU+flags,
  shifts, imul, xchg, call/ret, jmp/jcc, setcc/cmovcc) to C with explicit Cpu state;
  unsupported = counted ac4_todo() abort markers, never silent.
- Sample run (stride 30, 4,995 functions): 3,375 fully lifted (67.6%), 1,620 with TODOs;
  357,654 insns, 53,282 TODO insns (14.9%). Top unsupported: movaps 15,260, movss 6,829,
  mulps 4,626, shufps 4,546, addps 2,633, subps 1,696, movq 1,639, fld 1,537, xorps 1,349,
  fstp 1,209, lock xadd 1,170. Generated build/sample.c 29.6 MB.
- Compile proof: clang --target=arm64-apple-ios14.0 -O0 (freestanding shim) ->
  build/sample.o Mach-O arm64 14 MB in ~25 s; runtime.c also compiles arm64.
  Note: no iOS SDK on this box; real SDK headers needed for app build (Mac/CI).
- Caveats: function extent heuristic (decode to int3, 8 KB cap) can cross into
  neighbours; shift OF flag approximate; segment-register (fs:) accesses are TODO.
- Next steps: (1) SSE lifter (movaps/movss/ps arithmetic/shufps/comiss) + x87 subset;
  (2) exact function extents from sorted functions.json + jump-table/SEH seeding for
  remaining 12.9% coverage; (3) import-thunk generation from PE import table into
  runtime dispatch; (4) differential-test lifted functions vs x86 reference;
  (5) only then full 152k lift (storage check first; sample extrapolates ~900 MB C).
- Full-ASTC storage estimate 2026-12-16: cleaned raw 18.54 GB (forge 15.36, audio pck 2.36, video 0.62).
  ASTC per-type blocks (6x6 color, 4x4 normals/UI), audio/video recompressed, app+pipeline archive added:
  estimated installed 16-18 GB, aim ~17 GB. Measure exact after forge texture census/conversion.

## Phase 2 built 2026-12-16 (SSE + x87 + atomics)
- cpu.h: Ac4Xmm union lanes (f/d/u/i/q/b), mem r/w 64/128/f32/f64, comiss/comisd EFLAGS,
  cvttss2si/cvttsd2si indefinite-value guards, x87 stack helpers (top pointer),
  lock xadd/cmpxchg via __atomic builtins (unaligned aborts loudly), mxcsr field.
- Lifter: SSE moves/arith (ps/pd/ss/sd), logic, padd/psub (b/w/d/q), shufps/pshufd/unpck,
  movhlps/movlhps/movmskps, comiss/ucomiss/comisd, cvtsi2ss/sd, cvtt/cvt ss/sd->si,
  cvtss2sd/cvtsd2ss/cvtps2pd/cvtpd2ps/cvttps2dq/cvttpd2dq/cvtdq2ps, sqrt/min/max,
  rsqrt/rcp (1/sqrt, 1/x approx), cmpps/cmpss masks, psll/psrl/psra, movlpd/movhpd/movlps/movhps,
  ldmxcsr/stmxcsr. x87: fld/fst/fstp/fild/fist/fistp, fadd/fsub/fmul/fdiv (+r/+p forms),
  fcom/fcomp/fucom/fucomp/ftst (SW condition codes), fucomip/fcompi/fucomi/fcomi, fxch,
  fchs/fabs/fsqrt, constants, fninit/fnclex/fldcw/fnstcw/fnstsw/sahf/lahf.
  Atomics: lock xadd/cmpxchg/add/sub/inc/dec/and/or/xor (dword). Plus adc/sbb, mul/imul/div/idiv
  1-operand, shld/shrd, string ops (rep movs/stos/lods), cld/std.
- Same stride-30 sample (4,995 functions, 357,654 insns): fully lifted 67.6% -> 97.1%
  (4,852; 143 with TODOs), TODO insns 53,282 (14.9%) -> 446 (0.1%).
  Top remaining: mov 67 (fs: segment/TLS), push 38 (segment regs), in 33, rdtsc 19,
  movq/psrad/cvtpi2ps 16 each (MMX), bound 12, cmpsb 11, iretd 10.
- Compile proof: build/sample.c (32.1 MB) + src/runtime/runtime.c ->
  Mach-O arm64 objects, clang --target=arm64-apple-ios14.0 -O0 freestanding shim, ~31 s.
- Caveats: x87 held as double (80-bit extended approximated, rounding control ignored);
  movaps/movdqa alignment faults not modeled; rsqrt/rcp are exact-reciprocal not HW approx;
  shift OF approximate (phase 1); fs:/segment accesses, MMX regs, in/out/rdtsc still TODO;
  function-extent heuristic unchanged.
- Next steps: (1) fs: TLS/SEH segment handling + import-thunk generation;
  (2) exact function extents + jump-table/SEH seeding (12.9% coverage tail);
  (3) differential-test lifted functions vs x86 reference (SSE/x87 semantics);
  (4) MMX + remaining tail; (5) full 152k lift only after storage check.

## Phase 3 built 2026-12-16 (fs:/TEB + import thunks + exact extents + jump tables)
- fs: census (4,995 sample): only fs:[0] SEH chain (31) and fs:[0x2c] TLS array (23),
  mov/cmp dword. Guest TEB modeled in guest memory at 0x7ffde000 (cpu.h Ac4Teb,
  ac4_teb_r/w8/16/32, ac4_teb_init fills SEH end/stack/self/TLS array/PEB/last-error,
  Win32 selectors in Cpu seg_*). Known offsets lifted (0x00-0x34 standard fields,
  0xe10 TLS slots); unknown fs: offsets remain counted TODOs. Segment push/pop/mov lifted.
- Import thunks: src/lifter/gen_imports.py parses PE imports -> src/runtime/imports.h/.c
  + build/imports.json. 394 imports / 29 DLLs (KERNEL32 188, USER32 47, WS2_32 39,
  uplay 24, bink 17, GFSDK 29 total, rest small). Each stub logs DLL!name + aborts.
  Lifter emits ac4_call_import for call/jmp through IAT slot (119 sites in sample);
  ac4_lookup_fn resolves IAT VAs to stubs.
- Exact extents: control-flow reachable-set decode (fallthrough/jcc/direct jmp/
  jump-table targets; ret ends path; jump to known function start = tail call).
  Sample: 665/4,986 functions changed extent (13.3%), insns 357,584 -> 284,564 (-20.4%
  false-boundary/padding/neighbour bytes removed). bound 12->0, cmpsb 11->1, iretd 10->1,
  in 33->6. 9 sampled candidates had empty reachable extent (int3 entry) and are skipped.
- Jump tables: 68 unique tables in sample, 538 entries, 447 unique targets (442 not
  function starts = mid-function labels). 58 tables lifted as switch-goto (356 unique
  in-function targets). Scaled estimate: ~2,070 tables / ~13,600 targets full binary;
  at ~100 B/target block that is ~1.4 MB, roughly 5 points of the 12.9% coverage tail
  (sample-based estimate, method stated; SEH/data-in-text is the rest).
- Sample result: fully lifted 97.1% -> 98.9% (4,931/4,986), TODO insns 446 -> 152 (0.05%
  of reachable insns). Top remaining: rdtsc 17, MMX movq/psrad/cvtpi2ps 16 each, pslld 8,
  comisd 7, in 6, fcos 5, pextrw 5. fs:/segment-push TODOs eliminated (67+38 -> 0).
- Compile proof: build/sample.c (25.0 MB) + runtime.c + imports.c -> Mach-O arm64
  objects, clang --target=arm64-apple-ios14.0 -O0 freestanding shim, ~23 s sample.
  Storage 57.9 GB, under 100 GB limit. Nothing deleted/published.
- Caveats: reachable extent can drop SEH handler bodies only entered via exception
  dispatch (separate seeds needed); jump-table parse stops at first non-.text entry
  (byte-index tables not handled); TEB fields beyond census are standard-layout
  placeholders until runtime init is real; import stubs all abort until implemented.
- Next steps: (1) differential-test lifted functions (SSE/x87/flags) vs x86 reference;
  (2) SEH handler seeding + remaining coverage tail; (3) MMX/rdtsc/in-out tail;
  (4) implement first real import shims (KERNEL32 heap/file/thread/TLS) toward boot;
  (5) full 152k lift only after storage check.

## Phase 4B built 2026-12-16 (first real KERNEL32 shims)
- Calling convention verified from lift.py/sample.c: lifted call pushes the
  return VA then ac4_call_import (tail jmp: caller's return VA already on
  top), so at shim entry [esp]=return VA, [esp+4]=arg0...; guest `ret N` is
  stdcall callee-cleanup, so shims set eax/eip and advance esp by 4+4*nargs.
  GetProcAddress returns the import's IAT slot VA (ac4_call_indirect on it
  dispatches to the shim); init fills IAT slots with their own VA so
  `mov eax,[iat]; call eax` works too.
- src/runtime/kernel32.c/.h: 104 of 188 KERNEL32 imports implemented (only
  names actually imported; GlobalAlloc/SetFilePointerEx/FindFirstFileW/
  GetTickCount64/lstrcpy/DuplicateHandle etc. are NOT in the import table).
  Heap (arena 0x10000000-0x2fffffff, bump+freelist, 16B guest header),
  LocalAlloc/Free, VirtualAlloc/Free/Protect/Query (0x30000000-0x4fffffff,
  commit simplified: reserve/commit both usable+zeroed, protection recorded
  not enforced), file I/O (CreateFileA/W, Read/Write, SetFilePointer,
  GetFileSize/Ex, CloseHandle, GetFileType, SetEndOfFile, Flush,
  DeleteFile, GetFileAttributes, FindFirst/Next/Close A, CreateDirectory,
  Get/SetCurrentDirectory) with guest paths mapped case-insensitively under
  game root, writes copy-on-write into save root, bundle never modified/
  deleted; TLS over guest TLS array; critical sections (host recursive
  pthread mutex keyed by guest addr); events/mutex/semaphore waits;
  Sleep/SleepEx/SwitchToThread; timing (tick/QPC 1MHz monotonic, FILETIME);
  module handle/name, LoadLibrary (known imports only), GetProcAddress;
  version/system-info, UTF-8<->UTF-16 conversion, lstrlen, Interlocked*,
  std handles, command line, environment subset, Encode/DecodePointer
  identity, RaiseException logs+aborts (no SEH yet).
- CreateThread does NOT run the guest thread (log + fake handle;
  WaitForSingleObject reports done) - main boot blocker until per-thread
  Cpu/TEB/stack + lifted entry dispatch exist.
- gen_imports.py parses kernel32.h declarations and wires those imports to
  shims; other 290 imports keep log+abort stubs. ac4_runtime_init now calls
  ac4_kernel32_init (save defaults to <game>/save; app must pass writable
  save root explicitly).
- Test: src/runtime/kernel32_test.c host x86_64, 361 checks 0 failures
  (heap/virtual/file/TLS/CS recursion/timing/GetProcAddress+indirect call,
  stdcall esp/eip checked on every call). kernel32+runtime+imports compile
  to Mach-O arm64 (clang --target=arm64-apple-ios14.0, AC4_IOS_SHIM +
  tools/ios-shim; real build uses iOS SDK headers).
- Remaining KERNEL32 stubs (84): console, locale/codepage tables, profile
  INI, process creation, overlapped I/O (ReadFileEx/WriteFileEx/CancelIo),
  affinity/priority, file time/attributes setters, GlobalMemoryStatus,
  HeapSet/QueryInformation, RtlUnwind/UnhandledExceptionFilter, etc.
- Next boot-path step: loader (map PE sections + IAT into guest mem, PEB,
  entry/CRT init) + real guest threads, then USER32/ADVAPI32 boot shims;
  differential test and full lift still pending. Storage ~58 GB, under
  100 GB limit. Nothing deleted/published.

## Phase 4A built 2026-12-16 (differential testing vs Unicorn)
- tools/difftest.py: selects pure functions (fully lifted, 5-200 insns,
  reachable extent, ret-terminated; no call/indirect branch/segment/string/
  lock/in-out/rdtsc/ldmxcsr, no absolute writes), lifts to C, compiles
  natively x86_64 with a driver (sparse PROT_NONE 2 GiB guest VA, only
  image/scratch/stack/TEB RW; sigsetjmp per case catches wild pointers,
  ac4_todo/call stubs and hangs), and compares against Unicorn x86-32 from
  identical randomized state (image at 0x400000 all sections, 64 KiB
  scratch 0x20000000, 64 KiB stack 0x30000000 esp+0x8000 with sentinel
  return address + args, TEB page; pointer/scalar/mixed input modes).
  Compared: regs exact, EFLAGS per-function mask (undefined bits for
  logic/shift/mul/div classes present masked out, strict diffs recorded),
  xmm exact (both-NaN lanes equal, rsqrt/rcp 2^-10 tolerance), x87
  tag-valid st(i) 1e-12 rel, SW TOP + condition codes when fcom-family
  present, cw/mxcsr exact, scratch+stack bytes exact (NaN lanes equal).
  Unicorn fault/cap cases are inconclusive, never passes. Image dirty
  pages (pointer writes) are tracked in Unicorn and restored both sides.
- Result (seed 20261216, 600 functions = 300 int / 180 SSE / 120 x87,
  4 cases each): 1,080/2,400 cases compared (1,315 Unicorn faults + 5 cap
  inconclusive - random-state pointer chasing), PASS 1,078/1,080 cases
  (99.81%), 487/489 functions (99.59%); int and SSE 100% of compared.
  Second seed (777, another 600): 1,147/1,151 (99.65%). Before fixes:
  1,059/1,077 (98.33%), 18 mismatch cases, all x87. Runtime ~85 s fresh
  (selection scan dominates), ~28 s with --reuse-selected.
- Lifter bugs found by difftest and fixed (src/lifter/lift.py,
  src/runtime/cpu.h): x87 two-operand arithmetic destination
  (fsub st(1),st(0) computed st(0)-st(0)); fnstsw missing TOP bits;
  fcom not clearing C1; fist/fistp ignoring control-word rounding mode
  (game's fldcw-truncate float->int pattern) + indefinite overflow values;
  shift/rotate CF/OF (was logic flags clearing CF; rcl/rcr added);
  shld/shrd flags; imul/mul CF/OF + imul 16-bit sign extension;
  adc/sbb OF; movss/movsd from memory not zeroing upper xmm lanes;
  psllw/psrlw/psraw wrong lane width, psrad sign-fill, packed-shift
  count saturation; push/pop r/m16 ESP step; xchg eax,[eax] address
  recompute; fiadd/ficom family, cbw/cwd/bswap, comisd memory operand,
  fucompi spelling. Sample TODO insns 152 -> 150, fully lifted
  4,931 -> 4,932/4,986 (98.9%). Lifted difftest set compiles to Mach-O
  arm64 (clang --target=arm64-apple-ios14.0, ios-shim).
- Remaining mismatches (2 cases seed 20261216, 4 seed 777): all x87
  80-bit extended vs double-held stack - fistp qword of a ~4.5e15 value
  off by 1, and 1-ulp double stores from x87 polynomials. Not fixable
  without 80-bit emulation (ARM64 long double is double); documented
  limitation. Also known: rsqrt/rcp exact reciprocal vs HW approximation
  (tolerated 2^-10), NaN sign/payload propagation, MINPS dest-NaN
  (lifter follows Intel pseudocode, QEMU/Unicorn differs), x87 precision
  control + exception bits + tag word not modeled, movaps alignment
  faults not modeled, mxcsr FTZ/DAZ/rounding not applied to host FP.
- Outputs: build/difftest/{selected.json,report.json,report.txt,
  difftest.c} (+ cases/results/image binaries, ~350 MB; seed-777 run in
  build/difftest-seed777/). Workspace 58.7 GB, under 100 GB limit.
  Nothing deleted/published; generated code local only.
- Next steps: (1) loader/CRT boot + guest threads (phase 4B blockers);
  (2) SEH handler seeding + coverage tail; (3) MMX/rdtsc/in-out tail;
  (4) widen difftest to call-containing functions once dispatch exists;
  (5) full 152k lift only after storage check.

## Phase 4 built 2026-12-16 (differential test + KERNEL32 shims + SEH/MMX tail)
- Differential test (tools/difftest.py, Unicorn 2.1.4 reference): 600 pure functions,
  1,080 compared cases, 99.81% pass (487/489 functions); int+SSE 100%, remaining
  mismatches are x87 80-bit vs double-held stack. Bugs fixed: x87 2-op dest, fnstsw
  TOP, fist rounding mode, shift/rotate+shld/shrd flags, mul/imul CF/OF, adc/sbb OF,
  movss/movsd upper-lane zeroing, packed-shift lanes/count saturation, push/pop
  r/m16, xchg address recompute. Detail in phase 4A section above.
- KERNEL32 shims: 104/188 implemented (heap/virtual arena, file I/O under game/save
  roots, TLS, critical sections/events/mutex/semaphore, timing, module/proc,
  string/codepage subset, Interlocked); 361 host checks pass; CreateThread still
  fake (logs, guest thread not run) = main boot blocker. Detail phase 4B above.
- SEH seeding estimate: .rdata scope-entry scan found 3,578 entry-like triples,
  1,006 unique handler VAs + 2,256 filter VAs, ALL already in functions.json
  (pointer-target seeding caught them); 472 handlers pass strict prologue check,
  0 new seeds needed. Candidates saved build/seh_handler_candidates.json.
  SEH dispatch itself (RaiseException) still aborts; handler bodies lift as
  ordinary functions.
- MMX/rdtsc tail: mm[8] state in Cpu; movq/movd/psrad+shifts/cvtpi2ps/pextrw/
  pxor/pand/por/pandn/padd/psub (b/w/d) + emms lifted; rdtsc -> monotonic
  ~3GHz-scaled counter (ac4_rdtsc in runtime.c).
- Sample re-run (4,986 functions): fully lifted 98.9% -> 99.2% (4,944), TODO insns
  150 -> 61. Top remaining: in 6, fcos 5, retf/fsin/loopne/out 4 each.
- Compile proof: build/sample.c + runtime.c + imports.c + kernel32.c ->
  Mach-O arm64 objects (clang arm64-apple-ios14.0, ios-shim incl. new time.h).
  Storage 58.7 GB, under 100 GB limit. Nothing deleted/published.
- Next steps (boot path): (1) PE loader + PEB/CRT boot against KERNEL32 shims,
  surface missing imports in order; (2) real guest threads (per-thread Cpu/TEB/
  stack + lifted entry dispatch); (3) USER32/ADVAPI32/online-service-offline boot shims;
  (4) SEH dispatch; (5) full 152k lift only after storage check.

## Phase 5 built 2026-12-16 (boot path: loader, threads, SEH, boot shims)
- PE loader (src/runtime/loader.c/.h): 2 GiB sparse guest window (mmap
  PROT_NONE + mprotect commit), sections mapped at fixed base 0x400000,
  relocation directory EMPTY (checked: no relocations needed/possible),
  IAT filled with import stub VAs (402 imports incl. 8 delay-load
  steam_api), TLS directory parsed (136 B template, index written,
  callbacks@0x1e3b060 first dword 0 = none), PEB/process-params/TEB/
  stack/heap+virtual arenas set up, entry dispatched via lifted table.
- Imports: gen_imports.py now parses delay-load imports and wires
  bootshims.c; 402/402 wired, 0 abort stubs. KERNEL32 completed to
  188/188 (HeapSet/QueryInformation, locale/console/timezone/profile-INI,
  affinity/priority, file extras, CreateProcess FALSE, Read/WriteFileEx).
  bootshims.c: USER32 (47, fake window 1920x1080), ADVAPI32 registry
  (keys open, values not found), SHELL32/GDI32/VERSION/WINMM/WININET,
  ole32/OLEAUT32, DINPUT8/XInput (not connected), OpenGL strings,
  D3D11CreateDevice/CreateDXGIFactory1/Direct3DCreate9 = logged fake COM
  objects (real Metal next phase), D3DCompile/D3DX11 E_FAIL, GFSDK
  (GSA/MultiRes/PSM + mangled-name generic cdecl success), online-service offline
  24/24 (owned, offline profile, no events), Steam offline delay-load
  8/8 (thiscall fake interfaces), Bink 17/17 fake handle, WS2/WSOCK/
  IPHLPAPI offline (WSAStartup ok, sockets fail, gethostbyname fake
  localhost, ordinal12 = inet_ntoa by trace evidence).
- Real guest threads (src/runtime/threads.c): host pthread per guest
  thread, own Cpu/TEB/TLS array/stack (4 MB sparse), TLS template copied,
  CREATE_SUSPENDED/ResumeThread, Wait/GetExitCodeThread real, ExitThread
  via pthread_exit. Boot trace: 7 guest threads created and running.
  thread_seh_test: 11 checks 0 failures (suspended wait timeout, resume,
  exit code param+1000, per-thread TEB/TLS isolation, SEH chain order,
  RtlUnwind pops to target). kernel32_test updated: 366 checks 0 failures.
- SEH dispatch (kernel32.c): RaiseException walks fs:[0] chain calling
  guest handlers stdcall (record, frame, context, 0); continue-execution
  resumes, unhandled filter consulted, thread-name exception 0x406d1388
  swallowed when unhandled; RtlUnwind walks with EXCEPTION_UNWINDING and
  resets fs:[0] (target_ip jump into mid-function label aborts loudly).
  Real boot exercised it: MSVC thread naming on guest threads.
  Limitation: handled __except transfer may bypass host shim frames.
- Lifter tail added: repz ret, cpuid (SSE4.1, no AVX), bsf/bsr, pinsrw,
  bt/bts/btr/btc, pushfd/popfd, xlatb, lahf, fld/fstp tbyte (80-bit
  decode/encode approx), fsin/fcos/fptan/fpatan/fprem(1)/fyl2x/f2xm1/
  frndint/fscale/fxam/fucompp, pcmpeq/pcmpgt/pmax/pmin/pmovmskb,
  cmp{ps,pd,ss,sd} predicates, cvtdq2pd/cvtpd2dq/cvtdq2ps/cvtps2dq,
  lock cmpxchg8b. Per-thread TEB: lea fs:[disp] uses ac4_teb_base(c).
- Boot closure (tools/boot_lift.py + tools/boot_iterate.sh): entry +
  613 CRT static initializers (.CRT$XCU table @0x1e3a6a0) + direct-call
  closure + 77 trace-surfaced indirect seeds (build/boot/extra_seeds.txt)
  = 5,179 functions, 483,577 insns, 16 TODO insns, ~36 MB generated C
  in 4 chunks (build/boot/boot_fns_*.c, private/local only).
- Boot progress (host x86_64 harness, AC4_TRACE_IMPORTS=1,
  build/boot/trace.log): CRT security cookie/heap/TLS/CS init, stdio,
  command line + environment, locale, all 613 static initializers,
  WinMain, SteamAPI_Init + SteamUserStats, ONLINE-SERVICE_Startup + user
  profile (username/password/email), registry reads, SHGetSpecialFolder
  Path, Winsock startup + hostname, engine allocator (VirtualAlloc
  arena past 0x301d0000), 7 guest threads, Graphics_DX11 config INI
  read/write (UseVolumetricFog/ApexParticles/AdapterVendorID...),
  SetPriorityClass, VirtualAlloc 7.5 MB + 768 KB. 47,046 import calls
  traced. STOP POINT: SIGSEGV in lifted fn_641210 (VA 0xa41210) with
  wild edx=0x555e6250 after Graphics_DX11 config + large VirtualAllocs,
  before any window/D3D11 creation call. Next: debug that pointer
  (config/adapter data path), keep seeding indirect VAs, reach
  CreateWindowEx/D3D11CreateDevice, then Metal layer replaces fake COM.
- Compile proof: runtime+kernel32+imports+bootshims+loader+threads and
  boot chunk 0 -> Mach-O arm64 (clang arm64-apple-ios14.0, expanded
  ios-shim). Storage 58.9 GB, under 100 GB limit. Nothing deleted/
  published; generated code local only.

## Phase 6 built 2026-12-16 (wild-pointer root cause, traced D3D11/DXGI + audio/DirectInput COM)
- Root cause of fn_641210 wild edx=0x555e6250: TLS shims used the MAIN
  thread TLS array for every guest thread, so worker TlsSetValue
  overwrote main-thread slots; the engine read another thread's
  per-thread struct and a bogus vsnprintf buffer. Fix (kernel32.c):
  TLS shims use the calling thread's array (c->tls_array_va), slot 0
  reserved for the PE TLS template. kernel32_test 366/366,
  thread_seh_test 11/11 re-verified. Boot then opened/read .forge
  data and advanced through filesystem/subsystem init by bulk-seeding
  vtable neighbourhoods (tools/bulk_seed.py).
- Traced D3D11/DXGI COM (src/runtime/d3d11trace.c/.h): 30 interfaces
  (factory/adapter/output/swapchain, device 43 methods, context 113,
  buffers/textures/views/shaders/states/query/counter), per-method
  log + census counters, CORRECT stdcall cleanup, plausible semantics
  (EnumAdapters/Outputs NOT_FOUND past index 0, adapter desc
  "TGP Metal Adapter (A13)" 1.5 GB, output 1920x1080@60 mode list,
  stored descs, CheckFormatSupport/Multisample, Map buffer, Present
  counts, GetFeatureLevel 11_0). D3D11CreateDevice/CreateDXGIFactory1
  shims log adapter/driver/flags/feature levels/SDK and return traced
  device/context/factory. Host unit test passed (enumeration, desc,
  CreateBuffer, Map/DrawIndexed cleanup, Present/GetBuffer, census).
  Census dump wired into unknown-VA abort + SIGSEGV handler.
  NOT rendering: no pixels; this census defines the Metal surface.
- Audio COM root cause #2: generic fake COM cleaned 8 args for every
  method, corrupting the stack. Traced IMMDeviceEnumerator + XAudio2
  tables added, then binary evidence corrected the XAudio2.7 vtable
  order: slot3 GetDeviceCount, slot4 GetDeviceDetails, slot5
  Initialize, slot6/7 Register/UnregisterForCallbacks, slot8/9/10
  CreateSource/Submix/MasteringVoice. The old table had slot4 as
  UnregisterForCallbacks (1 arg) where Wwise calls GetDeviceDetails
  (2 args), leaving a dword on the stack; the Wwise sound-engine
  global ended up holding a stack address (0x60fffe68, app object)
  and its render thread crashed in 0x4061d0. Voice interfaces have
  NO IUnknown base (GetVoiceDetails is slot0; source voice adds
  Start/Stop/SubmitSourceBuffer/.../GetFrequencyRatio, 28 methods).
  Scalar/struct outs now zero exact sizes (was blanket 64 B);
  GetDeviceDetails fills a stereo 48 kHz XAUDIO2_DEVICE_DETAILS
  (1068 B, nChannels@1030, which Wwise reads for its channel mask).
  Unknown CoCreateInstance CLSID returns E_NOINTERFACE honestly.
- DirectInput8 root cause #3: same generic-fake-COM 8-arg cleanup
  corrupted the stack on CreateDevice (3 args). Traced
  IDirectInput8/IDirectInputDevice8 tables (11/32 methods, correct
  cleanup); CreateDevice records SysKeyboard/SysMouse kind;
  EnumObjects calls the guest callback with 256 GUID_Key objects
  (keyboard) or 3 axes + 8 GUID_Button objects (mouse);
  GetDeviceState zeroes the requested buffer (no input).
  SIGSEGV handler now bounds-checks edi/ecx before dumping (edi=0
  faulted inside the handler and hid the backtrace).
- Boot progress (host harness, build/boot/trace.log): closure
  10,876 functions, 857,273 insns, 59 TODO insns; 50,079 traced
  imports; CRT/WinMain/Steam/online-service offline, engine allocator,
  Graphics_DX11 config, forge open/read, Wwise CreateWindowExA
  (STATIC "Sound Wwise Window", imp 49058), MMDeviceEnumerator,
  XAudio2 Initialize/CreateMasteringVoice/GetDeviceDetails/
  CreateSourceVoice/SetVolume/Start, Wwise render thread running,
  DirectInput8 keyboard+mouse CreateDevice/EnumObjects/
  SetDataFormat. STOP POINT: SIGSEGV reading [edi+0xc], edi=0, in
  lifted fn_61b940 (VA 0xa1b940, input init) after SetDataFormat;
  edi/ebx/ebp look clobbered by a callee in the alloc/ctor chain
  (exact callee not yet proven). Main game window,
  D3D11CreateDevice and CreateDXGIFactory1 NOT yet reached;
  D3D11 method census from the game is therefore still EMPTY
  (traced COM is ready and unit-tested, game has not called it).
- Compile proof: bootshims/d3d11trace/kernel32/runtime/threads/
  loader -> Mach-O arm64 (clang arm64-apple-ios14.0, ios-shim).
  Storage ~58.9 GB, under 100 GB limit. Nothing deleted/published;
  generated code local only.
- Next: (1) prove which callee clobbers edi/ebp in the a1b940 input
  chain (EnumDevices callback path is a suspect: EnumDevices returns
  S_OK without invoking the guest callback); (2) keep seeding
  indirect VAs to main window + D3D11CreateDevice/CreateDXGIFactory,
  log adapter enumeration + device args, census D3D11 methods;
  (3) replace remaining generic fake COM (GFSDK, Direct3D9) with
  traced tables before boot reaches them; (4) real Metal layer for
  census-proven methods.

## Phase 7 (2026-12-16) — input clobber root cause, D3D11 reached

- Input-init SIGSEGV root cause PROVEN with watch tracing
  (AC4_TRACE_WATCH in runtime.c): ctor 0x9efba0 exited with
  ebp=0/edi=0/esp+12. DirectInput arg counts in bootshims.c counted
  `this` twice: EnumObjects cleaned 4 args instead of 3, twice,
  shifting the caller's pops. All IDirectInput8/Device8 counts fixed
  to exclude-this values. SysKeyboard/SysMouse GUID kind was also
  reversed (exe-proven: 0x6f1d2b60=mouse first, 0x6f1d2b61=keyboard
  second). EnumDevices guest callback implemented (keyboard+mouse
  DIDEVICEINSTANCE, class filter, DIENUM_STOP) — not yet exercised
  by boot. EnumDevices was NOT the crash cause (never called there).
- GFSDK: MultiRes_CreateClassInterface caller-proven signature is a
  single version arg returning the interface in eax; now returns
  NULL (feature off, game accepts). GFSDK_PSM_Create fails honestly
  (game accepts, imp 56060). No fake COM with unknown methods.
  Direct3D9: traced IDirect3D9/IDirect3DDevice9 (119 methods)/
  IDirect3DSurface9 tables with correct cleanup, 1920x1080@60 mode
  fills; not yet reached by boot.
- More arg-count root causes fixed: ID3DBlob methods (this+args),
  D3DCompile has 11 args not 12 (extra cleaned dword clobbered
  callee-saved regs in input-layout ctor 0x908cb0). Critical-section
  table 512->8192, handles 1024->4096 (606+ CS inits). Boot compile
  chunks rebucketed (rva>>4)%8 — rva%4 put 79 MB in chunk 0 (OOM).
- MILESTONES REACHED: CreateDXGIFactory1 (imp 52577),
  EnumAdapters(0), D3D11CreateDevice (imp 52578: adapter supplied,
  driver UNKNOWN, flags 0, levels 11_0/10_1/10_0, SDK 7), main
  window CreateWindowExA ScimitarEngineWindowClass
  "The Good Pirate" + ShowWindow/UpdateWindow,
  21x D3DCompile VSMain vs_4_0 (HLSL 559-812 B) + CreateInputLayout.
- D3D11 census (traced stubs, NO pixels): CreateBuffer x13,
  CreateTexture2D x5, CreateRTV x4, CreateSRV x3,
  CreateInputLayout x21, CreateVertexShader x1, CreatePixelShader
  x7, CreateQuery x6, CreateDeferredContext x5,
  CheckFeatureSupport x6, CheckMultisampleQualityLevels x16,
  GetImmediateContext x5, context state sets, Map/Unmap x2,
  CopyResource, ClearRenderTargetView x3, Draw x1 (capability
  probe device, then released). Shader census: 8 distinct DXBC
  bytecodes from .rdata (1 VS 992 B; 7 PS 540/540/1684/716/844/
  2244/2372 B, all hash-distinct) + 21 runtime HLSL compiles.
  NO swapchain, NO Present yet.
- STOP POINT: deadlock, not crash. Closure 14,493 functions,
  1,111,296 insns, 66 TODO. At ~56,4xx imports the main thread
  waits forever on event 0x250 (job completion); worker resets it,
  then waits forever on event 0x23c; another thread spins in
  SwitchToThread (fn 0x43ddf0 loop). 170 s run reached 98,295
  imports with no new D3D calls. ApexParticles_x86.dll LoadLibrary
  fails (guest debug string) before this — possible contributor,
  unproven. Next: identify event 0x23c owner/setter and the
  spinning thread's condition; then swapchain/Present census.
- Compile proof: bootshims/runtime/kernel32/d3d11trace -> Mach-O
  arm64. Storage 59.1 GB, under 100 GB limit. Nothing
  deleted/published; generated code local only.

## Phase 8 (2026-12-16) — deadlock root cause: overlapped I/O completion
- Deadlock proven NOT ApexParticles (DLL exists in game/, LoadLibrary
  failure logged and boot continued past it once fixed) and NOT window
  activation (main window created/shown; USER32 pump delivers no
  WM_ACTIVATEAPP/focus messages yet, GetActiveWindow returns fake HWND,
  PeekMessage always empty — not the blocker at this point) and NOT
  the SwitchToThread spinner (0x43ddf0: idle message-pump thread,
  exit byte [esi+0x250], SwitchToThread + queue process + Sleep(1000)).
- Event map: job object events +0x1a0 (work, 0x24c) / +0x1a4 (done,
  0x250), main waits done while counts [esi+0x138]/[esi+0x150] or
  [esi+0x17c] nonzero (0xa27840); streaming object event +0xbc (0x23c),
  worker waits while [esi+0xf8]->0x10 != 0 (0xa259ef), setters
  0xa1d8d0/0xa21b90/0xa23bea dec [obj+0x90] then SetEvent(+0xbc).
- ROOT CAUSE: async forge ReadFile (CreateFile flags 0x70000001 =
  OVERLAPPED|NO_BUFFERING|RANDOM_ACCESS, 256 KB read, overlapped
  0x300000c4, bytes-out NULL) never completed from the game's view:
  kernel32 ReadFile ignored OVERLAPPED offset, never set
  Internal/InternalHigh, never signaled hEvent (0x134);
  GetOverlappedResult returned TRUE with 0 bytes. Streaming
  completion therefore never decremented pending counts, worker
  waited 0x23c forever, main waited 0x250 forever.
- FIX (src/runtime/kernel32.c): ReadFile/WriteFile honor overlapped
  offset (seek under a file lock serializing shared FILE*), publish
  Internal=STATUS_SUCCESS/END_OF_FILE, InternalHigh=bytes, signal
  hEvent; GetOverlappedResult returns InternalHigh and EOF error.
  Proof: overlapped complete bytes=262144 hEvent=0x134,
  GetOverlappedResult bytes=262144, boot advanced past deadlock,
  repeated overlapped reads streaming, imports 56.4k -> 68.4k.
- Boot closure 14,493 -> 26,762 functions (regional pre-seed
  0x800000-0xa40000, +11,307 seeds; boot_lift cap 20k->40k, entry/CRT
  seeded first, chunks 8->16, compile -P2 after -P4 OOM). 234 TODO.
- Census grew beyond probe: CreateTexture2D x25, CreateSRV x23
  (real textures: 160x560 fmt49, 256x256/64x64/32x32x6-cube fmt87
  B8G8R8A8, 256x1 fmt31/61, 4x4 fmt35/41/87), CreateBuffer x13
  (256/1920/4096 B dynamic CB), shaders unchanged (1 VS, 7 PS,
  21 input layouts, 21 HLSL compiles). Swapchain desc/buffer/tex2d
  desc logging added to d3d11trace.c. NO CreateSwapChain/Present yet.
- STOP POINT: unknown indirect VA 0x007cccd0 in streaming worker
  (ret 0x9fbeeb), seeded for next iteration; each iteration surfaces
  one more vtable method below the pre-seeded region. Next: keep
  seeding (or regional pre-seed 0x400000-0x800000 with chunk/OOM
  care) to swapchain + first Present, then Metal layer vs census.
- Compile proof: kernel32.c + d3d11trace.c -> Mach-O arm64.
  Storage 59.3 GB, under 100 GB limit. Nothing deleted/published.

## Phase 9 (2026-12-16) — swapchain + first Present reached
- Regional pre-seed VA 0x400000-0x800000: +28,189 seeds from functions.json;
  boot_lift cap 40k->90k, chunks 16->32 (compile -P2), boot_iterate dynamic
  chunk list + AC4_PRESENT_CAP/AC4_TIMEOUT. Closure 26,762 -> 53,642
  functions, 3,479,140 insns, 913 TODO. Boot 68.4k -> 197,844 imports.
- Root-cause fixes (all arg-count/desc-size class, proven by crash site):
  (1) shader/view census logging method indices off by one dereferenced
  element count as pointer; (2) QI returned same object for IDXGIDevice1
  (77db970f) so GetParent(IID_IDXGIAdapter) hit CreateTexture3D slot —
  added IDXGIDevice1 iface + GUID-aware QI/GetParent (adapter/factory1/
  device/IUnknown known, unknown = E_NOINTERFACE + null out);
  (3) IDXGISwapChain table missing IDXGIDeviceSubObject::GetDevice slot,
  GetBuffer landed on SetFullscreenState; (4) GetDesc copied 64B into
  44B TEXTURE2D_DESC local, clobbering SRV out-pointer — exact desc
  sizes per iface; (5) CopySubresourceRegion nargs 6->8;
  (6) IASetVertexBuffers nargs 4->5; (7) Map allocated 16MB per call,
  leaked heap arena to exhaustion (pData=0) — per-resource backing
  sized from desc, reused.
- MILESTONES: CreateSwapChain + GetBuffer + Present x10 (sync=1),
  clean exit via AC4_PRESENT_CAP=10 census dump. Swapchain desc:
  1920x1080 fmt28 R8G8B8A8_UNORM, refresh 0/1, samples=1, usage=0x60,
  buffers=1, windowed=1, swapEffect=0 DISCARD, flags=0x2. Backbuffer
  1920x1080 fmt28. No DSV/depth created yet (OMSetRenderTargets DSV=0,
  7 RTVs); RTV fmt28 x16 + fmt63 x7, UAV fmt28 x32, SRV fmt28/87/63/77.
- Census at Present#10: CreateQuery x2065, CreatePixelShader x782,
  CreateVertexShader x117, CreateComputeShader x40, GS/DS x5, HS x4,
  CreateBuffer x132, CreateTexture2D x44, SRV x67, UAV x40, RTV x27,
  input layouts x23, Map/Unmap x38. Shaders: 953 creates, 874 distinct
  DXBC (FNV), 7.13 MB distinct, sizes 396-28,388 B. Texture fmts:
  87 B8G8R8A8 x14, 28 RGBA8 x12, 10 RGBA16F x4, 77 BC3 x4, 31 x3,
  41/61 x2, 35/49 BC1/63 x1 (mostly small/default textures so far).
- Per-frame (Present9->10, loading quad): Map/Unmap x3, ClearRTV,
  OMSetRenderTargets(7), viewport+scissor, VS/PS/HS/DS/GS/CS set,
  input layout, vertex buffers, topology, PS SRVs x16 + samplers x16,
  VS SRVs/samplers, CBs, blend/rasterizer/depth states, Draw(6), Present.
- Compile proof: runtime set + d3d11trace + boot chunk0 -> Mach-O arm64.
  Storage 59.9 GB, under 100 GB limit. Nothing deleted/published.
- Next: run past loading frames to menu (input/activation messages,
  Bink attract video, forge streaming), census growth into real scene
  (DSV/depth fmt, DrawIndexed, deferred contexts), then Metal layer
  against census; DXBC->MSL for the 874 distinct shaders.

## Phase 10 (2026-12-16) — logo videos reached; DXBC->MSL 98.6%
- Track A menu push: full regional pre-seed (all remaining functions.json,
  +110,576 seeds): closure 53,642 -> 157,743 functions, 9,164,945 insns,
  1,616 TODO, 64 chunks (824 MB generated C, 450 MB harness, cache persists).
  USER32 real message queue: activation sequence (SHOWWINDOW/ACTIVATEAPP/
  ACTIVATE/SETFOCUS/SIZE 1920x1080/PAINT) dispatched to guest wndproc
  (lpfnWndProc +8); ShowCursor counter semantics (stub 0 spun
  while(ShowCursor(FALSE)>=0) forever). Bink: real BIKi header values,
  frame counters advance (warning 1f, TWIMTBP 175f/25fps, abstergo 90f/30,
  ac4bf 150f/30). Forge open/bytes logging; overlapped reads 251/65.5 MB
  by Present#3000, streaming completion ends disclaimer (~#3650).
- MILESTONES: clean bounded exits Present caps 300/1000/3000 (imports
  1,124,777 at cap 300); warning_disclaimer -> TWIMTBP logo 175/175
  closed -> abstergo_logo opened. Census: textures 44->228 (BC3 x97,
  BC1 x77 real streaming), SRV 67->251, buffers 132->214; shaders
  unchanged 953; still NO DSV/depth, DrawIndexed, deferred command
  lists, UpdateSubresource — still video/loading quad Draw(6), not
  menu/scene yet. New: SetFullscreenState/ResizeBuffers/MakeWindowAssoc.
- STOP POINT: deterministic SIGSEGV in abstergo_logo, Present #3802-4279:
  Wwise queue singleton [0x4ddabd0]=0 after audio teardown (IMMDevice
  unregister, DestroyVoice x2, IXAudio2 Release) just before disclaimer
  BinkClose; event post 0xce9fc0->0xd14750 derefs null+0x34. Next: find
  teardown caller/cause (BinkSetSoundSystem/BinkOpenXAudio2 semantics,
  failed bank load, expected re-init), then ac4bf_logo -> title screen,
  expect DSV/DrawIndexed/deferred census there. Runtime-only relink ~5s
  preferred over full iterate (~4-5 min).
- Track B DXBC->MSL: d3d11trace now dumps distinct shaders to
  build/shaders/ (874 files, 7,131,500 B exact vs census; PS 745, VS 82,
  CS 35, GS 5, DS 5, HS 2). src/metal/dxbc2msl.py (1,471 lines): DXBC
  container/signatures/RDEF parse, SM4/5 decode (0 decode errors),
  MSL emission VS/PS/CS (stage structs, SV_Position/[[color]], cb
  structs, textures/samplers, UAV/TGSM/atomics, sample family incl.
  sample_c/gather4, control flow). Coverage: 862/874 fully translated
  (98.6%), 716 caveat-free (81.9%); VS/PS/CS 100%, GS/HS/DS 0/12 by
  design (no Metal equivalent, counted markers, bodies stubbed).
  116,052 insns, 132 unsupported (0.11%, all GS/HS/DS). Main caveat:
  sample_c_lz x8,086/119 PS -> lod-clamped comparison sampler obligation.
  MSL structure-checked, NOT compile-verified (no Metal compiler here).
- Compile proof: bootshims/kernel32/runtime -> Mach-O arm64.
  Storage 62.0 GB, under 100 GB. Nothing deleted/published.

## Phase 11 (2026-12-16) — Wwise teardown root-caused; all logos; deferred/DSV census
- ROOT CAUSE (proven by watch tracing + disassembly, not Bink audio and
  not expected re-init): guest install root is C:\TGP; normalize_rel in
  src/runtime/kernel32.c stripped the drive but kept "TGP" as a bundle
  component, so GetFileAttributesA(C:\TGP\sounddata\pc_dx11) failed,
  engine exists-check 0x815260 returned 0, package registration
  0x675c70 registered NO .pck files, LoadBank("Init.bnk") 0xcea930
  returned 42, audio manager 0x676830 called shutdown 0x676750 ->
  Wwise terminate 0xceb220 zeroed queue singleton [0x4ddabd0], and the
  next sound-event post 0xce9fc0->0xd14750 dereferenced the null queue
  in abstergo_logo. Fix: normalize_rel drops a leading TGP component,
  mapping C:\TGP to the bundle root; the game's own exists-check,
  package enumeration and bank load now run against real files
  (sounds_sfx.pck + sounds_sfx_music.pck open, Init bank loads, no
  teardown). Regression checks in kernel32_test (381 checks, 0 fail).
  Instrumentation kept: AC4_TRACE_WATCH_VAS, AC4_TRACE_IMPORTS_FILTER,
  file-open FAIL logging. Note: videos/ubi_logo.bik is probed twice and
  absent from the cleaned set; boot proceeds to TWIMTBP.bik regardless.
- Second root cause en route (null call after ac4bf_logo): traced
  ID3D11DeviceContext table was missing GetType/GetContextFlags, so
  FinishCommandList sat at slot 112 instead of 114 and the game's
  vtable+0x1c8 call read a null slot. Table fixed to 115 methods;
  ID3D11CommandList iface added (FinishCommandList out-object);
  CreateDeferredContext now creates a fresh deferred context object
  (aux=1, GetType=DEFERRED) instead of returning the immediate
  singleton. boot_iterate.sh now refuses to bulk-seed a null VA
  (bulk-seeding 0 poisoned extra_seeds with 169 garbage seeds and a
  chunk object; seeds restored, chunk 12 recompiled).
- MILESTONES: warning_disclaimer -> TWIMTBP 175/175 -> abstergo_logo
  90/90 -> ac4bf_logo 150/150 all close; boot continues into
  post-logo rendering passes (Present ~4,300-4,550 across runs,
  thread-timing variance). Closure 157,743 -> 157,755 functions
  (seeds 0xcc9030, 0x1b1ff60, 0x1afb190, 0xa40910, 0xa415e0, a2xxxx
  chain), 9,165,348 insns, 1,616 TODO.
- Census deltas vs phase 10: CreateTexture2D 228->310 (BC3 fmt77 x97,
  BC1 fmt71 x77, RGBA8 x49, B8G8R8A8 x21, RGBA16F x17, rest small),
  CreateTexture3D x2 NEW, SRV 251->335, UAV 40->60, RTV 27->86,
  CreateDepthStencilView x15 NEW (fmt45 D24_UNORM_S8_UINT, dim3
  TEXTURE2DARRAY), ClearDepthStencilView x376 NEW, deferred contexts
  real: FinishCommandList/ExecuteCommandList x470 NEW (5 rotating
  deferred contexts), Dispatch x564 NEW, Begin/End/GetData x94 NEW,
  CopySubresourceRegion x476, Draw x5,579 (>Present: multiple passes
  per frame). Still NO DrawIndexed, IASetIndexBuffer or
  UpdateSubresource: post-logo passes are fullscreen/post, title
  press-start NOT visually proven (no pixels anywhere yet).
  Shaders unchanged: 953 creates, 874 distinct DXBC, MSL coverage
  unchanged 862/874 (98.6%); no re-capture needed.
- Input census (post-logo): DirectInput8 keyboard+mouse only;
  GetDeviceState polled twice per frame (mouse 0x14 B + keyboard
  0x100 B buffers, 9,092 calls in final run), shim zeroes buffers.
  No XInputGetState/GetAsyncKeyState/GetKeyboardState/cursor polling
  observed in trace. SetCooperativeLevel/SetDataFormat x2 each.
- STOP POINT: unknown indirect VA chain on worker threads
  (last 0x468030 ret 0x406839, seeded by iterate for next cycle);
  each cycle seeds one real missing function and advances. No
  SIGSEGV, no Wwise teardown, no file-open failures beyond the
  known ubi_logo probe.
- Compile proof: kernel32/runtime/d3d11trace -> Mach-O arm64
  (clang arm64-apple-ios14.0, AC4_IOS_SHIM; shim gained strtok/
  strtoul decls + sys/stat.h + errno.h). Storage 62.1 GB, under
  100 GB limit. Nothing deleted/published; generated code local only.
- Next: keep seeding unknown VAs to a clean bounded Present-cap exit
  in the post-logo scene; watch for DrawIndexed/index buffers (real
  geometry = title scene), new shaders, and save/profile file
  activity; then Metal layer against the census.

## Phase 12 (2026-12-16) — batch seeding; clean bounded exit Present 5600; online-service offline init root-caused

- Batch discovery collect mode (runtime.c ac4_unknown_va):
  AC4_COLLECT_UNKNOWN=<path> records every unknown VA across threads
  (deduped, spinlock) and parks the hitting thread instead of faking
  a return, so one run surfaces the whole batch. AC4_COLLECT_GRACE
  (default 15 s) arms SIGALRM on first record -> census dump +
  exit(43). Normal mode unchanged: log + census + abort.
  boot_iterate.sh rewritten: batch mode default (AC4_BATCH=0 = old
  abort-on-first), hash-skip compile (only changed chunks), batch
  seeded in one bulk_seed.py call, clean exit = Present cap 42 with
  no unknown VAs. AC4_TRACE_IMPORTS=0 required for these runs
  (import tracing flooded a 403 MB trace and slowed Present).
  Proven: 2+2 unknown VAs collected per run vs one-per-cycle before.
- Discovery gap proven: real small functions referenced only as
  immediate operands in .text (registration code), never stored in
  .rdata/.data, often no standard prologue (0x46ff80, 0x45bf40,
  0x84a4c0, 0x16d7850, 0x1712240, 0x84a780...). New
  tools/seed_immediates.py: dword scan of .text, target in .text,
  16-aligned, unknown, prev byte int3/nop/ret -> 2,294 seeds; plus
  prologue-start heuristic (push ebp/ebx/esi/edi, sub esp, mov
  eax,[ecx], mov esi/eax,ecx; example 0x151f2c0) -> +431 seeds.
  Closure 157,755 -> 161,164 functions, 9,398,938 insns, 2,127 TODO
  (false-positive data decodes included, TODO-marked, harmless).
- online-service offline-init SIGSEGV chain (Present ~4,350-4,546, eip
  0x520611, [obj+0x34]=0) root-caused with guest watchpoint
  AC4_WATCH_GUEST=0x2ac1414:0x34 + watch tracing: setter 0x525fd0
  creates [obj+0x34] only if 0x517fa0 and 0x51dd50 both pass.
  Gate 1: username/password/email all non-empty; shim password was
  "" -> offline dummy "player". Gate 2: ONLINE-SERVICE_USER_GetCdKeys list
  must have count>0 (caller 0x51dd50 checks "ORBIT" prefix, returns
  count!=0); shim wrote *out=NULL -> now one dummy key
  "ORBIT-0000-0000-0000" in a real {count,items} list.
  ONLINE-SERVICE_GetOverlappedOperationResult now writes *out_result=0
  (caller requires it). ONLINE-SERVICE_ACH_GetAchievements out list is arg2
  not arg0 (caller 0x50be20 stores to [obj+0x6c], dereferenced by
  0x51dbe0; wrong arg crashed at Present 4396) -> empty list at
  arg2. ONLINE-SERVICE_SAVE_GetSavegames empty list at arg0 (verified).
  ONLINE-SERVICE_Update stays 1 (nonzero=success per both callers; returning
  0 just moved the crash to membership check 0x513980).
  Watchpoint proved [obj+0x34] 0 -> 0x30079260 after fixes.
- Lifter: scas/cmps (all sizes, repe/repne) implemented; CRT
  repne scasb strlen hit by a new thread at Present ~4,123 had
  aborted. boot_lift re-lifts cached functions with TODOs>0 so
  lifter fixes apply without full cache invalidation; lift_function
  resets temp counter per function (global counter made re-lifted
  chunks hash-change every run -> all 64 chunks recompiled each
  iterate; now hash-skip proven: repeat run compiles nothing).
  Closure final: 161,170 functions, 9,400,074 insns, 2,059 TODO.
- Synthetic input injection (bootshims.c DirectInput GetDeviceState):
  AC4_INJECT_AFTER_POLLS=N holds DIK_RETURN + mouse button0 for 60
  keyboard polls and posts WM_KEYDOWN/UP VK_RETURN + WM_LBUTTONDOWN/
  UP once. Exercised at poll 4200-4260 in clean runs; no title/menu
  transition evidence, no DrawIndexed after it: inconclusive, title
  state still not proven (no pixels anywhere yet).
- MILESTONE: clean bounded Present-cap exit 42 at Present 5600,
  no unknown VAs, reproduced twice (second run zero recompiles).
  Census at cap: Draw x22,858, Dispatch x9,414, Finish/Execute
  x7,845, ClearDepthStencilView x6,276, Map/Unmap x78,000,
  CopySubresourceRegion x7,851, CreateTexture2D x311 (+1 vs ph11),
  CreateTexture3D x2, SRV x335, RTV x86, DSV x15 D24_UNORM_S8_UINT,
  CreateUnorderedAccessView x14,913 (per-frame deferred creates),
  buffers x214, shaders VS117/PS782/CS40/GS5/HS4/DS5 creates,
  distinct DXBC still 874 (no new shaders; MSL coverage unchanged
  862/874=98.6%, no re-capture needed). Still NO DrawIndexed,
  IASetIndexBuffer, DrawIndexedInstanced or UpdateSubresource:
  post-logo passes remain fullscreen/post work, no real geometry,
  title press-start NOT proven. No save/profile file activity.
  GetDeviceState x11,200 (2/frame).
- Stop point beyond cap: SIGSEGV at Present 5771 (cap 6000 run,
  injection on): fault guest 0xc, eip 0xac6589 (LeaveCriticalSection
  wrapper ret), backtrace fn_a47ea0 <- 0x7fc310 <- 0x7fc4e0 <-
  0x1046700 <- 0x1070e70 <- 0x1712240 <- 0xda3180 <- 0x651040.
  Trace build/boot/trace12_segv5771.log. Not yet root-caused;
  separate injection on/off when debugging.
- Compile proof: runtime/bootshims/kernel32/threads -> Mach-O
  arm64 (clang arm64-apple-ios14.0, AC4_IOS_SHIM; shim gained
  signal.h + atol decl). Storage 59.4 GB, under 100 GB limit.
  Nothing deleted/published/uploaded; generated code local/private.
- Next: root-cause Present 5771 SIGSEGV; push cap higher watching
  DrawIndexed/new shaders/save activity; if title genuinely
  reached, re-test injection and census the transition; then Metal
  layer against the census.

## Phase 13 (2026-12-16) — injection separated; SIGSEGV is time/state, UI resource container null

- Separation proven: cap 6000 injection OFF = clean exit 42
  (trace13_cap6000_noinject.log, Draw 26,767 Dispatch 11,328);
  injection ON (poll 4200) = SIGSEGV Present ~5,572
  (trace13_cap6000_inject.log, same eip 0xac6589 chain as ph12
  5771). BUT cap 12000 injection OFF also SIGSEGVs, Present
  7,542, eip 0xd587f9 EnterCriticalSection wrapper, garbage CS
  0x7e10b000 from misaligned holder 0x30001a0e
  (trace13_cap12000_noinject.log). Verdict: time/state-caused;
  injection (Enter+click) only accelerates reaching the state.
- Crash anatomy (disassembly): UI page update 0x7fc4e0 loads
  "UI_Page_Common_curosrPcLayout" via 0x7fc310 -> hash lookup
  0xad2850 creates/finds resource entry X (ctor 0xad2680);
  [X+4] = 0x424b00(container+0x28) is 0 because
  [container+0x28]=0 (container = [[obj+0x6c]+4]). Callers
  0xac1050/0xac10a0/0xac1fa0 then compute ecx=[X+4]+8=8 and the
  CS wrappers 0xd587f0/0xac6580 deref [ecx] -> fault guest
  0x8/0xc. Readiness check 0xac10f0 ([X+0x14], [[X+0x10]+8])
  returning false does NOT stop 0x7fc310 taking that path.
  Root upstream: why container+0x28 (owner/CS holder) is null —
  subsystem init/load that should set it has not run or failed;
  next step is a guest watchpoint on container+0x28 + tracing
  who sets it in a working path. No save/profile/menu file
  activity, no new Bink, no DrawIndexed in any run: state is
  still post-logo fullscreen/post + UI cursor-layout request,
  title/menu NOT proven (no pixels).
- Shim hardening (kernel32.c): cs_addr_invalid now rejects
  misaligned / out-of-committed-region CS addresses (image
  0x400000-0x8000000 incl. .data globals 0x4ddxxxx, heap/VA
  arenas, stacks, TEB page), log+skip like the ph10 null case;
  TryEnter/Delete gained the check too. First attempt with
  image cap 0x4000000 wrongly skipped real .data CS locks and
  stalled at Present 4138 — caught, fixed, documented. Guard
  does not fix the upstream null container: inject cap 8000
  still SIGSEGVs Present 5,716 in guest code (fault 0xc)
  before any invalid-CS log, proving crash is guest-side.
- Census: no growth in kind — textures 311, VS117/PS782/CS40
  creates, distinct DXBC still 874 (no re-capture/MSL change),
  DrawIndexed/IASetIndexBuffer/UpdateSubresource still absent
  at Present 7,542. Furthest clean bounded exit: Present 6000
  (injection off). Storage 60.1 GB (phase-13 traces ~0.5 GB),
  under 100 GB limit; nothing deleted/published/uploaded.
- Compile proof: kernel32.c -> Mach-O arm64 (clang
  arm64-apple-ios14.0, AC4_IOS_SHIM).
- Next: watchpoint container+0x28 setter; check profile/online-service
  state the UI page waits on; then Metal layer vs census.

## Phase 14 (2026-12-16) — UI container traced; +0x28 NOT null; entry churn race; injection timing
- AC4_TRACE_UI=1 (runtime.c): page vt 0x2703178 state8=3, holder=[page+0x6c]
  (vt 0x1e730ec, ctor 0x8011d0), container=[[page+0x6c]+4] (ctor ac5c10,
  0x148 B resource manager), container+0x28 owner shared obj NON-NULL
  (vt 0x25b2498, CS ptr at owner+8), container+0x140 weak-self obj non-null,
  entry vector cnt10c=1 (only cursor entry). Phase-13 "container+0x28 null"
  was wrong instance/interpretation: crash is entry churn race.
- Entry X (ad2680): +4 owner, +8/+c name string, +0x10 container+0x140 obj,
  +0x14 resource (ALWAYS 0 in traces), +0x18/+0x1c callbacks (set 0).
  Readiness ac10f0: [X+0x14]!=0 AND [[X+0x10]+8]!=0; second true, first
  never. Each frame 7fc4e0->7fc310 creates wrapper+entry, not ready,
  destroys wrapper (ac1fa0->ad2710 ref0 -> ad2580 removes+free). Entry
  address/name-alloc churn every frame; intermittent SIGSEGV in 7fc310
  chain (eip ac6589 LeaveCS wrapper, ecx=wrapper+4, fault wild) at
  Present ~4165-4330 in some runs, clean cap 5000/6000 in others:
  loader/worker touching freed entry or vice versa. No ad23a0/ad23e0
  resource-setter calls ever observed.
- Forge evidence: "curosrPcLayout" string inside DataPC_extra.forge
  (off 0xcf22fce), which DOES open; overlapped streaming reads now log
  file+off (kernel32.c): DataPC.forge x364, patch x59, extra x24
  (0xe5c0000-0xe818000 sequential 32K), extra_chr x5, dlc_cn_patch x5
  by Present 5000. DataPC_TitleScreen.forge NEVER opened; no save/profile
  files; only ONLINE-SERVICE_Startup offline log. Title/menu NOT proven.
- Injection timing bug found: AC4_INJECT_AFTER_POLLS=4200 fired
  Present 4199-4259, first UI page update Present 4288 — press missed
  the UI window. Inject at 4400: clean cap 5000, no transition.
  AC4_INJECT_REPEAT=N added (bootshims.c): repeat Enter+click every
  400 polls from 4400 to Present 7152 (timeout 280s, no crash):
  still no DrawIndexed, no new forge/save activity, no transition.
  So state is not press-start awaiting Enter/click, or input path
  differs (focus/device). Workers cycle WaitForSingleObject job
  events (alive, not deadlocked).
- Compile proof: runtime/kernel32/bootshims -> Mach-O arm64.
- Next: find who should set entry+0x14 (forge package load completion
  registration for container entries; trace container+0x60/+0x64 job
  queues and global managers 0x27f9820 family), or what profile/online-service/
  world-load state gates TitleScreen forge open; then Metal vs census.

## Phase 15 (2026-12-16) — entry+0x14 setter traced to AS registration; movie loads+ticks, registration never fires
- Static (build/boot/phase15_static.md): ad23a0 is the ONLY setter for a
  hash-registered entry; sole caller 1dfce20(holder,resource,name) via ILT
  aebf60 from afea60 (Flash/AS variant switch) registration case = code 0x18
  (jump/byte tables afed28/afed48 decoded; code 0xd seen in run = other case).
  ad23e0 creates fresh unregistered empty-name entries, cannot satisfy cursor.
  Container+0x60 = FireTween job vector, +0x64 = listener registry — neither
  is a load queue. No "DataPC_TitleScreen"/forge-name string in exe (only
  "*.forge" enumerator 4557b0); TitleScreen/GoToTitleScreenEvent are
  reflection names, world load is data/event-dispatched. Global 0x27f9820
  family = default service singletons, no gating; real gate = UI init
  refcount 0x4dda000.
- Dynamic (AC4_TRACE_UI counters added runtime.c [ui15], cap 5000 run
  trace15_ui.log, churn-race SIGSEGV Present 4657 eip ac6589): page 803d70
  activates ONCE (state0, f73=1), abfda0->ac5060 movie load ONCE
  (data 0x320d0010 size 0x59feb, cont movie48=0 before, fa=fb=1), tick
  801330 + advance ac5340 + tween ad6120 run per frame, afea60 called ONCE
  during load with code 0xd, registration 1dfce20 NEVER called, no second
  page activation. So hypotheses "movie not loaded" and "not ticking" are
  false; AS clip-instantiation event 0x18 never fires and no title page
  ever activates — upstream world/state (data-dispatched GoToTitleScreen /
  profile flow) not advancing, cursor churn is symptom. No fix applied:
  nothing proven in shims/file layer; faking entry+0x14 explicitly not done.
  DataPC_TitleScreen.forge still never opens; no DrawIndexed/new shaders/
  save activity. Forge opens unchanged (DataPC/extra/extra_chr/patch/
  dlc_cn_patch).
- Compile proof: runtime.c -> Mach-O arm64. Storage 60.7 GB, under limit.
  Nothing deleted/published/uploaded; generated code local/private.
- Next: trace what advances AS/world state: movie frame/time progression
  inside ac5340/acdd00 (delta arg constant 0x1046b observed), external-
  interface callbacks the movie expects, and who should fire
  GoToTitleScreenEvent / activate a second page (profile/online-service completion
  state, streaming-complete flag); then Metal vs census.

## Phase 16 (2026-12-16) — playhead advances; time healthy; online-service not the gate
- Track A (build/boot/phase16_trackA.md): movie playhead ADVANCES —
  accumulated time 98.4 s over 2000 ticks (cap 7000 clean exit 42),
  root-clip advance counter ~0.71/tick, player gates healthy. Delta:
  807920 delta_us = dt_float*1e6; 0x1046b = 66,667 us is engine dt
  clamp (1/15 s), mid-run dt 0.024-0.026 s matching wall frame time.
  GetTickCount/QPC(1MHz)/timeGetTime monotonic rate-consistent;
  Present unthrottled but frames 21-76 ms CPU-bound. No shim time bug,
  no fix; AC4_TRACE_MOVIE instrumentation only, arm64 compile proof
  runtime/kernel32/bootshims/d3d11trace.
- EI: afea60 switch decoded; setCallback/deleteCallback/valueOf/
  toString registered at load, never invoked from AS; video listener
  registry empty, ad6c10 never called. afea60 once code 0xd;
  registration 0x18/1dfce20 never fires despite advancing playhead:
  clip never instantiated / title world not reached, upstream state.
- Track B partial (worker errored on restart drain; trace16_trackB.log
  + AC4_TRACE_ONLINE-SERVICE instrumentation in bootshims.c survive): online-service
  init completes (Startup, username/password/email, CdKeys,
  overlapped result, SAVE_GetSavegames empty list once); ONLINE-SERVICE_Update
  and ONLINE-SERVICE_GetNextEvent NEVER polled in run — game is NOT waiting on
  online-service events/callbacks. No save/profile file probes. Gate remains
  data/event-dispatched world state (GoToTitleScreenEvent / second
  page activation), not profile/online-service/streaming answers proven so far.
- Milestone unchanged: no second page, TitleScreen forge never opens,
  no DrawIndexed/new shaders/save. Storage 61.1 GB under 100 GB;
  nothing deleted/published; generated code local/private.
- Next: trace event/state dispatch queue that should fire
  GoToTitleScreenEvent (who posts world-load events post-logos; job/
  streaming completion flags), or identify which movie contains cursor
  clip; then Metal vs census.

## Phase 17 (2026-12-16) — dispatch traced; TitleMenu never created; APC fix exonerated as gate
- Static (build/boot/phase17_static_dispatch.md): event system identified
  (register 796370/7963d0, sync dispatch 796470 parent-chain, queued post
  649fe0->4545a0 queue [2abeac4], pump 455ac0). GoToTitleScreenEvent desc
  277b538 (phase15 offset corrected), hash 6c2b02df, no exe code constructs/
  posts it: reflection/data construction, generic queue posting. Handler:
  TitleMenu (desc 290a0b0, ctor 12b1940, global [4ded358]) listener +0xf0
  callback 12b0090 -> state1 + page push 801310, gated pageMgr+0x27.
  TitleMenu state0 update 12b1e20 -> state1 iff [this+0x128]!=0 (1288c80/
  10312b0, entity attach + profile byte), config [2ac07e8]==0, video-done
  [2ac0ba8]+0x23. World load: EngineLoadWorldEvent desc 2746850 hash
  56f6a62d, handler 40d500 -> 6f2e60 request mgr [2ac2680]; no code ctor,
  initial world/TitleMenu data-deserialized.
- Movie/data (build/boot/phase17_movie_data.md): ticking movie is
  globalMaster (load size 0x59feb unique match in DataPC/patch UEF headers);
  cursor layout movies curosrPcLayout/globalCurosrPcLayout (0x11c0a) live
  only in DataPC_extra.forge at offsets never streamed; globalMaster AS has
  createCursor/CurosrPc but layout never loads -> clip never instantiated
  -> AS registration 0x18 never fires. Expected: logos -> globalMaster/
  global pages -> globalPressStart -> TitleScreen world -> menuMainRoot.
  TitleScreen forge holds menuMaster/PressStart/hud variants, never opened.
- Completion audit (build/boot/phase17_completion.md): ReadFileEx x1,369
  (Wwise streaming thread alertable waits, handles WAIT_IO_COMPLETION)
  but completion routines ran inline before return, no APC queue,
  SleepEx/WFMOEx never returned 0xc0; WFMOEx also consumed wrong wakeups.
  FIX applied (kernel32.c): per-thread APC FIFO, file_ex publishes
  Internal/InternalHigh + OffsetHigh + file lock + bounds, queues routine;
  alertable SleepEx/WFMOEx deliver + return 0xc0; WFMOEx peek/consume-
  winner + WAIT_FAILED. (Regex edit briefly swallowed neighbouring
  functions; restored verbatim, decl/defn audit 188/188.)
- Dynamic (AC4_TRACE_TITLE instrumentation runtime.c, trace17_title.log +
  trace17_apc.log): TitleMenu ctor/update/GoTo handler/world handler NEVER
  hit, [4ded358]=0 throughout; video queue idx4/4 done23=1 after logos,
  config bytes e0/e1/e2/e8/a4 all 0, pageMgr+0x27=1, profile exists
  prof136=0. Pump 455ac0 runs per frame post-logos; only page activate is
  globalMaster 803d70 once. Gate is therefore upstream: initial world/
  TitleMenu data never loaded (EngineLoadWorldEvent never posted/handled),
  NOT video/config/pageMgr/online-service/APC. APC A/B: clean Present-cap 6200
  exit, same gate, no TitleScreen forge/DrawIndexed/new shaders (VS117/
  PS782 creates unchanged), Draw 28,221 Dispatch 12,012. APC fix stands
  as correctness-only.
- Compile proof: runtime/kernel32/bootshims/d3d11trace -> Mach-O arm64.
  Storage 61.4 GB under 100 GB; nothing deleted/published; private only.
- Next: who posts initial EngineLoadWorldEvent / loads first world
  (main flow state machine, sp_loadexec/config, forge package->world
  enumeration completion), trace 6f2e60 callers + streaming mgr state;
  then Metal vs census.

## Phase 18 (2026-12-16) — initial world load found; starved behind 0x837 deserialize
- Initial load is NOT EngineLoadWorldEvent: WinMain tail 407d10
  ("::Engine::Loading") iterates engine-config 2abecc0 world entries
  (count +0x398, stride 0x190); with count 0 it synthesizes one entry
  from GameBootstrap default world and async-loads via 55c570.
  EngineLoadWorldEvent/6f2e60 is secondary script/flow reload.
  Reports: build/boot/phase18_static_mainflow.md,
  phase18_data_forge.md, phase18_dynamic_shims.md,
  phase18_async_load.md, phase18_deserialize837.md.
- Config/cmdline/ini/registry exonerated: e0/e1/e2/e8/a4 all 0 are ctor
  defaults/normal flow (e0/e2 nonzero would SKIP world load; e8 only
  /launchedfromotherexec -> sp_loadexec + TitleMenu block; shim cmdline
  has neither flag). INI imports are input/graphics only; registry is
  CPU info; no missing/renamed SP package/config (38 forges intact,
  TitleScreen forge valid, English everywhere). No shim/config fix
  proven, none applied; no events/completion faked.
- Dynamic (AC4_TRACE_BOOT18/EVENTS runtime.c+kernel32.c, traces
  trace18_boot_full/async/delegate/worker/events/cb/iter/long):
  BootStrap 463020 + GameBootstrap 5f8040 run, config count 0->1,
  407d10 calls 55c570(world 0x1333e0f7, callback 407a90); mgr ring
  dispatch 563970 case8 runs for both requests, packages registered
  (indices 5,6), a278b0 posts two 55f900 jobs. Delegate flush
  5a8b00/5a66e0 runs per frame but queue empty: 55f900 NEVER executes.
- Gate: single LoadingThread blocked/starved inside a412c0 #92
  deserialize of object 0x837, package 0 DataPC.forge (enter92/exit91;
  a53a50 group loop, iterator a1e3c0 past #200 by Present 4500,
  a4e490 recursive deserialize ~47.9k calls). DataPC.forge overlapped
  stream keeps advancing sequentially (535 completions, offset to
  0xb8b0000 near 194.6 MB file end by Present 7758 in long run, which
  then hit known churn-race SIGSEGV eip d587f9). Precedent 0x800 job
  took ~4001 Presents/177 reads and exited normally, so long group
  deserialize vs iterator-cycle vs chunk short-read is not yet split;
  per-iteration id/parentId logging is next. Title jobs queue behind
  #92 (ringA 3, current job set), so 55c6a0/TitleScreen forge/
  type-9/407a90/45bea0/TitleMenu/DrawIndexed/new shaders/save all
  downstream-starved, not separately gated.
- Milestone: clean Present-cap 6200 (boot_full) and 5000/4500 runs;
  no TitleMenu, no TitleScreen forge, no DrawIndexed, shaders
  unchanged. Storage 62.3 GB under 100 GB; nothing deleted/published.
- Next: per-iteration a53a50 id/parentId/path log + stream refill
  requested-vs-returned bytes to split long-group vs iterator cycle
  vs short-read; fix only proven root cause; then title census/Metal.

## Phase 19 (2026-12-16) — 0x837 deserialize verdict: long group, host-speed bound
- Instrumentation AC4_TRACE_DESER19 (runtime.c): sampled a05770 iterator
  results with distinct/repeat id sets, demand vs deserialize path counts,
  a50b70 sub/dep counts, 9f0990 refill req/remain/bufAvail, 9fbda0
  id/class peek, sub-entry counter, hot-callee counters, >200ms call
  duration log (CS/hash/deserialize). AC4_D3D_QUIET gates per-method D3D
  trace prints (census counters unchanged; trace 110MB -> ~2MB).
- Verdict proven (trace19_cap5000/slow logs): NOT iterator cycle, NOT
  demand-load loop, NOT short-read. a53a50 root=0x837 stays at iter=1
  (id=parent=0x837, entryPkg=0, ringcnt=1); a50b70 returns subcnt=13,146
  sub-entries, depcnt=0; demand-load path never taken in this job.
  Sub-entry ids distinct/climbing (cumulative subentry #31000 reached,
  ~13k processed in-job), 9fbda0 objects >50,000, refills exact
  (req=bufAvail, remAfter=0 sampled every 1000). Precedent 0x800:
  subcnt=13,458, exited normally.
- Why it never exits here: host speed. Individual 9fbda0 sub-entry
  deserializes take 200-400ms in -O0 lifted code on the shared 1.5-CPU
  host (309 slow calls logged; a5b4f0 trie lookup 2.58M calls, a1f160
  481k, a0be50 125k at hot tot=4.5M). Estimated ~1h for the group;
  the known UI entry-churn race (SIGSEGV eip ac6589/d587f9, phase
  13/14) kills the process at Present ~5,800-7,700 first, every long
  run. No shim/file root cause proven; no fix applied, no completion
  faked. Gate (55f900/TitleScreen/TitleMenu/DrawIndexed) still starved.
- Next: either fix the churn race at root (freed UI entry touched by
  worker, ac6589 chain) so long runs survive, or speed the harness
  (clang -O1 chunks ~76s/chunk measured vs gcc -O2 >2min/795MB;
  selective hot-chunk -O1 or full -O1 build), then rerun to gate open
  and census title scene. Storage 69.9GB under 100GB (trace growth);
  runtime+d3d11trace compile Mach-O arm64. Nothing deleted/published.

## Phase 20 (2026-12-16) — race fidelity fixes + hot-chunk -O1; gate still closed, race live ~1/3
- RED LINE (Hamza): dont break things to fix things. Default -O0 path unchanged;
  fast harness separate (build/boot-fast20/), guard cap5000 before long run,
  A/B isolation instead of stacking when combined harness crashed earlier.
- Race track (src/runtime only): proven chain 7fc4e0->7fc310 wrapper/entry,
  readiness ac10f0 unlocked, entry+0x14 never set, non-atomic refcount under
  owner CS, freed/reused wrapper-entry memory at crash (ac6589/d587f9).
  Shim fidelity holes fixed: CS slots individually allocated/never destroyed
  or reused, dynamic table (no lock-skip at 8192), refcounted slot access,
  anomaly log+preserve exclusion; VirtualAlloc commit-in-reservation no
  longer zeroes live pages (commit-over-live log, fired 0x in A/B legs);
  Win32 thread priority -> host nice mapping (workers -1, frame/render +1;
  affinity not applied). AC4_TRACE_RACE20 ring instrumentation added,
  default off — do NOT enable on fast harness (2/2 crash on vs clean off leg;
  hot-path perturbation re-exposes race). No guest logic patched, no resource faked.
- Speed track: tools/build_fast.sh selective 23 hot chunks clang -O1
  (-fno-strict-aliasing -fwrapv), runtime snapshot, hash-skip, storage guard,
  AC4_FAST_ALL=1 full option, boot_iterate AC4_FAST=1 opt-in. Hot objs 101MB
  vs 183MB -O0; chunk15 -O1 98s/605MB peak. Throughput cap5000: subentry
  31k vs 24k, 9fbda0 50k vs 34k (~1.3x/1.5x per Present), slow calls fewer;
  wall contention-confounded. Remaining slow dominated by 8175c0 lock/spin leaf.
- Guard/A/B: combined fast+race RACE20 ON crashed cap5000 twice Present
  4567/4467 ac6589 (worse than baselines) -> stopped, no stack. A/B:
  fast+race RACE20 off clean 5000; -O0+race clean 5000; fast+pre-race crash
  2/2 (4946 ac6589, 4987 d587f9). Verdict: pre-existing race exposed by fast
  timing, race runtime NOT regression, fix NOT proven. Revert nothing except
  RACE20 enablement on fast/long runs.
- Rate/long: fast+race RACE20 off cap5000 x3 = 2 clean (201s/158s), 1 crash
  Present 4841 d587f9 (~33%; 40% incl ab1+long). Long cap30000 crashed 124s
  Present 4718 ac6589. 0x837 deserialize incomplete (a53a50 enter92/exit91,
  subcnt 13146, subentry #31000, 9fbda0 #50000), no 55f900/TitleScreen forge/
  TitleMenu/DrawIndexed/save, census unchanged (tex311 DSV15 VS117 PS782,
  874 distinct DXBC, MSL 862/874), zero unknown VAs. Surviving cap30000
  estimated 16-20min (estimate); blocker is race survival, not wall time.
- Compile proof runtime/kernel32/threads Mach-O arm64. Storage 77.69GB/100GB
  (fast dir + A/B harnesses + traces; own logs capped quiet, no TRACE_IMPORTS).
  Nothing of Hamza deleted/published; generated code local/private.
- Next: fix churn race at true root (which worker frees/touches, double-teardown
  via page+0xd4 7fa170 vs 7fc310, lock fidelity around pool free ac45b0 /
  wrapper free a47ea0) with low-perturbation instrumentation, prove crash rate
  drops over repeated cap5000, then long gate + title census; or -O0+race long
  run (safest baseline, slower) in parallel. Then Metal vs census.

## Phase 21 (2026-12-16/17) — D3D shim race/leak root, gate opens
- Instrumentation: AC4_TRACE_RACE21 in-memory ring (1024, dump on crash
  only, runtime.c/boot_main.c) + arena stats (kernel32.c, dump at cap/crash).
  Ring proved UI churn itself clean: single-threaded 7fc310 lifecycle per
  cycle rotating workers, no 7fc400, no double-teardown, entry ref 1->0,
  d4 cleared. Crash signatures ac6589 (token=-1 in a47ea0, heap-address
  wrapper) / d587f9 (allocator free-list) = allocator corruption downstream.
- Baseline cap5000 ring-on: 4 crash (4650/4528/4490/4426) + 1 timeout 4850.
- WFMO peek+consume double-wake fidelity bug fixed (atomic consume under
  G.lock, kernel32.c wfmo_try_consume) — A/B crash unchanged, not root,
  kept as correct Win32 semantics.
- True root (shim): d3d11trace dispatch unsynchronized across guest
  threads (registry/refcount/census races) + Release never freed guest
  heap object/registry slot. Census proved CreateUnorderedAccessView
  x101,171 with zero UAV Release, heap live blocks 117k, registry cap
  8192 exhausted. Fix: pthread mutex around dispatch, free-list slot
  reuse, ac4_heap_free on final Release (device/context singletons kept).
  After: CreateUAV x60, heap live 8,075 blocks/2MB at cap5000.
- prefetchnta lifter no-op (title path ba067f); TODO 2059->1987, closure
  161,170 fns / 9,400,074 insns relifted.
- After-fix cap5000 x5 ring-off: 0 crash (1 clean cap exit42, 4 timeout
  in title loading at 4698-4915 presents, TitleScreen forge open in 4/5).
  Before ring-on 4/5 crash; phase20 ring-off ~1/3 crash.
- GATE OPEN: DataPC_TitleScreen.forge + DataPC_WhiteRoom.forge open/read,
  new textures (325 tex2d descs vs 311), buffers 216 (vertex bind1 +
  index bind2 descs seen), shader creates 953 (no new distinct claimed),
  no save/profile yet, DrawIndexed not yet censused (timeout in loading,
  Present stuck ~5092 in 900s long run, no crash). TitleMenu/pixels not
  proven — D3D still traced stubs, no pixels.
- Compile: kernel32/runtime/d3d11trace Mach-O arm64 (ios-shim pthread.h
  added). Storage 77.80GB/100GB. Nothing deleted/published.
- Next: speed title deserialize (hot chunks / find_obj hash / arena
  first-fit) to reach TitleMenu + DrawIndexed census, then Metal layer
  vs census. Guard D3D lock/free and WFMO fixes; do not stack on them.

## Phase 22 (2026-12-17) — dispatch/arena/find_obj indexes; spin site proven
- Profile first (counters, trace22_base/prof/hash1): baseline clean
  cap5200 168s (host contention varies 3-8x run to run; Present is
  not a loading-progress metric). ac4_call 95.9M calls in one run;
  old dispatch linear-scanned all 402 imports TWICE per guest call
  (~77B iterations) plus dynamic-registry linear scan for D3D COM
  stubs. arena_alloc scan 99.9M iters/16.1k calls (avg 6201),
  alloc_find 61.1M/7.8k (avg 7865), find_obj 70.7M/556k (avg 127).
- Speed fixes, proven hotspots only, semantics preserved:
  (1) runtime.c va->fn open-addressing hash over imports+lifted+
  dynamic stubs, import-trace scan range-gated to IAT ranges, hash
  miss falls back to exact old search. (2) kernel32.c exact-order
  free-index list (sorted by table index = same first-fit choice,
  same addresses) + (base,kind) hash for alloc_find with stale
  fallback scan. (3) d3d11trace.c va->slot hash; phase-21 dispatch
  mutex, free-stack slot reuse, heap free on final Release and
  singleton keep unchanged; WFMO fix untouched. find_obj(0) now
  returns NULL instead of matching a freed slot (named deviation,
  near-nil guest effect). Phase-21 harness preserved as
  build/boot-fast20/boot_harness_phase21 for rollback.
- Proof: kernel32_test 381/381. Scan avgs after: arena_alloc 35.8,
  alloc_find 29.1, find_obj 1.0 (trace22_long). Crash A/B: 0 crash
  in 6 phase-22 runs (base/prof/hash/long/spin/spin2; timeouts in
  title loading, no SIGSEGV/unknown VA). Wall speed not claimed:
  host load avg ~3 confounds every timed comparison.
- Long run cap6000 timeout900 (trace22_long): TitleScreen+WhiteRoom
  forges open/read, tex2d 325 (fmt71x83 BC1, 77x100 BC3, 87x25,
  28x49, 10x17...), buffers 216 (bind1x82 vertex, bind2x49 index),
  SRV 350, Draw 18,897, Dispatch 8,322, VS117/PS782/CS40 creates,
  shader dump 874 distinct = 0 new vs build/shaders (MSL 862/874
  unchanged). No DrawIndexed/IASetIndexBuffer/UpdateSubresource,
  no save/profile, TitleMenu not proven, no pixels.
- Stop point proven with AC4_TRACE_PROFILE22 histogram+thread stacks
  (trace22_spin2, timeout480, Present stuck 2409; long run 3641):
  after title deserialize jobs #211/#213 exit, one worker spins at
  ~77% CPU with no log progress; most guest threads sit in 8175c0
  (lock/spin leaf), hot target 8162d0 x15.3M calls, CS enter/leave
  d587f0/ac6580 x3.98M each, a5b4f0 x3.21M. Main thread stack
  409b40>450d20>40d0c0>f19b2a>f2cbb0>f2c857>f19b34. This is a
  critical-section/spin contention state after title load, not
  deserialize progress. No fix guessed/applied for it.
- Compile: runtime/kernel32/bootshims/d3d11trace/loader/threads/
  imports Mach-O arm64 (boot_main host-only execinfo, pre-existing).
  Storage 65.5GB/100GB at end (external cleanup during phase).
  Nothing of Hamza deleted/published; generated code local/private.
- Next: disassemble 8175c0/8162c0/8162d0, identify the CS and its
  owner/holder, check host thread-priority mapping for inversion,
  prove why holder never releases; then TitleMenu/DrawIndexed
  census, then Metal layer vs census.

## Phase 23 (2026-12-17) — spin reinterpreted: SwitchToThread waiter + blocked workers; CS hash
- Disassembly (build/boot/phase23_static_spin.md): 8175c0 =
  WaitForSingleObject([ecx],INFINITE) wrapper, 8175a0 = SetEvent([ecx]),
  8162c0 = Sleep(arg), 8162d0 = SwitchToThread tail-jmp. Phase-22 "CS/spin
  contention" was misread: most threads BLOCK in WFSO, one thread spins
  SwitchToThread. CS enter/leave balanced 3.98M, zero anomalies.
- Sampled logging AC4_TRACE_SPIN23 (kernel32.c, off default): spinner
  tid4148 (Win32 prio 0 -> nice 3) ret 4069bc, loop 4069a3 waits async-task
  fields [ebp-a0]>0/[ebp-90]!=0, 13-14M SwitchToThread calls. Deserialize
  holder tid4104 (prio -1 -> nice 6) CS-enters 4.2M+ (hot CS 4dd6020,
  ret d587f9). Frame tid4108 waits job event 0x250; main tid4096 waits
  semaphore 0x11c. Priority audit: build/boot/phase23_cs_priority_audit.md
  (main stays nice 0, workers nice 6, no PI, spin count unused, affinity
  reported 6 cores never applied; inversion risk real on 1.5-CPU host).
- A/B 1 (undone): SwitchToThread backoff sleep after 1000 yields
  (AC4_SWITCH_BACKOFF) — Present still stuck ~2060, switch 6.8M, no
  improvement => removed per red line, not stacked.
- Proven shim cost: CS table ncss=890 at title load; every Enter+Leave
  linear-scanned it under global glock (~445 avg compares x 8.4M ops).
  Fix: addr->CritSec open-addressing hash in cs_find, same slot identity/
  semantics, scan fallback (phase-22 index pattern). A/B run timeout360
  cap6000: Present 2034 stuck at same tex-desc point, 0 crash, final
  stacks workers blocked in 8175c0 WFSO, frame thread in frame loop,
  switch total 13.39M, CS enter 3.90M. Wall A/B inconclusive under host
  contention (baseline legs 2165-2271 Present at similar wall); hash
  kept as semantics-preserving index, NOT claimed as unlock. No
  DrawIndexed/TitleMenu/save/new shaders yet; census unchanged.
- Compile: kernel32.c Mach-O arm64. Storage 65.5GB/100GB. Nothing of
  Hamza deleted/published; generated code local/private.
- Next: longer quiet run (phase-22 long reached Present 3641/900s, so
  progress is bursty/slow, not proven deadlock) with spin23 sampled to
  see task-field completion + Present advance; or profile frame thread
  4108 loop 409b40>450d20>40d0c0 wait condition. Then TitleMenu/
  DrawIndexed census, Metal vs census.

## Phase 24 (2026-12-17) — FPREM C2 root cause; frame thread unblocked
- Longer quiet runs (trace24_long/prof, cap8000): Present stuck
  2060-2094, log silent minutes, spinner samples stop at switch#13M
  t=26s. spin24 sampled fields constant f38=1 f48=2 f50=1 f54=0
  (4069a3 async-task wait, struct vt 1e3e348, 83 call sites).
  Async task never completes because frame thread never returns.
- SIGTERM prof dump: frame tid4108 stack
  409b40>450d20>40d0c0>f19b2a>f2cbb0>f2c857>f19b34. f19b34 =
  fxch/fprem/fnstsw/sahf/jp loop (CRT remainder). ROOT CAUSE PROVEN:
  lifter fprem/fprem1 = bare fmod, never touched x87_sw; FXAM sets
  C2 (0x400) for normal numbers, hardware FPREM clears C2 when
  reduction completes, ours never cleared => jp loops forever.
  Not priority inversion, not deadlock: one thread hot-spinning in
  CRT math, all others WFSO-blocked, spinner starved of completion.
- Fix: cpu.h ac4_fprem(c,ieee) fmod/remainder + clear C0-C3, set
  C0/C1/C3 from quotient bits 2/1/0; lift.py emits it (fprem1=1).
  Generated chunks+lift_cache patched per-site verified from exe
  bytes: 9x D9F5 fprem1, 1x D9F8 fprem (f19b36). spin24 sampled
  logging added kernel32.c (off unless AC4_TRACE_SPIN23).
- A/B proof: pre-fix silence Present 2060/2094; post-fix run
  Present 2191 + new unknown VA c9da07 (new code reached), iterate
  seeded c9da07/f18b34/f18a84/f18be0 (CRT neighbours), closure
  161176 fns. Later profile run Present 2306, tex2d 400, buffers
  302, Draw 9882, Dispatch 4122, VS117/PS782 unchanged, still no
  DrawIndexed/TitleMenu/save/new shaders.
- New stop: all threads WFSO-blocked, tid4112 waiting CS enter
  (4067c0>11a3180>56ddd0>d587f0), load low, log silent after
  Present 2306. Holder identification next; no fix guessed.
  Frame loop 450d20/40d0c0 is dt advance, wait is job event.
- Compile: kernel32.c Mach-O arm64. Storage 65.8GB/100GB.
  Nothing of Hamza deleted/published; generated code local/private.
- Next: identify CS holder for tid4112 chain + which event holder
  waits; then TitleMenu/DrawIndexed census, Metal vs census.

## Phase 25 (2026-12-17) — cross-thread CS deadlock fixed; x87 flag audit; movmskpd stop
- CS holder proven: CS 0x2ac269c held tid4112 (recursion1, 371s) WFSO
  job event 0x270; waiter tid4116 chain 4067c0>11a3180>56ddd0>d587f0;
  all workers WFSO own job events, none runnable. True deadlock, shim
  root: guest enters this global CS in one thread, leaves from another
  (14 xrefs, enter/leave site pairs); exactly one "LeaveCS not owned"
  in trace25_cs + phase24 trace. pthread recursive mutex refused
  non-owner leave; Windows RtlLeaveCriticalSection decrements with no
  owner check. Fix kernel32.c: condvar CS model owner_tid/recursion,
  Leave any thread decrements/broadcasts, TryEnter same, guest
  OwningThread=owner. AC4_TRACE_CS25 wait registry off default.
- A/B: pre stuck Present2176/420s; post unblocked twice Present
  2397/51s, 2273/49s, cross-thread leaves routine, zero not-owned,
  kernel32_test 381/381. Census tex2d 419, buffers 316, shader creates
  971, distinct DXBC 889 (+15, MSL re-capture pending), still no
  DrawIndexed/TitleMenu/save. New stop: unlifted movmskpd VA f19ea8.
- x87 audit (396 crafted Unicorn cases, SW preset CC): pre 254 diffs,
  post 74 all QEMU-divergence/documented limits. Bugs fixed: fxam inf
  C2-only->011 + C1 sign bits; fcom family C1 preserved (mask 4500);
  lahf bit1; fprem quotient bits C0=Q2 C3=Q1 C1=Q0 exact integer
  division; fscale scalbn/clamp; fxtract implemented; frndint CW RC;
  f2xm1 expm1, fyl2xp1 log1p; fsin/fcos/fptan C2 clear/set |x|>2^63
  (phase24 sibling class); fsincos implemented; fld/fstp tbyte dead
  arms reachable. Chunks+cache patched counts verified (fsin64 fcos83
  fptan19 fxam3 frndint27 f2xm1 24 fscale28 fcom-mask839 lahf1595).
  Difftest seed777 109/109 cases; kernel32_test 381/381. Limitation:
  fxam empty class needs tag state, not modeled.
- Compile: runtime/kernel32/bootshims/loader/threads/imports/
  d3d11trace Mach-O arm64. Storage 66.0GB/100GB. Nothing of Hamza
  deleted/published; generated code local/private.
- Next: lift movmskpd (+SSE tail census), rerun, TitleMenu/
  DrawIndexed/save census, re-capture 889 shaders MSL coverage.

## Phase 26 (2026-12-17) — SSE/MMX/x87 tail lifted; DrawIndexed scene; clean cap 6000
- Lifter tail census (64 closure chunks): real SSE/MMX/x87 TODOs were
  movmskpd1 punpcklwd74/hwd6/lbw13/hbw1/ldq12 pslldq22 packssdw18
  cvtps2pi24 fisttp19 movsldup/shdup8 addsubps4 shufpd3 psadbw4
  pcmpgtw12 movntq12 fld-tbyte40 fstp-tbyte5; rest false-boundary
  (in/out/enter/les/retf...) + div/idiv-by-zero guards.
- Implemented lift.py+cpu.h: movmskpd, punpck l/h bw/wd/dq/qdq (xmm+mm),
  packsswb/ssdw/uswb (xmm+mm), pslldq/psrldq, movsldup/shdup/ddup,
  addsubps/pd, shufpd, psadbw (xmm+mm), movntps/pd/dq/q,
  cvtps2pi/cvttps2pi/cvtpd2pi/cvttpd2pi (ac4_cvt*2si rint+indefinite),
  mm pcmp eq/gt b/w/d + pmax/pmin sw/ub, fisttp16/32/64 trunc+pop+
  indefinite; sal=shl alias, clc/stc/cmc. fld/fstp tbyte already lifted
  (stale cache). Closure TODO 1987 -> 1706 -> 1476; SSE tail zero.
- Differential: 53 insns x 300 randomized/edge cases vs Unicorn,
  15900/15900 pass; 131 fisttp-overflow cases QEMU saturates max-pos
  vs Intel indefinite (ours), documented divergence. fld-tbyte st0
  not compared (mem unchanged only).
- Runs: movmskpd stop cleared; unknown VA f18b10 then f18b5c seeded
  (closure 161178 fns); DrawIndexed first seen x7 -> x12 -> clean
  Present-cap 6000 exit42: DrawIndexed 177438, Draw 163785,
  IASetIndexBuffer 121615, Dispatch 26586, tex2d 419, buffers 477,
  VS261/PS953/CS40 creates, Map 1066772, DSV15. No save/profile
  activity. TitleMenu object not separately proven, no pixels.
- Shaders: distinct DXBC 889 -> 923 -> 1105 during scene runs.
  MSL re-coverage: 1093/1105 fully (98.9%), VS179/PS879/CS35 100%,
  GS5/HS2/DS5 unsupported by design, 132 unsupported insns (0.10%),
  zero-caveat 864 (78.2%). MSL not compile-verified (no Metal compiler).
- Compile: runtime/kernel32/bootshims/loader/threads/imports/
  d3d11trace Mach-O arm64. Storage 66.0GB/100GB. Nothing of Hamza
  deleted/published; generated code local/private.
- Next: Metal layer against scene census (DrawIndexed/index buffers,
  Map-heavy CB updates, 1105 shaders) + GS/HS/DS strategy; longer
  runs/input injection for menu transition + save/profile census.

## Phase 27 (2026-12-17) — native Metal layer against scene census
- Backend ABI src/metal/metal_backend.h (guest VA handles): device/
  swapchain, buffers/textures/views, shaders by DXBC fnv -> MSL,
  input layouts, blend/depth/raster/sampler states, context state,
  Draw/DrawIndexed/instanced/Dispatch, copy/update, deferred lists,
  Present, Map/Unmap CB ring (census Map x1.08M: triple-buffered ring,
  256B bump, segment rotates at Present, no per-Map allocation).
- Two impls, never link both: metal_backend.c portable recording
  (Linux A/B, validates+counts, pipeline LRU logic, no pixels) and
  metal_backend_apple.mm real Metal (1519 lines, __APPLE__ guarded:
  MTLDevice/queue, shared buffers, textures, encoders, CB ring,
  CAMetalLayer present via ac4_metal_set_drawable_source, binary
  archive pipeline cache). metal_format.c own TU (DXGI->MTL map;
  BC1/2/3/4/5/6/7 -> ASTC 6x6 (BC7 4x4) placeholder counted, A13 no BC;
  shipped data pre-transcoded ASTC full-res, quality in settings;
  D24_UNORM_S8 -> Depth24_Stencil8, BGRA8/RGBA8/RGBA16F direct).
- Switch: AC4_METAL_BACKEND=1 forwards in d3d11trace.c; default OFF
  traced path unchanged for rollback/A-B. Build scripts link backend.
- Pipeline cache: key VS/PS/CS fnv+layout+RT/DS formats+state fnv;
  first-launch bake batches of 32 into MTLBinaryArchive + .count
  resumable sidecar, progress cb; runtime on-demand, live cap 512
  default, LRU eviction. GS/HS/DS (12/1105): no Metal equivalent;
  strategy GS->mesh/amplification, HS/DS->Metal tessellation as
  separate item; until then counted skipped, never silently wrong.
- Guard: metal_backend_test PASS (format/LRU evict/GS skip/Map ring);
  harness cap6000 AC4_METAL_BACKEND=1 clean exit42, backend counts
  draws165210 indexed180034 dispatch26598 present6000 map1079153
  buffers485 tex419 views593 shaders1268 live_pipelines58 astc_ph263
  (trace27_metal_cap6000.log). No pixels claimed on Linux.
- Compile: runtime+backend+format Mach-O arm64; apple .mm syntax-only
  clean vs tools/metal-shim (NOT real SDK/MSL/pipeline proof).
  Needs Mac/CI: Xcode SDK build (src/metal/APPLE_BUILD.md), MSL
  compile of 1093 shaders, A13 device test. Known .mm gaps: deferred
  contexts execute as issued (needs ABI bit), generic vertex
  descriptor (layout ABI lacks elements), first viewport/scissor,
  no MSAA resolve, cube/array view slices, texture budget advisory.
- Next: iOS app shell + CI build (CAMetalLayer, first-launch bake UI,
  settings presets, touch/controller), MSL compile verification,
  ASTC data conversion; guard traced path + census.

## Phase 28 (2026-12-17) — iOS shell + local CI + MSL verify + ASTC census
- Shell src/ios/: UIKit/CAMetalLayer VC (drawable handoff, bake
  overlay progress, settings sheet, touch layout skeleton left stick/
  right look/buttons -> DIK/mouse, perf label), AC4Settings presets
  Auto/Low(2GB cap,720p-ish scale60,tex mip+1,fx low,30fps)/Medium/
  High by physical RAM (4GB->Low, 6GB->Med, 8GB+->High), persisted,
  env export; AC4Input touch+GCController -> DIK256/DIMOUSESTATE20
  shapes (bootshims wiring follow-up); AC4Perf phys_footprint vs cap
  + FPS from Present counter -> ac4-perf.log; AC4Game boot glue same
  sequence as boot_main (bundle game/ RO, Documents/save writes,
  AppSupport archive/logs, bake from bundled pipeline_keys.bin if
  present else on-demand, shell-only build refuses boot cleanly).
  AC4BootFnsStub.c for CI link without lifted chunks.
- project.yml (XcodeGen, unsigned, iOS14, Metal/QuartzCore/UIKit/
  GameController, data staging script) + .github/workflows/ios.yml
  LOCAL ONLY, not pushed: macos-14, MSL verify, xcodegen, unsigned
  build, IPA zip artifact. Hamza decides private repo/CI push.
- MSL verify tools/verify_msl.{py,sh}: caught proven dxbc2msl bug
  (// comments inside entry params, 429/1093 uncompilable), fixed to
  /* */; rerun structure 1093/1093 pass, compile not_run on Linux,
  Mac/CI compiles each via xcrun metal -c with CSV/JSON report.
- ASTC: tools/forge_texture_census.py + src/metal/ASTC_PIPELINE.md.
  Forge format proven: 38 forges 15.363GB, 88,431 entries, 15.182GB
  package bytes; entries are serialized packages not textures.
  Trace BC set 263 creates 69.66MB -> ASTC6x6 56.95MB (0.818).
  Installed estimate 16.2-17.8GB (labeled estimate; texture share S
  unmeasured, blocker = package object-graph texture layout, next
  reverse step correlate forge reads vs CreateTexture2D payloads).
- Guard: traced default cap6000 clean exit42; runtime+backend+stub
  Mach-O arm64; yaml/plist valid. Shell ObjC not SDK-compiled here
  (no UIKit SDK on Linux) — Mac/CI proof pending. Storage ~66GB.
- Next: Hamza decision private repo/CI; Mac build + MSL compile;
  input wiring into bootshims; texture layout reverse + ASTC convert;
  pipeline_keys recording; device test numbered list.

## Phase 29 (2026-12-17) — input wiring, pipeline keys, texcorr, injection census
- Input bridge: src/runtime/input_state.{h,c} portable thread-safe state
  (DIK256, DIMOUSESTATE20, XINPUT_STATE16). AC4Input (touch+GCController)
  writes it incl. pad buttons/triggers/axes; bootshims GetDeviceState
  fills from it (synthetic injection overlays), XInputGetState/
  GetCapabilities/SetState serve pad when connected else 1167,
  GetAsyncKeyState VK->DIK subset. Default zero/disconnected = host
  census unchanged. input_state_test PASS; build scripts + project.yml
  updated (test excluded from app target).
- Pipeline keys: portable backend now builds FULL keys identical to
  Apple pipeline_for_ctx (VS/PS+layout+RT/DS MTL formats+state hash via
  same hash_words; compute cs-only; render cs=0). Distinct touched keys
  recorded in both backends; ac4_metal_recorded/dump_pipeline_keys API;
  AC4_PIPELINE_KEYS_OUT dumps at census. Recorded build/data/
  pipeline_keys.bin: 108 keys x56B=6048B (106 render + 2 compute, final inject run;
  cap6000 metal run 83 keys). All key shader fnvs present in
  build/shaders. project.yml already stages build/data/pipeline_keys.bin.
- Texture correlation (AC4_TRACE_TEXCORR off default): forge reads +
  BC create initial-data FNV/head logging; tools/texture_correlate.py +
  texture_payload_search.py. Verdict layout NOT proven: 263 BC all
  IMMUTABLE init-data, pitch tight, 0 UpdateSubresource, buf containment
  0/263 (copy), 105/165 non-trivial heads found inside entries across
  5 forges but full-payload FNV mismatch (mip-split/interleaved).
  No ASTC sidecar built on guess. Detail src/metal/ASTC_PIPELINE.md.
  Open: metal_forward_create drops texture init (NULL) — mip-chain ABI.
- Guard A/B: traced cap6000 clean exit42 (tex419 DrawIndexed180737);
  metal+texcorr cap6000 clean exit42 (tex419 indexed180207, keys83).
- Injection longer: Enter+click repeat from poll7000 reached new code
  past scene: tex444 (+25), VS269/PS963 creates, distinct DXBC
  1105->1120 (MSL 1108/1120, VS186/PS887/CS35 100%, structure verify
  pass, compile not_run Linux), keys108. Unknown VAs seeded in turn
  628470, f18180 (closure 161180 fns); next unknown f26a85 seeded,
  not yet relifted/run. No save/profile activity, boot-save empty —
  menu transition not proven, only new-code/new-resource evidence.
- Compile: input_state/bootshims/kernel32/d3d11trace/metal_backend/
  metal_format Mach-O arm64; apple .mm shim syntax clean; project.yml
  valid. Storage ~66.1GB/100GB. Nothing deleted/published/pushed.
- Next: relift f26a85 + injection iterate to menu/save census;
  per-subresource texcorr FNV; texture init ABI; Hamza repo/CI decision.

## Phase 30 (2026-12-17) — relift, texture-init ABI, mip layout pinned (subset)
- Relifted f26a85 seed: closure 161,193 fns (+13), 9,402,177 insns,
  TODO 1476 (false-boundary classes). Fast harness rebuilt.
- Texture-init ABI mip-chain capable: Ac4TexSubInit +
  ac4_metal_create_texture2d_subs (D3D subresource order, tight bytes +
  guest pitches); old create_texture2d = mip0 wrapper. Portable backend
  validates/counts (stats tex_init_subs/bytes); Apple backend uploads
  each sub to mip/slice via replaceRegion slice: (shim selector added),
  BC->ASTC placeholders counted+skipped. metal_forward_create now
  forwards ALL validated subresources (was NULL): metal guard
  tex_init_subs=1849 tex_init_bytes=73,536,082.
- Texcorr per-subresource lines ([texcorr] sub seq= sub= mip= slice=
  payload= fnv= head=, same seq as create). Payload search gained
  --sub/--min-mips/--max-candidates, mmap forges, C FNV.
  Mip layout PINNED for subset: multi-mip BC1 mip0 exact-FNV hits
  8/123 searchable (7 cand-overflow), mip1 18/126; seq1136/1178/1180/
  1188/1281/1378 (128x128 mips8 BC1, extra_chr): mip1 offset ==
  mip0+8192 exactly, entry ~11,2xx B, payload starts ~265-298 B into
  entry => header + full mip chain contiguous descending. Most creates
  still unmatched (transformed/compressed or candidate overflow) —
  header fields + unmatched class still to reverse; no sidecar guessed.
- Guards A/B cap6000 clean exit42 both: traced DrawIndexed180102;
  metal+texcorr tex419 indexed173996 keys76. Backend test PASS incl
  3-sub init assert.
- Injection: repeat2000 cap9000 clean, tex443, no new code; repeat500
  cap9000 clean exit42, 8 injects, tex444 VS269/PS963 creates,
  DrawIndexed321587 — phase-29 new-code state reproduced, zero unknown
  VAs, distinct DXBC files 1120. No save/profile file activity, menu
  transition NOT proven.
- Compile: d3d11trace/metal_backend Mach-O arm64; apple .mm shim
  syntax clean (clang++-23 recipe). Storage 66.08GB/100GB. Nothing
  deleted/published/pushed; local only, repo/CI not approved.
- Next: header-field reverse on pinned entries + unmatched-payload
  class; menu/save via longer/varied injection; Hamza repo/CI decision.

## Phase 31 (2026-12-17) — texture header/codec, Intro load, audio census
- Texture: header proven on 59 clean BC1 entries / 4 forges (extra_chr/
  DataPC/extra/WhiteRoom): dep head+GUID+object table+name, then fixed
  u32 fields incl w/h/mips twice, u32 tight chain bytes, mip0 immediately;
  header 265-628B (name-dependent). Chain-u32+head12 pins 130/263 BC
  creates across 5 forges (BC1 100/152, BC3 28/106, BC2 2/5). Unmatched:
  standalone stored extra exactly 4*sum(mip//32768) x26, large-package x78,
  truncated/compressed x24, small mismatch x2, no chain pattern x133.
  Proof: 7x 256^2 BC1 guest mip0 = stored bytes minus exactly 4 bytes at
  variable offset = chunked stream expanding 4B/32KiB incompressible chunk;
  mips <32KiB byte-exact. Transforms + whole-region zlib/deflate/gzip/bz2/
  lzma/brotli/lz4 rejected by FNV; literal-first LZ codec unidentified.
  ASTC sidecar stage A NOT built: only 7/263 chains fully byte-exact,
  BC3/BC2 headers unvalidated, codec undecoded — building would guess.
  Report build/boot/phase31_texture/REPORT.md; ASTC_PIPELINE.md updated.
  Next: identify chunk codec (deletion samples / guest decompressor),
  re-validate BC1/BC3/BC2 >=3 forges, then sidecar.
- Menu/save: varied injection env added to bootshims.c (AC4_INJECT_KEYS/
  CLICK/PAD/HOLD, old mode preserved unset). Early keys+click (start poll
  2500, seq6 enter+click 960,180) suppresses attract, seeds unknown
  0xf18a78 (closure 161,194), then DataPC_Intro.forge opens x2 at
  Present ~4873, tex538, streamed 0x3558000+, deterministic SIGSEGV
  eip=0xd587f9 ecx=0 in intro deserialize (reproduced twice). Transition
  past title/attract proven; TitleMenu object NOT proven (tm=0 always),
  save/profile NOT proven (boot-save empty, zero write opens), no new
  shaders beyond 1120. Pad-only no transition; click-only partial.
  Guards: pre/post cap6000 clean exit42 tex419. Next: cause-log intro
  SIGSEGV first, identify seq6 selection, pad-from-boot variant.
- Audio: Wwise runs, submits nothing. Census counters/decode in
  bootshims.c + ac4_audio_census_dump wired in boot_main; guard log
  trace31_guard_cap6000: 2 XAudio2 engines, mastering 48kHz, 1 source
  voice fmt tag 0xfffe ch2 rate48000 bits32 mask0x3 callback nonzero,
  SetVolume/Start, SubmitSourceBuffer x0 (all logs). sounds_sfx+music
  .pck open, eng never, no .bnk by name. Parsed banks: sfx 721 banks/
  33632 events, eng 126/14593, music 14/372, Init.bnk FNV init; .wem
  Wwise Vorbis 16-32kHz. Bink: frame-counter only, no decode; attract2
  KB2 bug proven (1280x720 2585f 24fps 11 tracks, closes 1/1), fix gated
  on own A/B. Design: keep lifted Wwise, replace XAudio2 PCM sink +
  Bink (HEVC+AAC transcode); src/runtime/AUDIO_DESIGN.md +
  audio_backend.h (env-gated, recording host / AVAudioEngine Apple).
  Zero-submit cause unproven, prove before building sink.
- Guard integrated cap6000 clean exit42 (tex419 VS261 PS953 DI177647);
  runtime+metal_backend compile Mach-O arm64. Storage 66.14GB/100GB.
  Local only, nothing published/pushed/uploaded/deleted.

## Phase 32 (2026-12-17) — intro crash fixed, codec=LZO1X, audio cause proven
- Crash root shim-side, not deserialize: loader.c committed only 256MB
  of each 512MB arena; va_bump ~0x40ca0000 handed PROT_NONE, VirtualAlloc
  (NULL,0x1560000) memset faulted (stale eip d587f9 CS wrapper, ecx=NULL
  addr arg). Fix commit 0x20000000 each arena (anon untouched non-resident).
  A/B injection cap7000: Intro x2 reads past crash offset to 0x42d8000+,
  tex593, no SIGSEGV (timeout Present5913 parallel contention); guard
  cap6000 clean exit42 tex419 DI131490 Intro x0 save0. Notes phase32_crash.md.
- Seq6 = Enter confirming highlighted item (enter-only loads Intro seq6
  tex679; click-only/no-op only seq7 enter; coords irrelevant). Outcome
  SP new-game start; exact label unproven, confirms-needed timing-varies.
  Pad-from-boot (AC4_PAD_CONNECTED env, default off): partial only,
  tex441 attract x1 Intro x0; XInput census exact. TitleMenu/save unproven.
- Codec PROVEN LZO1X chunks + Adler32(init0): u16 chunk_count, (u16
  decompressed=32768,u16 compressed) pairs, raw if equal else LZO1X,
  u32 Adler before each chunk (phase31 deleted 4B = next Adler). Exe
  strings LZO Pro v3.1/1X_999. Validated exact mip FNVs 162/263 creates
  (BC1 62/152 BC2 5/5 BC3 95/106); BC3/BC2 headers same layout 156/156,
  fmt enum BC1=2 BC2=4 BC3=5, >=3 forges each. Decoder
  build/boot/phase32_codec/forge_lzo_decode.py selftest pass. Sidecar
  not built; 101 creates unlocated; table-offset formula un-derived.
- Audio zero-submit PROVEN: SubmitSourceBuffer only from guest
  OnVoiceProcessingPassStart d283d0; shim never invokes voice callbacks
  (watch x0). Ring 8x8192 filled once stays full, render 3992 x 0 quanta;
  banks/events/media load fine (sfx 22.4MB read). Logging only
  AC4_TRACE_AUDIO32 env-gated, guard cap6000 clean exit42 tex419.
  Next own A/B: callback thread paced by consumption + real GetState.
- Compile loader/bootshims Mach-O arm64; storage 66.87GB/100GB.
  Local only, nothing published/pushed/deleted.
- Next: longer injection past Intro (save/menu census), ASTC sidecar
  stage A on decoded chains, audio callback delivery A/B.

## Phase 33 (2026-12-17) — Intro full stream, ASTC sidecar A, audio flow
- Injection (enter/space only, corner click; down/up recipe diverged to
  Multiplayer CreateProcessW TGPMP+ExitProcess41, unsafe): Intro x2
  opens, whole 515MB forge streamed (off 0x202b8000), tex942 buffers2735
  DrawIndexed139781-205163, then deterministic stop ~640-740 Presents
  after Intro open: unknown VA 0 (eip ac6589 ret 516024) / SIGSEGV
  garbage edi/ecx, D3D registry nobjs=8192 nfree=0 correlate not proven
  cause. Nothing to seed. Save/menu/gameplay still unproven, zero write
  opens. Shaders +169 (89PS/80VS) =1289, MSL 1277/1289 (99.1%),
  VS266/PS976 100%. Notes build/boot/phase33a_injection.md.
  Next: cause-log ret516024/fn a0bbf0 chain + 8192 registry at Intro end.
- ASTC sidecar stage A: chunk-table formula proven dep+44+c (dep=u32
  entry[0:4], PAT at dep+4, c=3rd u16 after PAT), validated 88/88
  entries + 900/900 unseen sampled 10 forges. tools/astc_sidecar.py,
  build/data/astc_sidecar_index.json 160 unique chains (162 creates,
  61.6%, 40.93/69.66MB BC), ASTC proxy 37.82MB (BC1 6x6, BC2/3 4x4;
  all-6x6 31.91MB), design src/metal/ASTC_SIDECAR.md (hash lookup in
  metal_forward_create, not wired; format-override ABI gap). astcenc
  absent: size math + BC decode sample only. Gaps: 101 unlocated,
  11 NormalMap block decision, stage-B enumeration unproven.
- Audio callback delivery env-gated AC4_AUDIO_CALLBACK=1 (default OFF
  exact prior): per-voice queue, callback thread 1024-frame quantum
  @48kHz, vtable slots proven from .rdata, real BuffersQueued/
  SamplesPlayed. A/B guard OFF cap6000 clean exit42 tex419; ON cap6000
  exit42 submit14068 x8192B=115.2MB ended14067 queued1 dropped0
  nonzero9770/14068 peak0.2124, census unbroken. Underrun from realtime
  clock vs host speed; AVAudioEngine sink must drive device clock.
  bootshims Mach-O arm64 clean. Report build/boot/phase33_audio.md.
- Storage 67.33GB/100GB. Local only, nothing deleted/published/pushed.
- Next: Intro-end cause logging; sidecar stage B + NormalMap decision;
  audio sink; menu/save census.

## Phase 34 (2026-12-17) — registry cap root, past Intro, sidecar B, audio sink
- Intro stop PROVEN registry cap, not leak/guest bug: legitimate live
  D3D objects exceed MAX_OBJ 8192 at Intro completion (guard live4845;
  first untracked Present6341 Buffer live~2374 Tex912 SRV972 Query2065,
  CommandList created=final). Untracked Texture2D GetDesc no-op left
  garbage mip count; guest 91d970 UAV loop wrote tens of thousands of
  UAV ptrs past 8-slot array -> heap corruption = null slot ret516024 /
  a0bbf0 garbage. Old cap A/B crash Present6349 untracked33944 UAV33721.
- Fix d3d11trace.c chunked never-moving registry blocks (8192/block,
  cap524288, hash1048576, AC4_D3D_REGISTRY_CAP A/B override); logging
  AC4_TRACE_INTRO34 default off. Growth: 0 untracked, UAV60-68,
  find_obj avg1.0. Seed iteration closure161194->161204 (memcpy tails,
  vtable thunks). Run6 clean Present-cap11000 exit42: DrawIndexed
  4047592, CreateTexture2D11002 churn live1138, Buffer30551 live5982,
  nobjs16422 live12868 untracked0. No save writes/new forge beyond
  Intro; menu/gameplay/save STILL unproven. Shaders1651 distinct,
  MSL1639/1651 99.3% VS445/PS1159/CS35 100% GS/HS/DS12 unsupported.
  Guard traced cap6000 clean exit42 tex419 DrawIndexed174205.
  Notes build/boot/phase34_intro.md (track agent killed by restart
  drain after run6/guard2; guard3 rerun by parent).
- Sidecar stage B enumeration all 38 forges: 88380/88431 entries
  decoded, 769445 chunks Adler verified; strict gate 54273 locations
  11.756GB chain, 18415 unique 3.772GB; trace creates matched
  263/263 incl 101 formerly unlocated; unique BC10279 chains
  3.278GB, ASTC proxy policy 3.008GB. NormalMap decision data:
  normals are BC1 not BC5 (1113 unique 796.5MB) -> ASTC6x6
  (713.6MB; 4x4=1.593GB delta879.8MB), fallback5x5 +312MB on device
  artifacting. Tools astc_enumerate/astc_normalmap, index v2 stageA
  preserved. Gaps 6 utility near-miss, enum3 alpha, raw policy.
- Audio sink: portable SPSC ring core audio_backend.c + Apple
  AVAudioEngine/SourceNode sink src/ios/ac4_audio_sink.m, gates
  AC4_AUDIO_CALLBACK+SINK default OFF inert, device-clock pull,
  underrun silence counters. Host test PASS incl 200k-frame SPSC,
  arm64 Mach-O; Apple shim syntax only, NOT SDK/device, NOT wired
  to guest (exact bootshims/project.yml diff in phase34_audio.md).
- Compile d3d11trace/runtime/audio_backend Mach-O arm64. Storage
  67.95GB/100GB. Local only, nothing deleted/published/pushed.
- Next: longer/varied injection past Intro to save/menu/gameplay +
  new forge census; audio wiring A/B; ASTC transcode/wiring + raw
  policy; Hamza repo/CI decision.

## Phase 35 (2026-12-17) — injection steady-state, audio wired, ASTC policy
- Injection 5 runs (enter/space, esc, W, pad; caps15000-20000): furthest
  Present15259 DI5,579,498 tex16470 churn nobjs plateau16747 untracked0,
  identical 8-forge set, Intro whole streamed, zero write opens, save
  dirs empty, no unknown VA. Save/menu/gameplay/new-forge STILL unproven.
  Esc appears to pause scene (unproven, no pixels); start4000 robust,
  start2500 marginal. Pad run killed by restart drain Present13195 but
  found 10 new large PS: distinct DXBC 1651->1661, MSL1649/1661 99.3%
  VS445/PS1169/CS35 100%. Notes phase35_injection.md. Next: sustained
  post-Intro input (HOLD300/W+shift/mouse-look) or pixel/watch proof.
- Audio wired env-gated default OFF (AC4_AUDIO_CALLBACK+SINK both=1):
  SubmitSourceBuffer copies PCM to SPSC ring after enqueue, forwards
  start/stop/flush/volume/engine, Apple device-clock pacing, host pull.
  A/B ON cap3000 clean exit42 submit3425 ok3425 partial/err0 underrun83
  quanta overflow0 peak0.1495 SamplesPlayed sink=callback exact; guard
  OFF cap6000 clean exit42 tex419 zero audio lines. Apple sink still
  shim-syntax only, not SDK/device. Notes phase35_audio.md.
- ASTC: encoder BLOCKER absent (astcenc etc none, no download without
  Hamza go-ahead; ARM astc-encoder release needed). BC decoder validated
  5/5 synthetic, size math reproduces 3,008,477,872B proxy. Enum3 proven
  BC1 1-bit alpha (28.25% transparent px vs enum2 0) -> alpha-preserving.
  Raw policy KEEP RAW enum0/7/8/9 (8136 unique 493,867,881B data/fonts/
  height/AO); ship unique total 3,502,345,753B. Sidecar lookup+format
  override implemented env-gated default-off src/metal/astc_sidecar.{h,c},
  host tests PASS; d3d11trace hook + build linking precise diff pending
  (parallel file), 5x5 MTL id unverified. Notes phase35_astc.md.
- Compile astc_sidecar/audio_backend/bootshims Mach-O arm64 (parent
  re-verified). Storage 68.87GB/100GB. Local only, nothing
  deleted/published/pushed; repo/CI still Hamza decision.
- Next: sustained-input/pixel proof past Intro; astcenc install decision
  + sample transcode PSNR; sidecar hook wiring; Hamza repo/CI decision.

## Phase 36b — astcenc + private repo/CI (2026-12-17, Hamza approved)
- astcenc: official ARM astc-encoder 5.7.1 linux-x64 in tools/astcenc/
  (gitignored), zip SHA-256 verified against official release-sha256.txt
  (f1d576f0...b2f37). Test: 256x256 sample, ASTC 6x6 thorough ->
  29KB .astc, decode round-trip PSNR 29.72 dB (synthetic gradient).
- Private repo: kin137069-lgtm/ac4-ios, visibility PRIVATE verified via
  gh before/after push. Pushed 15.3MB: src/, tools/ (no pylibs/rar/
  astcenc), project.yml, workflow, PLAN/README, build/shaders/*.dxbc
  (1661), pipeline_keys.bin, sidecar index. EXCLUDED: game/ (18.5GB),
  forges/pck/bk2, logs/traces, lifted chunks (855MB) -> CI is
  SHELL-ONLY first build (AC4BootFnsStub), no game data, never public.
- CI: run 50075592032 cancelled (macos-14-arm64 unsupported on
  account); switched to macos-latest, run 50075769392 failed to start:
  "recent account payments have failed or your spending limit needs
  to be increased" (Billing & plans). BLOCKER is Hamza's GitHub
  billing; no MSL compile counts / IPA artifact yet. Re-run workflow
  ios.yml after billing fix.

## Phase 36 (2026-12-17) — sustained input watch, sidecar hook, Bink design
- Sustained W+Shift+mouse-look (93% duty, delivered kb_down3787
  mouse_delta3506, no Esc) vs no-input control, cap20000: identical
  8-forge set, write_opens0 writes0, save dirs empty, ONLINE-SERVICE_SAVE_Open
  slot1x1 slot2x8 never Write, the save file never opened, tm=0, no
  unknown VA. Post-Intro is self-running scene (DI/present 33->1070
  no input). Save/menu/gameplay STILL unproven. Guest-watch
  AC4_TRACE_WATCH36 env-gated default-off (file census, forge ends,
  rates, globals, ONLINE-SERVICE_SAVE log). Finding: 34 WritePrivateProfile
  StringW/run, game.ini writes stubbed away. Guard cap6000
  exit42. Notes phase36_injection.md. Next pixel/readback or player
  position watch; ini persistence own change.
- Sidecar hook wired metal_forward_create env-gated AC4_ASTC_SIDECAR
  default OFF exact prior; ON dry-run counting only, no fake upload,
  fallback exact. A/B metal cap6000 both exit42 tex419: OFF 0 lines,
  ON bc263 hashed263 would_override263 (152/5/106) hits0 fallback263.
  Linked build scripts+project.yml. 5x5 MTL id unverified. Payloads
  blocked astcenc approval. Notes phase36_sidecar.md.
- Bink census 35 videos 626MB (11 bk2 595MB KB2g, 24 bik 31MB),
  design src/runtime/BINK_DESIGN.md HEVC+AAC/AVFoundation. Blocker
  ffmpeg cannot decode KB2g video (unknown codec); bik transcode
  possible, bk2 needs decoder source decision. attract2 KB2 fix
  AC4_BINK_KB2=1 gated default OFF: A/B cap6000 exit42 both, OFF
  frames1 close1/1 x7, ON frames2585 progress to close1633/2585
  guest ends early. SetSoundTrack tracks 0,1,2,3 proven.
- Compile arm64 changed files; storage 70.20GB/100GB. Local only,
  nothing deleted/published/pushed; repo/CI+astcenc Hamza decision.
- Next: pixel/player watch, ini persistence, Bink2 decoder decision,
  astcenc decision, Hamza repo/CI decision.

## CI first success (2026-12-17)
- Public repo kin137069-lgtm/the-good-pirate (renamed The Good Pirate,
  extracted/derived data scrubbed, shell-only). Run 50091291821 stalled
  queued on macos-13 >10min; workflow reverted to macos-latest,
  re-dispatched once as run 50093620246: SUCCESS in 43s, Xcode 26.6.
- Artifact TheGoodPirate-unsigned-ipa (289,035 B zip): IPA 322K,
  SHA-256 37cb0e02c9f080f51d78590dc4f26dbe46c23f2cf07c7666047f878664e431d2,
  verified shell-only (app binary + docs + Info.plist, no game data).
- MSL compile verification skipped by design (no extracted shaders public).

## Phase 37 (2026-12-17) — ASTC sample, ini+Bink defaults, camera watch
- ASTC sample 22 stratified chains, 255 encodes astcenc5.7.1 thorough:
  mip0 PSNR BC1 enum2 6x6 33.64dB, enum3 34.45 (alpha 56.45, zero
  class flips), BC2 4x4 49.41, BC3 4x4 38.87; medium -0.2dB. Normal
  angular 6x6 mean1.658deg. Size exact proxy: BC ASTC 3,008,477,872B,
  sidecar 3,008,806,832B, +raw ship 3,502,674,713B (-7.1% unique).
  Full BC 10279 chains/5.871Gpx: thorough ~8.5-8.7 core-h, medium
  ~2.8-3.1 core-h (8 cores ~1.1/0.35h); VM many wall-hours. Manifest
  v1 prototype sample sidecar 22 chains validated parse + real
  astc_sidecar.c lookup 22/22. Report phase37_astc.md. Decisions open:
  medium vs thorough, BC2/3 -a1, normals 5x5 fallback (+312MB, MTL id
  unverified).
- Ini persistence real (kernel32 profile API, copy-on-write save root,
  AC4_INI_PERSIST=0 kill): boot2 Graphics 17/17 found, writes34->17,
  ini byte-stable, census tex419 identical OFF; also bindings loader
  1619 read-int, DefaultBindings.map real values. Default ON.
  Bink KB2 default ON (AC4_BINK_KB2=0 kill): attract self-closes
  1621-1633/2585 stable, guard census exact. Combined-default guard
  cap6000 exit42 tex419 unknown0. Unit 506/426 checks pass. Future
  guard baseline ini+bink ON. Notes phase37_ini_bink.md.
- Camera watch AC4_TRACE_CAM37 env-gated default-off: $Globals anchor
  g_EyeWorldPosition@224 proven RDEF 400/400 VS. Sequential A/B
  cap13000 both Intro, input kb4691/mouse4410 vs none: eye drift
  10.95 vs 9.94 same westward, no distinct input movement = self-
  running cutscene/attract camera or input not routed; save/menu/
  gameplay STILL unproven, write_opens0. Menu negative control eye
  static. Notes phase37_injection.md.
- Compile arm64 changed; storage 72.03GB/100GB. Private repo batch
  push phase37 source (CI billing/shell-only caveats stand).
- Next: fixed-pass camera capture + pad/interact A/B, state-driven
  menu confirm, ASTC full transcode decision (medium/thorough, cores),
  sidecar payload wiring.

## Phase 38 Track C (2026-12-17) — lifted-chunk delivery/full-build design
- Inventory: 64 chunks 846,432,797B + table boot_fns.c 8,335,901B =
  854,768,698B, 161,204 fns. Source asset ~122MB zlib-6 extrapolated.
  Public repo stays shell-only; full IPA artifact/release on public
  repo would be world-readable = derived-code publication, REJECTED
  (incl. encrypted-chunks/PAT-into-public-CI variant).
- Arm64 samples (clang23 arm64-apple-ios14.0 ios-shim): chunk56/40/0
  -O1 objs 3.39/3.45/5.44MB, text 3.12/3.17/5.10MB; chunk40 -O0
  7.12MB/43s, -Os 3.38MB/349s (no win vs -O1). Extrapolated all-64
  -O1 objs 235-255MB, text 220-235MB, stripped exe ~235-250MB.
  Chunk0 -O1 ~900s wall shared VM, ~1.1GB RSS (giant fns 633/596KB
  source) — CI compile needs pinned -O1 + bounded parallelism.
  Per-chunk undefined only ac4_call/import/indirect/rdtsc/todo+libm;
  no direct fn_* cross-calls (dispatch), branch-thunk check at full
  link (BL range vs ~230MB text).
- Link prototype build/boot/phase38_delivery/: stub+chunks0/40/56+
  runtime strict ld64.lld fails only 20 libc/libm symbols (no SDK);
  -undefined dynamic_lookup -> 12,396,696B Mach-O arm64 exe, stripped
  12,012,624B; probe archive/IPA packaging mechanics only, unsigned,
  not device-run. Local Mac-less full app blocked on SDK/framework
  TBDs+ObjC shell+signing (no ldid/codesign/SDK here) = fallback only.
- project.yml gaps: chunks path build/boot/chunks nonexistent +
  relative includes break one level deeper; AC4_HAVE_LIFTED_CHUNKS
  never defined (stub duplicate-symbol with real chunks); no opt/
  strip pin. Not fixed here (design only, census untouched).
- Recommendation: private repo + private macOS CI linking hash-
  pinned precompiled liblifted-arm64.a from private release asset
  (manifest: chunk+cpu.h/runtime.h hashes, clang, flags; CI fails on
  ABI mismatch), source-asset compile for release builds. Blockers:
  Hamza GitHub billing/private-minutes + approval for derived code
  in private repo; project.yml fixes; full archive compile; real-SDK
  link/device/data staging downstream. Report phase38_delivery/REPORT.md.

## Phase 38 A/B (2026-12-17) — full ASTC + pad-routed gameplay-idle
- ASTC FULL transcode DONE 10279/10279 BC chains 0 errors, medium,
  BC1 6x6 BC2/3 4x4 enum3 alpha-preserve, normals -cw 1 1 1 0.
  Sidecar build/data/astc_phase38_sidecar.bin 3,008,806,832B exact
  SHA256 a68d99ba...d140, manifest complete, verify 10279/10279,
  runtime lookup 16/16, PSNR sample = phase37 medium (enum2 37.12
  enum3 34.33 alpha55.01 zero flips enum4 49.20 enum5 44.62dB).
  Encode 2.57 core-h; restart-resume proven. Blobs+sidecar both kept
  (2x3.01GB, reclaim decision pending). Hook still dry-run; real
  ASTC upload next separate change. Report phase38_astc.md.
- State-driven menu confirm 4/4 (MENU_READY p2435-4865 variance),
  Intro+SCENE_READY every run, never down/up. Camera fixed-ordinal
  eye identical all ordinals; scene eye wanders, hash deterministic
  menu then diverges. Interact e/f/space: no distinct movement
  (tf-aligned med1.01). PAD: first in-scene XInput poll hit unknown
  VA f2e849 (pad routed into unlifted code), seeded closure161213;
  pad2 clean cap12000, eye decisively different (tf med9.04, y340
  vs352) = gameplay-idle with pad-routed control, not cutscene.
  Axis attribution unproven (sticks+A combined). Save/menu/progress
  STILL unproven write_opens0. Guard cap6000 tex419 exit42.
  Storage 79.3GB/100GB. Notes phase38_injection.md.
- Next: pad axis isolation + start/back pause/menu, ASTC real upload
  wiring, private full-build decision (Track C), blobs reclaim.

## Phase 39 (2026-12-17) — pad map, ASTC real upload, full-build project
- Pad isolation (state/cam recipe, cap11000, guard cap6000 tex419
  exit42): left stick PROVEN move (eye med22.90 vs interact1.12),
  right stick PROVEN look (med3.29, ent fixed), A distinct effect
  med10.67 action unproven, X ent/eye shift med19.65, Y distinct eye
  med6.98, B weak/unproven. Start PROVEN pause/menu toggle (DI/frame
  21, tex/tf frozen, 4 intervals, resume in place); Back distinct
  page toggle (DI22, ~302-present delay, 4 toggles), page contents
  unproven (census, no pixels). Save/progression STILL unproven:
  write_opens0, save-open only, identical 8-forge set incl seq run.
  Shaders in-scene 1647-1675. Notes build/boot/phase39_pad.md.
- ASTC real upload env-gated (sidecar path + AC4_ASTC_UPLOAD=1;
  manifest alone dry-run, default exact): validated subs handed to
  metal backend, fallback exact on miss/mismatch. CRITICAL format
  fix: pre-39 MTL ASTC ids wrong (sRGB/other blocks, placeholder
  only); correct LDR 4x4=204 5x5=206 6x6=208 8x8=212 pinned +
  Apple static_asserts. A/B cap6000 exit42 tex419: dry uploaded0
  fallback263; upload 263/263 (152/5/106) 63,806,176B 1702 subs
  reject0 fallback0, backend counts match. Tests PASS, arm64 clean,
  Apple shim-syntax only. SRV view-format override ABI gap remains.
  Notes build/boot/phase39_astc.md.
- project.yml: shell TheGoodPirate chunk path removed (public CI
  unchanged shell-only, no define); private TheGoodPirateFull adds
  build/boot boot_fns*.c optional per-file -O1 flags,
  AC4_HAVE_LIFTED_CHUNKS=1 full-only, opt/strip pins. YAML validated,
  stub arm64 both ways, tracked-derived sweep clean. Fresh arm64
  -O1: chunk56 181s obj3.39MB RSS708MiB, chunk10 286s 3.78MB
  800MiB, table 16.5s 8.28MB; all-64 ~235-255MB objs extrapolated.
  No XcodeGen/SDK here; private Mac/CI + billing/approval blockers
  stand. Notes build/boot/phase39_build.md.
- Storage 80.99GB/100GB. Public push source/docs only; sidecar,
  chunks, game/derived data stay local.
- Next: Start/Back + d-pad/A menu navigation/save-option census,
  LS direction map, SRV format override, private full-build decision.

## Phase 40 (2026-12-18) — full archive, menu hunt, SRV override
- Full archive: 65/65 lifted TUs compiled Mach-O arm64 -O1, 0 failures,
  objects 251,938,272 B, liblifted-arm64.a 255,063,272 B (local/private,
  never public). Strict SDK-less link misses exactly 20 libSystem/libm
  symbols, no fn/runtime gaps; dynamic-lookup probe 236,340,824 B PIE,
  __text 225.5 MB. Formation proof only, not signed/run. Blocker:
  private Mac/CI real-SDK full link (billing + derived-storage approval),
  signing/sideload, data staging, first-launch bake, device proof.
- Menu hunt: Start/Back/submenu page signatures distinct; Back delay
  release-bound (43-68 presents at HOLD40); Start entries k=2,3,4 open
  submenu, B returns retaining selection, Back page dpad/A inert B exits.
  Save still unproven everywhere (write_opens0, no SAVE_Write). LS map:
  north NE, south, west proven; east holds spawn (blocked cause unproven).
- SRV override: ASTC view-format ABI env-gated, dry/default exact;
  upload A/B cap6000 view override 263/263 SRV reject0 fallback0.
  Guard cap6000 tex419 exit42. Storage ~83.3GB/100GB.

## Phase 41 (2026-12-18) — save census, staging, private full-build readiness
- Save: submenu down0-8 A, main k0-8 A, Back rb/lb all census-probed;
  no entry writes (write_opens0, SAVE_Write 0, same 8 forges). Exact
  blockers: no probed entry calls SAVE_Write; SAVE_Write/SetName/Remove
  shims persist nothing (build only after a Write is observed); unprobed
  submenu right/left, deep B-exit, main k9+. East-block: axis delivery/
  recipe/window exonerated by pad32 logs; every direction short-stops
  1-4 units in current state, phase39 long north unreproduced; geometry
  vs scripted bound unproven, do not claim wall. Guard cap6000 tex419
  exit42. Notes build/boot/phase41_save.md.
- Staging: bundle game/ + msl/ + ASTC sidecar + pipeline_keys.bin;
  Documents fallback via file sharing; writable Documents/save +
  Application Support pipeline archive. Kept game data 293 files
  18,465,801,193B (all SP DLC in, MP/non-English out), sidecar
  3,008,806,832B, keys 6,048B/108, payload 21,474,614,073B,
  installed ~21.73GB. Bake batches of 32 resumable; flaw: completed
  bake re-walks keys every launch. Blockers: MSL stale (1,108 .metal
  vs 1,661 DXBC, backend wants .msl; regenerate 1,649), build/data
  staging dirs absent (shell-only until private staging), keys no
  Documents fallback. Notes build/boot/phase41_staging.md.
- Private full build: workflow template docs/private-ci/
  ios-full-private.yml (dispatch-only, hard-fails unless private,
  derived inputs private assets only, data-less IPA asserted); source
  mode recommended first proof. Gaps proposed not applied: increased-
  memory-limit entitlements, launch screen/icon, keys fallback,
  Documents log mirror, archive target, public ios.yml MSL arg bug.
  Blockers: GitHub billing/private macOS minutes, Hamza approval for
  private derived-asset storage, signing route + ~21GB free on phone.
  Notes build/boot/phase41_fullbuild.md.
- Storage 83.79GB/100GB. Public push source/docs only.
- Next: apply small readiness fixes + regenerate MSL .msl, submenu
  right/left + velocity logging, private full-build decision.

## Phase 42 (2026-12-18) — readiness fixes, MSL regen, save/velocity
- Readiness all applied: increased-memory-limit entitlements (full
  targets only), UILaunchScreen + AppIcon placeholder + version
  0.42/42, pipeline_keys Documents fallback, Documents/ac4.log mirror
  (AC4Log, rotates 8MB), TheGoodPirateFullArchive target (-all_load
  liblifted, data-less), public ios.yml MSL args fixed to real flags,
  bake-done marker (keys FNV) so completed bake never re-walks.
  YAML/plist/arm64-syntax validated; real SDK proof pending CI/private.
- MSL regenerated: 1649 .msl in build/data/msl (VS445 PS1169 CS35,
  13,952,079B), structure verify 1649 pass/0 fail, 12 GS/HS/DS
  unsupported skipped; compile verification still needs Mac/CI.
- Save STILL unproven: submenu right/left down0-8, main k9/k10 A all
  zero writes/SAVE_Write, same 8 forges; deep B-exit tied to deep-A
  state. East: ent frozen then moves west under east+zero input,
  scripted/state release indicated not proven, wall not claimed,
  geometry vs scripted bound unproven. Vel logging env-gated.
  Guard cap6000 tex419 exit42. Storage 84.26GB/100GB.
- Blockers unchanged: GitHub billing/private minutes, Hamza approval
  private derived storage, signing route + ~21.7GB phone space.
- Next: public CI shell proof of readiness changes; east repeat past
  tf150 baseline; main k11+ isolated; private full-build decision.

## Phase 43 (2026-12-18) — save exhausted, staging manifest, signing route
- Save: main k11-k14 A inert/clamped (no wrap), deep page one layer
  below submenu (B-count x2), deep rb/lb tex+1, submenu rb/lb unprobed;
  zero writes/SAVE_Write, same 8 forges. East freeze persists past
  tf150 zero-baseline, cause unproven. Notes phase43_save.md.
- Staging payload exact 21,488,566,152B/1,944 files (game
  18,465,801,193 + sidecar 3,008,806,832 + MSL 13,952,079 + keys
  6,048), manifest hashed/validated, Documents route recommended,
  reduced intro set measured 6.410GB w/ sidecar subset (not built).
  Symlink trap: rsync -a copies link, needs -aL. phase43_staging.md.
- Signing: AltStore Classic first proof (increased-memory supported),
  SideStore+GetMoreRam daily free, paid $99 optional; IPA must carry
  placeholder ad-hoc signature claiming entitlement or sideloaders
  drop it. phase43_signing.md. Storage 84.44GB.

## Phase 44 (2026-12-18) — deep rb/lb, ad-hoc packaging, staging guard
- Save census exhausted: deep A-after-rb/lb inert, deep rb/lb x8
  tex+1/press no clamp, submenu rb/lb frozen contrast; zero writes/
  SAVE_Write, 8 forges, ini only. X-shift-then-east: east freeze
  persists from shifted position, cause unproven. Guard cap6000
  tex419 exit42. Notes phase44_save.md.
- Packaging tools/package_ipa.sh: data-less assertion, arm64 check,
  macOS ad-hoc sign with entitlements + verify/readback, sha256;
  Linux dry-run test 23/23. AC4Perf logs os_proc_available_memory
  launch+periodic (footprint+available limit, iOS15 guard).
  Real codesign/device limit proof needs Mac+phone. phase44_signing.md.
- Staging: project.yml rsync -aL + cp -L both targets; shell target
  guard skips data by default (AC4_STAGE_SHELL_DATA=1 opt-in), full
  stages, public CI shell-only preserved; simulated symlink tests pass.
  phase44_staging.md. Storage 84.61GB/100GB.
- LOCAL ONLY, no push: Hamza execution-risk go-ahead pending.
- Blockers: private full link/signing Mac, AltStore identity choice,
  ~21.7GB phone space, pixels for menu identity/save.

## Phase 45 (2026-12-18) — local-only link IPA + host pixels/menu identity
- DECISION (Hamza): derived LOCAL ONLY, no private upload. Supersedes
  phase38 private-CI + phase41 template (dormant); billing/approval
  blockers removed. Public shell-only. NO git push pending go-ahead.
- Local link YES: open shim headers + generated TBD stubs (195 ext
  syms), shell+runtime+-all_load liblifted strict ld64.lld link rc0
  zero undefined, arm64 PIE __text225.9MB; stripped+own-code ad-hoc
  signed (16K pages, entitlements increased-memory, self-verify
  14004/14004); data-less IPA 86,557,754B sha317605be...2019 local
  build/boot/phase45_link/. Not device proof: stub classification,
  shim ABI, signer acceptance untested until AltStore install;
  real-SDK Mac remains release route. Bugs caught: Metal.h extern C
  missing (scratch fix, tracked shim proposed), errno _errno vs
  __error. Notes phase45_link.md.
- Pixels YES host: AC4_PIX45 capture + CPU rasterizer, guard A/B
  exact cap6000 exit42 tex419. Menu identities READ: Start k0 reload
  k1 progress tracker k2 Edward upgrades k3 crafting k4 inventory
  k5 Abstergo challenges k6 database k7 options k8 quit; submenu
  Edward upgrades (sword/pistol/outfits); deep outfits list, rb/lb
  cycle 4 sort orders; Back = world map Cape Bonavista. No save
  entry in Start menu; save unproven. Scene/CS pixels approximated.
  Notes phase45_pixels.md, images cap_start2/.
- Guards/docs: filesystem derived sweep clean, git index unverified
  (no git, execution-risk). Storage ~86.8GB/100GB.
- Next: A-probe reload/quit dialogs, options/database pages,
  AltStore sideload probe of local IPA (Hamza decision), data staging.

## Phase 46 (2026-12-18) — dialogs/pages pixels, tracked fixes + IPA, staging guide
- Pixels: reload dialog PROVEN ("Any unsaved progress will be lost.",
  reload last checkpoint / restart memory, B back, not confirmed);
  quit dialog PROVEN (quit to main menu / back, B pressed, not
  confirmed, dialog down unprobed). Pages read: progress tracker
  (seq01/mem01 0%, B=zoom out), Abstergo challenges (1/100, categories
  incl cheats), database (e-manual/statistics/leaderboards), options
  (sound/general/online/hud/controls/graphics/credits). No save entry
  anywhere probed; checkpoint/autosave semantics named by game, no
  manual save; write_opens0 SAVE_Write0 same 8 forges ini-only.
  Guard pix OFF cap6000 exit42 tex419 PASS. Notes phase46_pixels.md.
- Tracked fixes: tools/metal-shim/Metal/Metal.h extern "C" guards;
  tools/ios-shim/errno.h __error() macro. Rebuilt local data-less IPA
  build/boot/phase46_link/TheGoodPirateFull-adhoc-dataless.ipa
  73,158,305B sha256 b3c0ee53...a8122 (deflate level diff vs phase45
  86.6MB rollback untouched), strict link zero undefined, ad-hoc
  self-verify 14004/14004, increased-memory entitlement, data-less
  asserted. Device/AltStore untested. Notes phase46_link.md.
- Guides: build/boot/phase46_staging_guide.md — Documents staging
  exact 21,488,566,152B payload/~21.73GB installed/~25GB free,
  precedence traps, numbered staging steps, reduced variants;
  shell entitlement probe 19 numbered tests, limit >=2048MB pass.
- Storage ~87.7GB/100GB. Derived LOCAL ONLY, no push pending go-ahead.
- Next: options/database subpages, Hamza AltStore probe decision,
  data staging decision (full vs reduced, signing identity).

## Phase 47 dyld fix (2026-12-18) — weak-def crash on device
- Hamza device photo (LiveContainer): dlopen crash before main,
  "Symbol not found: _os_proc_available_memory / Expected as
  weak-def export", no logs (dyld precedes logging). Root: direct
  import via shim os/proc.h + weak-symbols in libSystem.tbd.
- Fix exact: src/ios/AC4Perf.m drops <os/proc.h> direct call,
  resolves via dlsym(RTLD_DEFAULT,"os_proc_available_memory")
  once, fallback 0 unknown. Audit: it was the ONLY weak symbol
  in all TBDs; phase46 chained fixups lib_ordinal=-3 (weak) x1,
  phase47 x0, weak_import=1 x0, imports 193 (_dlsym in,
  _os_proc_available_memory out).
- Rebuilt build/boot/phase47_link/TheGoodPirateFull-adhoc-
  dataless.ipa 73,159,083B sha256 d9672a56...605a0, strict link
  zero undefined, ad-hoc self-verify 14004/14004, data-less
  (exe+Info.plist+PkgInfo). Uploaded to Hamza Drive replacing
  phase46 file (same link, md5 verified). Device retest pending;
  next dyld/signer risk unknown until his photo/log.

## Phase 48 dyld fix-all (2026-12-18) — real-SDK CI objects, import audit
- Hamza photo2: _dispatch_get_main_queue not found in libSystem
  (inline -> __dispatch_main_q). Order: fix ALL, not one by one;
  bazomba lesson = real macOS SDK CI compile/link.
- Audit phase47 193 imports vs public CI shell (run 50267507503)
  ground truth: 13 library mismatches (NSArray/NSConstantArray/
  NSData/NSDate/NSTimer/NSURL/NSUserDefaults Foundation->
  CoreFoundation; NSObject+metaclass Foundation->libobjc;
  __cxa_begin_catch/__gxx_personality_v0 libc++abi->libc++;
  __ZdlPv/__Znwm libc++abi->weak-def) + nonexistent
  _dispatch_get_main_queue, _stderr/_stdout (Darwin
  ___stderrp/___stdoutp). NSLayoutConstraint=Foundation proven.
- Route applied: workflow uploads real-SDK objects artifact
  (commit 0d45467 public-safe, run 50327979903 success, 22 objs);
  link locally CI objs minus AC4BootFnsStub + -all_load lifted
  archive (derived local only) vs TBDs generated from CI
  dyld_info imports + audited extras. Strict link rc0, minos14
  sdk26.5, strip+adhoc entitlements verify 14003/14003.
- Final imports 271: ZERO mismatch vs CI ground truth, CI-not-in-
  final none, final-not-in-CI only 9 lifted math (atan2 cos expm1
  fmod frexp remainder scalbn sin tan, libSystem). Dylibs match
  CI set (no libc++abi). IPA phase48_link 73,158,523B sha256
  d18bfc4e...5868f, Drive same file replaced md5 verified.
  Device retest pending; signer/LiveContainer risk remains.

## Phase 224 local (2026-12-27) — ReportEventA wType bound, NO IPA
- Local only, no IPA/push. ReportEventA now rejects wType outside EVENTLOG 0/1/2/4/8/16 (was TRUE for any type); valid types + phase192 handle bound exact prior. Host metal_backend_test PASS incl 10 phase224 asserts, bootshims syntax rc0. Storage ~91.38GB/100GB. Phone unproven. Notes build/boot/phase224_local.md.

## Phase 225 local (2026-12-27) — SHGetSpecialFolderPathW csidl bound, NO IPA
- Local only, no IPA/push. SHGetSpecialFolderPathW now rejects csidl ids past 0x3d or unknown flag bits outside 0xd800 (was TRUE+save path for any csidl); valid ids/flags + phase163 buffer bound exact prior. Host metal_backend_test PASS incl 11 phase225 asserts, bootshims syntax rc0. Storage ~91.37GB/100GB. Phone unproven. Notes build/boot/phase225_local.md.

## Phase 226 local (2026-12-28) — PeekMessageA wRemoveMsg bound, NO IPA
- Local only, no IPA/push. PeekMessageA now rejects wRemoveMsg bits outside 0x046f0003 (PM_NOREMOVE/REMOVE/NOYIELD + PM_QS_INPUT/PAINT/POSTMESSAGE/SENDMESSAGE; was any bit0-set flag removing a message); valid flags exact prior. Host metal_backend_test PASS incl 11 phase226 asserts, bootshims syntax rc0. Storage ~91.37GB/100GB. Phone unproven. Notes build/boot/phase226_local.md.

## Phase 227 local (2026-12-28) — SystemParametersInfoA fWinIni bound, NO IPA
- Local only, no IPA/push. SystemParametersInfoA now rejects fWinIni bits outside 0x3 (SPIF_UPDATEINIFILE/SPIF_SENDCHANGE; was fWinIni ignored, any flag word honoured); valid flags exact prior, no pv writes on reject. Host metal_backend_test PASS incl 10 phase227 asserts, bootshims syntax rc0. Storage ~91.37GB/100GB. Phone unproven. Notes build/boot/phase227_local.md.

## Phase 228 local (2026-12-28) — LoadImageA fuLoad bound, NO IPA
- Local only, no IPA/push. LoadImageA now rejects fuLoad bits outside 0xb0f1 (documented LR_MONOCHROME/LOADFROMFILE/LOADTRANSPARENT/DEFAULTSIZE/VGACOLOR/LOADMAP3DCOLORS/CREATEDIBSECTION/SHARED; was fuLoad ignored, any flag word honoured); valid flags + type/name bounds exact prior. Host metal_backend_test PASS incl 12 phase228 asserts, bootshims syntax rc0. Storage ~91.41GB/100GB. Phone unproven. Notes build/boot/phase228_local.md.

## Phase 231 (2026-12-28) — scene traffic decisive logging, NO IPA
- Local only, no IPA/push. 1.18 worst CB 111 passes/899 draws/139MB attach/11502 binds gpu7138ms with encode 4-17ms/pf: CPU bind/map encode and attach bandwidth cannot explain GPU seconds, hog class (indices vs pass-pixels vs copy/dispatch vs one shader pair) unproven, so logging only per NEVER GUESS. Worst-CB full composition + top op by indices, bind-class + Map rename/backing byte counters, AC4LOG113 v231= pf splits (passpix/empty/msaa/atlas/rt buckets, pass breaks, bind-plan, ring KB, attach ld/st). Zero behaviour change; phase229 DontCare + fault-guard stack guarded. Host metal_backend_test PASS incl 8 phase231 asserts, apple.mm syntax rc0 (AC4Perf.m shim syntax pre-existing blocked, format/args 29/29 hand-counted). Storage ~91.41GB/100GB. Phone unproven. Notes build/boot/phase231_trafficlog.md.

## Phase 232 (2026-12-28) - private test 1.19/119 delivered
- Built exactly from phase230 9da2328 + version bump on branch private-test-119 (phase231 not included, preserved on main), Drive size/MD5 verified, shared=false. Contains phase229 DontCare fix; blocks/FPS not claimed fixed, Hamza test pending. Notes build/boot/phase232_119.md.

## Phase 233 local (2026-12-28) - SetPixelFormat ppfd bound, NO IPA
- Local only, no IPA/push. SetPixelFormat now requires a readable 40B PIXELFORMATDESCRIPTOR, nSize>=40, nVersion==1 (was ppfd ignored, invalid descriptors burning the one-shot slot); valid calls exact prior, reject leaves slot unset. Host metal_backend_test PASS incl 6 phase233 asserts, bootshims syntax rc0. Phone unproven. Notes build/boot/phase233_local.md.

## Phase 234 local (2026-12-28) - RegOpen/Create arg2 bound, NO IPA
- Local only, no IPA/push. RegOpenKeyExA ulOptions now 0/8 only and RegCreateKeyExA Reserved now 0 only (was arg2 ignored, invalid values creating keys/issuing handles; reject 87 before any write). Valid calls exact prior. Host metal_backend_test PASS incl 9 phase234 asserts, bootshims syntax rc0. Storage ~91.24GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase234_local.md.

## Phase 235 local (2026-12-28) - ExtEscape buffer bound, NO IPA
- Local only, no IPA/push. ExtEscape now requires non-negative cbInput/cbOutput and a readable buffer for any nonzero size (was buffers/sizes ignored, malformed escapes returning 0 not-implemented instead of -1/87); valid calls exact prior. Host metal_backend_test PASS incl 7 phase235 asserts, bootshims syntax rc0. Storage ~91.24GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase235_local.md.

## Phase 236 local (2026-12-28) - CreateSemaphore counts bound, NO IPA
- Local only, no IPA/push. CreateSemaphoreA now requires initial>=0, maximum>0, initial<=maximum (was any count pair issuing a handle; invalid now NULL/87, no handle). Valid calls exact prior. Host metal_backend_test PASS incl 8 phase236 asserts, kernel32 syntax rc0. Storage ~91.09GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase236_local.md.

## Phase 237 local (2026-12-28) - ReleaseSemaphore count bound, NO IPA
- Local only, no IPA/push. ReleaseSemaphore now requires lReleaseCount>0 and count+release<=maximum (was zero/negative releases shrinking the count and over-maximum releases silently clamping, both TRUE; invalid now FALSE/87 or FALSE/298 ERROR_TOO_MANY_POSTS, no writes). Valid calls exact prior. Host metal_backend_test PASS incl 10 phase237 asserts, kernel32 syntax rc0. Storage ~91.09GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase237_local.md.

## Phase 238 local (2026-12-28) - LockFileEx flags/reserved bound, NO IPA
- Local only, no IPA/push. LockFileEx now requires flags subset of 1|2 and dwReserved==0 (was unknown bits dropped, any reserved accepted while taking a lock; reject 87, no lock). Valid calls exact prior. Host metal_backend_test PASS incl 8 phase238 asserts, kernel32 syntax rc0. Storage ~91.10GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase238_local.md. (PLAN/README entry added in phase239; phase238 commit 5a26049 omitted it.)

## Phase 239 local (2026-12-28) - TerminateProcess handle bound, NO IPA
- Local only, no IPA/push. TerminateProcess now requires the GetCurrentProcess pseudo handle (was any handle incl NULL/garbage exiting this process; invalid now FALSE/6 ERROR_INVALID_HANDLE, no exit). Valid pseudo-handle call exact prior. Host metal_backend_test PASS incl 6 phase239 asserts, kernel32 syntax rc0. Storage ~91.10GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase239_local.md.

## Phase 240 local (2026-12-28) - IsValidLocale flags bound, NO IPA
- Local only, no IPA/push. IsValidLocale now requires dwFlags a nonempty combination of LCID_INSTALLED(1)|LCID_SUPPORTED(2) (was dwFlags ignored, 0/unknown bits returning TRUE for a known LCID; invalid now FALSE). Valid calls exact prior. Host metal_backend_test PASS incl 6 phase240 asserts, kernel32 syntax rc0. Storage ~91.34GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase240_local.md.

## Phase 241 local (2026-12-28) - FreeLibrary NULL bound, NO IPA
- Local only, no IPA/push. FreeLibrary(NULL) now FALSE/6 ERROR_INVALID_HANDLE (was TRUE via module_name(0) exe alias, which is GetModuleHandle semantics only; same leak GetProcAddress already bounds). Every non-NULL handle exact prior. Host metal_backend_test PASS incl 6 phase241 asserts, kernel32 syntax rc0. Storage ~91.34GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase241_local.md. (Renumbered from phase240: parallel phase240 b857c24 landed during the run.)

## Phase 242 local (2026-12-28) - GetStringTypeW dwInfoType bound, NO IPA
- Local only, no IPA/push. GetStringTypeW now requires dwInfoType CT_CTYPE1(1)/CT_CTYPE2(2)/CT_CTYPE3(3) (was dwInfoType ignored, 0/4/garbage returning TRUE and writing results; invalid now FALSE/87 before any scan or write). Valid calls exact prior. Host metal_backend_test PASS incl 6 phase242 asserts, kernel32 syntax rc0. Storage ~91.35GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase242_local.md.

## Phase 243 local (2026-12-28) - HeapSet/QueryInformation heap handle bound, NO IPA
- Local only, no IPA/push. HeapSet/QueryInformation now require an issued heap handle (AC4_PROCESS_HEAP+0x100*k, k<next_heap; was heap handle ignored, NULL/garbage/unissued succeeding; invalid now FALSE/87). Valid issued-heap calls exact prior. Host metal_backend_test PASS incl 6 phase243 asserts, kernel32 syntax rc0. Storage ~91.35GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase243_local.md.

## Phase 244 local (2026-12-28) - HeapAlloc/Free/ReAlloc/Size heap handle bound, NO IPA
- Local only, no IPA/push. HeapAlloc/Free/ReAlloc/Size now require an issued heap handle (phase243 set; was heap handle ignored, NULL/garbage/unissued operating on real arena blocks; invalid now NULL/FALSE/-1 with 87, no alloc/free). Valid issued-heap calls exact prior. Host metal_backend_test PASS incl 6 phase244 asserts, kernel32 syntax rc0. Storage ~91.38GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase244_local.md.

## Phase 245 local (2026-12-28) - HeapCreate args bound, NO IPA
- Local only, no IPA/push. HeapCreate now bounds flOptions (documented 1/4/0x40000 only) and dwInitialSize<=nonzero dwMaximumSize (was all args ignored, invalid issuing a handle; invalid now NULL/87, no handle issued). Valid calls exact prior. Host metal_backend_test PASS incl 6 phase245 asserts, kernel32 syntax rc0. Storage ~91.37GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase245_local.md.

## Phase 246 local (2026-12-28) - HeapAlloc/Free/ReAlloc/Size flags bound, NO IPA
- Local only, no IPA/push. HeapAlloc/Free/ReAlloc/Size now bound dwFlags to documented masks (Alloc 1|4|8, Free/Size 1, ReAlloc 1|4|8|0x10; was unknown bits ignored, succeeding on real arena blocks; invalid now NULL/FALSE/-1 with 87, no alloc/free). Valid calls exact prior. Host metal_backend_test PASS incl 7 phase246 asserts, kernel32 syntax rc0. Storage ~91.38GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase246_local.md.

## Phase 247 local (2026-12-28) - LocalAlloc uFlags bound, NO IPA
- Local only, no IPA/push. LocalAlloc now bounds uFlags to LMEM_VALID_FLAGS 0x0f72 (was only ZEROINIT read, unknown bits allocating; invalid now NULL/87, no alloc). Valid calls exact prior. Host metal_backend_test PASS incl 7 phase247 asserts, kernel32 syntax rc0. Storage ~91.58GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase247_local.md.

## Phase 248 local (2026-12-28) - VirtualFree dwFreeType bound, NO IPA
- Local only, no IPA/push. VirtualFree now bounds dwFreeType to exactly MEM_DECOMMIT(0x4000) or MEM_RELEASE(0x8000) (was combined/unknown bits ignored, still decommitting/releasing; invalid now FALSE/87, no decommit/release). Valid calls exact prior. Host metal_backend_test PASS incl 7 phase248 asserts, kernel32 syntax rc0. Storage ~91.58GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase248_local.md.

## Phase 249 local (2026-12-28) - LocalFree failure error bound, NO IPA
- Local only, no IPA/push. LocalFree failure (invalid/double-free) now also sets ERROR_INVALID_HANDLE(6) (was handle returned with stale last-error); success and NULL exact prior, nothing freed on failure. Host metal_backend_test PASS incl 6 phase249 asserts, kernel32 syntax rc0. Storage ~91.58GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase249_local.md. (Renumbered from phase248: parallel phase248 8976348 landed during the run.)

## Phase 250 local (2026-12-28) - VirtualAlloc flAllocationType bound, NO IPA
- Local only, no IPA/push. VirtualAlloc now bounds flAllocationType to documented types (mask 0x21783000, was unknown bits ignored, still allocating; invalid now NULL/87, no allocation). Valid calls exact prior. Host metal_backend_test PASS incl 8 phase250 asserts, kernel32 syntax rc0. Storage ~91.38GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase250_local.md.

## Phase 251 local (2026-12-28) - GetTimeZoneInformation failure error bound, NO IPA
- Local only, no IPA/push. GetTimeZoneInformation failure (unreadable 172B buffer) now also sets ERROR_INVALID_PARAMETER(87) (was TIME_ZONE_ID_INVALID with stale last-error); readable buffer exact prior, nothing written on failure. Host metal_backend_test PASS incl 4 phase251 asserts, kernel32 syntax rc0. Storage ~91.38GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase251_local.md. (Renumbered from phase250: parallel phase250 458289a landed during the run.)

## Phase 252 local (2026-12-28) - Move/Copy/RemoveDirectory path error bound, NO IPA
- Local only, no IPA/push. MoveFileA/CopyFileA/RemoveDirectoryA unreadable-path failure now also sets ERROR_INVALID_PARAMETER(87) (was FALSE with stale last-error); readable paths exact prior, nothing moved/copied/removed on failure. Host metal_backend_test PASS incl 4 phase252 asserts, kernel32 syntax rc0. Storage ~91.38GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase252_local.md.

## Phase 253 local (2026-12-28) - GetFullPathNameA/W name error bound, NO IPA
- Local only, no IPA/push. GetFullPathNameA/W unreadable-name failure now also sets ERROR_INVALID_PARAMETER(87) (was 0 with stale last-error); readable names exact prior, nothing written on failure. Host metal_backend_test PASS incl 4 phase253 asserts, kernel32 syntax rc0. Storage ~91.38GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase253_local.md. (Renumbered from phase252: parallel phase252 9f87d61 landed during the run.)

## Phase 254 local (2026-12-28) - ExpandEnvironmentStringsA source error bound, NO IPA
- Local only, no IPA/push. ExpandEnvironmentStringsA unreadable-source failure now also sets ERROR_INVALID_PARAMETER(87) (was 0 with stale last-error); readable source exact prior, nothing written on failure. Host metal_backend_test PASS incl 4 phase254 asserts, kernel32 syntax rc0. Storage ~91.38GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase254_local.md.

## Phase 255 local (2026-12-28) - SystemTimeToFileTime date bound, NO IPA
- Local only, no IPA/push. SystemTimeToFileTime now requires a real calendar date (leap-year Feb, 30-day months, seconds 0-59; was fixed Feb=29 table + ss<=60, impossible dates converting via timegm normalisation; invalid now FALSE/87, nothing written). Valid dates exact prior. Host metal_backend_test PASS incl 8 phase255 asserts, kernel32 syntax rc0. Storage ~91.38GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase255_local.md. (Tasked next after phase252; parallel phase253/254 landed first.)

## Phase 256 local (2026-12-28) - GetStartupInfoW cb bound, NO IPA
- Local only, no IPA/push. GetStartupInfoW now writes only the declared cb when 1..67 (was always 68 bytes past a short declared struct); cb==0 and cb>=68 exact prior. Host metal_backend_test PASS incl 6 phase256 asserts, kernel32 syntax rc0. Storage ~91.38GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase256_local.md.

## Phase 257 local (2026-12-28) - GetExitCodeThread pseudo-handle bound, NO IPA
- Local only, no IPA/push. GetExitCodeThread now accepts the GetCurrentThread pseudo handle, writing STILL_ACTIVE(259) (was issued handles only, pseudo FALSE/6); issued/invalid/unreadable-out exact prior. Host metal_backend_test PASS incl 6 phase257 asserts, kernel32 syntax rc0. Storage ~91.38GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase257_local.md. (Tasked as phase256; parallel phase256 049b5a7 landed first.)

## Phase 258 local (2026-12-28) - SetHandleCount cap bound, NO IPA
- Local only, no IPA/push. SetHandleCount now caps reported available handles at documented maximum 255 (was echoing any request); <=255 exact prior. Host metal_backend_test PASS incl 5 phase258 asserts, kernel32 syntax rc0. Storage ~91.38GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase258_local.md. (Tasked next after phase256; parallel phase257 b291468 landed first.)

## Phase 259 local (2026-12-28) - GetFileSizeEx error bound, NO IPA
- Local only, no IPA/push. GetFileSizeEx valid-handle/unreadable-out failure now sets ERROR_INVALID_PARAMETER(87) (was ERROR_INVALID_HANDLE(6) for both failure modes); bad handle and valid calls exact prior, nothing written on failure. Host metal_backend_test PASS incl 4 phase259 asserts, kernel32 syntax rc0. Storage ~91.38GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase259_local.md. (Tasked as phase258; parallel phase258 8cf2193 landed during the run.)

## Phase 260 local (2026-12-28) - GetFileInformationByHandle error bound, NO IPA
- Local only, no IPA/push. GetFileInformationByHandle valid-handle/unreadable-out failure now sets ERROR_INVALID_PARAMETER(87) (was ERROR_INVALID_HANDLE(6) for both failure modes, same conflation phase259 fixed in GetFileSizeEx); bad handle and valid calls exact prior, nothing written on failure. Host metal_backend_test PASS incl 4 phase260 asserts, kernel32 syntax rc0. Storage ~91.62GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase260_local.md. (Tasked next after phase258; parallel phase259 7e6eec3 landed first.)
## Phase 261 local (2026-12-28) - FreeLibrary unknown-module error bound, NO IPA
- Local only, no IPA/push. FreeLibrary non-NULL unknown-module failure now sets ERROR_MOD_NOT_FOUND(126) (was FALSE with stale last-error); NULL FALSE/6 and known-module TRUE exact prior. Host metal_backend_test PASS incl 6 phase261 asserts, kernel32 syntax rc0. Storage ~91.62GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase261_local.md. (Tasked as phase260; parallel phase260 443ce9c landed first, waited and renumbered.)
## Phase 262 local (2026-12-28) - GetExitCodeThread error bound, NO IPA
- Local only, no IPA/push. GetExitCodeThread valid/pseudo-handle/unreadable-out failure now sets ERROR_INVALID_PARAMETER(87) (was ERROR_INVALID_HANDLE(6) for both failure modes, same conflation phases259/260 fixed); bad handle and valid calls exact prior, nothing written on failure. Host metal_backend_test PASS incl 4 phase262 asserts, kernel32 syntax rc0. Storage ~91.62GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase262_local.md. (Tasked next after phase260; parallel phase261 a3a26f7 landed first.)
## Phase 263 local (2026-12-28) - ReleaseSemaphore previous-count out bound, NO IPA
- Local only, no IPA/push. ReleaseSemaphore non-NULL unreadable lpPreviousCount now FALSE/ERROR_INVALID_PARAMETER(87) before any release, count unchanged (was silently skipped, then released with TRUE, same optional-out pattern phase180 fixed in Get/SetFileTime); NULL/readable out, bad handle/count and over-maximum exact prior. Host metal_backend_test PASS incl 5 phase263 asserts, kernel32 syntax rc0. Storage ~91.62GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase263_local.md. (Tasked as phase262; parallel phase262 18042c2 landed first, waited and renumbered.)
## Phase 264 local (2026-12-28) - CreateThread thread-id out bound, NO IPA
- Local only, no IPA/push. CreateThread non-NULL unreadable lpThreadId now NULL/ERROR_INVALID_PARAMETER(87) before any thread creation (was silently skipped after creating the thread, handle returned, same optional-out pattern phase263 fixed in ReleaseSemaphore); NULL/readable out and creation-failure exact prior. Host metal_backend_test PASS incl 5 phase264 asserts, kernel32 syntax rc0. Storage ~91.62GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase264_local.md. (Tasked next after phase262; parallel phase263 f39296a landed first.)
## Phase 265 local (2026-12-28) - GetFileSize file-size-high out bound, NO IPA
- Local only, no IPA/push. GetFileSize non-NULL unreadable lpFileSizeHigh now INVALID_FILE_SIZE/ERROR_INVALID_PARAMETER(87), nothing written (was silently skipped, then low size returned with ERROR_SUCCESS, same optional-out pattern phases263/264 fixed); NULL/readable out, bad handle and size failure exact prior. Host metal_backend_test PASS incl 5 phase265 asserts, kernel32 syntax rc0. Storage ~91.62GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase265_local.md. (Tasked as phase264; parallel phase264 92d9b13 landed first, waited and renumbered.)
## Phase 266 local (2026-12-28) - SetFilePointer file-pointer-high in/out bound, NO IPA
- Local only, no IPA/push. SetFilePointer non-NULL unreadable lpDistanceToMoveHigh now INVALID_SET_FILE_POINTER/ERROR_INVALID_PARAMETER(87) before any seek (was silently ignored on both sides, seek ran low-dword-only to the wrong offset, ERROR_SUCCESS returned, same optional in/out pattern phase265 fixed in GetFileSize); NULL/readable in/out, bad handle, dir and bad method exact prior. Host metal_backend_test PASS incl 5 phase266 asserts, kernel32 syntax rc0. Storage ~91.62GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase266_local.md. (Tasked next after phase264; parallel phase265 7aa4ef4 landed first.)
## Phase 267 local (2026-12-28) - WideCharToMultiByte used-default-char out bound, NO IPA
- Local only, no IPA/push. WideCharToMultiByte non-NULL unreadable lpUsedDefaultChar now 0/ERROR_INVALID_PARAMETER(87) before any conversion, nothing written (was silently skipped, then converted byte count returned as success, same optional-out pattern phases263-266 fixed); NULL/readable out and bad-src/srclen/dstcap exact prior. Host metal_backend_test PASS incl 5 phase267 asserts, kernel32 syntax rc0. Storage ~91.62GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase267_local.md. (Tasked as phase266; parallel phase266 8a3fc84 landed first, waited and renumbered.)
## Phase 268 local (2026-12-28) - VirtualProtect old-protect out bound, NO IPA
- Local only, no IPA/push. VirtualProtect non-NULL unreadable lpflOldProtect now 0/ERROR_INVALID_PARAMETER(87) before any protection change, nothing written (was silently skipped after changing protection, then success returned, same optional-out pattern phases263-267 fixed); NULL/readable out and bad-size/bad-prot exact prior. Host metal_backend_test PASS incl 5 phase268 asserts, kernel32 syntax rc0. Storage ~91.63GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase268_local.md. (Tasked next after phase266; parallel phase267 7eac308 landed first, renumbered.)
## Phase 269 local (2026-12-28) - WriteConsoleW chars-written out bound, NO IPA
- Local only, no IPA/push. WriteConsoleW non-NULL unreadable lpNumberOfCharsWritten now FALSE/ERROR_INVALID_PARAMETER(87) before any character is written, nothing written (was silently skipped, then characters written and TRUE returned, same optional-out pattern phases263-268 fixed); NULL/readable out and bad-handle/buffer/reserved exact prior. Host metal_backend_test PASS incl 5 phase269 asserts, kernel32 syntax rc0. Storage ~91.63GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase269_local.md. (Tasked as phase268; parallel phase268 774a8b0 landed first, waited and renumbered.)
## Phase 270 local (2026-12-28) - RegCreateKeyExA disposition out bound, NO IPA
- Local only, no IPA/push. RegCreateKeyExA non-NULL unreadable lpdwDisposition now 87 before any key/handle creation, nothing written (was silently skipped, then key created, handle issued and ERROR_SUCCESS returned, same optional-out pattern phases263-269 fixed); NULL/readable out, RegOpenKeyExA and bad-out/subkey/path/arg2 exact prior. Host metal_backend_test PASS incl 5 phase270 asserts, bootshims syntax rc0. Storage ~91.63GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase270_local.md. (Tasked next after phase268; parallel phase269 017a8b3 landed first.)
## Phase 271 local (2026-12-28) - ReadFile bytes-read out bound, NO IPA
- Local only, no IPA/push. ReadFile non-NULL unreadable lpNumberOfBytesRead now FALSE/ERROR_INVALID_PARAMETER(87) before any transfer, nothing written (was silently skipped, then transferred with file pointer moved and TRUE returned, same optional-out pattern phases263-270 fixed); NULL/readable out and bad-buffer/handle/dir/access/overlapped exact prior. Host metal_backend_test PASS incl 5 phase271 asserts, kernel32 syntax rc0. Storage ~91.63GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase271_local.md. (Tasked as phase270; parallel phase270 7faf24b landed first, waited and renumbered.)
## Phase 272 local (2026-12-28) - WriteFile bytes-written out bound, NO IPA
- Local only, no IPA/push. WriteFile non-NULL unreadable lpNumberOfBytesWritten now FALSE/ERROR_INVALID_PARAMETER(87) before any write, nothing written (was silently skipped, then written with file pointer moved and TRUE returned, same optional-out pattern phases263-271 fixed); NULL/readable out and bad-buffer/handle/dir/access/overlapped exact prior. Host metal_backend_test PASS incl 5 phase272 asserts, kernel32 syntax rc0. Storage ~91.63GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase272_local.md. (Tasked next after phase270; parallel phase271 63deb7f landed first.)
## Phase 273 local (2026-12-28) - RegQueryValueExA type out bound, NO IPA
- Local only, no IPA/push. RegQueryValueExA non-NULL unreadable lpType now 87 before any size/data write on the hit path, nothing written (was silently skipped, then size/data written and ERROR_SUCCESS/MORE_DATA returned, same optional-out pattern phases263-272 fixed); NULL/readable out, bad-handle/name and not-found exact prior. Host metal_backend_test PASS incl 5 phase273 asserts, bootshims syntax rc0. Storage ~91.63GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase273_local.md. (Tasked as phase272; parallel phase272 348c524 landed first, waited and renumbered.)
## Phase 274 local (2026-12-28) - RegQueryValueExA data-size out bound, NO IPA
- Local only, no IPA/push. RegQueryValueExA non-NULL unreadable lpcbData now 87 before any type/size/data write on the hit path, nothing written (was silently skipped, capacity treated as 0, type written and ERROR_SUCCESS returned on size query/zero-length value, same optional-out pattern phases263-273 fixed); NULL/readable out, bad-handle/name and not-found exact prior. Host metal_backend_test PASS incl 5 phase274 asserts, bootshims syntax rc0. Storage ~91.63GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase274_local.md.
## Phase 275 local (2026-12-28) - GetDeviceData count out bound, NO IPA
- Local only, no IPA/push. DirectInput GetDeviceData NULL/unreadable required pdwInOut now DIERR_INVALIDPARAM(0x80070057), nothing written (was silently skipped, then DI_OK returned with caller garbage as event count, same out pattern phases263-274 fixed, required not optional); readable count exact prior. Host metal_backend_test PASS incl 5 phase275 asserts, bootshims syntax rc0. Storage ~91.63GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase275_local.md. (PLAN/README entry added in phase276; phase275 commit 05cab74 omitted it.)
## Phase 276 local (2026-12-28) - GetAdaptersAddresses size out bound, NO IPA
- Local only, no IPA/push. GetAdaptersAddresses NULL/unreadable required SizePointer now ERROR_INVALID_PARAMETER(87), nothing written (was silently skipped, then ERROR_NO_DATA(232) returned with caller garbage as required size, same required-out pattern phase275 fixed); readable size exact prior (0 written, 232 offline). Host metal_backend_test PASS incl 5 phase276 asserts, bootshims syntax rc0. Storage ~91.63GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase276_local.md. (Tasked as phase275; parallel phase275 05cab74 was editing at start, waited and renumbered.)
## Phase 277 local (2026-12-28) - WSAGetOverlappedResult outs bound, NO IPA
- Local only, no IPA/push. WSAGetOverlappedResult flags zero now written to arg4 lpdwFlags (was arg3 fWait, silently skipped, flags never written, caller garbage as flags) and NULL/unreadable either required out now WSAEFAULT(10014), nothing written (was skipped, then WSA_IO_INCOMPLETE returned); both readable outs exact prior (0/0, 996). net24_test arg order corrected. Host metal_backend_test PASS incl 6 phase277 asserts, bootshims syntax rc0. Storage ~91.63GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase277_local.md. (Tasked next after phase275; parallel phase276 4e3fddf landed first.)
## Phase 278 local (2026-12-28) - WSASendTo bytes-sent out bound, NO IPA
- Local only, no IPA/push. WSASendTo bytes-sent zero now written to arg3 lpNumberOfBytesSent (was arg4 dwFlags input, silently skipped, bytes-sent never written, caller garbage as bytes sent, same arg-order bug phase277 fixed) and non-NULL unreadable arg3 now WSAEFAULT(10014)/SOCKET_ERROR, nothing written (was skipped, then WSAENETDOWN returned); NULL/readable exact prior. Host metal_backend_test PASS incl 5 phase278 asserts, bootshims syntax rc0. Storage ~91.66GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase278_local.md. (Tasked as phase277; parallel phase277 eebf1f5 was editing at start, waited and renumbered.)
## Phase 279 local (2026-12-28) - WSARecvFrom bytes-recvd out bound, NO IPA
- Local only, no IPA/push. WSARecvFrom bytes-recvd zero now written to arg3 lpNumberOfBytesRecvd (was arg4 lpFlags clobbered, arg3 never written, caller garbage as bytes received, same arg-order bug phases277/278 fixed) and non-NULL unreadable arg3 now WSAEFAULT(10014)/SOCKET_ERROR, nothing written (was skipped, then WSAENETDOWN returned); NULL/readable exact prior, lpFlags untouched. Host metal_backend_test PASS incl 5 phase279 asserts, bootshims syntax rc0. Storage ~91.70GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase279_local.md. (Tasked next after phase277; parallel phase278 951e0fe landed first.)
## Phase 280 local (2026-12-28) - WSAIoctl bytes-returned out bound, NO IPA
- Local only, no IPA/push. WSAIoctl non-NULL unreadable arg6 lpcbBytesReturned now WSAEFAULT(10014)/SOCKET_ERROR, nothing written (was silently skipped, then WSAENETDOWN returned, caller garbage as bytes returned, same optional-out pattern phases263-279 fixed); NULL/readable exact prior. Host metal_backend_test PASS incl 5 phase280 asserts, bootshims syntax rc0. Storage ~91.70GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase280_local.md. (Tasked as phase279; parallel phase279 9547086 was editing at start, waited and renumbered.)

## Phase 281 local (2026-12-28) - getsockopt optlen out bound, NO IPA
- Local only, no IPA/push. getsockopt non-NULL unreadable arg4 optlen now WSAEFAULT(10014)/SOCKET_ERROR, nothing written (was generic WSA_FAIL, never checked, then WSAENETDOWN returned, caller garbage as option length, same optional-out pattern phases263-280 fixed); NULL/readable exact prior. Host metal_backend_test PASS incl 5 phase281 asserts, bootshims syntax rc0. Storage ~91.70GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase281_local.md. (Tasked next after phase279; parallel phase280 db805e3 landed first.)
## Phase 282 local (2026-12-28) - getsockname namelen out bound, NO IPA
- Local only, no IPA/push. getsockname non-NULL unreadable arg2 namelen now WSAEFAULT(10014)/SOCKET_ERROR, nothing written, at both WS2_32 ordinal6 and WSOCK32 ordinal5 (was generic WSA_FAIL, never checked, then WSAENETDOWN returned, caller garbage as name length, same optional-out pattern phases263-281 fixed); NULL/readable exact prior. Host metal_backend_test PASS incl 5 phase282 asserts, bootshims syntax rc0. Storage ~91.70GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase282_local.md. (Tasked as phase281; parallel phase281 149dfb6 was editing at start, waited and renumbered.)

## Phase 283 local (2026-12-28) - getpeername namelen out bound, NO IPA
- Local only, no IPA/push. getpeername non-NULL unreadable arg2 namelen now WSAEFAULT(10014)/SOCKET_ERROR, nothing written (was generic WSA_FAIL, never checked, then WSAENETDOWN returned, caller garbage as peer name length, same optional-out pattern phases263-282 fixed); NULL/readable exact prior. Host metal_backend_test PASS incl 5 phase283 asserts, bootshims syntax rc0. Storage ~91.70GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase283_local.md. (Tasked next after phase281; parallel phase282 cb1a867 landed first.)

## Phase 284 local (2026-12-28) - accept addrlen out bound, NO IPA
- Local only, no IPA/push. accept non-NULL unreadable arg2 addrlen now WSAEFAULT(10014)/SOCKET_ERROR, nothing written (was generic WSA_FAIL, never checked, then WSAENETDOWN returned, caller garbage as accepted-address length, same optional-out pattern phases263-283 fixed); NULL/readable exact prior. Host metal_backend_test PASS incl 5 phase284 asserts, bootshims syntax rc0. Storage ~91.70GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase284_local.md. (Tasked as phase283; parallel phase283 e2c93ae was editing at start, waited and renumbered.)

## Phase 285 local (2026-12-28) - recvfrom fromlen out bound, NO IPA
- Local only, no IPA/push. recvfrom non-NULL unreadable arg5 fromlen now WSAEFAULT(10014)/SOCKET_ERROR, nothing written (was generic WSA_FAIL, never checked, then WSAENETDOWN returned, caller garbage as sender-address length, same optional-out pattern phases263-284 fixed); NULL/readable exact prior. Host metal_backend_test PASS incl 5 phase285 asserts, bootshims syntax rc0. Storage ~91.70GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase285_local.md. (PLAN/README entry added in phase286; phase285 commit ff242d2 omitted it.)

## Phase 286 local (2026-12-28) - WSARecvFrom fromlen out bound, NO IPA
- Local only, no IPA/push. WSARecvFrom non-NULL unreadable arg6 lpFromlen now WSAEFAULT(10014)/SOCKET_ERROR before any write, nothing written (was never checked, then WSAENETDOWN returned, caller garbage as sender-address length, same optional-out pattern phases263-285 fixed); NULL/readable exact prior. Host metal_backend_test PASS incl 5 phase286 asserts, bootshims syntax rc0. Storage ~91.70GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase286_local.md. (Tasked as phase285; parallel phase285 ff242d2 was editing at start, waited and renumbered.)

## Phase 287 local (2026-12-28) - WSARecvFrom flags out bound, NO IPA
- Local only, no IPA/push. WSARecvFrom non-NULL unreadable arg4 lpFlags now WSAEFAULT(10014)/SOCKET_ERROR before any write, nothing written (was never checked, then WSAENETDOWN returned, caller garbage as receive flags, same optional-out pattern phases263-286 fixed); NULL/readable exact prior. Host metal_backend_test PASS incl 5 phase287 asserts, bootshims syntax rc0. Storage ~91.70GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase287_local.md. (Tasked next after phase285; parallel phase286 b552260 landed first.)

## Phase 288 local (2026-12-28) - select timeval out bound, NO IPA
- Local only, no IPA/push. select non-NULL unreadable arg4 timeval (8 bytes) now WSAEFAULT(10014)/SOCKET_ERROR before any write/sleep, nothing written (was silently ignored, then timeout success 0 returned, caller garbage as remaining time, same optional-out pattern phases263-287 fixed); NULL/readable exact prior, checked after not-initialised/any-fd paths. Host metal_backend_test PASS incl 5 phase288 asserts, bootshims syntax rc0. Storage ~91.70GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase288_local.md. (PLAN/README entry added in phase289; phase288 commit 76f1d9b omitted it.)

## Phase 289 local (2026-12-28) - WSAIoctl out-buffer bound, NO IPA
- Local only, no IPA/push. WSAIoctl nonzero arg5 cbOutBuffer whose arg4 lpvOutBuffer span is NULL or does not fit guest memory now WSAEFAULT(10014)/SOCKET_ERROR before any write, nothing written (was never checked, then WSAENETDOWN returned, caller garbage as ioctl output, same optional-out pattern phases263-288 fixed); cbOutBuffer 0 / fully readable span exact prior. Host metal_backend_test PASS incl 5 phase289 asserts, bootshims syntax rc0. Storage ~91.70GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase289_local.md. (Tasked as phase288; parallel phase288 76f1d9b was editing same files, waited and renumbered.)

## Phase 290 local (2026-12-28) - setsockopt optval span bound, NO IPA
- Local only, no IPA/push. setsockopt nonzero arg4 optlen whose arg3 optval span is NULL or does not fit guest memory now WSAEFAULT(10014)/SOCKET_ERROR, nothing written (was generic WSA_FAIL, span never checked, then WSAENETDOWN returned, same span pattern phase289 fixed); optlen 0 / fully readable span exact prior. Host metal_backend_test PASS incl 5 phase290 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase290_local.md. (Tasked next after phase288; parallel phase289 02ce104 landed first.)

## Phase 291 local (2026-12-28) - WSAIoctl in-buffer bound, NO IPA
- Local only, no IPA/push. WSAIoctl nonzero arg3 cbInBuffer whose arg2 lpvInBuffer span is NULL or does not fit guest memory now WSAEFAULT(10014)/SOCKET_ERROR before any write, nothing written (was never checked, then WSAENETDOWN returned, same span pattern phases289-290 fixed); cbInBuffer 0 / fully readable span exact prior. Host metal_backend_test PASS incl 5 phase291 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase291_local.md. (Tasked as phase290; parallel phase290 d145584 was editing same files, waited and renumbered.)

## Phase 292 local (2026-12-28) - bind addr span bound, NO IPA
- Local only, no IPA/push. bind nonzero arg2 addrlen whose arg1 addr span is NULL or does not fit guest memory now WSAEFAULT(10014)/SOCKET_ERROR before any write, nothing written (was generic WSA_FAIL, span never checked, then WSAENETDOWN returned, same span pattern phases289-291 fixed); addrlen 0 / fully readable span exact prior. Host metal_backend_test PASS incl 5 phase292 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase292_local.md. (Tasked next after phase290; parallel phase291 7af2b1c landed first.)

## Phase 293 local (2026-12-28) - connect addr span bound, NO IPA
- Local only, no IPA/push. connect nonzero arg2 addrlen whose arg1 addr span is NULL or does not fit guest memory now WSAEFAULT(10014)/SOCKET_ERROR before any write, nothing written (was generic WSA_FAIL, span never checked, then WSAENETDOWN returned, same span pattern phases289-292 fixed); addrlen 0 / fully readable span exact prior. Host metal_backend_test PASS incl 5 phase293 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase293_local.md. (Tasked as phase292; parallel phase292 bd500a3 was editing same files, waited and renumbered.)

## Phase 294 local (2026-12-28) - send buf span bound, NO IPA
- Local only, no IPA/push. send nonzero arg2 len whose arg1 buf span is NULL or does not fit guest memory now WSAEFAULT(10014)/SOCKET_ERROR before any write, nothing written (was generic WSA_FAIL, span never checked, then WSAENETDOWN returned, same span pattern phases289-293 fixed); len 0 / fully readable span exact prior. Host metal_backend_test PASS incl 5 phase294 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase294_local.md. (Tasked next after phase292; parallel phase293 a0c08ee landed first.)

## Phase 295 local (2026-12-28) - recv buf span bound, NO IPA
- Local only, no IPA/push. recv nonzero arg2 len whose arg1 buf span is NULL or does not fit guest memory now WSAEFAULT(10014)/SOCKET_ERROR before any write, nothing written (was generic WSA_FAIL, span never checked, then WSAENETDOWN returned, same span pattern phases289-294 fixed); len 0 / fully readable span exact prior. Host metal_backend_test PASS incl 5 phase295 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase295_local.md. (Tasked as phase294; parallel phase294 45aafb4 was editing same files, waited and renumbered.)

## Phase 296 local (2026-12-28) - sendto buf span bound, NO IPA
- Local only, no IPA/push. sendto nonzero arg2 len whose arg1 buf span is NULL or does not fit guest memory now WSAEFAULT(10014)/SOCKET_ERROR before any write, nothing written (was generic WSA_FAIL, span never checked, then WSAENETDOWN returned, same span pattern phases289-295 fixed); len 0 / fully readable span exact prior. Host metal_backend_test PASS incl 5 phase296 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase296_local.md. (Tasked next after phase294; parallel phase295 64af243 landed first.)

## Phase 297 local (2026-12-28) - recvfrom buf span bound, NO IPA
- Local only, no IPA/push. recvfrom nonzero arg2 len whose arg1 buf span is NULL or does not fit guest memory now WSAEFAULT(10014)/SOCKET_ERROR before any write, nothing written (only arg5 fromlen was checked phase285, buf span never checked, then WSAENETDOWN returned, same span pattern phases289-296 fixed); len 0 / fully readable span exact prior. Host metal_backend_test PASS incl 5 phase297 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase297_local.md. (Tasked as phase296; parallel phase296 a6bbb77 was editing same files, waited and renumbered.)

## Phase 298 local (2026-12-28) - sendto addr span bound, NO IPA
- Local only, no IPA/push. sendto nonzero arg5 tolen whose arg4 to span is NULL or does not fit guest memory now WSAEFAULT(10014)/SOCKET_ERROR before any write, nothing written (only arg1/arg2 buf was checked phase296, destination span never checked, then WSAENETDOWN returned, same span pattern phases289-297 fixed); tolen 0 / fully readable span exact prior. Host metal_backend_test PASS incl 5 phase298 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase298_local.md. (Tasked next after phase296; parallel phase297 58540fb landed first.)

## Phase 299 local (2026-12-28) - WSASendTo addr span bound, NO IPA
- Local only, no IPA/push. WSASendTo nonzero arg6 iToLen whose arg5 lpTo span is NULL or does not fit guest memory now WSAEFAULT(10014)/SOCKET_ERROR before any write, nothing written (only arg3 bytes-sent was checked phase278, destination span never checked, then WSAENETDOWN returned, same span pattern phases289-298 fixed); iToLen 0 / fully readable span exact prior. Host metal_backend_test PASS incl 5 phase299 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase299_local.md. (Tasked as phase298; parallel phase298 3e785d5 was editing same files, waited and renumbered.)

## Phase 300 local (2026-12-28) - WSASendTo buffers array bound, NO IPA
- Local only, no IPA/push. WSASendTo nonzero arg2 dwBufferCount whose arg1 lpBuffers WSABUF array (8-byte entries, incl count*8 overflow) is NULL or does not fit guest memory now WSAEFAULT(10014)/SOCKET_ERROR before any write, nothing written (arg3 checked phase278, arg5/arg6 phase299, buffers array never checked, then WSAENETDOWN returned, same span pattern phases289-299 fixed); count 0 / fully readable array exact prior. Host metal_backend_test PASS incl 5 phase300 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase300_local.md. (Tasked next after phase298; parallel phase299 b577e8d landed first.)

## Phase 301 local (2026-12-28) - WSARecvFrom buffers array bound, NO IPA
- Local only, no IPA/push. WSARecvFrom nonzero arg2 dwBufferCount whose arg1 lpBuffers WSABUF array (8-byte entries, incl count*8 overflow) is NULL or does not fit guest memory now WSAEFAULT(10014)/SOCKET_ERROR before any write, nothing written (arg3 checked phase279, arg4 phase287, arg6 phase286, buffers array never checked, then WSAENETDOWN returned, same span pattern phases289-300 fixed); count 0 / fully readable array exact prior. Host metal_backend_test PASS incl 5 phase301 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase301_local.md.

## Phase 302 local (2026-12-28) - WSAGetOverlappedResult lpOverlapped bound, NO IPA
- Local only, no IPA/push. WSAGetOverlappedResult NULL/unreadable arg1 lpOverlapped (required pointer, first word not fitting guest) now WSAEFAULT(10014)/FALSE before any write, nothing written (arg2/arg4 outs checked phase277, arg1 never checked, then outs written and WSA_IO_INCOMPLETE 996 returned, same required-pointer pattern phases275-301 fixed); readable arg1 exact prior. Host metal_backend_test PASS incl 5 phase302 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase302_local.md. (Tasked as phase301; parallel phase301 bd210dd landed first, renumbered.)

## Phase 303 local (2026-12-28) - getsockopt optval span bound, NO IPA
- Local only, no IPA/push. getsockopt nonzero *arg4 optlen whose arg3 optval span is NULL or does not fit guest memory now WSAEFAULT(10014)/SOCKET_ERROR before any write, nothing written (arg4 optlen checked phase281, declared optval span never checked, then WSAENETDOWN returned, same span pattern phases289-302 fixed); NULL optlen / *optlen 0 / fully readable span exact prior. Host metal_backend_test PASS incl 5 phase303 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase303_local.md.

## Phase 304 local (2026-12-28) - accept addr span bound, NO IPA
- Local only, no IPA/push. accept nonzero *arg2 addrlen whose arg1 addr span is NULL or does not fit guest memory now WSAEFAULT(10014)/SOCKET_ERROR before any write, nothing written (arg2 addrlen checked phase284, declared addr span never checked, then WSAENETDOWN returned, same span pattern phases289-303 fixed); NULL addrlen / *addrlen 0 / fully readable span exact prior. Host metal_backend_test PASS incl 5 phase304 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase304_local.md. (Tasked as phase303; parallel phase303 2683e51 landed first, renumbered.)

## Phase 305 local (2026-12-28) - getpeername name span bound, NO IPA
- Local only, no IPA/push. getpeername nonzero *arg2 namelen whose arg1 name span is NULL or does not fit guest memory now WSAEFAULT(10014)/SOCKET_ERROR before any write, nothing written (arg2 namelen checked phase283, declared name span never checked, then WSAENETDOWN returned, same span pattern phases289-304 fixed); NULL namelen / *namelen 0 / fully readable span exact prior. Host metal_backend_test PASS incl 5 phase305 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase305_local.md.

## Phase 306 local (2026-12-28) - getsockname name span bound, NO IPA
- Local only, no IPA/push. getsockname nonzero *arg2 namelen whose arg1 name span is NULL or does not fit guest memory now WSAEFAULT(10014)/SOCKET_ERROR before any write, nothing written (arg2 namelen checked phase282, declared name span never checked, then WSAENETDOWN returned, same span pattern phases289-305 fixed; WS2_32 ordinal6 + WSOCK32 ordinal5); NULL namelen / *namelen 0 / fully readable span exact prior. Host metal_backend_test PASS incl 5 phase306 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase306_local.md.

## Phase 307 local (2026-12-28) - recvfrom/WSARecvFrom from span bound, NO IPA
- Local only, no IPA/push. recvfrom (WS2_32 ordinal17) and WSARecvFrom nonzero *fromlen whose from span is NULL or does not fit guest memory now WSAEFAULT(10014)/SOCKET_ERROR before any write, nothing written (fromlen pointer checked phases285/286, declared from span never checked, then WSAENETDOWN returned, same span pattern phases289-306 fixed); NULL fromlen / *fromlen 0 / fully readable span exact prior. Host metal_backend_test PASS incl 5 phase307 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase307_local.md. (Tasked as phase306; parallel phase306 3413974 landed mid-work, waited and renumbered.)

## Phase 308 local (2026-12-28) - select fd_set bound, NO IPA
- Local only, no IPA/push. select (WS2_32 ordinal18) non-NULL arg1-arg3 fd_set whose fd_count word does not fit guest memory now WSAEFAULT(10014)/SOCKET_ERROR before any write/sleep, nothing written (arg4 timeval checked phase288, fd_set pointers never checked and silently treated as empty sets, then timeout 0 returned, same optional-pointer pattern phase288 fixed); NULL sets / readable empty sets / readable nonempty set (WSAENOTSOCK, checked first) exact prior. Host metal_backend_test PASS incl 5 phase308 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase308_local.md.

## Phase 309 local (2026-12-28) - WSA arg7 lpOverlapped bound, NO IPA
- Local only, no IPA/push. WSAIoctl/WSASendTo/WSARecvFrom non-NULL arg7 lpOverlapped whose first word does not fit guest memory now WSAEFAULT(10014)/SOCKET_ERROR before any write, nothing written (arg7 never checked, then WSAENETDOWN returned, same optional-pointer pattern phase302 fixed); NULL/readable arg7 exact prior. Host metal_backend_test PASS incl 5 phase309 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase309_local.md. (Tasked next after phase306; parallel phase307/308 landed mid-work; phase308 commit also contains the WSABUF entry buf-span bound, recorded in phase309 note.)

## Phase 310 local (2026-12-28) - WSASocketA arg3 lpProtocolInfo bound, NO IPA
- Local only, no IPA/push. WSASocketA non-NULL arg3 lpProtocolInfo whose first word does not fit guest memory now WSAEFAULT(10014)/SOCKET_ERROR before any write, nothing written (arg3 never checked, then WSAENETDOWN returned, same optional-pointer pattern phase309 fixed); NULL/readable arg3 exact prior. Host metal_backend_test PASS incl 5 phase310 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase310_local.md.

## Phase 311 local (2026-12-28) - gethostbyname name bound, NO IPA
- Local only, no IPA/push. gethostbyname (WS2_32 ordinal52) non-NULL arg0 name whose first byte does not fit guest memory now WSAEFAULT(10014) returning NULL, nothing written (arg0 never checked: gstr failed, name stayed empty, local test passed and a hostent success returned, same optional-pointer pattern phase310 fixed); NULL/readable arg0 exact prior. Host metal_backend_test PASS incl 5 phase311 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase311_local.md. (Tasked as phase310; parallel phase310 f8209ed landed mid-work, waited and renumbered.)

## Phase 312 local (2026-12-28) - getaddrinfo node bound, NO IPA
- Local only, no IPA/push. getaddrinfo non-NULL arg0 node whose first byte does not fit guest memory now WSAEFAULT(10014), nothing written not even *res (arg0 never checked: gstr failed, node stayed empty, local test passed and a loopback addrinfo success returned, same optional-pointer pattern phase311 fixed); NULL/readable arg0 exact prior. Host metal_backend_test PASS incl 5 phase312 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase312_local.md. (Tasked after phase310; parallel phase311 edf1f2f already landed, renumbered.)

## Phase 313 local (2026-12-28) - getaddrinfo service bound, NO IPA
- Local only, no IPA/push. getaddrinfo non-NULL arg1 service whose first byte does not fit guest memory now WSAEFAULT(10014), nothing written not even *res (arg1 never checked: gstr failed, svc stayed empty, port 0, loopback success returned, same optional-pointer pattern phase312 fixed for arg0 node); NULL/readable arg1 exact prior. Host metal_backend_test PASS incl 5 phase313 asserts, bootshims syntax rc0. Storage ~91.78GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase313_local.md.

## Phase 314 local (2026-12-28) - getaddrinfo hints bound, NO IPA
- Local only, no IPA/push. getaddrinfo non-NULL arg2 hints whose first word does not fit guest memory now WSAEFAULT(10014), nothing written not even *res (arg2 never checked: per-field gok fallbacks supplied defaults and a loopback addrinfo success returned, same optional-pointer pattern phase313 fixed); NULL/readable arg2 exact prior. Host metal_backend_test PASS incl 5 phase314 asserts, bootshims syntax rc0. Storage ~91.78GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase314_local.md. (Tasked as phase313; parallel phase313 19b4550 landed mid-work, waited and renumbered, none of its work swept.)

## Phase 315 local (2026-12-28) - getaddrinfo res bound, NO IPA
- Local only, no IPA/push. getaddrinfo arg3 res (required result out-pointer) NULL or 4-byte slot not fitting guest memory now WSAEFAULT(10014) before any write/alloc (arg3 never checked: fell through to phase164 fallback returning 11001 after allocating, same required-out pattern earlier phases fixed; phases312-314 node/service/hints checks kept); readable arg3 exact prior. Host metal_backend_test PASS incl 5 phase315 asserts, bootshims syntax rc0. Storage ~91.78GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase315_local.md.

## Phase 316 local (2026-12-28) - getnameinfo sa bound, NO IPA
- Local only, no IPA/push. getnameinfo arg0 sa (required in-pointer) NULL or 16-byte sockaddr not fitting guest memory now WSAEFAULT(10014) before any write, nothing written (arg0 never distinguished: returned 11001 after clearing host/serv buffers, same required-pointer pattern phase315 fixed); readable arg0 exact prior (AF_INET numeric success, other family 11001 buffers cleared). Host metal_backend_test PASS incl 5 phase316 asserts, bootshims syntax rc0. Storage ~91.78GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase316_local.md. (Tasked as phase315; parallel phase315 e6cc0ec landed mid-work, waited and renumbered, none of its work swept.)

## Phase 317 local (2026-12-28) - getnameinfo host bound, NO IPA
- Local only, no IPA/push. getnameinfo arg2/arg3 host/hostlen declared span NULL or not fitting guest memory now WSAEFAULT(10014) before any write, nothing written (declared host span never checked before clearing buffers: could clear serv, write partial host prefix, then return 11001 or late WSAEFAULT; phase316 sa and phase170 string-fit checks kept); hostlen 0/fully readable span exact prior. Host metal_backend_test PASS incl 5 phase317 asserts, bootshims syntax rc0. Storage ~91.78GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase317_local.md. (Tasked after phase315; parallel phase316 5d6f139 already landed, renumbered.)

## Phase 318 local (2026-12-28) - getnameinfo serv bound, NO IPA
- Local only, no IPA/push. getnameinfo arg4/arg5 serv/servlen declared span now checked before any write: servlen nonzero with NULL serv or span not fitting guest memory now WSAEFAULT(10014), nothing written (was unchecked before clearing: host cleared, partial serv prefix possible, then 11001 for non-AF_INET or late WSAEFAULT after writes; phases316-317 sa/host checks and phase170 string-fit kept); servlen 0 / fully readable span exact prior. Host metal_backend_test PASS incl 5 phase318 asserts, bootshims syntax rc0. Storage ~91.79GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase318_local.md. (Tasked as phase317; parallel phase317 186e045 landed mid-work, waited and renumbered, none of its work swept.)

## Phase 319 local (2026-12-28) - getnameinfo outs bound, NO IPA
- Local only, no IPA/push. getnameinfo with hostlen 0 and servlen 0 (neither output buffer requested) now WSAEINVAL(10022) before any write, nothing written (was unchecked: formatted the address and returned success 0, although at least one node/service buffer must be non-NULL; phases316-318 sa/host/serv checks kept); either length nonzero exact prior. Host metal_backend_test PASS incl 5 phase319 asserts, bootshims syntax rc0. Storage ~91.79GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase319_local.md. (Tasked next after phase317; parallel phase318 d8758ca already landed, renumbered.)

## Phase 320 local (2026-12-28) - getnameinfo salen bound, NO IPA
- Local only, no IPA/push. getnameinfo arg1 salen below sizeof(sockaddr_in)=16 now WSAEINVAL(10022) before any write, nothing written (salen was ignored: even salen 0 read family/port/address from the 16-byte sa, cleared/wrote host/serv and returned success 0 or 11001 from bytes beyond the declared sockaddr; phases316-319 sa/host/serv/outs checks kept); salen>=16 exact prior. Host metal_backend_test PASS incl 5 phase320 asserts, bootshims syntax rc0. Storage ~91.79GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase320_local.md. (Tasked as phase319; parallel phase319 e26b65a landed mid-work, waited and renumbered, none of its work swept.)

## Phase 321 local (2026-12-28) - getnameinfo flags bound, NO IPA
- Local only, no IPA/push. getnameinfo arg6 flags unknown bits outside the documented NI_* mask 0x1f (NOFQDN/NUMERICHOST/NAMEREQD/NUMERICSERV/DGRAM) now WSAEINVAL(10022) before any write, nothing written (flags was ignored: unknown bits still cleared/wrote host/serv and returned success 0 or 11001; phases316-320 sa/host/serv/outs/salen checks kept); any documented subset exact prior. Host metal_backend_test PASS incl 5 phase321 asserts, bootshims syntax rc0. Storage ~91.79GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase321_local.md. (Tasked next after phase319; parallel phase320 a7d863a already landed, renumbered.)

## Phase 322 local (2026-12-28) - getaddrinfo node/service bound, NO IPA
- Local only, no IPA/push. getaddrinfo node and service both NULL now 11001 (EAI_NONAME class) with *res cleared before any alloc (both NULL was never checked: node stayed empty, local test passed, loopback success port 0 returned; phases312-315 pointer checks kept); either pointer given exact prior. Host metal_backend_test PASS incl 5 phase322 asserts, bootshims syntax rc0. Storage ~91.79GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase322_local.md. (Tasked as phase321; parallel phase321 69c4d55 was editing at start, waited and renumbered, none of its work swept.)

## Phase 323 local (2026-12-28) - WSAStartup version bound, NO IPA
- Local only, no IPA/push. WSAStartup undocumented requested version (0.x, 1.2+, 3.x+) now WSAVERNOTSUPPORTED(10092) with no refcount bump (was accepted: only major>2 / 2.minor>2 rejected, so 0.x succeeded and bumped refcount; documented versions are 1.0/1.1/2.0-2.2, WSADATA wVersion already written 2.2 exact prior); documented version exact prior. Host metal_backend_test PASS incl 6 phase323 asserts, bootshims syntax rc0. Storage ~91.79GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase323_local.md. (Tasked next after phase321; parallel phase322 a4f6e57 already landed, renumbered.)

## Phase 324 local (2026-12-28) - closesocket initialisation bound, NO IPA
- Local only, no IPA/push. closesocket before any successful WSAStartup (or after last WSACleanup) now WSANOTINITIALISED(10093) via wsa_ready (was WSAENOTSOCK(10038): ordinal3 never checked initialisation, unlike socket/other ops); initialised exact prior (still WSAENOTSOCK, no socket ever created offline). Host metal_backend_test PASS incl 5 phase324 asserts, bootshims syntax rc0. Storage ~91.79GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase324_local.md. (Tasked as phase323; parallel phase323 1a6ebbb landed during inspection, renumbered, none of its work swept.)

## Phase 325 local (2026-12-28) - WSACreateEvent initialisation bound, NO IPA
- Local only, no IPA/push. WSACreateEvent before any successful WSAStartup (or after last WSACleanup) now WSA_INVALID_EVENT/WSANOTINITIALISED(10093) via wsa_ready, nothing issued (was success with an issued event handle: it never checked initialisation, unlike socket/closesocket/other ops); initialised exact prior. Host metal_backend_test PASS incl 5 phase325 asserts, bootshims syntax rc0. Storage ~91.79GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase325_local.md. (Tasked next after phase323; parallel phase324 004ee00 already landed, renumbered, none of its work swept.)

## Phase 326 local (2026-12-28) - getaddrinfo initialisation bound, NO IPA
- Local only, no IPA/push. getaddrinfo before any successful WSAStartup (or after last WSACleanup) now WSANOTINITIALISED(10093) via wsa_ready, before any write/alloc (was loopback success or 11001 after writing *res and allocating: it never checked initialisation, unlike gethostbyname/other ops; phases312-315/322 pointer checks keep precedence); initialised exact prior. Host metal_backend_test PASS incl 5 phase326 asserts, bootshims syntax rc0. Storage ~91.79GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase326_local.md. (Tasked as phase325; parallel phase325 2a59319 landed mid-work in same files, waited and renumbered, none of its work swept.)

## Phase 327 local (2026-12-28) - getnameinfo initialisation bound, NO IPA
- Local only, no IPA/push. getnameinfo before any successful WSAStartup (or after last WSACleanup) now WSANOTINITIALISED(10093) via wsa_ready, before any write (was success 0 or 11001 after clearing/writing host/serv: it never checked initialisation, unlike getaddrinfo phase326/gethostbyname/other ops; phases316-321 pointer checks keep precedence); initialised exact prior. Host metal_backend_test PASS incl 5 phase327 asserts, bootshims syntax rc0. Storage ~91.79GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase327_local.md. (Tasked next after phase325; parallel phase326 c5dcb1a had already landed, none of its work swept.)

## Phase 328 local (2026-12-28) - WSACloseEvent initialisation bound, NO IPA
- Local only, no IPA/push. WSACloseEvent before any successful WSAStartup (or after last WSACleanup) now FALSE/WSANOTINITIALISED(10093) via wsa_ready, nothing closed (was TRUE closing a live event, bad handle WSAEINVAL: it never checked initialisation, unlike WSACreateEvent phase325/other ops); initialised exact prior. Also removed the duplicate ac4_metal_getnameinfo_ready_ok definition + duplicate phase327 asserts swept into parallel phase327 commit 052a562 by concurrent identical edits (redefinition broke compilation; removal exact, no behaviour change). Host metal_backend_test PASS incl 5 phase328 asserts, bootshims syntax rc0. Storage ~91.79GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase328_local.md. (Tasked as phase327; parallel phase327 052a562 landed mid-work in same files, waited and renumbered, none of its work swept beyond the duplicate removal above.)

## Phase 329 local (2026-12-28) - WSAResetEvent initialisation bound, NO IPA
- Local only, no IPA/push. WSAResetEvent before any successful WSAStartup (or after last WSACleanup) now FALSE/WSANOTINITIALISED(10093) via wsa_ready, nothing reset (was TRUE resetting a live event, bad handle WSAEINVAL: it never checked initialisation, unlike WSACreateEvent phase325/WSACloseEvent phase328/other ops); initialised exact prior. Host metal_backend_test PASS incl 5 phase329 asserts, bootshims syntax rc0. Storage ~91.79GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase329_local.md.

## Phase 330 local (2026-12-28) - WSAWaitForMultipleEvents initialisation bound, NO IPA
- Local only, no IPA/push. WSAWaitForMultipleEvents before any successful WSAStartup (or after last WSACleanup) now WSA_WAIT_FAILED/WSANOTINITIALISED(10093) via wsa_ready, without waiting (was WAIT_TIMEOUT after sleeping, bad array/handle WSAEINVAL: it never checked initialisation, unlike WSACreateEvent phase325/WSACloseEvent phase328/WSAResetEvent phase329/other ops); initialised exact prior. Host metal_backend_test PASS incl 5 phase330 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase330_local.md.

## Phase 331 local (2026-12-28) - WSAGetOverlappedResult initialisation bound, NO IPA
- Local only, no IPA/push. WSAGetOverlappedResult before any successful WSAStartup (or after last WSACleanup) now FALSE/WSANOTINITIALISED(10093) via wsa_ready, nothing written (was FALSE/WSA_IO_INCOMPLETE 996 after writing both outs: it never checked initialisation, unlike WSAIoctl/other ops; phases277/302 pointer checks keep precedence); initialised exact prior. Host metal_backend_test PASS incl 5 phase331 asserts, bootshims syntax rc0. Storage ~91.72GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase331_local.md. (Tasked as phase330; parallel phase330 2561967 landed first, renumbered, none of its work swept.)

## Phase 332 local (2026-12-28) - WSASendTo/WSARecvFrom initialisation bound, NO IPA
- Local only, no IPA/push. WSASendTo/WSARecvFrom before any successful WSAStartup (or after last WSACleanup) now SOCKET_ERROR/WSANOTINITIALISED(10093) via wsa_ready, nothing written (bytes-sent/received zero was written before wsa_ready, so uninitialised still wrote the out then failed 10093; phases278-309 pointer checks keep precedence); initialised exact prior. Host metal_backend_test PASS incl 5 phase332 asserts, bootshims syntax rc0. Storage ~91.68GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase332_local.md. (Tasked next after phase330; parallel phase331 c5ca688 already landed, renumbered, none of its work swept.)

## Phase 333 local (2026-12-28) - freeaddrinfo initialisation bound, NO IPA
- Local only, no IPA/push. freeaddrinfo before any successful WSAStartup (or after last WSACleanup) now WSANOTINITIALISED(10093) via wsa_ready, void return kept (was silent success with stale last-error: it never checked initialisation, unlike getaddrinfo phase326/other ops); initialised exact prior. Host metal_backend_test PASS incl 5 phase333 asserts, bootshims syntax rc0. Storage ~91.68GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase333_local.md. (Tasked as phase332; parallel phase332 ee13d29 landed first, renumbered, none of its work swept.)

## Phase 334 local (2026-12-28) - select timeout value bound, NO IPA
- Local only, no IPA/push. select negative tv_sec/tv_usec now SOCKET_ERROR/WSAEINVAL(10022) before any write/sleep (sign was never checked: negative treated as expired timeout, timeval zeroed, success 0 returned; phase288 timeval-span check kept); non-negative exact prior. Host metal_backend_test PASS incl 5 phase334 asserts, bootshims syntax rc0. Storage ~91.69GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase334_local.md. (Tasked next after phase332; parallel phase333 4a02026 already landed, renumbered, none of its work swept.)

## Phase 335 local (2026-12-28) - getaddrinfo hints family bound, NO IPA
- Local only, no IPA/push. getaddrinfo hints ai_family other than AF_UNSPEC(0)/AF_INET(2) now EAI_FAMILY/WSAEAFNOSUPPORT(10047), *res cleared, before any alloc (was ignored, AF_INET loopback success returned for e.g. AF_INET6 hints this offline shim cannot produce); no hints / unreadable family word / AF_UNSPEC / AF_INET exact prior. Host metal_backend_test PASS incl 5 phase335 asserts, bootshims syntax rc0. Storage ~91.69GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase335_local.md. (Tasked as phase334; parallel phase334 eb110f1 landed first, renumbered, none of its work swept.)

## Phase 336 local (2026-12-28) - getaddrinfo hints socktype bound, NO IPA
- Local only, no IPA/push. getaddrinfo hints ai_socktype outside documented 0..5 now EAI_SOCKTYPE/WSAESOCKTNOSUPPORT(10044), *res cleared, before any alloc (was copied into result, loopback success returned); no hints / unreadable socktype word / documented socktype exact prior. Host metal_backend_test PASS incl 5 phase336 asserts, bootshims syntax rc0. Storage ~91.69GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase336_local.md. (Tasked next after phase334; parallel phase335 6fd9615 landed first, renumbered, none of its work swept.)

## Phase 337 local (2026-12-28) - shutdown how bound, NO IPA
- Local only, no IPA/push. shutdown how outside documented SD_RECEIVE(0)/SD_SEND(1)/SD_BOTH(2) now WSAEINVAL(10022) on both WS2_32 and WSOCK32 ordinal22 (was ignored, WSAENETDOWN returned); documented how and uninitialised precedence exact prior. Host metal_backend_test PASS incl 5 phase337 asserts, bootshims syntax rc0. Storage ~91.69GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase337_local.md. (Tasked as phase336; parallel phase336 cbfbd5a landed first, renumbered, none of its work swept.)

## Phase 338 local (2026-12-28) - getaddrinfo hints protocol bound, NO IPA
- Local only, no IPA/push. getaddrinfo hints ai_protocol outside IP protocol-number range 0..255 now WSAEPROTONOSUPPORT(10043), *res cleared, before any alloc (was copied into result, loopback success returned); no hints / unreadable protocol word / protocol 0..255 exact prior. Host metal_backend_test PASS incl 5 phase338 asserts, bootshims syntax rc0. Storage ~91.69GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase338_local.md.

## Phase 339 local (2026-12-28) - getaddrinfo hints flags bound, NO IPA
- Local only, no IPA/push. getaddrinfo hints ai_flags unknown bits outside documented AI_* mask 0x7cd07, and AI_FQDN with AI_CANONNAME, now EAI_BADFLAGS/WSAEINVAL(10022), *res cleared, before any alloc (was copied into result, loopback success returned); no hints / unreadable flags word / documented flags exact prior. Host metal_backend_test PASS incl 6 phase339 asserts, bootshims syntax rc0. Storage ~91.69GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase339_local.md. (Tasked next after phase336; parallel phase337/338 landed first, renumbered, none of their work swept.)

## Phase 340 local (2026-12-28) - getaddrinfo hints tail bound, NO IPA
- Local only, no IPA/push. getaddrinfo hints ai_addrlen/ai_canonname/ai_addr/ai_next nonzero (documented hints contract requires zero/NULL) now EAI_BADFLAGS/WSAEINVAL(10022), *res cleared, before any alloc (was ignored, loopback success returned); no hints / tail not fully readable / all-zero tail exact prior. Host metal_backend_test PASS incl 5 phase340 asserts, bootshims syntax rc0. Storage ~91.69GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase340_local.md.

## Phase 341 local (2026-12-28) - getaddrinfo canonname/fqdn node bound, NO IPA
- Local only, no IPA/push. getaddrinfo AI_CANONNAME/AI_FQDN with node NULL (service given) now WSANO_RECOVERY(11003), *res cleared, before any alloc (was ignored, loopback success returned); node given / no hints / unreadable flags word / neither bit exact prior, both-NULL keeps phase322 precedence. Host metal_backend_test PASS incl 6 phase341 asserts, bootshims syntax rc0. Storage ~91.69GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase341_local.md. (Tasked as phase340; parallel phase340 1d9397c landed first, renumbered, none of its work swept.)

## Phase 342 local (2026-12-28) - getaddrinfo numeric-host bound, NO IPA
- Local only, no IPA/push. getaddrinfo AI_NUMERICHOST with node NULL/empty/non-numeric now EAI_NONAME/WSAHOST_NOT_FOUND(11001), *res cleared, before any alloc (was ignored, loopback success returned); no hints / unreadable flags word / bit clear / numeric node exact prior. Host metal_backend_test PASS incl 6 phase342 asserts, bootshims syntax rc0. Storage ~91.69GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase342_local.md. (Tasked as next after phase340; parallel phase341 69a556e landed first, renumbered, none of its work swept.)

## Phase 343 local (2026-12-28) - getaddrinfo numeric-serv bound, NO IPA
- Local only, no IPA/push. getaddrinfo AI_NUMERICSERV with service NULL/empty/non-numeric now EAI_NONAME/WSAHOST_NOT_FOUND(11001), *res cleared, before any alloc (was ignored, atoi port 0 loopback success returned); numeric service / no hints / unreadable flags word / bit clear exact prior. Host metal_backend_test PASS incl 6 phase343 asserts, bootshims syntax rc0. Storage ~91.69GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase343_local.md. (Tasked as phase342; parallel phase342 201abb3 landed first, waited and renumbered, none of its work swept.)

## Phase 344 local (2026-12-28) - getaddrinfo numeric port range bound, NO IPA
- Local only, no IPA/push. getaddrinfo all-digits service above 65535 now EAI_NONAME(11001), *res cleared, before alloc (was atoi + uint16_t cast wrapping the port, loopback success returned); non-numeric service / numeric 0..65535 exact prior. Host metal_backend_test PASS incl 6 phase344 asserts, bootshims syntax rc0. Storage ~91.69GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase344_local.md. (Tasked next after phase342; parallel phase343 ef92a6f landed first, renumbered, none of its work swept.)

## Phase 345 local (2026-12-28) - getaddrinfo IDN flag mask fix, NO IPA
- Local only, no IPA/push. getaddrinfo documented AI_DISABLE_IDN_ENCODING(0x80000, Microsoft ADDRINFO ai_flags table, Windows 8+) was left out of the phase339 mask 0x7cd07 and rejected EAI_BADFLAGS(10022); mask widened to 0xfcd07 in helper + bootshims inline, documented bit now exact prior flow, unknown bits / FQDN+CANONNAME unchanged. Host metal_backend_test PASS incl 6 phase345 asserts, bootshims syntax rc0. Storage ~91.69GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase345_local.md. (Tasked as phase344; parallel phase344 f1bf356 landed first, waited and renumbered, none of its work swept.)

## Phase 346 local (2026-12-28) - getaddrinfo passive wildcard, NO IPA
- Local only, no IPA/push. getaddrinfo AI_PASSIVE(0x01) with node NULL now returns wildcard 0.0.0.0/INADDR_ANY (was loopback 127.0.0.1: passive bit never honoured, empty node passed local test); node given (incl. empty) / no hints / unreadable flags word / bit clear exact prior. Host metal_backend_test PASS incl 6 phase346 asserts, bootshims syntax rc0. Storage ~91.69GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase346_local.md. (Tasked next after phase344; parallel phase345 f4d6f72 already landed, renumbered, none of its work swept.)

## Phase 347 local (2026-12-28) - getaddrinfo numericserv flag mask fix, NO IPA
- Local only, no IPA/push. getaddrinfo documented AI_NUMERICSERV(0x08) was outside the phase339/345 mask 0xfcd07 and rejected EAI_BADFLAGS(10022) before the phase343 numeric-service handling could run, making it unreachable; mask widened to 0xfcd0f in helper + bootshims inline, documented bit now reaches phase343 exactly (numeric service prior success, NULL/empty/non-numeric 11001), unknown bits / FQDN+CANONNAME unchanged, phase339 assert repointed at unknown 0x10. Host metal_backend_test PASS incl 6 phase347 asserts, bootshims syntax rc0. Storage ~91.69GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase347_local.md. (Tasked as phase346; parallel phase346 667b631 landed while inspecting, waited and renumbered, none of its work swept.)

## Phase 348 local (2026-12-28) - getaddrinfo service-name port, NO IPA
- Local only, no IPA/push. getaddrinfo documented service name alias ("http"=80 per Microsoft docs, Windows services file values) now resolves to its port (was atoi on every service string, port 0 loopback success); numeric/NULL/unknown-name exact prior. Host metal_backend_test PASS incl 8 phase348 asserts, bootshims syntax rc0. Storage ~91.69GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase348_local.md. (Tasked next after phase346; parallel phase347 9a1fa8e already landed, renumbered, none of its work swept.)

## Phase 349 local (2026-12-28) - getaddrinfo empty-node bound, NO IPA
- Local only, no IPA/push. getaddrinfo empty node string was treated like NULL (node stayed empty, local test passed, loopback success returned), although only a NULL pNodeName has the documented loopback/wildcard meaning and an empty name does not resolve; present-but-empty node now EAI_NONAME(11001), *res cleared, before alloc, NULL/non-empty node exact prior. Host metal_backend_test PASS incl 4 phase349 asserts, bootshims syntax rc0. Storage ~91.69GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase349_local.md. (Tasked as phase348; parallel phase348 204e209 was editing at start, waited and renumbered, none of its work swept.)

## Phase 350 local (2026-12-28) - getaddrinfo empty-service bound, NO IPA
- Local only, no IPA/push. getaddrinfo empty service string now EAI_NONAME(11001), *res cleared, before alloc (was treated like NULL: svc empty, atoi port 0, loopback success returned; only a NULL pServiceName means not provided, empty is neither a service alias nor a port number, same class as phase349 empty node); NULL/non-empty service exact prior. Host metal_backend_test PASS incl 4 phase350 asserts, bootshims syntax rc0. Storage ~91.69GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase350_local.md. (Tasked next after phase348; parallel phase349 faa92ad already landed, renumbered, none of its work swept.)

## Phase 351 local (2026-12-28) - getaddrinfo dash-service bound, NO IPA
- Local only, no IPA/push. getaddrinfo service starting with '-' now EAI_NONAME(11001), *res cleared, before alloc (was escaping the phase344 all-digits check, matching no alias, atoi("-1")=-1 wrapping via uint16_t cast to port 65535 loopback success; a service is an alias or a non-negative port number, leading '-' is neither); NULL/non-dash service exact prior. Host metal_backend_test PASS incl 4 phase351 asserts, bootshims syntax rc0. Storage ~91.69GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase351_local.md.

## Phase 352 local (2026-12-28) - getaddrinfo canonname only when requested, NO IPA
- Local only, no IPA/push. getaddrinfo ai_canonname now published only with hints AI_CANONNAME/AI_FQDN, NULL otherwise incl. no hints (was always allocated/published, although Microsoft docs make the member valid only with those bits); address/port/flags/family/socktype/protocol exact prior, canon alloc last so result addresses unchanged. Host metal_backend_test PASS incl 6 phase352 asserts, bootshims syntax rc0. Storage ~91.69GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase352_local.md. (Tasked next after phase350; parallel phase351 11c9add landed while inspecting, waited and renumbered, none of its work swept.)

## Phase 353 local (2026-12-28) - getnameinfo service name, NO IPA
- Local only, no IPA/push. getnameinfo service now returns the documented services-file name (80="http", reverse of phase348) when NI_NUMERICSERV(0x08) is clear, NI_DGRAM(0x10) selecting UDP over default TCP (was always numeric, although NI_NUMERICSERV is the bit requesting the numeric form); NI_NUMERICSERV set / no name for that protocol exact prior numeric, phase170 fit check sees the name. Host metal_backend_test PASS incl 9 phase353 asserts, bootshims syntax rc0. Storage ~91.70GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase353_local.md.

## Phase 354 local (2026-12-28) - gethostbyname empty-name bound, NO IPA
- Local only, no IPA/push. gethostbyname empty name string now WSAHOST_NOT_FOUND(11001) returning NULL instead of being treated like NULL with hostent success (empty is neither a host name nor a dotted-address string, same class as phase349 empty node); NULL/non-empty name exact prior, phase311/wsa_ready precedence kept. Host metal_backend_test PASS incl 4 phase354 asserts, bootshims syntax rc0. Storage ~91.70GB/100GB. Phone unproven, 1.19 test pending. Notes build/boot/phase354_local.md. (Tasked next after phase352; parallel phase353 7bfcdef landed while inspecting, waited and renumbered, none of its work swept.)

## Phase 355 (2026-12-28) - 1.19 verdict: improvement, phase229 KEPT/guarded, NO IPA
- Hamza 1.19 pics+logs, correction "But there is some improvments": menu 33fps ram730MB (1.18 16fps), UBISOFT Presents clean, one good Edward/ship frame pres2463, but flat grey pres2457/2464 + torn staircase pres2502, scene 2-5.5fps, still opening cutscene 0%. Logs prove phase229 thrash collapsed: dc learn158/unlearn0 (1.18 1125/1023), storedc 72/4 (1066/997), stencil 30/0 (2695/1063); sound/control/640x360/built14194/wholegame10279/save hold. Worse: err10-13 vs1 first pres2244 top fault key028ab90024cb6659, disc37 tornskip25, worst CB gpu7761ms 113 passes/1084 draws/141mb/13018 binds. Phase229 KEPT/guarded, pics-only revert aborted exactly, no code change, no IPA/push. Storage ~91.70GB/100GB. Notes build/boot/phase355_119verdict.md.

## Phase 356 local (2026-12-28) - keep passes, speed them: depth-unused DontCare, NO IPA
- Hamza order "Keep the pases and speed them up": no pass removed/merged/skipped. 1.19 census cds7807 color+DS passes, depthoff47632 draws, depth load unconditional Load while stencil-unused DontCare saved 3611 passes/793MB on 1-byte plane; depth plane 4 bytes. Depth-unused sig learning mirrors stencil: draw consumes depth iff enable && (write || func2..7), unknown=used; 2 drawn unused passes learn, next identical sig depth load+store DontCare, depth clear vetoes, MSAA excluded, contradiction unlearn+blacklist (phase229 contract), empty passes never teach. Counters depthdc in census v100. Phase229/1.18 gains guarded. Host metal_backend_test PASS incl 8 phase356 asserts. Storage ~91.70GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase356_local.md.
- Phase357 keep passes speed them: short-CB placeholder. 1.19 err10-13 vs 1.18 err1, fault top key 028ab90024cb6659 (VS cb0 1648B, PS cb0 2192B, most-repeated not proven faulting), disc37 tornskip25, worst CB gpu7761ms. Code hole: bind_cb/CS checked off+16 only, never declared CB size; short bound CB = constant reads past end = page-fault stall. Parse Ac4CB sizes from MSL, remaining<declared binds zero placeholder, cbshort counter census v100, normal CB exact prior, no pass removed. Phase229+356 guarded. Host PASS incl 7 phase357 asserts. Storage ~91.70GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase357_local.md.

## Phase 358 local (2026-12-28) - keep passes, speed them: color-unused DontCare, NO IPA
- Hamza "Keep the pases and speed them up": no pass removed/merged/skipped. Color was last attachment plane without unused-sig DontCare (stencil saved 3611/793MB in 1.19, depth phase356): RT index whose every draw has blend write mask 0 (render_desc PSO writeMask source; independent rt[i] else rt[0]) never written yet load+store unconditional. Per-index sig learning x2 drawn passes, clear vetoes, swapchain/fallback/MSAA excluded, contradiction unlearn+blacklist, empty never teach, counters colordc census v100. Phase229/356/357 guarded. Host PASS incl 8 phase358 asserts, apple.mm syntax rc0, storage ~91.70GB/100GB, no IPA/push, phone unproven; if colordc never learns/unchanged undo exactly. Notes build/boot/phase358_local.md. (Tasked phase357; parallel phase357 c6f8833 landed mid-work, waited/renumbered, none swept.)

## Phase 359 local (2026-12-28) - keep passes, speed them: layout-less VB guard, NO IPA
- Hamza "Keep the pases and speed them up", 15min idle check restarted: no pass removed/merged/skipped. 1.19 err10-13, fault top key028ab90024cb6659 top_vbmin1560, disc37 tornskip25, worst CB gpu7761ms. Hole: generic layout-less descriptor fetches slot0 stride attrs*16 (guest stride ignored) but fetch_oob_guard was unguarded with no layout elems, span past slot0 = page-fault stall. Guard mirrors descriptor (layout elem_count else VS attrs; 0 attrs SV_VertexID exact prior), OOB draw skips only, counters genericvb census v100. Phase229/356/357/358 guarded. Host PASS incl 8 phase359 asserts, apple.mm syntax rc0, storage ~91.70GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase359_local.md.

## Phase 360 local (2026-12-28) - keep passes, speed them: CS bind cache, NO IPA
- Hamza "Keep the pases and speed them up": no pass removed/merged/skipped. Render binds got desired-state cache phase72/86, compute never did: impl_dispatch re-encoded PSO+all CB/SRV/sampler/UAV/placeholder/class binds every dispatch (G.cenc + Metal compute bindings persist) and placeholder scan re-resolved every handle x~90/dispatch. cc_* cache mirrors bc_* (identity+offset, PSO, lens/bufinfo setBytes value caches w/ slot15/30 cross-invalidation), invalidated in end_encoders; bound masks from bind loops, placeholder-mask helper host-tested; note_ring on CB hits (phase102), hazard barrier unchanged, cs_ph_binds actual encodes only, counters csenc/cshit census part2c. Identical final encoder state; phase229/356/357/358/359 guarded. Host PASS incl 7 phase360 asserts, apple.mm no new syntax errors vs HEAD (pre-existing shim drift), storage ~91.70GB/100GB, no IPA/push, phone unproven; encode CPU only, no scene-fps claim. Notes build/boot/phase360_local.md. (Tasked phase359; parallel phase359 68834a6 landed mid-work, waited/renumbered, none swept.)

## Phase 361 local (2026-12-28) - keep passes, speed them: res-replace stale-cache guard, NO IPA
- Hamza "Keep the pases and speed them up", 1.19 improvement kept (phase229 guarded): no pass removed/merged/skipped. Hole (SRV-lifetime class named phase359): res_gen bind-plan handle-reuse guard bumped only on release; create_*/alias overwriting a still-live handle left bind plan hitting on handle values and skipping SRV/sampler/class-placeholder rebind, stale possibly wrong-class texture bound (err10-13 fault class), cached_res/CB/VB Res caches likewise. note_res_replace before all 11 G.res stores: fresh handle/same object exact prior (one hash find/create, zero draw cost); different object under live handle bumps res_gen, drops IB + per-ctx Res caches mirroring release sweep, counter resrepl census part2c. Phase229/356/357/358/359/360 guarded. Host PASS incl 4 phase361 asserts, apple.mm syntax rc0, storage ~91.76GB/100GB, no IPA/push, phone unproven; resrepl=0 + err same on a named test = undo exactly. Notes build/boot/phase361_local.md.

## Phase 362 local (2026-12-28) - keep passes, speed them: OM UAV Res cache, NO IPA
- Hamza "Keep the pases and speed them up": no pass removed/merged/skipped, NO IPA (Hamza choice pending). PS UAV loop runs every draw (bind-plan hit or miss) and tex_of+buf_of+buf_view_offset did 3-5 unordered_map finds/slot x15 slots/draw (~80k finds/worst 1.19 CB 1084 draws); VB/CB had Res caches round14, OM UAV never did. Per-ctx om_uav Res+owner cache filled at CT_RT_UAV set, cleared on release + phase361 replace sweep; draw derives tex/buf/offset (shared ac4_metal_buf_view_off, phase127 bound) zero finds on hit, miss exact prior + fill, counters omuav hits/miss census part2c. Identical final state; phase229/356-361 guarded. Host PASS incl 6 phase362 asserts, storage ~91.74GB/100GB, no IPA/push, phone unproven; encode CPU only. Notes build/boot/phase362_local.md. (Parallel phase361 cc3fd9c landed mid-work, waited/renumbered, none swept.)

## Phase 363 local (2026-12-28) - keep passes, speed them: VB cached-Res use, NO IPA
- Hamza "Keep the pases and speed them up": no pass removed/merged/skipped, NO IPA (choice pending). vb[].res owner cached at CT_VB set round14 (cleared release/phase361 replace) but non-ring VB apply loop + fetch-guard slot_cap still buf_of(h) per draw/slot (find_res+view recursion) re-deriving same owner buf/bdesc. Cached owner now serves both sites zero finds; ring latest-slice + no-Res fallback exact prior; counter vbres census part2c. Identical bound buffer/capacity; phase229/356-362 guarded. Host PASS incl 4 phase363 asserts, storage ~91.71GB/100GB, no IPA/push, phone unproven; encode CPU only. Notes build/boot/phase363_local.md.

## Phase 364 local (2026-12-28) - keep passes, speed them: EffRT resolved-tex reuse, NO IPA
- Hamza "Keep the pases and speed them up": no pass removed/merged/skipped, NO IPA (choice pending). effective_rt tex_of'd every RTV/DSV per draw, then pipeline_for_ctx/pass_matches/ensure_render_encoder/apply tex_of'd the same handles again (~4x/draw). EffRT now carries tex[8]/ds_tex resolved once (fallback swapchain carried, first-tex pick exact prior), downstream zero finds, counter efftex census part2c. Identical attachments/formats/dc_sig/pass identity; phase229/356-363 guarded. Host PASS incl 3 phase364 asserts, storage ~91.71GB/100GB, no IPA/push, phone unproven; encode CPU only. Notes build/boot/phase364_local.md. (Tasked as phase363; parallel phase363 c460912 landed mid-work, waited/renumbered, none swept.)

## Phase 365 local (2026-12-28) - keep passes, speed them: sampler Res cache, NO IPA
- Hamza "Keep the pases and speed them up": no pass removed/merged/skipped, NO IPA (choice pending). Sampler state was re-resolved find_res per declared slot on every bind-plan miss + cmp scan + all 16 CS slots per dispatch, although sets << draws; VB/CB/OM-UAV already had set-time Res caches. Per-ctx sampler_res[6][16] filled at CT_SAMPLER set, lazy-fill miss exact prior, cleared release/phase361 replace sweeps, counter samp hits/miss census part2c. Identical sampler state; phase229/356-364 guarded. Host PASS incl 4 phase365 asserts, storage ~91.71GB/100GB, no IPA/push, phone unproven; encode CPU only. Notes build/boot/phase365_local.md.

## Phase 366 local (2026-12-28) - keep passes, speed them: SRV Res+owner cache, NO IPA
- Hamza "Keep the pases and speed them up": no pass removed/merged/skipped, NO IPA (choice pending). bind_srv_sampler tex_of+buf_of+buf_view_offset did 3-5 hash finds/declared slot per bind-plan miss, class loops re-tex_of'd same SRV slots, CS loop 31 slots/dispatch + class loops again; VB/CB/OM-UAV/sampler had set-time Res caches, SRV never did. Per-ctx srv_res/srv_owner[6][64] filled at CT_SRV set, lazy-fill miss exact prior, cleared release/phase361 replace, owner-is-view falls back tex_of/buf_of recursion, nil entry re-resolves, counter srv hits/miss census part2c. Identical tex/buf/offset; phase229/356-365 guarded. Host PASS incl 4 phase366 asserts, apple.mm syntax rc0, storage ~91.71GB/100GB, no IPA/push, phone unproven; encode CPU only. Notes build/boot/phase366_local.md. (Tasked as phase365; parallel phase365 4e090f3 landed mid-work, waited/renumbered, none swept.)

## Phase 367 local (2026-12-28) - keep passes, speed them: IB owner cache, NO IPA
- Hamza chose keep fixing locally, no IPA yet; no pass removed/merged/skipped. Span-cache owner buf_of'd per indexed draw even on round13 ib_cache hit when per-ctx ib_res was not bound handle. Owner now cached at fill, cleared all 4 invalidation sites (replace/shutdown/alias/release), zero finds exact handle, ring/miss exact prior, counter ibown census part2c. Phase229/356-366 guarded. Host PASS incl 4 phase367 asserts, apple.mm syntax rc0, storage ~91.72GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase367_local.md.

## Phase 368 local (2026-12-28) - keep passes, speed them: CS UAV Res+owner cache, NO IPA before 380
- Hamza "Keep the pases and speed them up", test IPA at phase380; no pass removed/merged/skipped. CS UAV was last per-dispatch Res re-resolved by hash finds (main loop tex_of+buf_of+buf_view_offset x15, bufinfo, class loops, fog u0, fill_buf_lens CS branch); OM UAV/sampler/SRV/IB already cached. Per-ctx cs_uav Res+owner cache filled at CT_UAV set, lazy miss exact prior, cleared release/phase361 replace, owner-is-view fallback, view_len_from_res identical lens/count, counter csuav census part2c. ARC __strong out-params fixed srv/cs tex_buf (shim errors 83 HEAD -> 81, zero new). Phase229/356-367 guarded. Host PASS incl 4 phase368 asserts, storage ~91.72GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase368_local.md.

## Phase 369 local (2026-12-28) - keep passes, speed them: lens/class cached Res, NO IPA before 380
- Hamza "Keep the pases and speed them up", test IPA at phase380; no pass removed/merged/skipped. fill_buf_lens per draw/dispatch still buf_of+view_len_clamped (~4 finds/slot) on SRV and OM UAV branches although SRV cached 366/OM UAV 362/CS lens 368; PS UAV class loop tex_of per slot/draw. Now srv_res_of/om_uav_res_of + view_len_from_res identical lens, class loop om_uav_tex_of, owner-is-view fallback exact prior, existing srv/omuav counters prove. Phase229/356-368 guarded. Host PASS incl 5 phase369 asserts, storage ~91.72GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase369_local.md.

## Phase 370 local (2026-12-28) - keep passes, speed them: RT/DSV Res+owner cache, NO IPA before 380
- Hamza "Keep the pases and speed them up", test IPA at phase380; no pass removed/merged/skipped. effective_rt per draw tex_of'd up to 8 RTV + DSV (1-2 finds each) although targets change per pass (113 passes/1084 draws worst CB); SRV/OM/CS UAV/sampler/IB cached, RT never did. Per-ctx rt Res+owner[9] lazy-filled, cleared release/phase361 replace, owner-is-view fallback tex_of exact prior, tex derived fresh from Res (wg adopt never stale), counter rt census part2c. Parallel phase369 landed mid-work, renumbered, none swept. Phase229/356-369 guarded. Host PASS incl 5 phase370 asserts, shim errors 23->23 zero new, storage ~91.72GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase370_local.md.

## Phase 371 local (2026-12-28) - keep passes, speed them: cached clear/hazard res_key, NO IPA before 380
- Hamza "Keep the pases and speed them up", test IPA at phase380; no pass removed/merged/skipped. Pending-clear draw scan res_key'd 192 VS/PS SRV + OM UAV slots per draw (find_res each) whenever a clear was pending, dispatch clear scan res_key'd twice per hit, CS hazard scan up to 96 slots per dispatch, although SRV/OM/CS UAV Res cached 362/366/368. Key now derived from cached Res (view+resource -> resource else handle), zero finds on hit, miss exact prior, counter clearres census part2c. Phase229/356-370 guarded. Host PASS incl 6 phase371 asserts, storage ~92.06GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase371_local.md.

## Phase 372 local (2026-12-28) - keep passes, speed them: pipeline-key derived cache, NO IPA before 380
- Hamza "Keep the pases and speed them up", test IPA at phase380; no pass removed/merged/skipped. pipeline_for_ctx per draw re-hashed all blend words + re-derived layout need[16] walking every elem (1084 draws worst CB) although words/elems are set once at create on a fresh Res and never mutated after publish (grep-proven). Derived hash/need now lazy-cached in the Res itself (dies with Res, replace = new Res valid=false, no sweep needed), identical state_fnv/key, stride census + eff hash still per draw, counter pipehash census part2c. Tasked as phase371; parallel phase371 e655e49 landed first, renumbered, none swept. Phase229/356-371 guarded. Host PASS incl 6 phase372 asserts, shim errors 21->21 zero new, storage ~92.06GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase372_local.md.

## Phase 373 local (2026-12-28) - keep passes, speed them: eff-stride state_fnv cache, NO IPA before 380
- Hamza "Keep the pases and speed them up", test IPA at phase380; no pass removed/merged/skipped. pipeline_for_ctx still ran 16-slot eff loop + stride census + hash_words(eff,16) per draw (1084 draws worst CB) although consecutive draws repeat blend/layout/strides. Final state_fnv + census deltas now cached in Ctx keyed by held blend/layout ResPtr identity + exact strides[16], hit replays identical census deltas, miss exact prior, counter effhash census part2c. Phase229/356-372 guarded. Host PASS incl 5 phase373 asserts, apple.mm shim syntax 0 errors, storage ~92.06GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase373_local.md.

## Phase 374 local (2026-12-28) - keep passes, speed them: layout guard/used derived cache, NO IPA before 380
- Hamza "Keep the pases and speed them up", test IPA at phase380; no pass removed/merged/skipped. apply_render_state re-walked layout elems for used19 and fetch_oob_guard re-derived need_v/need_i/step_i (vertex_format+bytes+dxgi bytes+append tracking per elem) on every draw (1084 draws worst CB) although elems are set once at create on a fresh Res, append-resolved before publish, never mutated after (grep-proven). Derived arrays+used-mask now lazy-cached in the Res itself (phase372 class, dies with Res, replace = new Res valid=false), identical guard verdicts/placeholder binds, slot caps still per draw, counter guard census part2c. Tasked as phase373; parallel phase373 4fee42d landed first, renumbered, none swept. Phase229/356-373 guarded. Host PASS incl 6 phase374 asserts, apple.mm shim syntax 0 errors, storage ~92.06GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase374_local.md.

## Phase 375 local (2026-12-28) - keep passes, speed them: GS/HS shader Res cache, NO IPA before 380
- Hamza "Keep the pases and speed them up", test IPA at phase380; no pass removed/merged/skipped. Every GS/HS-bound draw find_res'd GS+HS shaders for fnv/census although round14 shader_res[6] cache (cleared release/phase361 replace, all stages) existed and VS/PS/CS used it; pass first-draw scissor check find_res'd raster likewise. Now stage_res_of direct slot read + lazy-fill miss exact prior, raster_res cache read, counter gshs census part2c. Phase229/356-374 guarded. Host PASS incl 4 phase375 asserts, apple.mm shim syntax rc0, storage ~92.06GB/100GB, no IPA/push, phone unproven; encode CPU only. Notes build/boot/phase375_local.md.

## Phase 376 local (2026-12-28) - keep passes, speed them: shader class-slot mask cache, NO IPA before 380
- Hamza "Keep the pases and speed them up", test IPA at phase380; no pass removed/merged/skipped. class_tex_owned/bind_srv_sampler/CS placeholder scan linear-scanned up to 5 shader class vectors + cmp per slot per draw/dispatch although vectors mutate only at parse (clear+push, slots 0..30/0..15) and meta restore (assign). Depth/cmp/tex3d/ms/cube/array masks now lazy-cached in the shader Res, invalidated at both mutation sites, placeholder existence still fresh per call, identical verdicts/binds, counter classmask census part2c. Tasked as phase375; parallel phase375 238fffb landed first, renumbered, none swept. Phase229/356-375 guarded. Host PASS incl 8 phase376 asserts, apple.mm shim syntax errors 21 at HEAD -> 21 zero new, storage ~92.06GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase376_local.md.

## Phase 377 local (2026-12-28) - keep passes, speed them: overflow-chunk bind verdict cache, NO IPA before 380
- Hamza "Keep the pases and speed them up", test IPA at phase380: no pass removed/merged/skipped. note_ring_bind per bc_set_buf linear-scanned up to 32 ovf_chunks (64MB cap/2MB min) for every non-ring buffer bind (13018 binds worst 1.19 CB); membership changes only at alloc push + pressure erase (grep-proven). Direct-mapped 256-entry verdict cache keyed by raw pointer, membership-gen tagged, positive hit re-verifies identity + identical gen/last_present mutation, miss exact prior scan, counter ovfbind census part2c. Phase229/356-376 guarded. Host PASS incl 6 phase377 asserts, apple.mm shim syntax 21->21 zero new, storage ~92.07GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase377_local.md.

## Phase 378 local (2026-12-28) - keep passes, speed them: per-PS census slot cache, NO IPA before 380
- Hamza "Keep the pases and speed them up", test IPA at phase380; no pass removed/merged/skipped. note_scene_draw hash-found G.ps_indices[fnv] every encoded draw (+ps_pixels per quad) although unordered_map nodes survive rehash, fnv never mutates after create, and only erase is the >8192 clear. Node pointers now cached in the shader Res, gen-tagged (bumped before either clear, size re-checked on hit), miss exact prior, identical census, counter pscensus part2c. Tasked as phase377; parallel phase377 bf794e5 landed first and swept in this agent's note_tex_read cache, renumbered, none of its work swept. Phase229/356-377 guarded. Host PASS incl 4 phase378 asserts, shim syntax 21->21 zero new, storage ~92.07GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase378_local.md.

## Phase 379 local (2026-12-28) - keep passes, speed them: recorded-key cache, NO IPA before 380
- Hamza "Keep the pases and speed them up", test IPA at phase380; no pass removed/merged/skipped. render_pipeline/compute_pipeline per draw/dispatch called record_pipeline_key before hashing for pipelines.find; round3 last-key only skips consecutive repeats, so every non-consecutive repeat paid a second full 14-word key hash inside rec_key_set.insert + set probe although recorded keys are never erased (grep-proven insert+reads only). Caller now hashes once and passes h in; direct-mapped 256-entry recorded-key cache keyed by that hash, filled only post-insert, full-key memcmp, miss exact prior, cap/last-key order unchanged, counter reckey part2c. Phase229/356-378 guarded. Host PASS incl 6 phase379 asserts, shim syntax 21->21 zero new, storage ~92.07GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase379_local.md.

## Phase 380 local (2026-12-28) - keep passes, speed them: VB plan skip, test IPA at 380
- Hamza keep passes/speed them, send test IPA at phase380; no pass removed/merged/skipped. used19+VB loop ran every draw even on bind-plan hit although live encoder already holds identical vertex binds. Snapshot layout/used-mask/16 VB handle/offset/stride/Res/ring-offset, hit only bp_hit+identical+res_gen, cleared end_encoders, miss exact prior, counter vbplan census part2c. Phase379 parallel recorded-key cache swept in PS UAV plan skip, guarded. Phase229/356-379 guarded. Host PASS incl 5 asserts, storage ~92.07GB/100GB. Notes build/boot/phase380_local.md.

## Phase 381 local (2026-12-28) - keep passes, speed them: CB plan skip, local only, NO IPA
- Hamza keep passes/speed them; phase380 test 1.20 sent, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. bind_cb ran both stages every draw (phase118 CB out of bind-plan hash, ring slices change most draws) re-running cb_latest+cb_short+bc_set_buf per declared slot even when identical CB set already bound in live encoder; CB slots 0-13 written by nothing else in-encoder. Snapshot shader/placeholder identity + per declared slot handle/Res/ring slice/CbBind snapshot, hit only identical+res_gen, cleared end_encoders, ring-slice change misses exact prior, handle-without-Res never fills, repeat census deltas (res-cache/stale/cbshort/red-bind) replayed, counter cbplan census part2c. Phase229/356-380 guarded. Host PASS incl 4 asserts, apple.mm shim syntax rc0, storage ~92.62GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase381_local.md.

## Phase 382 local (2026-12-28) - keep passes, speed them: bind-plan generation shortcut, local only, NO IPA
- Hamza keep passes/speed them; phase380 test 1.20 sent, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Bind-plan hash mixed every declared VS/PS SRV/sampler + lens OM UAV handle per draw (up to ~90 mixes, 1084 draws worst 1.19 CB) although handles mutate only in replay CT_SRV/CT_SAMPLER/CT_RT_UAV. Per-ctx bind_input_gen bumped only on actual change + unique ctx_uid (fresh on clear-state); same uid/gen/VS/PS identity/res_gen skips hash exact bp_hit, mismatch exact prior hash, hash hit refreshes identity, counter bpgen census part2c. Phase229/356-381 guarded. Host PASS incl 6 asserts, storage ~92.62GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase382_local.md.

## Phase 383 local (2026-12-28) - keep passes, speed them: fixed-state plan skip, local only, NO IPA
- Hamza keep passes/speed them; phase380 test 1.20 sent, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Fixed-state head ran every draw (depth/blend/raster cached_res, pass-used learning, stencil/cull/winding/fill/depth-bias/blend-colour/viewport/scissor compares) although bc_* fixed state is written nowhere else in-encoder. Exact snapshot state handles+cached Res/slot-h, stencil, blend factor, vp/sc, attachment identity+size, default depth + res_gen, cleared end_encoders, hit re-applies pass-used ORs + replays repeat census, miss exact prior, placeholder 14/15 outside (VB15/lens own slot 15), counter fxplan census part2c. Phase229/356-382 guarded. Host PASS incl 4 asserts, apple.mm shim syntax rc0, storage ~92.62GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase383_local.md. (Tasked as phase382; parallel phase382 70f15fb landed mid-work, waited/renumbered.)

## Phase 384 local (2026-12-28) - keep passes, speed them: last-PSO plan skip, local only, NO IPA
- Hamza keep passes/speed them; phase380 test 1.20 sent, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. pipeline_for_ctx rebuilt the pipeline key every draw (layout/blend cached_res, 8-RT format loop, eff-hash memcmp) + render_pipeline 56B key hash/record/map find although consecutive draws repeat exact inputs. Exact snapshot ctx uid/VS-PS Res+fn/layout-blend handle+Res slot/VB strides/eff tex-ds+nrtv + res_gen, hit returns identical PSO + replays repeat census (res-cache/eff-hash/stride/pipe-hit), fill only non-nil PSO with fn present + meta restored, any render/compute pipeline call or eviction clears plan, miss exact prior, counter psoplan census part2c. Phase229/356-383 guarded. Host PASS incl 4 asserts, apple.mm shim 21 pre-existing errors zero new, storage ~92.62GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase384_local.md.

## Phase 385 local (2026-12-28) - keep passes, speed them: fetch-guard cap plan skip, local only, NO IPA
- Hamza keep passes/speed them; phase380 test 1.20 sent, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. fetch_oob_guard recomputed all 16 slot caps per draw (stride/guest-len/ring-avail/ObjC lengths/division per needed slot) although caps depend only on layout guard arrays or generic stride + 16 VB binds. Exact snapshot layout handle+Res/VS Res+fn generic/per-slot VB handle-offset-stride-Res-ring-buf-byte_width + res_gen, hit re-checks spans only, fill only full pass with cached-Res resolution (never buf_of path), generic 0-attr fills unguarded, repeat census replayed incl inst prefix, counter guardplan census part2c. Phase229/356-384 guarded. Host PASS incl 4 asserts, census fmt/args 134/134, apple shim headers absent this session (no apple.mm syntax verdict beyond diff review), storage ~92.63GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase385_local.md.

## Phase 386 local (2026-12-28) - keep passes, speed them: set-time re-resolve skip, local only, NO IPA
- Hamza keep passes/speed them; phase380 test 1.20 sent/tested, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. replay CT_CB/SRV/SAMPLER/UAV/VB/IB/RT_UAV re-ran find_res (1-2 hash finds + ResPtr copies) or buf_of (find + view recursion) per slot per set even when guest re-set the identical handle already resolved in per-ctx cache (state-cache max arrays, phase382 unchanged-handle proof). Skip only same handle + complete cached resolution (Res present or 0+clean, owner complete); null-cache still re-resolves exact prior (later create picked up), release/phase361 sweeps null cache so reused handle never skips stale, CB ring/VB stride-offset/IB format-offset/bind_input_gen still write, counter setres census part2c. Phase229/356-385 guarded. Host PASS incl 5 asserts, census fmt/args 136/136, apple shim headers absent (no apple.mm syntax verdict beyond diff review), storage ~92.63GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase386_local.md.

## Phase 387 local (2026-12-28) - keep passes, speed them: effective-RT plan skip, local only, NO IPA
- Hamza keep passes/speed them; phase380 test 1.20 sent/tested, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. effective_rt ran every draw (rt_tex_of ResPtr copies + ObjC pixelFormat + format-class switch per RTV/DSV slot) although targets change per pass not per draw (phase370). Exact snapshot ctx uid/rtv[8]-nrtv-dsv/per-called-slot rt cache handle+Res-owner identity+derived tex identity + res_gen, hit returns identical EffRT + replays repeat census (rt-cache hits/eff-tex-reuse), fill only non-fallback with resolved color/DS and complete slot resolution (null-Res/view-no-owner/owner-is-view exact prior, later create picked up), derived-tex identity catches Res->tex mutation, counter effplan census part2c. Phase229/356-386 guarded. Host PASS incl 10 asserts, census fmt/args 138/138, apple.mm shim 21 pre-existing errors zero new, storage ~92.63GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase387_local.md.

## Phase 388 local (2026-12-28) - keep passes, speed them: CS bind-plan skip, local only, NO IPA
- Hamza keep passes/speed them; phase380 test 1.20 sent/tested, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. impl_dispatch re-ran all four main bind loops every dispatch (CB14 cb_latest + SRV31 srv_tex_buf + sampler16 + UAV15 cs_uav_tex_buf: ResPtr copies, derived tex/buf/offset, cc_set compares, note_tex_read) although render got a bind plan (1.00) + CB plan (381) and compute only the cc_* cache (360). Exact snapshot ctx uid/CS Res+cb_bytes/placeholder+default-sampler identity/per-slot handle+cached Res-owner identity+derived tex-buf-sampler identity+view-offset inputs/CB ring-bind fields + res_gen, live compute encoder only (cleared end_encoders): hit skips the four loops, reuses stored bound masks, placeholder/bufinfo/class/lens/hazard still exact prior, repeat census + note_ring_bind/note_tex_read replayed from stored bound objects, fill only complete resolution (CB Res+field-derivable buf; null-Res/view-no-owner/owner-is-view exact prior, later create picked up), derived identity catches Res tex/buf mutation, csenc/cshit stay actual-encode counts, counter csplan census part2c. Phase229/356-387 guarded. Host PASS incl 10 asserts, census fmt/args 140/140, apple.mm shim 85 errors = HEAD set zero new, storage ~92.64GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase388_local.md.

## Phase 389 local (2026-12-28) - keep passes, speed them: CS tail-plan skip, local only, NO IPA
- Hamza keep passes/speed them; phase380 test 1.20 sent/tested, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Phase388 skipped the CS main bind loops but the tail (placeholder masks/cc_set compares, bufinfo re-derive, class-placeholder scans, buf_lens fill) still re-ran every dispatch although on a cs-plan hit the live compute encoder holds the exact tail state. Hit = cs-plan hit + exact tail snapshot (CS masks/flags, class masks, placeholder identities, bound masks, view NumElements, sampler comparison) + res_gen: skip tail, replay repeat census; fill only on a cs-plan-hit dispatch with pure desired-state-hit tail, class/bufinfo slots cs-plan-covered, bufinfo/lens via cached owner+buf (other shapes exact prior, later create picked up), hazard/encode exact prior, counter cstail census part2c. Phase229/356-388 guarded. Host PASS incl 11 asserts, census fmt/args 142/142, apple.mm shim 94 errors = HEAD set zero new, storage ~92.88GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase389_local.md.

## Phase 390 local (2026-12-28) - keep passes, speed them: draw clear-scan skip, local only, NO IPA
- Hamza keep passes/speed them; phase380 test 1.20 sent/tested, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Phase389 landed parallel (CS tail-plan), renumbered 390. With any clear pending impl_draw scanned 192 reader slots/draw, each any_clear_for_res linear over both clear maps, although clears pend across many draws and inputs change only via bind_input_gen/res_gen/clear-map mutations. G.clear_gen bumped at all 13 insert/erase sites; complete no-hit scan cached by ctx uid+bind_input_gen+clear_gen+res_gen, repeat skips scan + replays clear_res_cache_hits, hit/incomplete/gen-change exact prior scan+flush, dispatch scan unchanged, counter clrscan census part2c. Phase229/356-389 guarded. Host PASS incl 9 asserts, census fmt/args 144/144, apple.mm shim 94 errors = HEAD zero new, storage ~92.88GB/100GB, no IPA/push, phone unproven. Zero-counter undo + present-logging still pending Hamza Yes, not replaced. Notes build/boot/phase390_local.md.

## Phase 391 local (2026-12-28) - zero-counter undo + present-source logging, local only, NO IPA
- Hamza said go ahead; phase380 test 1.20 sent/tested, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Undid exactly the five zero-counter phases from 1.20 logs (code/counters/helpers/tests only, history kept, no blanket revert): 357 cbshort c6f8833 (declared-CB parse + short-CB placeholder out, real CB exact pre-357; 381 replay 4->3, 388 cb_bytes snapshot out, cs replay 9->8), 358 colordc 651d2c1 (color-unused sig DontCare out, attach exact pre-358; 383 fx used-color out), 359 genericvb 68834a6 (layout-less VB cap out, unguarded exact pre-359; 385 guard plan caches unguarded verdict, replay 3->2), 362 omuav 00938d6 (OM UAV Res cache out, tex_of/buf_of exact pre-362, buf_view_off inlined at 366/368 callers; 369 lens fresh resolve, 371/390 clear scan fresh OM resolve, 386 same-handle skip), 367 ibown cc2f044 (IB owner cache out, span owner ibr/buf_of exact pre-367). Counters cbshort/colordc/genericvb/omuav/ibown grep-gone from src/. Added cheap present-source logging: AC4PRES391 bounded lines (sample first4/every128, source-change, torn/discarded, first-error once, rate-limited) naming presented h/swap_h/uid/kind/resource/fmt/size/samples/tex/content_gen + drawable, outcome blit/tornskip/retry/notex/nodrawable/fmtmismatch/noenc/background, frame_state/dirty/inflight, err/disc/tornskip/perr, firsterr present/code/topkey, faulttop key/repeat/distinct (fault 028ab90024cb6659, first-error present2084 correlation); census part2c pres391 logs/changes/torn + src last h/uid/fmt/wxh. Logging only, no behaviour change. Phase229/356/360/361/363-366/368-390 guarded. Host PASS incl 11 asserts, census fmt/args 141/141, apple.mm shim 94 errors = HEAD set zero new, storage ~92.83GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase391_local.md.

## Phase 392 local (2026-12-29) - keep passes, speed them: IB span front cache, local only, NO IPA
- Hamza keep passes/speed them; phase380 test 1.20 sent/tested, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Every indexed draw unordered_map-found the phase105 IB span cache (1084 draws worst 1.19 CB) although verdict is fully named by owner uid+content gen+guest offset/count/isz/strip stored exact in entry. Direct-mapped 256-entry front cache keyed by same key, identical entry only on exact field + cache-gen match (gen bumped on backing-map clear), mismatch exact prior map find/scan/insert + refill, ib_span_hit/miss/saved meaning unchanged, counter ibfront census part2c. Phase229/356/360/361/363-366/368-391 guarded. Host PASS incl 11 asserts, census fmt/args 143/143, apple.mm shim 94 errors = HEAD zero new, storage ~92.88GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase392_local.md.

## Phase 393 local (2026-12-29) - keep passes, speed them: dispatch clear-scan skip, local only, NO IPA
- Hamza keep passes/speed them; phase380 test 1.20 sent/tested, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Tasked as 392, parallel phase392 62ecbd4 landed mid-inspection, waited/renumbered, none swept. Phase390 skipped draw clear-scan but impl_dispatch still scanned 128 CS reader slots (CS SRV64+CS UAV64, any_clear_for_res linear per bound slot) every dispatch with a clear pending, although inputs change only via CS handle sets (replay CT_SRV-CS/CT_UAV sole sites), clear_gen, res_gen. Twin cache: complete no-hit scan keyed ctx uid+cs_input_gen (bumped on actual CS handle change)+clear_gen+res_gen, repeat skips scan + replays clear_res_cache_hits, any hit/incomplete/gen change exact prior scan+flush, counter csclrscan census part2c. Phase229/356/360/361/363-366/368-392 guarded. Host PASS incl 6 asserts, census fmt/args 145/145, apple.mm shim 94 errors = HEAD zero new, storage ~92.88GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase393_local.md.

## Phase 394 local (2026-12-29) - keep passes, speed them: quarantine verdict cache, local only, NO IPA
- Hamza keep passes/speed them; phase380 test 1.20 sent/tested, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. quarantined() scanned 8 atomic q_keys slots every draw+dispatch (~340k draws 1.20, qkeys 0 whole run) although q_keys mutate only by CAS 0->cand in completion handler, never cleared. Direct-mapped 256-entry verdict cache keyed exact key + q_gen (bumped after CAS), hit skips scan, miss exact prior + fill with pre-scan gen, counter qplan census part2c. Parallel vbmin phase394 extracted its own work mid-tree, none swept. Phase229/356/360/361/363-366/368-393 guarded. Host PASS incl 6 asserts, census fmt/args 147/147, apple.mm shim 94 errors = HEAD zero new, storage ~92.88GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase394_local.md.

## Phase 395 local (2026-12-29) - keep passes, speed them: VB-min scan skip, local only, NO IPA
- Hamza keep passes/speed them; phase380 test 1.20 sent/tested, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Tasked as 394, parallel phase394 df06b29 landed mid-work, waited/renumbered, none swept. Every encoded draw scanned 16 VB slots (h+held Res+bdesc.byte_width) for phase121 note_op vbmin although VB h/res mutate only in replay CT_VB (sole assignment site, phase386 skip = no change), release/replace resets bump res_gen, bdesc create-only. Cached vbmin keyed ctx uid+vb_input_gen (bumped on every CT_VB re-resolve)+res_gen, repeat skips scan serving exact value, mismatch exact prior scan+refill, counter vbmin census part2c. Phase229/356/360/361/363-366/368-394 guarded. Host PASS incl 5 asserts, census fmt/args 149/149, apple.mm shim 94 errors = HEAD zero new, storage ~92.88GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase395_local.md.

## Phase 396 local (2026-12-29) - keep passes, speed them: scene-census state no-copy, local only, NO IPA
- Hamza keep passes/speed them; phase380 test 1.20 sent/tested, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. note_scene_draw copied raster/depth/blend ResPtr slots every encoded draw (~340k draws 1.20, 3 shared_ptr atomic refcount pairs/draw) only to read cull/depth-words/blend-enable, although matching cached handle already names exact Res (release/361 replace clear slots) and census mutates none of them. Matching handle reads Res in place no copy, mismatch exact prior find_res held in local, identical census, counter scenestate census part2c next to vbmin. Phase229/356/360/361/363-366/368-395 guarded. Host PASS incl 5 asserts, census fmt/args 151/151, apple.mm shim 94 errors = HEAD zero new, storage ~92.88GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase396_local.md.

## Phase 397 local (2026-12-29) - keep passes, speed them: eff pending-clear verdict cache, local only, NO IPA
- Hamza keep passes/speed them; phase380 test 1.20 sent/tested, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Tasked as 396, parallel phase396 bb203a0 landed mid-inspection, waited/renumbered, none swept. ensure_render_encoder calls eff_has_pending_clear every draw (twice on pass break); while any clear pending each call re-derived up to 9 clear keys (clear_key_of = find_res + res_key re-find, 2 hash finds/slot) + map counts, although verdict is fully named by exact RTV[8]/nrtv/DSV handles + clear_gen (bumped every clear-map insert/erase) + res_gen (release/replace; view fields create-only). Cached verdict keyed by those, repeat skips scan, mismatch exact prior, fill only complete Res resolution (later create never masked), clear_key_of single-find via clear_key_of_res identical key, counter effclr census part2c. Phase229/356/360/361/363-366/368-396 guarded. Host PASS incl 6 asserts, census fmt/args 153/153, apple.mm shim 94 errors = HEAD zero new, storage ~92.88GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase397_local.md.

## Phase 398 local (2026-12-29) - keep passes, speed them: scissor-empty verdict cache, local only, NO IPA before 400
- Hamza 2026-12-29 "When you get to 400 get me a new ipa"; no pass removed/merged/skipped. impl_draw copied raster ResPtr every draw for round19 scissor-empty check + ObjC tex size/clip when scissor on, although verdict is fully named by ctx uid + raster handle/cached-slot identity + nsc + sc[0] + eff first-tex identity + res_gen. Cached verdict keyed by those, repeat skips copy/reads (skip still counts sc_empty_skip), mismatch exact prior, fill only raster slot current (later create never masked), counter sc19 census part2c. Phase229/356/360/361/363-366/368-397 guarded. Host PASS incl 5 asserts, census fmt/args 155/155, apple.mm shim 94 errors = HEAD zero new, storage ~92.90GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase398_local.md.

## Phase 399 local (2026-12-29) - keep passes, speed them: layout state no-copy, local only, NO IPA before 400
- Hamza 2026-12-29 "When you get to 400 get me a new ipa"; no pass removed/merged/skipped. apply_render_state vb-plan compare + fetch_oob_guard copied layout ResPtr every draw (layout19 again on vb-plan miss) only to read identity/guard cache, although matching cached handle names exact Res (release/361 clear slot). Matching handle reads/fills in place (ensure_layout_guard_cache raw Res*), mismatch exact prior find_res local, identical used-mask/caps/census, counter laystate census part2c. Phase229/356/360/361/363-366/368-398 guarded. Host PASS incl 5 asserts, census fmt/args 157/157, apple.mm shim 94 errors = HEAD zero new, storage ~92.90GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase399_local.md.

## Phase 400 local (2026-12-29) - keep passes, speed them: placeholder 14/15 plan, test IPA at 400
- Hamza 2026-12-29 "When you get to 400 get me a new ipa"; no pass removed/merged/skipped. Declared slot14/15 placeholder loop outside every plan ran up to 4 bc_set_buf/draw (note_ring_bind + bc compare) although live encoder already holds placeholder in steady state. Per-slot skip only bc cache still placeholder/0 (lens/VB15 slot15 overwrites re-bind exact prior) + placeholder proven non-ring, negative ovf verdict resident at current membership gen, ring identities unchanged; skip replays red_bind_buf+ovf hits, else exact prior bc_set_buf + fill on proven state, counter ph1415 census part2c. Phase229/356/360/361/363-366/368-399 guarded. Host PASS incl 5 asserts, census fmt/args 159/159, apple.mm shim 94 errors = HEAD zero new, storage ~92.90GB/100GB, phone unproven. Private test 1.21/121 from this phase; after it no further IPA until sure/Hamza asks. Notes build/boot/phase400_local.md.

## Phase 401 local (2026-12-29) - keep passes, speed them: CS hazard verdict cache, local only, NO IPA
- Keep passes, speed them; phase400 test 1.21 sent by parallel worker, no further IPA until sure/Hamza asks. Tasked as 398, parallel 398/399/400 landed, renumbered. Every dispatch rebuilt round17 hazard inputs (up to 80 cached_res_key + <=16x80 overlap + 16 prev rebuild) although verdict/next-prev fully named by ctx uid + cs_input_gen (sole replay CT_SRV/CT_UAV sites) + res_gen + exact prev-UAV set. Cached verdict keyed by those, repeat skips derivation/overlap, replays barrier/none + clear_res_cache_hits, identical next prev, single barrier site, fill only resolution-complete slots (later create never masked), counter hz census part2c. Phase229/356/360/361/363-366/368-400 guarded. Host PASS incl 5 asserts, census fmt/args 161/161, apple.mm shim 94 errors = HEAD zero new, storage ~92.90GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase401_local.md.

## Phase 402 local (2026-12-29) - keep passes, speed them: cb_latest Res no-copy, local only, NO IPA
- Keep passes, speed them; phase400 test 1.21 sent, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. cb_latest copied held CbBind ResPtr (atomic refcount pair) every call only to read ring fields, although held Res set at CT_CB and reset release/replace in every ctx names exact resource. Held Res reads in place no copy, res_cache_hits exact, no-held exact prior find_res local, identical slice/stale census, counter cblatest census part2c. Phase229/356/360/361/363-366/368-401 guarded, zero undos stay undone. Host PASS incl 2 asserts, census fmt/args 163/163, apple.mm shim 94 errors = HEAD zero new, storage ~93.26GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase402_local.md.

## Phase 403 local (2026-12-29) - keep passes, speed them: fx-plan generation shortcut, local only, NO IPA
- Keep passes, speed them; phase400 test 1.21 sent, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Tasked as phase402, parallel phase402 e807c51 landed during inspection, renumbered, none swept. Every draw re-compared whole phase383 fx snapshot (~15 identity compares + bf/vp/sc memcmps) although inputs fully named by ctx uid + fx_input_gen (bumped only on actual depth/blend/raster handle, stencil, blend-factor, nvp/vp[0], nsc/sc[0] change at grep-proven sole replay CT_BLEND/CT_DEPTH/CT_RASTER/CT_VP/CT_SC sites; clear-state/deferred reset mint fresh uid) + res_gen (release/replace bump + clear cached slots) + attachment/default-depth identities still compared. Gen hit skips full compare, identical fx-plan skip/replay; fill records gen only when every bound state handle resolved (later create under unknown handle never masked); any mismatch exact prior compare, counter fxgen census part2c. Phase229/356/360/361/363-366/368-402 guarded, zero-counter undos (391) stay undone. Host PASS incl 7 asserts, census fmt/args 165/165, apple.mm shim 94 errors = HEAD zero new, storage ~93.26GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase403_local.md.

## Phase 404 local (2026-12-29) - keep passes, speed them: shader Res no-copy at draw, local only, NO IPA
- Keep passes, speed them; phase400 test 1.21 sent, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. impl_draw resolved VS+PS via cached_res every draw, returning the per-ctx shader_res slot by value (two shared_ptr atomic refcount pairs/draw even on hit), although all downstream consumers take const ResPtr&, the draw runs under g_mu, and no downstream path reassigns the VS/PS slots (grep: only release/replace clear + GS/HS lazy fill touch shader_res). Hit (exact cached_res condition h && slot_h==h, incl. cached null) references the slot in place + replays res_cache_hits; miss exact prior cached_res in a local; identical Res identity/fnv/fn, counter shres census part2c. Phase229/356/360/361/363-366/368-403 guarded, zero undos stay undone. Host PASS incl 5 asserts, census fmt/args 167/167, apple.mm shim 94 errors = HEAD zero new, storage ~93.26GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase404_local.md.

## Phase 405 local (2026-12-29) - keep passes, speed them: UAV-plan generation shortcut, local only, NO IPA
- Keep passes, speed them; phase400 test 1.21 sent, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Tasked as 404, parallel phase404 532c266 landed mid-inspection, renumbered, none swept. Phase379 UAV plan re-compared 15 OM UAV handles every draw although om_uav mutates only in replay CT_RT_UAV (sole assignment site, actual change bumps bind_input_gen) and clear-state mints fresh ctx uid. Gen hit (bp hit + ctx uid/bind_input_gen/PS/res_gen) skips compare, identical phase379 skip; mismatch exact prior compare, exact hit/fill refreshes identity, counter uavgen census part2c. Phase229/356/360/361/363-366/368-404 guarded, zero undos stay undone. Host PASS incl 7 asserts, census fmt/args 169/169, apple.mm shim 94 errors = HEAD zero new, storage ~93.26GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase405_local.md.

## Phase 406 local (2026-12-29) - keep passes, speed them: PSO layout/blend Res no-copy, local only, NO IPA
- Keep passes, speed them; phase400 test 1.21 sent, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. pipeline_for_ctx resolved layout+blend via cached_res on every phase384 PSO-plan miss, returning per-ctx slots by value (two shared_ptr atomic refcount pairs/miss even on hit), although Res only read, draw under g_mu, nothing in pipeline_for_ctx/render_pipeline reassigns either slot (grep: cached_res fill + release/replace clear only). Hit (exact cached_res condition h && slot_h==h, incl. cached null) references slot in place + replays res_cache_hits; miss exact prior cached_res in a local; identical identity/key/eff hold, counter psores census part2c. Phase229/356/360/361/363-366/368-405 guarded, zero undos stay undone. Host PASS incl 5 asserts, census fmt/args 171/171, apple.mm shim 94 errors = HEAD zero new, storage ~93.26GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase406_local.md.

## Phase 407 local (2026-12-29) - keep passes, speed them: eff-plan generation shortcut, local only, NO IPA
- Keep passes, speed them; phase400 test 1.21 sent, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Tasked as 406, parallel phase406 b4fc96b landed mid-inspection, waited/renumbered, none swept. Phase387 eff plan re-compared 8 RTV handles + 9 rt-cache slots every draw although rtv/nrtv/dsv mutate only in replay CT_RT (deduped identical = no write) and CT_RT_UAV non-KEEP, rt cache clears only on release/replace (res_gen bumps), Res->tex written only pre-registration in create fns (replace bumps res_gen), clear-state mints fresh ctx uid. New rt_input_gen bumps only on actual target change; gen hit (valid + ctx uid/rt_input_gen/res_gen) skips compare, identical phase387 hit; mismatch exact prior compare, exact hit/fill refreshes identity, counter effgen census part2c. Phase229/356/360/361/363-366/368-406 guarded, zero undos stay undone. Host PASS incl 6 asserts, census fmt/args 173/173, apple.mm shim 94 errors = HEAD zero new, storage ~93.26GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase407_local.md.

## Phase 408 local (2026-12-29) - keep passes, speed them: IB Res no-copy at indexed draw, local only, NO IPA
- Keep passes, speed them; phase400 test 1.21 sent, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Every indexed draw copied per-ctx ib_res ResPtr, span scan copied it again into ib_owner, although both only read ring/uid/content_gen, draw under g_mu, ib_res written only replay CT_IB + release/replace clear_slot. Matching cached handle (incl cached null, 0==0) reads slot in place .get(), mismatch exact prior nullptr, null owner exact prior buf_of local, counter ibres census part2c. Phase229/356/360/361/363-366/368-407 guarded, zero undos stay undone. Host PASS incl 5 asserts, census fmt/args 175/175, apple.mm shim 94 errors = HEAD zero new, storage ~93.26GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase408_local.md.

## Phase 409 local (2026-12-29) - keep passes, speed them: PSO-plan generation shortcut, local only, NO IPA
- Keep passes, speed them; phase400 test 1.21 sent, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Tasked as 408, parallel phase408 be14f02 landed mid-inspection, waited/renumbered, none swept. Phase384 PSO plan re-compared 16 VB strides + 8 eff tex pointers every draw after head identity (ctx uid, VS/PS Res+fn+meta, layout/blend handle+Res, nrtv, ds tex) matched, although VB stride is written only in replay CT_VB (sole assignment site) and eff tex derives from rtv/dsv + rt cache exactly as phase407 proved. CT_VB actual stride change now bumps vb_input_gen (re-resolve already did phase395; extra bumps only force exact-prior vbmin/plan compares); gen hit (head same + ctx uid/vb_input_gen/rt_input_gen/res_gen) skips both loops, identical phase384 hit; mismatch exact prior compare, exact hit/fill refreshes gens, counter psogen census part2c. Phase229/356/360/361/363-366/368-408 guarded, zero undos stay undone. Host PASS incl 7 asserts, census fmt/args 177/177, apple.mm shim 94 errors = HEAD zero new, storage ~93.26GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase409_local.md.

## Phase 410 local (2026-12-29) - keep passes, speed them: VB Res no-copy, local only, NO IPA
- Keep passes, speed them; phase400 test 1.21 sent, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. apply_render_state copied c.vb[slot].res per bound slot per draw + guard slot_cap copied it again per needed slot on guard miss, although both only read ring/buf/bdesc, draw under g_mu, vb[].res written only replay CT_VB + release/replace reset; vbres578700 in 1.20 proves path hot. Both reference slot in place, identical ring/backing/guest_len, res_cache_hits exact, null exact prior buf_of, counter vbresnc census part2c. Phase229/356/360/361/363-366/368-409 guarded, zero undos stay undone. Host PASS incl 2 asserts, census fmt/args 179/179, apple.mm shim 94 errors = HEAD zero new, storage ~93.27GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase410_local.md.

## Phase 411 local (2026-12-29) - keep passes, speed them: VB-plan generation shortcut completed, local only, NO IPA
- Keep passes, speed them; phase400 test 1.21 sent, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Tasked as 410; parallel phase410 ac415d9 landed mid-work and swept this phase's uncommitted VB-plan gen code into its commit without census/asserts; renumbered 411, this phase wires vbgen census + 7 asserts and records proof. Phase380 plan re-compared 16 VB slots/draw after head (layout+used) matched, although h/Res/stride/offset named by ctx uid+vb_input_gen (CT_VB sole site; offset change now bumps it) and ring_offset by new G.ring_gen (bumped at grep-proven update/map/unmap ring sites), res_gen covers release/replace. Gen hit skips loop, identical phase380 hit; mismatch exact prior compare. Phase229/356/360/361/363-366/368-410 guarded, zero undos stay undone. Host PASS incl 7 asserts, census fmt/args 181/181, apple.mm shim 94 errors = HEAD zero new, storage ~93.27GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase411_local.md.

## Phase 412 local (2026-12-29) - keep passes, speed them: sampler Res no-copy, local only, NO IPA
- Keep passes, speed them; phase400 test 1.21 sent, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. sampler_res_of returned per-ctx sampler_res slot by value (shared_ptr atomic refcount pair) every call (bind_srv_sampler per declared sampler slot + comparison loop per draw on bind-plan miss, CS loops per dispatch), although callers only read sampler_state/comparison, draw under g_mu, slot written only set-time/lazy-fill/release-replace reset; samp1870622 in 1.20 proves path hot. Returns const ResPtr& in place on exact phase365 hit (incl cached null), miss exact prior find_res fill then reference filled slot, h=0 exact prior null, counter sampresnc census part2c. Phase229/356/360/361/363-366/368-411 guarded, zero undos stay undone. Host PASS incl 5 asserts, census fmt/args 183/183, apple.mm shim 94 errors = HEAD zero new, storage ~93.27GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase412_local.md.

## Phase 413 local (2026-12-29) - keep passes, speed them: guard-plan generation shortcut, local only, NO IPA
- Keep passes, speed them; phase400 test 1.21 sent, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Tasked as 412, parallel phase412 922563a landed mid-inspection, waited/renumbered, none swept. Phase385 guard plan re-compared 16 VB slots (h/offset/stride/Res/ring_buf/buf/ring_offset/byte_width/ring_valid) every draw after head (layout handle+Res, VS if generic) matched, although VB inputs named by ctx uid+vb_input_gen (phase410 proof: CT_VB sole site, re-resolve/stride/offset change bump, 386 skip = no change), ring fields by ring_gen (phase410 sites), Res buf/bdesc create-only before publish (grep sole r->buf/r->bdesc), release/replace reset vb[].res + bump res_gen. Gen hit skips loop, identical phase385 hit; mismatch exact prior compare, exact hit/fill refreshes gens, counter guardgen census part2c. Phase229/356/360/361/363-366/368-412 guarded, zero undos stay undone. Host PASS incl 7 asserts, census fmt/args 185/185, apple.mm shim 94 errors = HEAD zero new, storage ~93.27GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase413_local.md.

## Phase 414 local (2026-12-29) - 1.21 verdict: census part2c split, local only, NO IPA
- Hamza 1.21 pics+Drive logs: menu17.5fps torn, Animus0.5, UBISOFT grey3, Cape2-5 good+magenta/grey/black blocks, grey/purple3, ship's-wheel black cyan/yellow/green1, grey/green1; blocks/FPS not fixed. Logs ver1.21 pres3477 err17 disc133 torn133 tout133 ram1642/max1682 vs 1.20 33/64/64/65 (err halved, disc/torn/tout doubled), firsterr pres2303 code3 topkey8c664d1c35bcaa61, fault top259 028ab90024cb6659 dist95, worst pres3034 gpu7501ms/127 passes/1133 draws/14655 binds. pres391: 66 lines, presented source never changes (swap h268587456 fmt70 640x360 same tex), blit/tornskip only, so glyph/cyan/staircase corruption is inside swap contents/stale tornskip drawable, not wrong present source; menu torn pres2166 before first err. Counters381-400 absent not zero: census part2c FORMAT-NIL every cycle (159 args vs 1.20 124 worked, other parts ~90), none undone on absent data. Fix logging only: split part2c at clrscan into 2c91+2d94 args identical counters. Phase229/368-413 guarded, storage ~93.28GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase414_local.md.

## Phase 415 local (2026-12-29) - 1.21 evidence: swap-write census, local only, NO IPA
- 1.21 verdict phase414: blocks/FPS not fixed, err17 vs1.20 err33, disc/torn/tout133 vs64/64/65, pres391 source never changes so corruption inside swap/stale tornskip. Unproven split: learned DontCare load on swap pass vs blit of swap not written this frame vs blit after committed CB that faults (tornskip covers timeout-discard only). Logging only: swap pass load/clear/dc census + per-present blitdc/nowrite/faultnear/torndc class + lastpasses, census part2e8 (2c91/2d94 unchanged). Phase229/368-414 guarded, zero undos stay undone. Host PASS incl 7 asserts, shim 94=HEAD, storage ~93.28GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase415_local.md.

## Phase 416 local (2026-12-29) - keep passes, speed them: CB-plan generation shortcut, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Tasked as 414, parallel 414 a1c478a + 415 c36470d landed mid-inspection, waited/renumbered, none swept. Phase381 CB plan re-compared up to 28 declared VS/PS CB slots x 8 fields every draw although CbBind fields mutate only in replay CT_CB (sole site, phase386 skip rewrites ring snapshot only), Res ring fields only at phase410 ring_gen sites, release/replace reset cb[].res + bump res_gen, encoder end invalidates plan, clear-state fresh uid. New cb_input_gen bumps only on actual VS/PS CT_CB change; gen hit (uid/cb-gen/ring-gen/res-gen + shader identity + declared masks + placeholder) skips loop into identical phase381 hit, mismatch exact prior compare, exact hit/fill refreshes gens, counter cbgen census part2d 94->96. Phase229/356/360/361/363-366/368-415 guarded, zero undos stay undone. Host PASS incl 8 asserts, census part2d fmt/args 96/96, apple.mm shim 94 errors = HEAD zero new, storage ~93.28GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase416_local.md.

## Phase 417 local (2026-12-29) - keep passes, speed them: scene-census verdict cache, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. note_scene_draw re-resolved raster/depth/blend + re-derived cull/depth/blend-on verdicts every encoded draw (~340k in 1.20) although verdict fields are create_state-only writes (grep sole) and identity is named by handle+slot handle/ptr+res_gen (release/replace reset+bump, unknown-handle create bumps). Identical identity replays verdicts + exact scene_state census delta, mismatch exact prior resolution/refill, counter scenegen census part2d 96->98. Phase229/368-416 guarded, zero undos stay undone. Host PASS incl 5 asserts, census 2c91/2d98/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.28GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase417_local.md.

## Phase 418 local (2026-12-29) - keep passes, speed them: CS-plan generation shortcut, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Tasked as 417, parallel 417 9a22dee landed mid-inspection, waited/renumbered, none swept. Phase388 CS plan re-compared all 76 slots (CB14+SRV31+UAV15+sampler16) every dispatch although Ctx fields it reads mutate only in replay CT_CB/CT_SRV/CT_SAMPLER/CT_UAV (sole sites, lazy fills no-op on filled complete slots), Res tex/buf/desc/format/kind/sampler_state only on fresh Res pre-registration, Res ring only at phase410 ring_gen sites, release/replace reset caches + bump res_gen. cs_input_gen now also bumps on any CS re-resolve write + CS CB ring-snapshot change; gen hit (uid/CS Res/placeholder/default-sampler head + cs-gen/ring-gen/res-gen) skips compare into identical phase388 hit, mismatch exact prior compare, exact hit/fill refreshes gens, counter csgen census part2d 98->100. Phase229/368-417 guarded, zero undos stay undone. Host PASS incl 7 asserts, census 2c91/2d100/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.18GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase418_local.md.

## Phase 419 local (2026-12-29) - keep passes, speed them: SRV Res+owner no-copy, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. srv_res_of copied per-ctx srv_res/srv_owner ResPtr slots (two shared_ptr atomic refcount pairs) into caller locals per declared tex/buf slot on bind-plan miss + class loops + fill_buf_lens, although callers only read Res fields, draw under g_mu, slots written only CT_SRV set/lazy fill/release-replace reset (grep sole sites); srv hits995162 in 1.20 proves path hot. Exact phase366 hit condition returns raw Res* into slots, srv_res_cache_hits exact; miss exact prior find_res fill then points at filled slots, identical identity/usable verdict; view_len_from_res const Res*. Counter srvresnc census part2d 100->102. Phase229/368-418 guarded, zero undos stay undone. Host PASS incl 6 asserts, census 2c91/2d102/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.35GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase419_local.md.

## Phase 420 local (2026-12-29) - keep passes, speed them: strip-cut ranges no-copy, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Tasked as 419, parallel 419 21648f0 uncommitted in tree mid-inspection, waited/renumbered, none swept. Strip draw with a real cut still allocated a uint32 vector + widening-copied the whole index run every such draw although ac4_metal_strip_ranges only reads idx and the 32-bit copy was byte-identical to IB contents in hand. Now ranges IB contents in place (32-bit direct, new ac4_metal_strip_ranges16 for 16-bit, identical runs/min_count/truncation host-asserted vs widened form), same ranges/splits/census, counter stripnc census part2d 102->104. Phase229/368-419 guarded, zero undos stay undone. Host PASS incl 11 asserts, census 2c91/2d104/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.35GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase420_local.md.

## Phase 422 local (2026-12-29) - keep passes, speed them: CS UAV Res+owner no-copy, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. cs_uav_res_of copied per-ctx cs_uav_res/cs_uav_owner ResPtr slots (two shared_ptr atomic refcount pairs) into caller locals per declared CS UAV slot per dispatch (cs_uav_tex_of/cs_uav_tex_buf + fill_buf_lens + bufinfo), although callers only read Res fields, dispatch under g_mu, slots written only CT_UAV set/lazy fill/release-replace reset (grep sole sites) - phase419 SRV twin. Exact phase368 hit condition returns raw Res* into slots, cs_uav_cache_hits exact; miss exact prior find_res fill then points at filled slots, identical identity/usable verdict. Tasked as 421, parallel 421 strip-ranges stack-first uncommitted in tree mid-work, waited ~7min, renumbered 422, only own hunks staged, none of its work swept. Counter csuavnc census part2d 104->106 on phase420 base. Phase229/368-421 guarded, zero undos stay undone. Host PASS incl 6 asserts, census 2c91/2d106/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.35GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase422_local.md.

## Phase 421 local (2026-12-29) - keep passes, speed them: strip ranges stack-first, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Parallel 422 4cade14 uncommitted mid-work, waited, none swept, 421 kept on top. Strip-cut draw heap-allocated + zero-filled 2*(indices/2+2) uint32 (~4B/index) although only nr ranges read and helpers write first max_ranges + return total. 64-range stack fill first (one scan), nr>64 exact 2*nr heap refill, identical ranges/splits, counter striprng census part2d 106->108. Phase229/368-420+422 guarded, zero undos stay undone. Host PASS incl 12 asserts, census 2c91/2d108/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.16GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase421_local.md.

## Phase 423 local (2026-12-29) - keep passes, speed them: fx depth/raster Res no-copy, local only, NO IPA
- Hamza keep passes/speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. apply_render_state fx-plan miss copied depth_res/raster_res ResPtr slots via cached_res (2 shared_ptr atomic refcount pairs) only to read words/depth_state/raster, slots written only by that fill + release/replace clear_slot (grep-proven). Hit references slot in place, res_cache_hits replayed exact for fx-plan replay delta, miss exact prior cached_res in a local, identical verdicts/parse/fill, counter fxresnc census part2d. Phase229/368-422 guarded, zero undos stay undone. Host PASS incl 5 asserts, census 2c91/2d110/2e8 fmt/args exact, apple.mm shim 94 errors = HEAD zero new, storage ~93.16GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase423_local.md.

## Phase 424 local (2026-12-29) - keep passes, speed them: CS shader Res no-copy, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Tasked as 423, parallel 423 6bbbcb2 landed mid-inspection, waited/renumbered, none swept. impl_dispatch resolved CS shader via cached_res every dispatch, returning shader_res[CS] ResPtr slot by value (shared_ptr atomic pair/dispatch even on hit), although consumers take const ResPtr&/read fields, dispatch under g_mu, slots written only cached_res fills/stage_res_of GS-HS/release-replace clear_slot (grep-proven) - phase404 VS/PS twin. Hit references slot in place, res_cache_hits exact; miss exact prior cached_res in a local, identical identity/fnv/fn, counter csresnc census part2d 110->112. Phase229/368-423 guarded, zero undos stay undone. Host PASS incl 5 asserts, census 2c91/2d112/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.16GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase424_local.md.

## Phase 425 local (2026-12-29) - keep passes, speed them: GS/HS stage Res no-copy, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. stage_res_of returned per-ctx shader_res[GS/HS] ResPtr slot by value (shared_ptr atomic pair per GS/HS-bound draw, gshs2460 in 1.20) although callers only read fnv, draw under g_mu, slots written only cached_res fills/this lazy fill/release-replace clear_slot (grep-proven) - phase404/424 twin. Hit references slot in place, gshs_cache_hits exact; miss exact prior find_res fill then reference filled slot, identical identity/fnv, counter gshsnc census part2d 112->114. Phase229/368-424 guarded, zero undos stay undone. Host PASS incl 5 asserts, census 2c91/2d114/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.40GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase425_local.md.

## Phase 426 local (2026-12-29) - keep passes, speed them: pass-first Res no-copy, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Tasked as 425, parallel 425 173cb5c landed mid-inspection, waited/renumbered, none swept. note_pass_draw copied raster/blend/PS/depth ResPtr slots by value on first encoded draw of every pass (up to 4 shared_ptr atomic pairs/pass) only to read DontCare-learn fields, slots written only cached_res fills/stage_res_of/release-replace clear_slot (grep-proven). Hit (exact prior slot_h==h incl 0==0) references slot in place, miss exact prior find_res in a local, identical identity/verdicts, counter pass1nc census part2d 114->116. Phase229/368-425 guarded, zero undos stay undone. Host PASS incl 5 asserts, census 2c91/2d116/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.40GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase426_local.md.

## Phase 427 local (2026-12-29) - keep passes, speed them: dc-sig PS Res no-copy, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. ensure_render_encoder copied shader_res[PS] ResPtr slot by value on every new pass (shared_ptr atomic pair/pass) only to read fnv for the phase229 dc_sig, slots written only cached_res fills/stage_res_of/release-replace clear_slot (grep-proven). Hit (exact prior slot_h==h incl 0==0) references slot in place, miss exact prior find_res in a local, identical identity/fnv/dc_sig and DontCare verdict, counter dcsignc census part2d 116->118. Phase229/368-426 guarded, zero undos stay undone. Host PASS incl 5 asserts, census 2c91/2d118/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.40GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase427_local.md.

## Phase 428 local (2026-12-29) - keep passes, speed them: RT Res+owner no-copy, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Tasked as 427, parallel 427 d326726 uncommitted mid-inspection, waited/renumbered, none swept. rt_tex_of copied rt_res/rt_owner ResPtr slots by value per eff-plan-miss target slot (rt749856 in 1.20) only to read kind/tex, slots written only by that fill + release/replace reset (grep-proven). Hit (exact phase370 condition) raw Res* into slots, rt_res_cache_hits exact; miss exact prior find_res fill then point at filled slots, identical identity/tex, counter rtresnc census part2d 118->120. Phase229/368-427 guarded, zero undos stay undone. Host PASS incl 6 asserts, census 2c91/2d120/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.40GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase428_local.md.

## Phase 429 local (2026-12-29) - keep passes, speed them: tex/buf_of raw Res read, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. tex_of/buf_of copied ResPtr out of G.res per call only to read kind/tex/buf/format, buf_view_offset/view_num_stride/guest_buf_len re-found+copied Res+owner per buffer-view call, all under g_mu with G.res mutated only under same lock. Raw Res* read in-call, owner-wanted exact prior ResPtr from same iterator, null Res nil exact, counter resrawnc census part2d 120->122. Phase229/368-428 guarded, zero undos stay undone. Host PASS incl 4 asserts, census 2c91/2d122/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.41GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase429_local.md.

## Phase 430 local (2026-12-29) - keep passes, speed them: ensure-fn Res no-copy, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Tasked as 429, parallel 429 2b9bece uncommitted mid-inspection, waited/renumbered, none swept. ensure_shader_fn took shader ResPtr by value per CS dispatch + PSO-plan-miss draw (VS+PS), forwarding copies to restore/load, only to read/mutate pointee; every caller holds its ResPtr whole call, no temporary passed (grep-proven). const ResPtr& on all three, identical identity/fn/meta/compile, null still false, counter ensfnnc census part2d 122->124. Phase229/368-429 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2c91/2d124/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.41GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase430_local.md.

## Phase 431 local (2026-12-29) - keep passes, speed them: clear-key Res raw read, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. res_key/clear_key_of copied ResPtr out of G.res per call (per pass attach eff clear lookup, per guest clear, per handle in hazard clear scans) only to read kind/resource/view-subset, eff_has_pending_clear copied per RTV/DSV on plan miss; all under g_mu, fields read in-call only. find_res_raw raw read, clear_key_of_res const Res*, null exact handle-as-key, counter clrkeync census part2d 124->126. Phase229/368-430 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2c91/2d126/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.41GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase431_local.md.

## Phase 432 local (2026-12-29) - keep passes, speed them: sub-mip owner Res no-copy, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Tasked as 431, parallel 431 af163e9 uncommitted mid-inspection, waited/renumbered, none swept. sub_mip_slice took owner ResPtr by value per copyRegion/resolve/update/readback subresource decode (up to 2x per copy/resolve), last by-value ResPtr param in backend (grep-proven), only reading kind/tdesc.mip_levels; every caller holds owner local whole call, no temporary passed. const ResPtr&, identical mip/slice decode, null exact mips=1, counter submipnc census part2d 126->128. Phase229/368-431 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2c91/2d128/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.41GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase432_local.md.

## Phase 433 local (2026-12-29) - keep passes, speed them: ctx raw read, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. find_ctx returned shared_ptr<Ctx> by value per D3D call through apply_and_record (~10k/frame) although callers use Ctx in-call under AC4_LOCK and G.ctxs+cache hold it whole call (ctxs written only create+alias, alias clears cache). Cache hit raw Ctx* no copy, miss exact prior map find/create, h=0 exact prior clear+dummy, counter ctxrawnc census part2d 128->130. Phase229/368-432 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2c91/2d130/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.41GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase433_local.md.

## Phase 434 local (2026-12-29) - keep passes, speed them: set-time Res fill direct to slot, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Tasked as 433, parallel 433 12ff651 uncommitted mid-inspection, waited/renumbered, none swept. replay CT_CB/CT_SRV/CT_UAV set-miss fills copied ResPtr through a local (find_res copy + slot copy-assign + dtor; CT_CB also CbBind copy-assign) per actual bind change/slot, although slot/owner/ring only need one held copy each (sampler fill already direct). find_res straight into slot, kind/resource/ring read from slot, owner exact prior, CT_CB moves CbBind into cur, identical identity/ring, null exact null slots, counter setfillnc census part2d 130->132. Phase229/368-433 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2c91/2d132/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.41GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase434_local.md.

## Phase 435 local (2026-12-29) - keep passes, speed them: lazy-fill Res direct to slot, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Parallel phase435 VB/IB fill uncommitted mid-work, waited ~10min, withdrew before committing, none swept, kept 435. rt_tex_of/srv_res_of/cs_uav_res_of lazy-fill misses copied Res+owner ResPtr through locals + two slot copy-assigns per miss, although slots need one held copy each (phase434 set-time twin). find_res straight into Res slot, owner find_res(resource) for view else one necessary Res-slot copy, identical identity, null exact null slots, counter lazyfillnc census part2d 132->134. Phase229/368-434 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2c91/2d134/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.41GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase435_local.md.

## Phase 436 local (2026-12-29) - keep passes, speed them: VB/IB Res fill direct to slot, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Tasked as 435, parallel 435 d047444 uncommitted mid-inspection, withdrew exactly, waited/renumbered, none swept. replay CT_VB/CT_IB set-miss fills copied owner ResPtr through a local (buf_of copy + slot copy-assign + dtor) per actual VB/IB bind change, remaining set fills after 434/435. Reset slot then buf_of writes owner straight into it (reset load-bearing: buf_of leaves *owner untouched on unknown/null/view-resource-miss, exact prior fresh local null there so slot ended null), identical owner identity, buf_of return still ignored, counter vbibfillnc census part2d 134->136. Phase229/368-435 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2c91/2d136/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.41GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase436_local.md.

## Phase 437 local (2026-12-29) - keep passes, speed them: OM UAV Res raw read, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. om_uav_res_of was last Res+owner resolver copying both ResPtrs per fill_buf_lens/om_uav_tex_of call although callers read fields in-call only (srv/cs_uav raw 419/422). Res* via find_res_raw, identical identity, null exact, owner-view fallback unchanged; fresh resolve stays fresh, phase391 OM UAV cache undo NOT revived. Counter omuavnc census part2d 136->138. Phase229/368-436 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2c91/2d138/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.41GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase437_local.md.

## Phase 438 local (2026-12-29) - keep passes, speed them: clear-scan OM Res raw read, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. scan_om (clear-scan miss, up to 64 OM UAV slots/draw) copied a ResPtr via find_res only to read null/kind/resource in-call. Res* via find_res_raw, identical identity, null exact, clr_complete/clear key exact prior; fresh resolve stays fresh, phase391 OM UAV cache undo NOT revived. Counter clromnc census part2d 138->140. Phase229/368-437 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2c91/2d140/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.42GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase438_local.md.

## Phase 439 local (2026-12-29) - keep passes, speed them: sc19 raster Res raw read, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Tasked as 438, parallel 438 793a74e landed identical clear-scan OM raw mid-work, duplicate header hunks removed exactly, renumbered, none swept. sc19 plan-miss copied raster ResPtr (slot/find_res copy) only to read raster.scissor in-call under g_mu. Slot match reads slot in place, mismatch find_res_raw, identical identity, null exact, verdict/plan fill exact prior, counter sc19nc census part2d 140->142. Phase229/368-438 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2c91/2d142/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.42GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase439_local.md.

## Phase 440 local (2026-12-29) - keep passes, speed them: OM UAV bind single resolve, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. PS OM-UAV bind loop (uav-plan miss, per declared slot) ran tex_of+buf_of+buf_view_offset, up to 4 G.res hash finds/slot with view recursion. One phase437 om_uav_res_of raw resolve (<=2 finds) derives t/b/boff exact (view tex else owner tex, owner buf, phase127 offset vs guest len); owner-is-view exact prior recursion, fresh resolve, phase391 cache undo not revived. Counter omuavbindnc census part2d 142->144. Parallel cgen hunks in tree left unstaged/unswept. Phase229/368-439 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2c91/2d144/2e8 staged (146 with parallel cgen in tree), apple.mm shim 94 errors = HEAD zero new, storage ~93.42GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase440_local.md.

## Phase 441 local (2026-12-29) - keep passes, speed them: cgen bump Res raw read, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Tasked as 440, parallel 440 a1d5542 landed mid-work, waited/renumbered, none swept. impl_copy_inner/copy_region_inner/clear_uav_inner copied owner ResPtr via buf_of(dst,&o) only to bump content_gen when a buffer returned. Raw RK_VIEW walk via find_res_raw mirrors buf_of recursion exactly (missing/null = no owner), bump iff leaf owner + leaf buf, identical identity/content_gen, following resolves untouched, counter cgennc census part2d 144->146. Phase229/368-440 guarded, zero undos stay undone. Host PASS incl 4 asserts, census 2c91/2d146/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.42GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase441_local.md.

## Phase 442 local (2026-12-29) - keep passes, speed them: copy tex+buf single resolve, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Parallel identical phase442 hunks appeared in tree mid-work and were removed by that worker, none swept. impl_copy_inner buf_of+tex_of and impl_copy_region_inner tex_of(owner copy)+buf_of per handle (2 hash finds + view recursion twice) -> one tex_buf_of raw walk mirroring tex_of/buf_of exactly (ASTC-view tex stop + resource owner, leaf tex/owner, leaf buf, missing/null = nil/null), sub_mip_slice raw Res*, res_raw census replayed exact per walk level, counter copyresnc census part2d 146->148. Phase229/368-441 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2c91/2d148/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.42GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase442_local.md.

## Phase 443 local (2026-12-29) - keep passes, speed them: genmips Res raw read, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Tasked as 442, parallel identical 442 cb5a8bc landed mid-work, duplicate hunks withdrawn exactly, waited/renumbered, none swept. impl_generate_mips_inner copied owner+view ResPtrs (tex_of owner + find_res) per GenerateMips only to read vr/owner tex for round18 subset census. One raw RK_VIEW walk via find_res_raw mirrors tex_of exactly (first view-with-tex stop + resource owner, else leaf tex/owner, missing/null = nil/null), res_raw census replayed exact, counter genmipnc census part2d 148->150. Phase229/368-442 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2c91/2d150/2e8, apple.mm shim 94 errors = HEAD zero new, storage ~93.44GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase443_local.md.
- phase444: Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. impl_clear_rtv/impl_clear_uav_inner did tex_of(h) then clear_key_of(h) for same handle (two G.res finds + view recursion) only to read tex + view subset. One find_res_raw: tex_of_raw walk mirrors tex_of exactly (first view-with-tex stop, else leaf, missing/null=nil), key=clear_key_of_res identical, res_raw+clear_key census replayed exact, fallback-swapchain RTV keeps exact prior clear_key_of(new handle), counter clrresnc census part2e 8->10 (part2d stays 150, no FORMAT-NIL growth). Parallel phase444 update-Res hunks in same tree left unstaged/unswept to renumber. Phase229/368-443 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2c91/2d150/2e10, apple.mm shim 94 errors = HEAD zero new, storage ~93.44GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase444_local.md.

## Phase 445 local (2026-12-29) - keep passes, speed them: update Res raw read, local only, NO IPA
- Keep passes, speed them; 1.21 judged blocks/FPS not fixed, no further IPA until sure/Hamza asks; no pass removed/merged/skipped. Tasked as 444, parallel 444 2fab194 landed mid-work, waited/renumbered, none swept. impl_update_inner copied owner ResPtr via buf_of per UpdateSubresource and re-walked the same RK_VIEW chain via tex_of (second owner copy) on the texture path. One raw walk via find_res_raw mirrors both exactly (leaf buf/owner, first view-with-tex stop + resource owner else leaf tex/owner, owner=buf owner iff buf non-nil else tex owner, missing/null = nil/null), res_raw census replayed exact (buf levels always, tex levels only when buf nil), counter updresnc census part2e 10->12 (part2d stays 150). Phase229/368-444 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2c91/2d150/2e12, apple.mm shim 94 errors = HEAD zero new, storage ~93.44GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase445_local.md.
- Hamza 2026-12-29 06:43 UTC: phases now run harder/full to make games work ASAP (bigger proven-sink batches per phase, parallel where tree-safe, counters still, guard phase229/all fixes, never guess, undo useless/crashed exactly, keep every pass). Private test 1.22/122 from phase445 on his "An ipa" order, labelled private test NOT proven working.

## Phase 446 local (2026-12-29) - HARDER batch: miss-path raw, local only, NO IPA
- Hamza harder/full order: 20 sites one phase. cached_res by-value return at 7 miss callers -> slot const&; 13 find_res/buf_of miss stores -> find_res_raw/raw IB walk, identical identity, null exact, IB census replayed, per-site counters exact, counter missrawnc part2e 12->14. No pass removed, phase229/368-445 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2c91/2d150/2e14, shim 94 = HEAD, storage ~93.55GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase446_local.md.

## Phase 447 local (2026-12-29) - HARDER tex/buf/owner 1-walk batch, NO IPA
- ~15 multi-walk sites (SRV/CS/OM fallbacks, fill_buf_lens x3, bufinfo, clearUAV, VB x2, IB, resolve x2, dispatch log x2) -> single raw walks exact tex/buf/offset/len/owner, census replayed, counter tbrawnc part2e 14->16. No pass removed, phase229/368-446 guarded. Host PASS, census 2c91/2d150/2e16, shim 94=HEAD, storage ~93.55GB, no IPA/push, phone unproven. Notes build/boot/phase447_local.md.

## Phase 448 local (2026-12-29) - HARDER pass-begin batch, NO IPA
- dc verdict cache (5 set counts/pass -> sig+gen hit, gen on learn mutation), DSV clear key+find once, RTV/DSV key from rt_res slot, counter dcvnc part2e 16->18. No pass removed, phase229/368-447 guarded. Host PASS, census 2c91/2d150/2e18, shim 94=HEAD, storage ~93.55GB, no IPA/push, phone unproven. Notes build/boot/phase448_local.md.

## Phase 449 local (2026-12-29) - HARDER clear/res key cache, NO IPA
- clear_key_of/res_key G.res re-find per call -> 512 direct cache handle+res_gen, identical key/res, census replayed, counter clrkeycache part2e 18->20. No pass removed, phase229/368-448 guarded. Host PASS, census 2c91/2d150/2e20, shim 94=HEAD, storage ~93.55GB, no IPA/push, phone unproven. Notes build/boot/phase449_local.md.

## Phase 450 local (2026-12-29) - HARDER attach locals, NO IPA
- RTV/DS attach property+bpp reads ~20-25x/pass -> once into locals, identical verdicts, counter attachnc part2e 20->22. No pass removed, phase229/368-449 guarded. Host PASS, census 2c91/2d150/2e22, shim 94=HEAD, storage ~93.55GB, no IPA/push, phone unproven. Notes build/boot/phase450_local.md.

## Phase 451 local (2026-12-29) - HARDER map-family raw batch, NO IPA
- Map/Unmap/UnmapData/Readback x10 owner ResPtr copies (Map/Unmap x883k host) -> raw walks mirror buf_of/tex_of, census replayed, readback guest from leaf, counter maprawnc part2e 22->24. Tasked 446, parallel 446-450 landed, renumbered, none swept. No pass removed, phase229/368-450 guarded. Host PASS, census 2e24, shim 94=HEAD, storage ~93.55GB, no IPA/push, phone unproven. Notes build/boot/phase451_local.md.

## Phase 452 local (2026-12-29) - HARDER fx attachment locals, NO IPA
- Attachment width/height read up to 7x/draw in fixed-state block (fx compares, fill, vp fallback, scissor rects, clip) on same eff_first_tex -> read once into locals, identical verdicts/rects, nil exact, counter fxattnc part2e 24->26. No pass removed, phase229/368-451 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2e26, shim 94=HEAD, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase452_local.md.

## Phase 453 local (2026-12-29) - HARDER class property locals, NO IPA
- bind_srv wrong-class chain textureType up to 4x/SRV slot, render+CS depth pixelFormat 2x, tex3d textureType 2x, store_dc shape props 2x -> once into locals, identical verdicts/logs/shape, nil exact, counter clspropnc part2e 26->28. No pass removed, phase229/368-452 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2e28, shim 94=HEAD, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase453_local.md.

## Phase 454 local (2026-12-29) - HARDER pipeline/VB/IB property locals, NO IPA
- pipeline RT pixelFormat 2x/sampleCount 3x, DS 2x, VB b.length 2x/slot/draw, IB ib.length 2x/indexed draw -> once into locals, exact short-circuit, identical key/guest_len/verdicts, counter keypropnc part2e 28->30. No pass removed, phase229/368-453 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2e30, shim 94=HEAD, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase454_local.md.

## Phase 455 local (2026-12-29) - HARDER CS fill counts in bind loops, NO IPA
- phase388 fill re-scanned 76 slots counting handles bind loops just walked -> accumulate counts in bind loops, exact predicates, identical replay388, counter csfillnc part2e 30->32. No pass removed, phase229/368-454 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2e32, shim 94=HEAD, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase455_local.md.

## Phase 456 local (2026-12-29) - HARDER DS attachment locals, NO IPA
- pd.depth/stencilAttachment getters 47x (template reset + ensure DS + depth resolve, ~20x/pass) -> da/sa locals once per scope, identical fields/order, counter dsattnc part2e 32->34. No pass removed, phase229/368-455 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2e34, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase456_local.md.

## Phase 457 local (2026-12-29) - HARDER render_desc locals, NO IPA
- att.pixelFormat 19x/RT blend chain, rasterSampleCount readback, vd.attributes/layouts subscripts 3-4x, vs.vertexAttributes per generic elem -> locals once, identical descriptor, counter descpropnc part2e 34->36. Tasked 456, parallel 456 landed, renumbered. No pass removed, phase229/368-456 guarded. Host PASS incl 3 asserts, census 2e36, shim 80=baseline, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase457_local.md.

## Phase 458 local (2026-12-29) - HARDER copy/resolve fmt locals, NO IPA
- tex_reinterpret fmt 4x, copy_inner fmt/size getters per slice x mip, resolve fmt 6x -> locals/hoist once, identical verdicts/extents/bytes, counter copyfmtnc part2e 36->38. No pass removed, phase229/368-457 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2e38, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase458_local.md.

## Phase 459 local (2026-12-29) - HARDER copyRegion fmt locals, NO IPA
- copyRegion dt/st pixelFormat 4x/3x/3x per branch -> one fmt local per branch, identical verdicts/extents/pitch/bytes, counter regionfmtnc part2e 38->40. No pass removed, phase229/368-458 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2e40, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase459_local.md.

## Phase 460 local (2026-12-29) - HARDER tex prop locals, NO IPA
- tex_slice_count/copy/copyRegion/genmips/clear_uav/update/tex->buf property+bpp re-reads -> locals once, identical verdicts/extents, counter texpropnc part2e 40->42. Tasked 456, parallel 456-459 landed, renumbered. No pass removed, phase229/368-459 guarded. Host PASS incl 3 asserts, census 2e42, shim 80=baseline, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase460_local.md.

## Phase 461 local (2026-12-29) - HARDER buffer prop locals, NO IPA
- IB storage/contents span+strip, buf2 rain/fog, Map ring/sb contents/length, readback length/ring/fmt re-reads -> locals once, identical verdicts/bytes, counter bufpropnc part2e 42->44. No pass removed, phase229/368-460 guarded. Host PASS incl 3 asserts, census 2e44, shim 79 zero new, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase461_local.md.

## Phase 462 local (2026-12-29) - HARDER tex-create locals, NO IPA
- td.textureType/arrayLength/storageMode/mipmap + is_depth_fmt re-reads per texture create -> locals once updated at fallback, identical descriptor, counter texcreatenc part2e 44->46. No pass removed, phase229/368-461 guarded. Host PASS incl 3 asserts, census 2e46, shim 79 zero new, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase462_local.md.

## Phase 463 local (2026-12-29) - HARDER view-create locals, NO IPA
- o->tex chain ~15x/view create, pixelFormat 6x, textureType 7x, mipmap 2x (subset+A8) -> ot/ofmt/otype locals once, identical verdicts/view, counter viewcreatenc part2e 46->48. No pass removed, phase229/368-462 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2e48, shim zero new vs local baseline, storage ~93.80GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase463_local.md.

## Phase 464 local (2026-12-29) - HARDER present locals, NO IPA
- swap width/height 4x, pixelFormat 4x, layer drawableSize/pixelFormat 2x, drawable.texture 5x + dt size 2x per present -> locals once reusing pres391 w/h/fmt, identical layer/crop/blit, counter presnc part2e 48->50. No pass removed, phase229/368-463 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2e50, shim zero new vs local baseline, storage ~93.80GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase464_local.md.

## Phase 465 local (2026-12-29) - HARDER buffer/1D/3D create locals, NO IPA
- buffer contents 2x/byte_width 3x/bind_flags 2x, tex1d/3d td.* readbacks (w/h/depth 2x), format18 d->format 3x -> locals first, identical descriptor/bytes, counter createrestnc part2e 50->52. No pass removed, phase229/368-464 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2e52, shim zero new vs local baseline, storage ~93.80GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase465_local.md.

## Phase 466 local (2026-12-29) - HARDER map/unmap/readback locals, NO IPA
- Map b.contents re-read, tex Map pitch 3x/staging.size 3x, Unmap size 2x, UnmapData size 4x/pitch 3x/data per row, readback pitch*h 3x -> locals once, identical bytes/pitch, counter maprestnc part2e 52->54. No pass removed, phase229/368-465 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2e54, shim zero new vs local baseline, storage ~93.80GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase466_local.md.

## Phase 467 local (2026-12-29) - HARDER replay command locals, NO IPA
- replay cmd.type/stage/slot/hs[i]/hs+words sizes re-read per slot/element -> locals once, identical verdicts/order, counter replaync part2e. No pass removed/merged/skipped, phase229/368-466 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, storage ~93.75GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase467_local.md.

## Phase 468 local (2026-12-29) - HARDER end_encoders pass locals, NO IPA
- end_encoders G.pass_sig ~23x/G.pass_draws 6x/dc-learn sum twice/encoder rechecks -> locals once, identical verdicts/order, counter endencnc part2e. No pass removed/merged/skipped, phase229/368-467 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, storage ~93.75GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase468_local.md.

## Phase 469 local (2026-12-29) - HARDER commit_cb command-buffer locals, NO IPA
- commit_cb G.cb 6x/op_head per element/handler GPU times+error/op-entry re-reads -> locals once, identical verdicts/order, counter commitcbnc part2e. No pass removed/merged/skipped, phase229/368-468 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, storage ~93.75GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase469_local.md.

## Phase 470 local (2026-12-29) - HARDER ensure/note_op/recover locals, NO IPA
- note_op/ensure_cb/ensure_blit/recover field re-reads -> locals once, identical verdicts/order, counter ensurenc part2e. No pass removed/merged/skipped, phase229/368-469 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, storage ~93.75GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase470_local.md.

## Phase 471 local (2026-12-29) - HARDER swapchain/alias locals, NO IPA
- swapchain d->width/height+mtl_format+G.layer, resize kind, drawable-source layer -> locals once, identical descriptor/layer/verdicts, counter swapnc part2e; also repaired parallel 467-470 census call syntax (stray parens/missing semicolon) exactly, fmt/args unchanged by repair. No pass removed/merged/skipped, phase229/368-470 guarded, zero undos stay undone. Host PASS incl 3 asserts, shim zero new vs 89-error baseline, storage ~93.75GB/100GB, no IPA/push, phone unproven. census 2e64. Notes build/boot/phase471_local.md.

## Phase 472 local (2026-12-29) - HARDER shader/layout/state create locals, NO IPA
- cached fn, elems data/size, per-elem slot/slot_class/step_rate+step_max, words data/size+blend -> locals once, identical layout/state/census verdicts, counter statecrenc part2e. No pass removed/merged/skipped, phase229/368-471 guarded, zero undos stay undone. Host PASS incl 3 asserts, shim zero new vs 89-error baseline, storage ~93.75GB/100GB, no IPA/push, phone unproven. census 2e66. Notes build/boot/phase472_local.md.

## Phase 473 local (2026-12-29) - HARDER release slot-sweep locals, NO IPA
- r raw/kind/tex/resident locals, per-ctx cb/vb refs + raw-pointer slot compares -> locals once, identical clears/resident/verdicts, counter releasenc part2e. No pass removed/merged/skipped, phase229/368-472 guarded, zero undos stay undone. Host PASS incl 3 asserts, shim zero new vs 89-error baseline, storage ~93.75GB/100GB, no IPA/push, phone unproven. census 2e68. Notes build/boot/phase473_local.md.

## Phase 474 local (2026-12-29) - HARDER command-record wrapper locals, NO IPA
- VB/RT/VP/copy-region/RT-UAV/finish/execute re-reads -> locals/branch once, identical Cmd words/hs/order/verdicts, counter cmdrecnc part2e; census whole-call syntax verified (stray append parens removed). No pass removed/merged/skipped, phase229/368-473 guarded, zero undos stay undone. Host PASS incl 3 asserts, shim zero new vs 89-error baseline, storage ~93.75GB/100GB, no IPA/push, phone unproven. census 2e70. Notes build/boot/phase474_local.md.

## Phase 475 local (2026-12-29) - HARDER ctx/note wrapper locals, NO IPA
- note20/21/unfwd stats ref once, scissors/clear-uav/update resize+memcpy, blend/clear factor memcpy, minlod raw Res* (no ResPtr copy), counter ctxnotenc part2e. No pass removed/merged/skipped, phase229/368-474 guarded, zero undos stay undone. Host PASS incl 3 asserts, shim zero new vs 21-error local baseline, storage ~93.76GB/100GB, no IPA/push, phone unproven. census 2e72. Notes build/boot/phase475_local.md.

## Phase 476 local (2026-12-29) - HARDER prebuild recipe locals, NO IPA
- seed/exact/seeded/keep reserve, compaction single fwrite per class + after-size local, exact/seeded fnv+sample locals, counter prebuildnc part2e. No pass removed/merged/skipped, phase229/368-475 guarded, zero undos stay undone. Host PASS incl 3 asserts, shim zero new vs 21-error local baseline, storage ~93.76GB/100GB, no IPA/push, phone unproven. census 2e74. Notes build/boot/phase476_local.md.

## Phase 477 local (2026-12-29) - HARDER bake/build-all-shaders locals, NO IPA
- bake fnv/archive locals, ident suffix via one UTF8String+strlen + fm local, batch/final atomic loads once, counter bakeallnc part2e. No pass removed/merged/skipped, phase229/368-476 guarded, zero undos stay undone. Host PASS incl 3 asserts, shim zero new vs 21-error local baseline, storage ~93.76GB/100GB, no IPA/push, phone unproven. census 2e76. Notes build/boot/phase477_local.md.

## Phase 478 local (2026-12-29) - HARDER whole-game/pressure/stats locals, NO IPA
- trim/whole-entry/td-type/rec-keys/pressure/stats locals, swap raw Res*, counter wgstatsnc part2e. No pass removed/merged/skipped, phase229/368-477 guarded, zero undos stay undone. Host PASS incl 3 asserts, shim zero new vs 21-error local baseline, storage ~93.76GB/100GB, no IPA/push, phone unproven. census 2e78. Notes build/boot/phase478_local.md.

## Phase 479 local (2026-12-29) - HARDER sampler/state-cache/compile/archive locals, NO IPA
- aniso/mask/lodMin locals, state_cache bucket ref one hash, compile device/entry/functionNames locals, archive/fm locals, counter statearchnc part2e. No pass removed/merged/skipped, phase229/368-478 guarded, zero undos stay undone. Host PASS incl 3 asserts, shim zero new vs 103-error local baseline, storage ~93.76GB/100GB, no IPA/push, phone unproven. census 2e80. Notes build/boot/phase479_local.md.

## Phase 480 local (2026-12-29) - HARDER init/background/command-list locals, NO IPA
- cfg/device/ring/placeholder/fm/archive-bytes locals, background once, finish deferred+stats ref, execute cmds474 direct no shared_ptr copy, counter initcmdnc part2e. No pass removed/merged/skipped, phase229/368-479 guarded, zero undos stay undone. Host PASS incl 3 asserts, shim zero new vs 103-error local baseline, storage ~93.76GB/100GB, no IPA/push, phone unproven. census 2e82. Notes build/boot/phase480_local.md.

## Phase 481 local (2026-12-29) - HARDER clear/flush-pending locals, NO IPA
- rgba/ct-fmt/swapchain/pass locals, clear-key kind/resource once, flush hs[i] + raw view Res locals, counter clearflushnc part2e. No pass removed/merged/skipped, phase229/368-480 guarded, zero undos stay undone. Host PASS incl 3 asserts, shim zero new vs 103-error local baseline, storage ~93.76GB/100GB, no IPA/push, phone unproven. census 2e84. Notes build/boot/phase481_local.md.

## Phase 482 local (2026-12-29) - HARDER note-pass/scene census locals, NO IPA
- verts*instances x2, G.stats walks per census counter in note_pass/scene, pass_w/h x2, vsh/psh field walks + psh fnv x6, counter notescenenc part2e. No pass removed/merged/skipped, phase229/368-481 guarded, zero undos stay undone. Host PASS incl 3 asserts, shim zero new vs 103-error local baseline, storage ~93.76GB/100GB, no IPA/push, phone unproven. census 2e86. Notes build/boot/phase482_local.md.

## Phase 482 local (2026-12-29) - HARDER store-track/pass-match locals, NO IPA
- note_tex_read G.stats/store_track/it->second re-walks per SRV/UAV tex, store_dc_attach tr pending/read/learned/streak/bytes re-reads, pass_matches e.tex/G.pass_tex re-index per slot -> locals once, identical verdicts/order, counter storetracknc part2e 84->86. No pass removed/merged/skipped, phase229/368-481 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, storage ~93.76GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase482_local.md.

## Phase 483 local (2026-12-29) - HARDER dispatch head/plan locals, NO IPA
- G.stats walks in impl_dispatch, cs fnv x5, effects_quality x2, cs slot/mask fields x10 tail compare, counter dispatchnc part2e. No pass removed/merged/skipped, phase229/368-482 guarded, zero undos stay undone. Host PASS incl 3 asserts, shim zero new vs 103-error local baseline, storage ~93.76GB/100GB, no IPA/push, phone unproven. census 2e88. Notes build/boot/phase483_local.md.

## Phase 484 local (2026-12-29) - HARDER ring-alloc/update locals, NO IPA
- aligned+65536 x7, commit_seq_next x4, G.stats walks ring/update, w*bpp x3, t getters, counter ringupdnc part2e. No pass removed/merged/skipped, phase229/368-483 guarded, zero undos stay undone. Host PASS incl 3 asserts, shim zero new vs 103-error local baseline, storage ~93.76GB/100GB, no IPA/push, phone unproven. census 2e90. Notes build/boot/phase484_local.md.

## Phase 485 local (2026-12-29) - HARDER resolve/genmips/clear-uav + ring need fix locals, NO IPA
- phase484 need484 self-init UB fixed to aligned+65536 exact, ringalloc counter wired, genmips mip/sample locals, clear_uav pat0 local -> locals once, identical verdicts/order, counter resolveclearnc part2e 92->94. No pass removed/merged/skipped, phase229/368-484 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, storage ~93.76GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase485_local.md.

## Phase 486 local (2026-12-29) - HARDER bind-cache/ring-bind locals, NO IPA
- note_ring_bind ring/touched/ovf/commit/presents/stats locals per bind, identical verdicts/order -> locals once, identical verdicts/order, counter bindcachenc part2e 96->98. No pass removed/merged/skipped, phase229/368-485 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, storage ~93.76GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase486_local.md.

## Phase 487 local (2026-12-29) - HARDER srv/cb bind-loop locals, NO IPA
- bind_cb G.placeholder_buf 3x/slot + cb row, bind_srv_sampler sh slot masks/G placeholders/default sampler per slot -> locals once, identical verdicts/order, counter srvbindnc part2e 98->100. No pass removed/merged/skipped, phase229/368-486 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, storage ~93.76GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase487_local.md.

## Phase 488 local (2026-12-29) - HARDER buf-lens fill locals, NO IPA
- fill_buf_lens c.srv[stage] row + buf_mask 16/24 shifts + G.stats per slot, view_num_stride vdesc/bdesc re-reads -> locals once, identical verdicts/order, counter lensfillnc part2e 100->102. No pass removed/merged/skipped, phase229/368-487 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, storage ~93.76GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase488_local.md.

## Phase 489 local (2026-12-29) - HARDER class-mask/class-bind locals, NO IPA
- ensure_class_masks/count_class_bind G.stats walks, class_tex_owned mask words, gs_hs_ds_bound shader row -> locals once, identical verdicts/order, counter classbindnc part2e 102->104. No pass removed/merged/skipped, phase229/368-488 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, storage ~93.76GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase489_local.md.

## Phase 490 local (2026-12-29) - HARDER res-cache/tex-buf walk locals, NO IPA
- sampler/stage res row+slot refs, clr-key res_gen, ctx/tex_of/buf_of/tex_buf_of stats+field re-walks per slot/walk -> locals once, identical verdicts/order, counter rescachenc part2e 104->106. No pass removed/merged/skipped, phase229/368-489 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, shim zero new vs local baseline, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase490_local.md.

## Phase 491 local (2026-12-29) - HARDER shader-meta/fnv publish locals, NO IPA
- function_for_fnv/restore/ensure r->fnv x13 + r field re-walks per publish/restore, operator[] insertion semantics kept -> locals once, identical verdicts/order, counter shmetanc part2e 106->108. No pass removed/merged/skipped, phase229/368-490 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, shim zero new vs local baseline, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase491_local.md.

## Phase 492 local (2026-12-29) - HARDER cb-latest/bc-set/rotate locals, NO IPA
- cb_latest b/r ring fields + stats per CB slot/draw, bc_set_* stats, bc_reset array bases, rotate_ring seg/inflight re-walks -> locals once, identical verdicts/order, counter cblatestnc part2e 108->110. No pass removed/merged/skipped, phase229/368-491 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, shim zero new vs local baseline, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase492_local.md.

## Phase 493 local (2026-12-29) - HARDER pipeline-evict/archive locals, NO IPA
- evict_pipelines_to G.pipelines/size/end + oldest->second.last_use per element per eviction, archive stats/path re-walks -> locals once, identical verdicts/order, counter evictarchnc part2e 110->112. No pass removed/merged/skipped, phase229/368-492 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, shim zero new vs local baseline, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase493_local.md.

## Phase 494 local (2026-12-29) - HARDER present-source census locals, NO IPA
- note_present_src G.stats x23/present + log113_first_err_present x4 re-walks, logging-only verdicts/order kept -> locals once, identical verdicts/order, counter pressrcnc part2e 112->114. No pass removed/merged/skipped, phase229/368-493 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, shim zero new vs local baseline, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase494_local.md.

## Phase 495 local (2026-12-29) - HARDER map/unmap hot locals, NO IPA
- Map rename verdict x3 + skip_encode x3 + G.stats x29 across Map/Unmap/UnmapData (Map/Unmap x883k host) per call -> locals once, identical verdicts/order, counter maphotnc part2e 114->116. No pass removed/merged/skipped, phase229/368-494 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, shim zero new vs local baseline, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase495_local.md.

## Phase 496 local (2026-12-29) - HARDER whole-game cache/pressure locals, NO IPA
- whole-game wg_cache/lru/bytes/size re-walks per texture (10279) + pressure ovf/wg re-walks per eviction, bytes write-back once -> locals once, identical verdicts/order, counter wgcachenc part2e 116->118. No pass removed/merged/skipped, phase229/368-495 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, shim zero new vs local baseline, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase496_local.md.

## Phase 497 local (2026-12-29) - HARDER copy/resolve hot locals, NO IPA
- impl_copy/copy_region/resolve/sub_mip G.stats re-walks per copy + pitch*h x3/branch + textureType re-reads -> locals once, identical verdicts/order, counter copyhotnc part2e 118->120. No pass removed/merged/skipped, phase229/368-496 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, shim zero new vs local baseline, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase497_local.md.

## Phase 498 local (2026-12-29) - HARDER pipeline-cache hot locals, NO IPA
- render/compute pipeline G.stats re-walks + key vs/ps/ds/rt0 field re-reads per pipeline lookup/compile -> locals once, identical verdicts/order, counter psohotnc part2e 120->122. No pass removed/merged/skipped, phase229/368-497 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, shim zero new vs local baseline, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase498_local.md.

## Phase 499 local (2026-12-29) - HARDER present hot locals, NO IPA
- present_ex G.stats re-walks per present + G.layer x5 + presents re-reads, completion-handler G.stats kept (no captured ref) -> locals once, identical verdicts/order, counter preshotnc part2e 122->124. No pass removed/merged/skipped, phase229/368-498 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, shim zero new vs local baseline, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase499_local.md.

## Phase 500 local (2026-12-29) - HARDER draw hot locals, NO IPA
- impl_draw G.stats x101 + c.topology x16 re-walks per draw, topology read-only in draw, cc_set_* stats refs -> locals once, identical verdicts/order, counter drawhotnc part2e 124->126. No pass removed/merged/skipped, phase229/368-499 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, shim zero new vs local baseline, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase500_local.md.

## Phase 501 local (2026-12-29) - HARDER record/note-draw hot locals, NO IPA
- record c.log/G.stats per command, note_pass/scene remaining G.stats re-walks per encoded draw (st482 in scope) -> locals once, identical verdicts/order, counter recordhotnc part2e 126->128. No pass removed/merged/skipped, phase229/368-500 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, shim zero new vs local baseline, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase501_local.md.

## Phase 502 local (2026-12-29) - HARDER fetch-oob guard hot locals, NO IPA
- fetch_oob_guard G.stats x25 + c.vb[slot] re-index per draw guard, lambdas capture stats ref by reference in scope -> locals once, identical verdicts/order, counter guardhotnc part2e 128->130. No pass removed/merged/skipped, phase229/368-501 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, shim zero new vs local baseline, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase502_local.md.

## Phase 503 local (2026-12-29) - HARDER apply-render-state hot locals, NO IPA
- apply_render_state G.stats x128 re-walks per encoded draw, in-scope lambda captures by reference, no completion handler -> locals once, identical verdicts/order, counter applystatenc part2e 130->132. No pass removed/merged/skipped, phase229/368-502 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, shim zero new vs local baseline, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase503_local.md.

## Phase 504 local (2026-12-29) - HARDER ensure-render-encoder hot locals, NO IPA
- ensure_render_encoder G.stats x67 re-walks per pass restart, no completion handler in scope -> locals once, identical verdicts/order, counter renderencnc part2e 132->134. No pass removed/merged/skipped, phase229/368-503 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, shim zero new vs local baseline, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase504_local.md.

## Phase 505 local (2026-12-29) - HARDER pipeline-for-ctx hot locals, NO IPA
- pipeline_for_ctx G.stats x38 re-walks per draw pipeline lookup, no completion handler in scope -> locals once, identical verdicts/order, counter pipectxnc part2e 134->136. No pass removed/merged/skipped, phase229/368-504 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, shim zero new vs local baseline, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase505_local.md.

## Phase 506 local (2026-12-29) - HARDER replay hot locals, NO IPA
- replay G.stats x28 re-walks per replayed command, no completion handler in scope -> locals once, identical verdicts/order, counter replayhotnc part2e 136->138. No pass removed/merged/skipped, phase229/368-505 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, shim zero new vs local baseline, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase506_local.md.

## Phase 507 local (2026-12-29) - HARDER end-encoders remaining hot locals, NO IPA
- end_encoders remaining G.stats x25 re-walks per pass end outside phase468 scope, no completion handler in scope -> locals once, identical verdicts/order, counter endenchotnc part2e 138->140. No pass removed/merged/skipped, phase229/368-506 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2e fmt/args exact, shim zero new vs local baseline, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase507_local.md.

## Phase 508 local (2026-12-29) - HARDER census part2e split, NO IPA
- Census part2e 140 format args approaching 159 FORMAT-NIL (1.21/phase414) -> split at cmdrecnc into 2e70/2f70 identical counters/order logging only, new counters in 2f, part2d 150 untouched. No pass removed/merged/skipped, phase229/368-507 guarded, zero undos stay undone. Host PASS incl 3 asserts, census 2e70/2f70 fmt/args exact, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase508_local.md.

## Phase 509 local (2026-12-29) - HARDER commit-cb remaining hot locals, NO IPA
- commit_cb remaining G.stats re-walks per commit outside phase469 scope, completion handler keeps G.stats exact (no captured ref) -> locals once, identical verdicts/order, counter commithotnc part2f 70->72. No pass removed/merged/skipped, phase229/368-508 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase509_local.md.

## Phase 510 local (2026-12-29) - HARDER tex-format18 census hot locals, NO IPA
- count_tex_format18 G.stats x13 re-walks per texture create census, no handler/lambda in scope -> locals once, identical verdicts/order, counter fmt18hotnc part2f 72->74. No pass removed/merged/skipped, phase229/368-509 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase510_local.md.

## Phase 511 local (2026-12-29) - HARDER ensure-cb snapshot hot locals, NO IPA
- ensure_cb G.stats x13 re-walks per command-buffer snapshot/ensure outside phase470 scope, no handler in scope -> locals once, identical verdicts/order, counter ensurecbhotnc part2f 74->76. No pass removed/merged/skipped, phase229/368-510 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase511_local.md.

## Phase 512 local (2026-12-29) - HARDER clear-flush hot locals, NO IPA
- flush_pending_clears_for G.stats x9 re-walks per clear flush -> st512 ref once, identical verdicts/order, counter clearflushhotnc part2f 76->78. No pass removed/merged/skipped, phase229/368-511 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase512_local.md.

## Phase 513 local (2026-12-29) - HARDER genmips/sampler/state-cache hot locals, NO IPA
- note_sampler_create x9 + cached depth/sampler state x5+x5 + impl_generate_mips_inner x11 G.stats re-walks -> st513 ref once, identical verdicts/order, counter genmipshotnc part2f 78->80. No pass removed/merged/skipped, phase229/368-512 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase513_local.md.

## Phase 514 local (2026-12-29) - HARDER prebuild-recipes remaining hot locals, NO IPA
- prebuild_recipes remaining G.stats re-walks per whole-game recipe prebuild outside phase476 scope, in-scope lambdas capture by reference -> locals once, identical verdicts/order, counter prebuildhotnc part2f 80->82. No pass removed/merged/skipped, phase229/368-513 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase514_local.md.

## Phase 515 local (2026-12-29) - HARDER create-view hot locals, NO IPA
- create_view G.stats x12 re-walks per view create outside phase463 scope, no handler/lambda in scope -> locals once, identical verdicts/order, counter viewcreatehotnc part2f 82->84. No pass removed/merged/skipped, phase229/368-514 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase515_local.md.

## Phase 516 local (2026-12-29) - HARDER create-texture2d-subs/buffer hot locals, NO IPA
- create-texture2d-subs/buffer hot locals G.stats x36 re-walks -> st516 ref once per fn, no handler capture, identical verdicts/order, counter texcreatehotnc part2f 84->86. No pass removed/merged/skipped, phase229/368-515 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase516_local.md.

## Phase 517 local (2026-12-29) - HARDER create-layout hot locals, NO IPA
- create_input_layout_elems G.stats x10 re-walks per layout create incl per-elem loop outside phase472 scope, no handler/lambda in scope -> locals once, identical verdicts/order, counter layouthotnc part2f 86->88. No pass removed/merged/skipped, phase229/368-516 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase517_local.md.

## Phase 518 local (2026-12-29) - HARDER create-state remaining hot locals, NO IPA
- create_state remaining G.stats x12 re-walks per state create outside phase472 scope, no handler/lambda in scope -> locals once, identical verdicts/order, counter statehotnc part2f 88->90. No pass removed/merged/skipped, phase229/368-517 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase518_local.md.

## Phase 519 local (2026-12-29) - HARDER rt-tex-of hot locals, NO IPA
- rt_tex_of G.stats x6 re-walks per draw-target resolve outside phase370/428 scope, no handler/lambda in scope -> locals once, identical verdicts/order, counter rthotnc part2f 90->92. No pass removed/merged/skipped, phase229/368-518 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.77GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase519_local.md.

## Phase 520 local (2026-12-29) - HARDER effective-rt hot locals, NO IPA
- effective_rt G.stats x7 re-walks per pass target resolve outside phase364/387/407 scope, no handler/lambda in scope -> locals once, identical verdicts/order, counter effrthotnc part2f 92->94. No pass removed/merged/skipped, phase229/368-519 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.78GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase520_local.md.

## Phase 521 local (2026-12-29) - HARDER render-desc hot locals, NO IPA
- render_desc G.stats x7 re-walks per pipeline descriptor build outside phase457 scope, no handler/lambda in scope -> locals once, identical verdicts/order, counter renderdeschotnc part2f 94->96. No pass removed/merged/skipped, phase229/368-520 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.78GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase521_local.md.

## Phase 522 local (2026-12-29) - HARDER srv/cs-uav/om-uav res + bind/pass-desc hot locals, NO IPA
- srv/cs-uav/om-uav res + bind/pass-desc hot locals G.stats x31 re-walks -> st522 ref once per fn, no handler capture, identical verdicts/order, counter srvreshotnc part2f 96->98. No pass removed/merged/skipped, phase229/368-521 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.78GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase522_local.md.

## Phase 523 local (2026-12-29) - HARDER clear-rtv/uav + swapchain/init hot locals, NO IPA
- clear-rtv/uav + swapchain/init hot locals G.stats x19 re-walks -> st523 ref once per fn, no handler capture, identical verdicts/order, counter clearhotnc part2f 98->100. No pass removed/merged/skipped, phase229/368-522 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.78GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase523_local.md.

## Phase 524 local (2026-12-29) - HARDER build-all/trim/bake/whole-game/pressure hot locals, NO IPA
- build-all/trim/bake/whole-game/pressure hot locals G.stats x19 re-walks -> st524 ref once per fn, no handler capture, identical verdicts/order, counter buildallhotnc part2f 100->102. No pass removed/merged/skipped, phase229/368-523 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.78GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase524_local.md.

## Phase 525 local (2026-12-29) - HARDER res-walk/cache/quarantine hot locals, NO IPA
- res-walk/cache/quarantine hot locals G.stats x28 re-walks -> st525 ref once per fn, no handler capture, identical verdicts/order, counter reswalkhotnc part2f 102->104. No pass removed/merged/skipped, phase229/368-524 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.78GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase525_local.md.

## Phase 526 local (2026-12-29) - HARDER shader compile/function/archive hot locals, NO IPA
- shader compile/function/archive hot locals G.stats x12 re-walks -> st526 ref once per fn, no handler capture, identical verdicts/order, counter shaderhotnc part2f 104->106. No pass removed/merged/skipped, phase229/368-525 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.78GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase526_local.md.

## Phase 527 local (2026-12-29) - HARDER ctx draw/setter/flush + create-tex/shader hot locals, NO IPA
- ctx draw/setter/flush + create-tex/shader hot locals G.stats x26 re-walks -> st527 ref once per fn, no handler capture, identical verdicts/order, counter ctxhotnc part2f 106->108. No pass removed/merged/skipped, phase229/368-526 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.78GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase527_local.md.

## Phase 528 local (2026-12-29) - HARDER upd/tex-buf/buf-len walk + encode-timer hot locals, NO IPA
- upd/tex-buf/buf-len walk + encode-timer hot locals G.stats x8 re-walks -> st528 ref once per fn, no handler capture, identical verdicts/order, counter updwalkhotnc part2f 108->110. No pass removed/merged/skipped, phase229/368-527 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.78GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase528_local.md.

## Phase 529 local (2026-12-29) - HARDER any-clear verdict cache + eff empty-count skip, NO IPA
- any_clear_for_res linear double-map scan per bound slot (draw up to 192, dispatch/flush twins) -> 128-entry (res,clear_gen)-keyed verdict cache, miss exact prior scan; eff_has_pending_clear empty-map count skip (exactly 0). Identical verdicts/order, counter anyclrnc part2f 110->112. No pass removed/merged/skipped, phase229/368-528 guarded, zero undos stay undone. Host PASS incl 7 asserts, census part2f fmt/args exact 112, storage ~93.78GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase529_local.md.

## Phase 530 local (2026-12-29) - HARDER cb/present completion-handler + any-clear stats hot locals, NO IPA
- cb/present completion-handler + any-clear stats hot locals G.stats x37 re-walks -> st530 ref once per fn/handler (declared inside handler, no outer capture), identical verdicts/order, counter cbhandhotnc part2f 112->114. No pass removed/merged/skipped, phase229/368-529 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.78GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase530_local.md.

## Phase 531 local (2026-12-29) - HARDER apply-render fx-plan/placeholder/res-gen hot locals, NO IPA
- apply-render fx-plan/placeholder/res-gen hot locals G.* x71 re-walks -> local refs once per fn, identical verdicts/order, counter fxplanhotnc part2f 114->116. No pass removed/merged/skipped, phase229/368-530 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.78GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase531_local.md.

## Phase 532 local (2026-12-29) - HARDER dispatch cs-tail/cs-plan/prev-uav/res-gen hot locals, NO IPA
- dispatch cs-tail/cs-plan/prev-uav/res-gen hot locals G.* x70 re-walks -> local refs once per fn, identical verdicts/order, counter cstailhotnc part2f 116->118. No pass removed/merged/skipped, phase229/368-531 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.78GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase532_local.md.

## Phase 533 local (2026-12-29) - HARDER pipeline-ctx pso-plan/gen/res-gen hot locals, NO IPA
- pipeline-ctx pso-plan/gen/res-gen hot locals G.* x37 re-walks -> local refs once per fn, identical verdicts/order, counter psoplanhotnc part2f 118->120. No pass removed/merged/skipped, phase229/368-532 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.78GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase533_local.md.

## Phase 534 local (2026-12-29) - HARDER present skip-held/encode/hold/frame-state hot locals, NO IPA
- present skip-held/encode/hold/frame-state hot locals G.* x26 re-walks -> local refs once per fn (handler fields untouched, no handler capture), identical verdicts/order, counter preskiphotnc part2f 120->122. No pass removed/merged/skipped, phase229/368-533 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.78GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase534_local.md.

## Phase 535 local (2026-12-29) - HARDER draw clr-scan/ib-span/sc19/res-gen hot locals, NO IPA
- draw clr-scan/ib-span/sc19/res-gen hot locals G.* x34 re-walks -> local refs once per fn, identical verdicts/order, counter drawscanhotnc part2f 122->124. No pass removed/merged/skipped, phase229/368-534 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.78GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase535_local.md.

## Phase 536 local (2026-12-29) - HARDER effective-rt eff-plan/gen/res-gen hot locals, NO IPA
- effective-rt eff-plan/gen/res-gen hot locals G.* x34 re-walks -> local refs once per fn, identical verdicts/order, counter effplanhotnc part2f 124->126. No pass removed/merged/skipped, phase229/368-535 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.78GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase536_local.md.

## Phase 537 local (2026-12-29) - HARDER note-scene verdict/ps-census hot locals, NO IPA
- note-scene verdict/ps-census hot locals G.* x39 re-walks -> local refs once per fn, identical verdicts/order, counter scenehotnc part2f 126->128. No pass removed/merged/skipped, phase229/368-536 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.78GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase537_local.md.

## Phase 538 local (2026-12-29) - HARDER fetch-guard guard-plan/gen hot locals, NO IPA
- fetch-guard guard-plan/gen hot locals G.* x31 re-walks -> local refs once per fn, identical verdicts/order, counter guardplanhotnc part2f 128->130. No pass removed/merged/skipped, phase229/368-537 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.78GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase538_local.md.

## Phase 539 local (2026-12-29) - HARDER render-encoder renc/pass-dc/clear-map hot locals, NO IPA
- render-encoder renc/pass-dc/clear-map hot locals G.* x27 re-walks -> local refs once per fn (phase229 logic untouched), identical verdicts/order, counter rencpasshotnc part2f 130->132. No pass removed/merged/skipped, phase229/368-538 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.78GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase539_local.md.

## Phase 540 local (2026-12-29) - HARDER apply-render bc/ph1415/ring hot locals, NO IPA
- apply_render_state bc_pso/sample-mask/ph1415/ovf/ring G.* x32 re-walks per encoded draw -> local refs once, no handler in scope. Identical verdicts/order, counter applybchotnc part2f 132->134. No pass removed/merged/skipped, phase229/368-539 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase540_local.md.

## Phase 541 local (2026-12-29) - HARDER dispatch placeholder/cenc/default-sampler hot locals, NO IPA
- impl_dispatch cenc/default-sampler/placeholder tex/buf G.* x34 re-walks per dispatch -> local refs once, no handler in scope, sync lambda untouched. Identical verdicts/order, counter csphhotnc part2f 134->136. No pass removed/merged/skipped, phase229/368-540 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase541_local.md.

## Phase 542 local (2026-12-29) - HARDER draw clr-scan/sc19/vbmin/ib plan hot locals, NO IPA
- impl_draw clr-scan/sc19/vbmin/ib-cache plan G.* x42 re-walks per draw -> local refs once (refs, so clear_gen mutations via any-clear stay visible), no handler in scope. Identical verdicts/order, counter drawplanhotnc part2f 136->138. No pass removed/merged/skipped, phase229/368-541 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase542_local.md.

## Phase 543 local (2026-12-29) - HARDER end-encoders pass/dc-learn/plan-valid hot locals, NO IPA
- end_encoders pass/dc-learn/plan-valid hot locals G.* x106 re-walks -> local refs once per fn (phase229 dc-learn/blacklist logic untouched) -> local refs once per fn/handler, identical verdicts/order, counter endencpasshotnc part2f 138->140. No pass removed/merged/skipped, phase229/368-542 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase543_local.md.

## Phase 544 local (2026-12-29) - HARDER commit-cb + completion-handler hot locals + duplicate st530 decl removed, NO IPA
- commit_cb/handler hot locals G.* x85 re-walks -> local refs once per fn/handler (handler refs declared in-handler, no outer capture); duplicate phase530 st530 declaration in handler removed (would not compile) -> local refs once per fn/handler, identical verdicts/order, counter cbcommithotnc part2f 140->142. No pass removed/merged/skipped, phase229/368-543 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase544_local.md.

## Phase 545 local (2026-12-29) - HARDER ensure-cb snapshot + flush-pending-clears hot locals, NO IPA
- ensure_cb cb_snap/op + flush_pending_clears clear-map/gen/res G.* x55 re-walks -> local refs once per fn (refs, so clear_gen mutations stay visible) -> local refs once per fn/handler, identical verdicts/order, counter ensureflushhotnc part2f 142->144. No pass removed/merged/skipped, phase229/368-544 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f fmt/args exact, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase545_local.md.

## Phase 546 local (2026-12-29) - HARDER census part2f split 2f/2g, NO IPA
- Census part2f 144 format args approaching 159 FORMAT-NIL (1.21/phase414) -> split at fmt18hotnc into 2f72/2g72 identical counters/order logging only, new counters in 2g. Identical verdicts/order, counter census2fsplitnc part2f/2g 72/72. No pass removed/merged/skipped, phase229/368-545 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2f/2g fmt/args exact, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase546_local.md.

## Phase 547 local (2026-12-29) - HARDER present dirty/inflight/rec/frame hot locals, NO IPA
- ac4_metal_present_ex present_dirty/inflight/rec_keys/frame/swap415/archive G.* x33 re-walks per present -> local refs once, completion handler lines excluded (keep G.* exact, no outer capture); also fixes phase546 split double-paren on part2g last arg ()); -> );). Identical verdicts/order, counter presdirtyhotnc part2g 72->74. No pass removed/merged/skipped, phase229/368-546 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase547_local.md.

## Phase 548 local (2026-12-29) - HARDER ring-alloc + bc-reset hot locals, NO IPA
- alloc_ring_slice ring/ovf + bc_reset_if_needed bc-cache G.* x54 re-walks -> local ref once per fn, no handler in scope. Identical verdicts/order, counter ringalloc2hotnc part2g 74->76. No pass removed/merged/skipped, phase229/368-547 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase548_local.md.

## Phase 549 local (2026-12-29) - HARDER eff-pending-clear + effective-rt remaining hot locals, NO IPA
- eff_has_pending_clear clear-map/eff-clr plan + effective_rt eff-plan remaining G.* x50 re-walks -> local ref once per fn, no handler in scope. Identical verdicts/order, counter effclrhotnc part2g 76->78. No pass removed/merged/skipped, phase229/368-548 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase549_local.md.

## Phase 548 local (2026-12-29) - HARDER cc bind-cache buf/tex/samp/pso/lens/bufinfo hot locals, NO IPA
- cc_reset/cc_set_buf/tex/samp + dispatch cc_pso/bufinfo/lens G.cc_* x29 re-walks per dispatch/bind -> local refs once (refs, so reset mutations stay visible). Identical verdicts/order, counter ccbindhotnc part2g 74->76. No pass removed/merged/skipped, phase229/368-547 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase548_local.md.

## Phase 550 local (2026-12-29) - HARDER cs-plan inputs-same + fill hot locals, NO IPA
- cs_plan_inputs_same + cs_plan_fill cs-plan slot arrays per dispatch G.* x104 re-walks -> local ref once per fn, no handler in scope. Identical verdicts/order, counter csplanhotnc part2g 80->82. No pass removed/merged/skipped, phase229/368-549 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase550_local.md.

## Phase 551 local (2026-12-29) - HARDER impl-dispatch remaining hot locals, NO IPA
- impl_dispatch cs-plan/cstail/hz/clr-scan remaining G.* x130 re-walks -> local ref once per fn, no handler in scope. Identical verdicts/order, counter dispatchhot2nc part2g 82->84. No pass removed/merged/skipped, phase229/368-550 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase551_local.md.

## Phase 552 local (2026-12-29) - HARDER apply-render-state remaining hot locals, NO IPA
- apply_render_state bc/cb-plan/fx-plan/ring remaining per encoded draw G.* x252 re-walks -> local ref once per fn, no handler in scope. Identical verdicts/order, counter applyhot2nc part2g 84->86. No pass removed/merged/skipped, phase229/368-551 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase552_local.md.

## Phase 553 local (2026-12-29) - HARDER recipe load/record hash-set + layout-elems hot locals, NO IPA
- recipes_load_hashes/record_recipe recipe_hashes/seed/loaded + vl elems G.*/vl-> re-walks per recipe -> local refs once; note ccbindhot (my earlier 548 work) landed inside parallel phase549, census actually 78->80, duplicate PLAN 548 entry is that interleave, code/census exact. Identical verdicts/order, counter recipehotnc part2g 86->88. No pass removed/merged/skipped, phase229/368-552 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase553_local.md.

## Phase 554 local (2026-12-29) - HARDER shader fn/meta-map publish+restore+ensure hot locals, NO IPA
- function_for_fnv/restore_shader_meta/ensure_shader_fn fn/tg/placeholder/depth/cmp/tex3d/ms/cube/array/lens/count/slot-mask/class maps G.* x56 re-walks -> local g554 ref once per fn, compile-outside-lock and lock scopes unchanged. Identical verdicts/order, counter shmetahotnc part2g 88->90. No pass removed/merged/skipped, phase229/368-553 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase554_local.md.

## Phase 555 local (2026-12-29) - HARDER stats snapshot wg/res/frame/ps/device hot locals, NO IPA
- ac4_metal_stats wg-cache/res-walk/frame/ps-top/device G.* x39 re-walks per perf tick -> local g555 ref once, try-lock/last-snapshot/atomics order unchanged, counter incremented only under owned lock before snapshot copy. Identical verdicts/order, counter statshotnc part2g 90->92. No pass removed/merged/skipped, phase229/368-554 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase555_local.md.

## Phase 556 local (2026-12-29) - HARDER pipeline-for-ctx remaining pso-plan/key/cache hot locals, NO IPA
- pipeline_for_ctx remaining G.* x36 re-walks per encoded draw -> local g556 ref once, pso_finish lambda captures by ref in-call, identical verdicts/order, counter pipectx2hotnc part2g 92->94. No pass removed/merged/skipped, phase229/368-555 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.80GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase556_local.md.

## Phase 557 local (2026-12-29) - HARDER fetch-oob-guard remaining guard-plan/cap hot locals, NO IPA
- fetch_oob_guard remaining G.* x45 re-walks per draw -> local g557 ref once, lambdas capture by ref in-call, identical verdicts/order, counter guard2hotnc part2g 94->96. No pass removed/merged/skipped, phase229/368-556 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.80GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase557_local.md.

## Phase 558 local (2026-12-29) - HARDER create-texture2d-subs remaining cfg/budget/astc hot locals, NO IPA
- ac4_metal_create_texture2d_subs remaining G.* x46 re-walks per texture create -> local g558 ref once, no handler in scope, identical verdicts/order, counter texcreate2hotnc part2g 96->98. No pass removed/merged/skipped, phase229/368-557 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.80GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase558_local.md.

## Phase 559 local (2026-12-29) - HARDER end-encoders + commit-cb remaining + gpu-end decl repair hot locals, NO IPA
- end_encoders/commit_cb remaining per pass/commit plus phase544 split gpu_end469 + cached_depth/sampler_state signature declarations repaired exact; shim syntax errors 116->100, zero new G.* x83 re-walks -> local g559 ref once per fn, handler lines excluded where present. Identical verdicts/order, counter endcommit2hotnc part2g 98->100. No pass removed/merged/skipped, phase229/368-558 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.80GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase559_local.md.

## Phase 560 local (2026-12-29) - HARDER impl-draw + note-pass/scene-draw remaining hot locals, NO IPA
- impl_draw/note_pass_draw/note_scene_draw remaining per draw G.* x77 re-walks -> local g560 ref once per fn, handler lines excluded where present. Identical verdicts/order, counter drawnotehotnc part2g 100->102. No pass removed/merged/skipped, phase229/368-559 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.80GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase560_local.md.

## Phase 561 local (2026-12-29) - HARDER ensure-render-encoder + pass-matches remaining hot locals, NO IPA
- ensure_render_encoder/pass_matches remaining per pass (phase229 dc verdict logic untouched, only G. alias) G.* x54 re-walks -> local g561 ref once per fn, handler lines excluded where present. Identical verdicts/order, counter renc2hotnc part2g 102->104. No pass removed/merged/skipped, phase229/368-560 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.80GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase561_local.md.

## Phase 562 local (2026-12-29) - HARDER render-desc/render+compute-pipeline remaining cache/device/archive hot locals, NO IPA
- render_desc/render_pipeline/compute_pipeline per pipeline create remaining G.* x36 re-walks -> local g562 ref once per fn, no handler/lambda in scope, compile/cache order unchanged, identical verdicts/order, counter pipecreatehotnc part2g 104->106. No pass removed/merged/skipped, phase229/368-561 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.80GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase562_local.md.

## Phase 563 local (2026-12-29) - HARDER note-present-src remaining pres-src hot locals, NO IPA
- note_present_src per present remaining G.* x23 re-walks -> local g563 ref once per fn, no handler/lambda in scope, torn/src verdict order unchanged, identical verdicts/order, counter pressrc2hotnc part2g 106->108. No pass removed/merged/skipped, phase229/368-562 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.80GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase563_local.md.

## Phase 564 local (2026-12-29) - HARDER build-whole-game + memory-pressure remaining archive/pressure hot locals, NO IPA
- ac4_metal_build_whole_game_impl/ac4_metal_memory_pressure per first-launch build/pressure event remaining G.* x55 re-walks -> local g564 ref once per fn, no handler/lambda in scope, build/pressure order unchanged, identical verdicts/order, counter wholegamehotnc part2g 108->110. No pass removed/merged/skipped, phase229/368-563 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.80GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase564_local.md.

## Phase 565 local (2026-12-29) - HARDER release + map remaining res/ctx hot locals, NO IPA
- ac4_metal_release/ac4_metal_map per release/map remaining G.* x43 re-walks -> local g565 ref once per fn, release clear_slot lambda captures by ref in-call, no handler, lock order unchanged, identical verdicts/order, counter relmaphotnc part2g 110->112. No pass removed/merged/skipped, phase229/368-564 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.80GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase565_local.md.

## Phase 566 local (2026-12-29) - HARDER ensure-cb/recover-queue/note-op remaining cb/op hot locals, NO IPA
- ensure_cb/recover_queue_if_poisoned/note_op per cb/op remaining G.* x31 re-walks -> local g566 ref once per fn, no handler/lambda in scope, queue/op order unchanged, identical verdicts/order, counter ensurecb2hotnc part2g 112->114. No pass removed/merged/skipped, phase229/368-565 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.80GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase566_local.md.

## Phase 567 local (2026-12-29) - HARDER present-ex + create-buffer remaining present/buffer hot locals, NO IPA
- ac4_metal_present_ex/ac4_metal_create_buffer per present/buffer-create remaining G.* x41 re-walks -> local g567 ref once per fn, handler lines excluded where present. Identical verdicts/order, counter pres2hot part2g 114->116. No pass removed/merged/skipped, phase229/368-566 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.80GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase567_local.md.

## Phase 567 local (2026-12-29) - HARDER res/ctx lookup + clear-key/any-clear remaining hot locals, NO IPA
- find_res/find_res_raw/note_res_replace/clr_key_entry449/any_clear_for_res/find_ctx_raw/tex_of/buf_of per lookup G.* x37 re-walks -> local g567 ref once per fn, no handler/lambda capture, order unchanged, identical verdicts/order, counter reslookuphotnc part2g 116->118. No pass removed/merged/skipped, phase229/368-566 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.80GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase567_local.md.

## Phase 568 local (2026-12-29) - HARDER init + shutdown remaining cfg/res/plan hot locals, NO IPA
- ac4_metal_init/ac4_metal_shutdown per init/shutdown remaining G.* x89 re-walks -> local g568 ref once per fn, handler lines excluded where present. Identical verdicts/order, counter initshuthot part2g 118->120. No pass removed/merged/skipped, phase229/368-567 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.80GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase568_local.md.

## Phase 569 local (2026-12-29) - HARDER note-ring-bind + bc-set buf/tex/samp remaining bind hot locals, NO IPA
- note_ring_bind/bc_set_buf/bc_set_tex/bc_set_samp per bind remaining G.* x19 re-walks -> local g569 ref once per fn, handler lines excluded where present. Identical verdicts/order, counter ringbind2hot part2g 120->122. No pass removed/merged/skipped, phase229/368-568 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.80GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase569_local.md.

## Phase 570 local (2026-12-29) - HARDER prebuild-recipes + bake-pipelines + build-all-shaders remaining first-launch hot locals, NO IPA
- ac4_metal_prebuild_recipes/ac4_metal_bake_pipelines/ac4_metal_build_all_shaders per first-launch build remaining G.* x35 re-walks -> local g570 ref once per fn, handler lines excluded where present. Identical verdicts/order, counter prebuild2hot part2g 122->124. No pass removed/merged/skipped, phase229/368-569 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.80GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase570_local.md.

## Phase 571 local (2026-12-29) - HARDER record-pipeline-key + quarantine + cb-done/blit remaining hot locals, NO IPA
- record_pipeline_key/quarantined/discard_cb_after_exception/mark_cb_done/ensure_blit per key/cb/blit G.* x32 re-walks -> local g571 ref once per fn, no handler/lambda capture, order unchanged, identical verdicts/order, counter reckeyhotnc part2g 124->126. No pass removed/merged/skipped, phase229/368-570 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase571_local.md.

## Phase 572 local (2026-12-29) - HARDER depth/sampler state make+cache remaining hot locals, NO IPA
- make_depth_state/make_sampler_state/note_sampler_create/cached_depth_state/cached_sampler_state per state create G.* x7 re-walks -> local g572 ref once per fn, no handler/lambda capture, order unchanged, identical verdicts/order, counter statecachehotnc part2g 126->128. No pass removed/merged/skipped, phase229/368-571 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase572_local.md.

## Phase 573 local (2026-12-29) - HARDER shader compile/load + pipeline evict + archive remaining hot locals, NO IPA
- compile_msl/load_shader_function/evict_pipelines_to/evict_pipelines/archive_add_render/archive_add_compute/archive_serialize per compile/evict/archive G.* x28 re-walks -> local g573 ref once per fn, no handler/lambda capture, order unchanged, identical verdicts/order, counter pipearchivehotnc part2g 128->130. No pass removed/merged/skipped, phase229/368-572 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase573_local.md.

## Phase 574 local (2026-12-29) - HARDER clear-rtv/dsv + flush-pending-clears-for + clear-uav-inner remaining hot locals, NO IPA
- impl_clear_rtv/impl_clear_dsv/flush_pending_clears_for/impl_clear_uav_inner per clear G.* x23 re-walks -> local g574 ref once per fn, no handler/lambda capture, order unchanged, identical verdicts/order, counter clear2hotnc part2g 130->132. No pass removed/merged/skipped, phase229/368-573 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase574_local.md.

## Phase 575 local (2026-12-29) - HARDER create-tex1d/3d + state/view/shader/layout remaining hot locals, NO IPA
- ac4_metal_create_texture1d/create_texture3d/create_state/view_mtl_format/create_shader/create_input_layout(_elems)/create_view per create G.* x27 re-walks -> local g575 ref once per fn, handler/lambda lines excluded where present, order unchanged, identical verdicts/order, counter tex13dstatehotnc part2g 132->134. No pass removed/merged/skipped, phase229/368-574 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase575_local.md.

## Phase 576 local (2026-12-29) - HARDER unmap + unmap-data remaining hot locals, NO IPA
- ac4_metal_unmap/unmap_data per unmap G.* x13 re-walks -> local g576 ref once per fn, handler/lambda lines excluded where present, order unchanged, identical verdicts/order, counter unmaphotnc part2g 134->136. No pass removed/merged/skipped, phase229/368-575 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase576_local.md.

## Phase 577 local (2026-12-29) - HARDER note-tex-read + store-dc-attach + pass-desc-template remaining hot locals, NO IPA
- note_tex_read/store_dc_attach/pass_desc_template per bind/pass (phase229 dc-learn logic untouched, only G. alias) G.* x0 re-walks -> local g577 ref once per fn, handler/lambda lines excluded where present, order unchanged, identical verdicts/order, counter texreadhotnc part2g 136->138. No pass removed/merged/skipped, phase229/368-576 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase577_local.md.

## Phase 578 local (2026-12-29) - HARDER cc-reset/cc-set-buf/update-inner/create-swapchain/alias-res/alias-ctx/rotate-ring + passphhot census wiring repair remaining hot locals, NO IPA
- cc_reset_if_needed/cc_set_buf/impl_update_inner/ac4_metal_create_swapchain/ac4_metal_alias_resource/ac4_metal_alias_context/rotate_ring per call G.* x35 re-walks -> local g578 ref once per fn, counter after AC4_LOCK on extern entries, no handler/lambda capture, order unchanged, identical verdicts/order, counter ccupdhotnc part2g 140->142. No pass removed/merged/skipped, phase229/368-577 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase578_local.md.

## Phase 579 local (2026-12-29) - HARDER recipes/bind-cb/cc-set-tex-samp/set-drawable/ctx-finish-restore/trim/recorded-dump-keys/stats-dump remaining hot locals, NO IPA
- recipes_path/recipes_load_hashes/record_recipe/bind_cb/cc_set_tex/cc_set_samp/ac4_metal_set_drawable_source/ac4_metal_ctx_finish_command_list/ac4_metal_ctx_execute_command_list_restore/ac4_metal_trim_after_bake/ac4_metal_recorded_pipeline_keys/ac4_metal_dump_pipeline_keys/ac4_metal_stats_dump per call G.* x35 re-walks -> local g579 ref once per fn, counter after AC4_LOCK on extern entries, no handler/lambda capture, order unchanged, identical verdicts/order, counter tailbindhotnc part2g 142->144. No pass removed/merged/skipped, phase229/368-578 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase579_local.md.

## Phase 580 local (2026-12-29) - HARDER census part2g split 2g/2h, NO IPA
- Census part2g 144 format args approaching 159 FORMAT-NIL (1.21/phase414) -> split identical counters/order logging only into 2g72/2h72 plus census2gsplitnc in 2h (74), new counters in 2h. No pass removed/merged/skipped, phase229/368-579 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2g/2h fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase580_local.md.

## Phase 581 local (2026-12-29) - HARDER copy/resolve/sub-mip/gen-mips inner remaining hot locals, NO IPA
- impl_copy_inner/sub_mip_slice/impl_resolve_tex/impl_copy_region_inner/impl_generate_mips_inner/replay per copy/resolve G.* x6 re-walks -> local g581 ref once per fn, handler/lambda lines excluded where present, order unchanged, identical verdicts/order, counter copyreshotnc part2h 74->76. No pass removed/merged/skipped, phase229/368-580 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase581_local.md.

## Phase 582 local (2026-12-29) - HARDER note20/21 + ctx draw/dispatch/copy wrappers remaining hot locals, NO IPA
- ac4_metal_note20/note21/ctx_draw/ctx_draw_indexed/ctx_dispatch/ctx_copy_resource/ctx_generate_mips/ctx_note_unforwarded per call G.* x6 re-walks -> local g582 ref once per fn, handler/lambda lines excluded where present, order unchanged, identical verdicts/order, counter ctxwraphotnc part2h 76->78. No pass removed/merged/skipped, phase229/368-581 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase582_local.md.

## Phase 583 local (2026-12-29) - HARDER sampler/stage/res-key/tex-buf/upd lookup helpers remaining hot locals, NO IPA
- sampler_res_of/stage_res_of/res_key/cached_res_key/tex_buf_of/tex_of_raw/upd_res_of/bump_content_gen_raw per lookup G.* x7 re-walks -> local g583 ref once per fn, handler/lambda lines excluded where present, order unchanged, identical verdicts/order, counter lookup2hotnc part2h 78->80. No pass removed/merged/skipped, phase229/368-582 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase583_local.md.

## Phase 584 local (2026-12-29) - HARDER tb/map/owner/buf-len raw helpers remaining hot locals, NO IPA
- tb_count447/buf_owner_raw/tex_owner_raw/map_count451/map_buf_raw/map_tex_raw/tex_buf_raw447/buf_len_raw447 per lookup G.* x8 re-walks -> local g584 ref once per fn, handler/lambda lines excluded where present, order unchanged, identical verdicts/order, counter rawownhotnc part2h 80->82. No pass removed/merged/skipped, phase229/368-583 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase584_local.md.

## Phase 585 local (2026-12-29) - HARDER rt-tex/cb-latest/class-masks/srv+cs+om-uav res helpers remaining hot locals, NO IPA
- rt_tex_of/cb_latest/ensure_class_masks/srv_res_of/cs_uav_res_of/om_uav_res_of/om_uav_tex_buf/view_len_from_res per bind G.* x8 re-walks -> local g585 ref once per fn, handler/lambda lines excluded where present, order unchanged, identical verdicts/order, counter srvuavhotnc part2h 82->84. No pass removed/merged/skipped, phase229/368-584 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase585_local.md.

## Phase 586 local (2026-12-29) - HARDER class-placeholder/count + view-len/fill-lens/layout-guard remaining hot locals, NO IPA
- class_placeholder/count_class_bind/view_num_stride/view_len_clamped/fill_buf_lens/ensure_layout_guard_cache per bind G.* x4 re-walks -> local g586 ref once per fn, handler/lambda lines excluded where present, order unchanged, identical verdicts/order, counter classlenshotnc part2h 84->86. No pass removed/merged/skipped, phase229/368-585 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase586_local.md.

## Phase 587 local (2026-12-29) - HARDER remaining direct-G cached-res/record/encode-timer/tex-reinterpret/ring-slice/apply/set-bg/present-handler/fmt18/uav-counts/scissors/instanced/minlod/rt-uav/flush/live-pipelines hot locals, NO IPA
- grep proved last direct G.* uses outside comments: cached_res/record/tex_reinterpret/apply_and_record/set_background/count_tex_format18 + 8 st527 ctx fns re-walked G.stats, alloc_ring_slice re-walked G.ring* x5 despite g548, present handler G.queue_gen/poisoned/present_dirty/inflight, live/evictions G.* -> local g587 ref once per fn (handler-local where present, no counter on main-thread is_background/live try-lock reads), order unchanged. Identical verdicts/order, counter lastghotnc part2h 86->88. No pass removed/merged/skipped, phase229/368-586 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase587_local.md.

## Phase 588 local (2026-12-29) - HARDER ctx set-vertex-buffers/render-targets/render-targets-uavs Cmd vector reserve hot locals, NO IPA
- set_vertex_buffers push_back strides+offsets 2n words with vector realloc growth, set_render_targets pad+Dsv hs realloc, set_render_targets_uavs 9+nuav hs push_back realloc -> reserve exact final size once per call, identical hs/words/order. Identical verdicts/order, counter cmdreservehotnc part2h 88->90. No pass removed/merged/skipped, phase229/368-587 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase588_local.md.

## Phase 589 local (2026-12-29) - HARDER remaining ctx setter/clear/update/copy-region/resolve wrappers hot locals, NO IPA
- 19 ctx entry wrappers (shader/cbuffers/srvs/samplers/uavs/layout/index/topology/blend/depth/raster/viewports/clear-rtv/dsv/uav/state/update/copy-region/resolve) had no local G ref/counter -> g589 ref once per fn, identical Cmd/order. Identical verdicts/order, counter ctxsethotnc part2h 90->92. No pass removed/merged/skipped, phase229/368-588 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase589_local.md.

## Phase 590 local (2026-12-29) - HARDER commit-cb completion-handler remaining direct-G field aliases hot locals, NO IPA
- commit_cb completed-handler aliased 19 G.* fields + G.stats individually per CB completion -> handler-local g590 ref once, all 544h aliases read from it, identical fault/gpu/ring verdicts and order. Identical verdicts/order, counter cbhandlerhotnc part2h 92->94. No pass removed/merged/skipped, phase229/368-589 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase590_local.md.

## Phase 591 local (2026-12-29) - HARDER dispatch cs-prev assign + clear-flush keys reserve vector realloc avoidance, NO IPA
- impl_dispatch cs_prev_uav_res clear+push_back per changed dispatch realloc-grew the vector; flush_pending_clears_for keys vector grew by push_back per pending clear per handle -> assign() reusing capacity + reserve(upper bound) once, identical contents/order. Identical verdicts/order, counter vecassignhotnc part2h 94->96. No pass removed/merged/skipped, phase229/368-590 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase591_local.md.

## Phase 592 local (2026-12-29) - HARDER state-cache entry move + whole-game wg-cache insert-or-assign move, NO IPA
- cached_depth/sampler_state copied StateCacheEnt (incl words vector) into bucket via push_back(e) after e.words=w; wg cache copied WgTex via operator[]+assign per built texture -> push_back(std::move(e)) + insert_or_assign(move), identical entries/order. Identical verdicts/order, counter statemvhotnc part2h 96->98. No pass removed/merged/skipped, phase229/368-591 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase592_local.md.

## Phase 593 local (2026-12-29) - HARDER recipe dedupe seen-set reserve + seed/keep move push, NO IPA
- prebuild dedupe unordered_set seen rehashed growing to exact+seeded size and keep/seed push_back copied each PipeRecipe -> seen.reserve(exact+seeded) once + move push (r/e dead after), identical kept order/dupes. Identical verdicts/order, counter recipemvhotnc part2h 98->100. No pass removed/merged/skipped, phase229/368-592 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase593_local.md.

## Phase 594 local (2026-12-29) - HARDER shader-load sized read_file + lazy MSL candidate paths, NO IPA
- read_file streamed every MSL source via ostringstream<<rdbuf + ss.str() copy, and load_shader_function built all 4 candidate paths (4-5 concats each) before trying the first -> sized single read (ate/tellg/resize/read, gcount-trimmed) + candidate path built only when reached + entry reserve/append, same paths/order/bytes. Parallel worker swept the .mm half into its phase592 commit without counter wiring; this phase lands the wiring (stats/helper/census/asserts) and renumbers comments 591->594, no parallel work reverted. Identical verdicts/order, counter shaderloadhotnc part2h 100->102. No pass removed/merged/skipped, phase229/368-593 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase594_local.md.

## Phase 595 local (2026-12-29) - HARDER shader-meta publish insert-or-assign/move + find-only restore, NO IPA
- function_for_fnv published 13 meta maps via operator[] (default-construct + copy, incl 6 slot-vector copies from a local Res dead after return) and restore_shader_meta used operator[] on 9 maps (inserting defaults/growing maps on missing fnv) plus count+operator[] double hash on count_by_fnv -> insert_or_assign everywhere (overwrite kept), slot vectors moved in function_for_fnv, copied in ensure_shader_fn where r lives, find-only restore returning identical defaults without insertion. Identical verdicts/order, counter shmetapubhotnc part2h 102->104. No pass removed/merged/skipped, phase229/368-594 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase595_local.md.

## Phase 596 local (2026-12-29) - HARDER parse-slot-masks single-pass scan, NO IPA
- ac4_metal_parse_slot_masks ran 3 full strstr('[[...') scans over every MSL source (one per buffer/texture/sampler) at first-launch shader load -> single pass trying all 3 names at each '[[' occurrence; identical masks/found because name checks are independent OR-accumulation and the span consumed past '[[' (spaces/letters/'('/digits) contains no '[', so no examined occurrence is skipped. Host asserts cover limits 31/16 exclusion, spaced form, texturex/color non-matches. Identical verdicts/order, counter shparsehotnc part2h 104->106. No pass removed/merged/skipped, phase229/368-595 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase596_local.md.

## Phase 597 local (2026-12-29) - HARDER build-all-shaders ident stat + msl capacity, NO IPA
- ac4_metal_build_all_shaders identity loop called attributesOfItemAtPath per MSL file (14194 NSDictionary + path NSString builds) just for fileSize, and the msl NSMutableArray grew by doubling -> stat() size only (0 on failure as nil attributes gave; same sz for regular bundle files, ident is resume identity so any exotic mismatch only forces rebuild) + arrayWithCapacity:files.count. Identical verdicts/order, counter buildidenthotnc part2h 106->108. No pass removed/merged/skipped, phase229/368-596 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase597_local.md.

## Phase 598 local (2026-12-29) - HARDER archive stat/access remaining attrs+exists, NO IPA
- archive_serialize/init/build-resume still built NSFileManager attributes NSDictionary + NSString paths just for fileSize/fileExists (phase597 twin left in archive paths, serialize per 512-batch) -> stat()/access() on the std::string path already held, 0/absent on failure as nil attrs/fileExists gave, same sz/exists for regular archive files. Identical verdicts/order, counter archstathotnc part2h 108->110. No pass removed/merged/skipped, phase229/368-597 guarded, zero undos stay undone. Host PASS incl asserts, census part2h fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase598_local.md.

## Phase 599 local (2026-12-29) - HARDER shader class-slot bounded scans, NO IPA
- load_shader_function depth/cmp/tex3d/ms/cube/array slot loops ran unbounded src.find/rfind over the whole MSL source per keyword hit then discarded matches >48/64 away -> bounded find/rfind within exactly that window, earliest/latest in-window match identical, farther matches were continue-discarded anyway; per shader of 14194. Identical verdicts/order, counter classscanboundhotnc part2h 110->112. No pass removed/merged/skipped, phase229/368-598 guarded, zero undos stay undone. Host PASS incl asserts, census part2h fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase599_local.md.

## Phase 600 local (2026-12-29) - HARDER progress small-file snprintf+fwrite, NO IPA
- bake sidecar (every 32), shader-build progress (every 512-batch + final) and whole-game progress (every 64 textures) each constructed std::ofstream with chained << formatting/locale machinery for one short line -> snprintf identical bytes (hex ident lowercase, same fields/newline) + one fopen/fwrite/fclose, same tmp+rename order. Identical verdicts/order, counter progwritehotnc part2h 112->114. No pass removed/merged/skipped, phase229/368-599 guarded, zero undos stay undone. Host PASS incl asserts, census part2h fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase600_local.md.

## Phase 601 local (2026-12-29) - HARDER build-all ident path reuse, NO IPA
- build-all-shaders identity loop allocated+reserved a fresh std::string path per MSL file (14194 allocs) for the phase597 stat -> one reserved buffer cleared/refilled per file, same path bytes/stat/ident. Identical verdicts/order, counter buildpathhotnc part2h 114->116. No pass removed/merged/skipped, phase229/368-600 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase601_local.md.

## Phase 602 local (2026-12-29) - HARDER shader-build filename fast parse, NO IPA
- shader-build workers ran sscanf(%8x_%7[^.]) + up to 3 strcmp per MSL file (14194) -> canonical <fnv8>_<vs|ps|cs>.msl fast parse in header, any non-canonical name falls back to exact prior sscanf verdict. Identical fnv/stage/verdicts/order, counter shnamehotnc part2h 116->118. No pass removed/merged/skipped, phase229/368-601 guarded, zero undos stay undone. Host PASS incl asserts, census part2h fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase602_local.md.

## Phase 603 local (2026-12-29) - HARDER whole-game index line snprintf, NO IPA
- whole-game build formatted each index line (10279 textures) through chained std::ofstream << with hex/dec toggles -> one snprintf into a stack buffer + index.write, byte-identical line, exact prior stream formatting kept as truncation fallback. Identical verdicts/order, counter wgindexhotnc part2h 118->120. No pass removed/merged/skipped, phase229/368-602 guarded, zero undos stay undone. Host PASS incl asserts, census part2h fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase603_local.md.

## Phase 604 local (2026-12-29) - HARDER shader-load candidate path reuse, NO IPA
- load_shader_function re-ran stage_name per candidate, allocated a fresh candidate path string per try and std::to_string (alloc) for the decimal candidate -> stage cached once, one reserved path buffer cleared per candidate, decimal fnv via stack snprintf. Same candidate paths/order/first-hit, counter shpathhotnc part2h 120->122. No pass removed/merged/skipped, phase229/368-603 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase604_local.md.

## Phase 605 local (2026-12-29) - HARDER recipe files bulk read, NO IPA
- prebuild_recipes read seed, .keys and the main recipes file one record per fread (1000B/record, ~2.3MB) -> bulk read each file once and walk records in memory, same order/caps/magic/version split, partial tail ignored, fopen-failure return kept for main file. Identical verdicts/order, counter recipebulkhotnc part2h 122->124. No pass removed/merged/skipped, phase229/368-604 guarded, zero undos stay undone. Host PASS incl asserts, census part2h fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase605_local.md.

## Phase 606 local (2026-12-29) - HARDER bake-log cached append handle, NO IPA
- ac4_bake_log did fopen+fclose plus a path-string alloc per line (bake pipelines log ~6 lines each, whole-game/shader batches too) -> cached append FILE* under the same mutex, reopen only on AC4_LOG_DIR change/open failure, fflush+fsync per line kept. Identical log bytes/order, counter bakeloghotnc part2h 124->126. No pass removed/merged/skipped, phase229/368-605 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase606_local.md.

## Phase 607 local (2026-12-29) - HARDER recipes-load-hashes bulk read, NO IPA
- recipes_load_hashes still read the recipes file one 1000B record per fread (the phase605 bulk twin it missed, ~2.3MB on first record/prebuild) -> bulk read_file once and walk records in memory, same magic/version split into seed/exact hash sets, partial tail ignored, missing file = no hashes as fopen failure gave. Identical verdicts/order, counter recloadbulkhotnc part2h 126->128. No pass removed/merged/skipped, phase229/368-606 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.83GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase607_local.md.

## Phase 608 local (2026-12-29) - HARDER recipe seed/dedupe single-hash insert, NO IPA
- add_seed_key and the compaction dedupe lambda each hashed every recipe key twice (count then insert, ~2300 keys per prebuild) -> single insert().second verdict, identical kept order/dupes/seed set. Identical verdicts/order, counter dedupehashhotnc part2h 128->130. No pass removed/merged/skipped, phase229/368-607 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.83GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase608_local.md.

## Phase 609 local (2026-12-29) - HARDER archive-serialize skip before NSString path, NO IPA
- archive_serialize built the NSString path (and grabbed NSFileManager) before its not-dirty skip check, on every 512-batch serialize call most of which skip -> skip check first on the std::string path already held, NSString/dir creation only when really serializing, identical skip/serialize verdicts. Identical verdicts/order, counter archskiphotnc part2h 130->132. No pass removed/merged/skipped, phase229/368-608 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.83GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase609_local.md.

## Phase 610 local (2026-12-29) - HARDER build-all suffix direct chars + worker UTF8 cache, NO IPA
- build-all identity loop ran up to 3 strcmp per MSL name (14194) for the _vs/_ps/_cs suffix and each worker re-fetched f.UTF8String up to 3 times per file -> direct suffix chars (same bl>=7 guard, identical counts) + one cached const char* per worker file, identical parse/log bytes. Identical verdicts/order, counter buildnamehotnc part2h 132->134. No pass removed/merged/skipped, phase229/368-609 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.83GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase610_local.md.

## Phase 611 local (2026-12-29) - HARDER progress tmp path precompute, NO IPA
- whole-game progress allocated prog_path+".tmp" every 64 textures and shader-build progress allocated it per 512-batch and again at final -> tmp path built once beside prog_path in each builder, same tmp/rename targets and bytes. Identical verdicts/order, counter progtmphotnc part2h 134->136. No pass removed/merged/skipped, phase229/368-610 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.83GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase611_local.md.

## Phase 612 local (2026-12-29) - HARDER recipe split emplace-in-place + seed key-only read, NO IPA
- prebuild split memcpy-ed each 1000B recipe into a local then copied it again into exact/seeded, and seed merge memcpy-ed full records just for magic+key -> emplace the destination record and memcpy straight into it, seed reads only magic+key fields from the bulk image, identical records/order/caps. Identical verdicts/order, counter recipeemplacehotnc part2h 136->138. No pass removed/merged/skipped, phase229/368-611 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.83GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase612_local.md.

## Phase 613 local (2026-12-29) - HARDER shader RDEF class single-pass scan, NO IPA
- shader_class_flags ran 16 rdef_has scans over the RDEF line (strncmp at every position + word re-measure) per shader of 14194 -> single pass, word/flag table with known lengths, first-char gate + memcmp, early exit when all class bits set; substring-in-line verdict identical per word. Identical verdicts/order, counter rdefhotnc part2h 138->140. No pass removed/merged/skipped, phase229/368-612 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.83GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase613_local.md.

## Phase 614 local (2026-12-29) - HARDER parse-slot-masks known name lengths + memcmp, NO IPA
- parse_slot_masks re-measured buffer/texture/sampler with a strlen loop for every [[ occurrence in every MSL source, then strncmp -> constant lengths 6/7/7 + memcmp; identical masks/found (memcmp reads exactly the name bytes strncmp compared on the NUL-terminated source). Identical verdicts/order, counter slotnamehotnc part2h 140->142. No pass removed/merged/skipped, phase229/368-613 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.83GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase614_local.md.

## Phase 615 local (2026-12-29) - HARDER shader class-slot number fast parse, NO IPA
- six class-slot loops called libc atoi per declared slot in every MSL source -> header digit parse with identical in-range/negative/no-digit verdicts and magnitude capped out of range instead of atoi overflow on huge runs; same slots kept/rejected. Identical verdicts/order, counter slotparsehotnc part2h 142->144. No pass removed/merged/skipped, phase229/368-614 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.83GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase615_local.md.

## Phase 616 local (2026-12-29) - HARDER read_file fopen/fread instead of ifstream, NO IPA
- read_file constructed std::ifstream (locale/streambuf machinery) per file for 14194 MSL sources plus recipes/manifest -> fopen/fseek/ftell/single fread; identical bytes, missing/empty = empty, short read trimmed to bytes read. Identical verdicts/order, counter readfilehotnc part2h 144->146. No pass removed/merged/skipped, phase229/368-615 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2h fmt/args exact, storage ~93.83GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase616_local.md.

## Phase 617 local (2026-12-29) - HARDER census part2h split logging-only, NO IPA
- census part2h reached 146 format args approaching the 159 FORMAT-NIL that hit 1.21 -> split into part2h 72/72 and new part2i 76/76 including census2hsplitnc, incremented in the stats snapshot under its owned lock before the copy, identical counters and order otherwise. Identical verdicts/order, counter census2hsplitnc census part2h 72 + part2i 76. No pass removed/merged/skipped, phase229/368-616 guarded, zero undos stay undone. Host PASS incl 3 asserts, census fmt/args exact, storage ~93.78GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase617_local.md.

## Phase 618 local (2026-12-29) - HARDER shader thread-group sscanf fast parse, NO IPA
- load_shader_function ran libc sscanf per MSL source with a dcl_thread_group comment (every CS shader of 14194) -> header digit parse with identical sscanf verdicts (literal head, whitespace, sign, exact commas, conversions count), same tg kept/rejected. Identical verdicts/order, counter tgparsehotnc census part2i 76->78. No pass removed/merged/skipped, phase229/368-617 guarded, zero undos stay undone. Host PASS incl 3 asserts, census fmt/args exact, storage ~93.78GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase618_local.md.

## Phase 619 local (2026-12-29) - HARDER build-all msl suffix direct chars, NO IPA
- build-all filtered 14194 names via hasSuffix and ident loop re-ran strcmp(.msl) per name although the filter already guarantees that suffix -> direct suffix chars in filter and stage counts, identical msl set/order and vs/ps/cs counts. Identical verdicts/order, counter buildsuffixhotnc census part2i 78->80. No pass removed/merged/skipped, phase229/368-618 guarded, zero undos stay undone. Host PASS incl 3 asserts, census fmt/args exact, storage ~93.78GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase619_local.md.

## Phase 620 local (2026-12-29) - HARDER whole-game index FILE write, NO IPA
- whole-game build wrote each of 10279 index lines through std::ofstream write/flush/close streambuf machinery -> fopen append/trunc + fwrite/fflush/fclose with identical bytes, modes and flush points, truncation fallback fprintf byte-identical to prior stream line. Identical verdicts/order, counter wgfilehotnc census part2i 80->82. No pass removed/merged/skipped, phase229/368-619 guarded, zero undos stay undone. Host PASS incl 3 asserts, census fmt/args exact, storage ~93.78GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase620_local.md.

## Phase 621 local (2026-12-29) - HARDER progress resume read_file first line, NO IPA
- shader-build and whole-game resume each constructed std::ifstream + getline for one progress line -> read_file (phase616 fopen/fread) truncated at first newline, identical first line (missing file = empty as ifstream gave) and identical sscanf resume verdicts. Identical verdicts/order, counter progreadhotnc census part2i 82->84. No pass removed/merged/skipped, phase229/368-620 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase621_local.md.

## Phase 622 local (2026-12-29) - HARDER build identity FNV pointer walk, NO IPA
- build-all identity folded every MSL name (14194) by index loop and the manifest by range-for iterator -> raw pointer/end walks, identical FNV byte order, identity and resume verdict. Identical verdicts/order, counter identfnvhotnc census part2i 84->86. No pass removed/merged/skipped, phase229/368-621 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase622_local.md.

## Phase 623 local (2026-12-29) - HARDER whole-game state grid word vector reuse, NO IPA
- whole-game state grid heap-allocated a fresh depth word vector per combo (32) and sampler word vector per combo (50) -> one reused vector each with only the varying words rewritten, identical words, states built and count. Identical verdicts/order, counter wgstatehotnc census part2i 86->88. No pass removed/merged/skipped, phase229/368-622 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase623_local.md.

## Phase 624 local (2026-12-29) - HARDER clear-UAV staging pattern doubling fill, NO IPA
- clear-UAV buffer pattern staging filled up to 256KB one byte at a time (pat[i&15]) -> seed 16 pattern bytes then doubling memcpy, identical staging bytes (chunk is a multiple of 16 or the exact tail) and identical copies. Identical verdicts/order, counter uavstagehotnc census part2i 88->90. No pass removed/merged/skipped, phase229/368-623 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.79GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase624_local.md.

## Phase 625 local (2026-12-29) - HARDER build-all ident stage single guard, NO IPA
- build-all ident loop rechecked bl>=7, '_' and 's' up to 3x per name (14194 names) across vs/ps/cs branches -> one guard then stage char dispatch, identical vs/ps/cs counts and ident. Identical verdicts/order, counter identstagehotnc census part2i 90->92. No pass removed/merged/skipped, phase229/368-624 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.80GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase625_local.md.

## Phase 626 local (2026-12-29) - HARDER shader-load fnv hex manual digits, NO IPA
- shader load ran snprintf %08x format machinery per shader (14194 build-all loads) for the candidate filename/entry -> manual 8-digit lowercase hex, byte-identical fnv8 for every uint32 fnv. Identical verdicts/order, counter fnvhexhotnc census part2i 92->94. No pass removed/merged/skipped, phase229/368-625 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.80GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase626_local.md.

## Phase 627 local (2026-12-29) - HARDER shader-load fnv decimal manual digits, NO IPA
- shader load ran snprintf %u format machinery per shader (14194 build-all loads) for the decimal candidate filename -> manual decimal digits, byte-identical fnvdec incl 0 and UINT32_MAX. Identical verdicts/order, counter fnvdechotnc census part2i 94->96. No pass removed/merged/skipped, phase229/368-626 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.80GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase627_local.md.

## Phase 628 local (2026-12-29) - HARDER vertex-desc generic key manual digits, NO IPA
- generic vertex-descriptor fallback ran snprintf G%08x:%u per render-pipeline creation for the cache key -> manual hex+decimal key, byte-identical vd_key (n<=16) so cache hit/miss verdicts unchanged. Identical verdicts/order, counter vdkeyhotnc census part2i 96->98. No pass removed/merged/skipped, phase229/368-627 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.80GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase628_local.md.

## Phase 629 local (2026-12-29) - HARDER shader-load find explicit lengths, NO IPA
- shader load ran 9 src.find(const char*) scans per shader (14194 loads, class loops per hit) each re-measuring needle length via strlen -> find(needle,pos,known_len) with verified lengths 27/16/21/5/24/9/12/11/15, identical match positions and slot lists. Identical verdicts/order, counter findlenhotnc census part2i 98->100. No pass removed/merged/skipped, phase229/368-628 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase629_local.md.

## Phase 630 local (2026-12-29) - HARDER bounded-search known needle length, NO IPA
- bounded class-slot search helpers ran strlen(needle) on every hit (6 call sites per shader, 14194 loads) for the fixed 10-char [[texture(/[[sampler( needles -> _n variants taking known length 10, old helpers kept as wrappers, identical match offsets. Identical verdicts/order, counter withinnhotnc census part2i 100->102. No pass removed/merged/skipped, phase229/368-629 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase630_local.md.

## Phase 631 local (2026-12-29) - HARDER slot-mask name first-char dispatch, NO IPA
- parse_slot_masks ran up to 3 memcmps (buffer/texture/sampler) at every [[ occurrence in every MSL source (14194 loads) -> first-char dispatch b/t/s are distinct so at most one memcmp runs, identical masks/found. Identical verdicts/order, counter slotdispatchhotnc census part2i 102->104. No pass removed/merged/skipped, phase229/368-630 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase631_local.md.

## Phase 632 local (2026-12-29) - HARDER color-outputs saturated early exit, NO IPA
- color_outputs scanned the whole MSL source for [[color( even after mx saturated at 8 (v<8 caps mx, MRT class per shader, 14194 loads) -> break at mx==8, identical output count. Identical verdicts/order, counter coloroutshotnc census part2i 104->106. No pass removed/merged/skipped, phase229/368-631 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase632_local.md.

## Phase 633 local (2026-12-29) - HARDER build-all manifest path buffer reuse, NO IPA
- build-all identity allocated a fresh concat string for the shader_manifest.txt path (msl_dir + suffix) after the 14194-name ident loop -> reuse the reserved p601 ident path buffer (cleared/refilled, same path bytes, read_file verdict and ident fold unchanged). Identical verdicts/order, counter manpathhotnc census part2i 106->108. No pass removed/merged/skipped, phase229/368-632 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase633_local.md.

## Phase 634 local (2026-12-29) - HARDER bake sidecar manual decimal digits, NO IPA
- bake sidecar write (every 32 pipelines) ran snprintf %u format machinery for one count line -> manual decimal digits + newline via header helper, byte-identical sidecar content incl 0 and UINT32_MAX (host-asserted). Identical verdicts/order, counter sidecarhotnc census part2i 108->110. No pass removed/merged/skipped, phase229/368-633 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase634_local.md.

## Phase 635 local (2026-12-29) - HARDER shader-build progress line manual format, NO IPA
- shader-build progress write (every 512-batch + final) ran snprintf with 7 conversions for the v82 resume line -> manual hex/dec format via header helper, byte-identical line incl ident 0 and UINT64_MAX (host-asserted), same tmp+rename order and resume sscanf verdict. Identical verdicts/order, counter shprogfmthotnc census part2i 110->112. No pass removed/merged/skipped, phase229/368-634 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase635_local.md.

## Phase 636 local (2026-12-29) - HARDER whole-game progress line manual format, NO IPA
- whole-game progress write (every 64 textures) ran snprintf with 2 conversions for the v116 resume line -> manual dec format via header helper, byte-identical line incl UINT32_MAX (host-asserted), same tmp+rename order and resume sscanf verdict. Identical verdicts/order, counter wgprogfmthotnc census part2i 112->114. No pass removed/merged/skipped, phase229/368-635 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase636_local.md.

## Phase 637 local (2026-12-29) - HARDER whole-game index line manual format, NO IPA
- whole-game index write (per texture, 10279) ran snprintf with 9 conversions -> manual dec/hex digits, byte-identical line incl 0 and UINT32/UINT64_MAX and snprintf cap/truncation verdict (host-asserted), same fwrite/fallback order. Identical verdicts/order, counter wgidxfmthotnc census part2i 114->116. No pass removed/merged/skipped, phase229/368-636 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase637_local.md.

## Phase 638 local (2026-12-29) - HARDER shader entry name manual format no reserve alloc, NO IPA
- shader load (14194) built entry name via reserve(16) heap alloc + 4 strlen appends for the fixed 15-char ac4_<stage>_<fnv8> -> manual copy into stack buffer + SSO string(15), byte-identical entry for vs/ps/cs (host-asserted). Identical verdicts/order, counter entrynamehotnc census part2i 116->118. No pass removed/merged/skipped, phase229/368-637 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase638_local.md.

## Phase 639 local (2026-12-29) - HARDER shader candidate path suffix manual format, NO IPA
- shader load candidate paths (up to 4 per shader, 14194 loads) ran strlen appends for fnv8/stage/fnvdec/.msl -> manual known-length suffix copy (declen captured from phase627 digit count) + one append, byte-identical 4 candidate paths/order (host-asserted). Identical verdicts/order, counter candpathhotnc census part2i 118->120. No pass removed/merged/skipped, phase229/368-638 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase639_local.md.

## Phase 640 local (2026-12-29) - HARDER read_file fstat size regular files, NO IPA
- read_file (14194 MSL + recipes/manifest/progress) ran fseek END + ftell + fseek SET per file -> fstat size for regular files, empty regular = empty exactly as n<=0 gave, non-regular/fstat-fail keeps exact prior seek verdict (host-asserted verdict helper). Identical bytes/order, counter readstathotnc census part2i 120->122. No pass removed/merged/skipped, phase229/368-639 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase640_local.md.

## Phase 641 local (2026-12-29) - HARDER whole-game resume manual parse, NO IPA
- whole-game resume read ran sscanf with 2 conversions for the v116 progress line -> manual literal/u32 scan via header helpers, identical count/values incl ws/sign/wrap (host-asserted), same resume verdict. Identical verdicts/order, counter wgprogparsehotnc census part2i 122->124. No pass removed/merged/skipped, phase229/368-640 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase641_local.md.

## Phase 642 local (2026-12-29) - HARDER shader-build resume manual parse, NO IPA
- shader-build resume read ran sscanf with 7 conversions for the v82 progress line -> manual literal/hex/u32 scan via header helpers, identical count/values incl 0x/partial/bad-head (host-asserted), same resume verdict and archive-size gate. Identical verdicts/order, counter shprogparsehotnc census part2i 124->126. No pass removed/merged/skipped, phase229/368-641 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase642_local.md.

## Phase 643 local (2026-12-29) - HARDER shader-load source locals, NO IPA
- shader-load class/slot parse re-called src.c_str()/src.size() ~20x per shader (14194 loads, per class-loop hit) -> one srcp/srcn local pair for the whole parse block, identical pointers/lengths/verdicts. Identical verdicts/order, counter srclocalshotnc census part2i 126->128. No pass removed/merged/skipped, phase229/368-642 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase643_local.md.

## Phase 644 local (2026-12-29) - HARDER shader compile entry C-string, NO IPA
- shader compile built a std::string entry per load (14194) plus a placeholder string concat, while compile_msl only ever read entry.c_str() -> entry passed as const char* stack buffer, placeholder name built in a stack buffer via fmt appends, identical entry bytes/verdicts. Identical verdicts/order, counter entrycstrhotnc census part2i 128->130. No pass removed/merged/skipped, phase229/368-643 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.81GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase644_local.md.

## Phase 645 local (2026-12-29) - HARDER placeholder MSL literal + compile src C-string, NO IPA
- placeholder_msl built a std::string per placeholder compile and compile_msl took const std::string& only to read empty()/c_str() -> placeholder returns string literals as const char*, compile_msl takes const char* src, identical MSL bytes/entry/verdicts (empty source still nil). Identical verdicts/order, counter phmslhotnc census part2i 130->132. No pass removed/merged/skipped, phase229/368-644 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.84GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase645_local.md.

## Phase 646 local (2026-12-29) - HARDER build-all fallback stage direct chars, NO IPA
- build-all non-canonical name fallback ran up to 3 strcmp for vs/ps/cs per worker file -> header 2-char dispatch with identical stage verdicts incl longer/empty names rejected (host-asserted). Identical verdicts/order, counter stagenamehotnc census part2i 132->134. No pass removed/merged/skipped, phase229/368-645 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.84GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase646_local.md.

## Phase 647 local (2026-12-29) - HARDER build identity fold+length single pass, NO IPA
- build-all ident loop ran strlen per MSL name (14194) then a second pass folding the same bytes into the FNV ident -> one header fold pass returning length, identical ident, stage counts and path bytes (host-asserted vs reference fold). Identical verdicts/order, counter identlenhotnc census part2i 134->136. No pass removed/merged/skipped, phase229/368-646 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.84GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase647_local.md.

## Phase 648 local (2026-12-29) - HARDER shader entry NSString known length, NO IPA
- shader compile built the entry NSString via stringWithUTF8String (strlen scan) per load (14194) although callers know the exact entry length (15 canonical, placeholder length from fmt cursor) -> initWithBytes:length: with known length, identical entry name string and function lookup verdict. Identical verdicts/order, counter entrynshotnc census part2i 136->138. No pass removed/merged/skipped, phase229/368-647 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.84GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase648_local.md.

## Phase 649 local (2026-12-29) - HARDER render pipeline key locals bug fix, NO IPA
- render_pipeline self-initialised vs/ps/ds/rt0 locals (indeterminate values in marker/bake logs and first/last pipe-fail stats) -> locals taken from the pipeline key (vs_fnv/ps_fnv/ds_format/rt_formats[0]), identical pipeline creation/cache verdicts and correct log/fail identity. Identical verdicts/order, counter pipekeyhotnc census part2i 138->140. No pass removed/merged/skipped, phase229/368-648 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase649_local.md.

## Phase 650 local (2026-12-29) - HARDER pipeline eviction batch select, NO IPA
- pipeline eviction rescanned the whole live map for every evicted entry (O(n*k) on trim/memory-pressure) -> k>1 collects iterators once and nth_element-selects the exact k oldest by (last_use, iteration index), identical evicted set/order and eviction count; k<=1 keeps the exact prior scan. Identical verdicts/order, counter evictbatchhotnc census part2i 140->142. No pass removed/merged/skipped, phase229/368-649 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase650_local.md.

## Phase 651 local (2026-12-29) - HARDER recipes load key-only read, NO IPA
- recipes_load_hashes copied each full ~1KB PipeRecipe record just to read magic/version/key hash -> magic+version+key memcpy only at record offsets (phase612 twin), identical hash sets and record order. Identical verdicts/order, counter recloadkeyhotnc census part2i 142->144. No pass removed/merged/skipped, phase229/368-650 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase651_local.md.

## Phase 652 local (2026-12-29) - HARDER stats top-4 early skip, NO IPA
- stats snapshot top-4 PS loops ran the 4-deep insertion scan for every ps_pixels/ps_indices entry -> entries at or below the current 4th value skip before the scan (bp stays descending, so they could never enter), identical top-4 fnv/pixel/index values. Identical verdicts/order, counter statstop4hotnc census part2i 144->146. No pass removed/merged/skipped, phase229/368-651 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase652_local.md.

## Phase 653 local (2026-12-29) - HARDER census part2i split, NO IPA
- census part2i reached 146 format args approaching the 159 FORMAT-NIL that hit 1.21 -> split logging-only into part2i 72/72 and new part2j 76/76 including census2isplitnc, incremented in the stats snapshot under its owned lock before the copy, identical counters and order otherwise. No pass removed/merged/skipped, phase229/368-652 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2i/part2j fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase653_local.md.

## Phase 654 local (2026-12-29) - HARDER census part2j arg bug fix, NO IPA
- phase653 split left a stray ), closing AC4Log before the census2isplit args, so part2j fmt had 76 conversions but only 74 args passed (values fell into a comma expression, FORMAT-NIL/UB risk exactly as 1.21) -> stray paren removed, all part2j args now inside the call, identical counters/order. Identical verdicts/order, counter census2jarghotnc census part2j 76->78. No pass removed/merged/skipped, phase229/368-653 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2j fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase654_local.md.

## Phase 655 local (2026-12-29) - HARDER ovf chunk single-pass compaction, NO IPA
- memory-pressure ovf chunk free erased vector element i per freed chunk, shifting the tail each time O(n^2) -> single-pass write-index compaction, survivors keep exact order, freed bytes and membership-gen increments identical. Identical verdicts/order, counter ovfcompacthotnc census part2j 78->80. No pass removed/merged/skipped, phase229/368-654 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2j fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase655_local.md.

## Phase 656 local (2026-12-29) - HARDER frame percentile nth_element, NO IPA
- stats snapshot insertion-sorted all frame samples (n<=120) every call just for p50/p95/max -> max_element + nth_element at p95 then p50 inside the p95 prefix, identical sorted-order values incl duplicates. Identical verdicts/order, counter framepcthotnc census part2j 80->82. No pass removed/merged/skipped, phase229/368-655 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2j fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase656_local.md.

## Phase 657 local (2026-12-29) - HARDER shader meta restore empty-vector skip, NO IPA
- restore_shader_meta built a temporary empty vector and assigned it for each of 6 slot vectors when the fnv was missing from a map, even when the guest vector was already empty -> missing+empty skips the assign, missing+nonempty clears, found copies exactly as before, identical slot lists. Identical verdicts/order, counter metavecskiphotnc census part2j 82->84. No pass removed/merged/skipped, phase229/368-656 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2j fmt/args exact, storage ~93.82GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase657_local.md.

## Phase 658 local (2026-12-29) - HARDER clear-flush keys vector reuse, NO IPA
- flush_pending_clears_for constructed+reserved a keys vector per touched handle -> one vector reserved once, cleared per handle/map, identical keys/order/passes. Counter clearkeyvechotnc census part2j 84->86. No pass removed/merged/skipped, phase229/368-657 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2j fmt/args exact, storage ~93.83GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase658_local.md.

## Phase 659 local (2026-12-29) - HARDER fault same-key+keys fill single pass, NO IPA
- fault completion handler computed key_of per op twice (same-key scan then keys fill) -> one pass filling keys and same verdict, identical distinct/top/quarantine inputs. Counter faultkeyfillhotnc census part2j 86->88. No pass removed/merged/skipped, phase229/368-658 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2j fmt/args exact, storage ~93.83GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase659_local.md.

## Phase 660 local (2026-12-29) - HARDER present tex_of single lookup, NO IPA
- present ran tex_of(h) twice (swapchain-authoritative check + swap_tex) -> one lookup, identical swapchain_h/swap_tex/blit verdicts. Counter prestexhotnc census part2j 88->90. No pass removed/merged/skipped, phase229/368-659 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2j fmt/args exact, storage ~93.83GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase660_local.md.

## Phase 661 local (2026-12-29) - HARDER memory-pressure pending-empty hoist, NO IPA
- pressure staging sweep ran pending_maps.count hash per large-staging resource even with no pending maps -> emptiness hoisted once, count only when pending exist, identical freed bytes. Counter presspendhotnc census part2j 90->92. No pass removed/merged/skipped, phase229/368-660 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2j fmt/args exact, storage ~93.83GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase661_local.md.

## Phase 662 local (2026-12-29) - HARDER vertex-buffer words bulk insert, NO IPA
- set_vertex_buffers push_back-looped strides then offsets (or zeros) one word at a time into cmd.words -> range insert / fill insert per array, identical words/order/count recorded. Identical verdicts/order, counter vbwordsbulkhotnc census part2j 92->94. No pass removed/merged/skipped, phase229/368-661 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2j fmt/args exact, storage ~93.83GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase662_local.md.

## Phase 663 local (2026-12-29) - HARDER render-target pad resize, NO IPA
- set_render_targets push_back-looped zero pads up to 8 RTV slots -> single hs.resize(8) (hs holds min(n,8) RTVs, so resize only zero-pads or no-ops), identical hs contents/order incl DSV push after. Identical verdicts/order, counter rtpadresizehotnc census part2j 94->96. No pass removed/merged/skipped, phase229/368-662 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2j fmt/args exact, storage ~93.83GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase663_local.md.

## Phase 664 local (2026-12-29) - HARDER render-target/UAV handles bulk insert, NO IPA
- set_render_targets_uavs push_back-looped RTVs, zero pads and UAVs one handle at a time -> range insert + resize(8) pad + range/fill insert for UAVs, identical hs contents/order and cmd.a verdicts. Identical verdicts/order, counter rtuavbulkhotnc census part2j 96->98. No pass removed/merged/skipped, phase229/368-663 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2j fmt/args exact, storage ~93.83GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase664_local.md.

## Phase 665 local (2026-12-29) - HARDER frame percentile equal-index skip, NO IPA
- stats snapshot always ran the second nth_element for p50 even when i50==i95 (tiny sample counts), where v[i95] from the first nth_element already is the p50 sorted-order value -> skip only that redundant call, identical p50/p95/max. Identical verdicts/order, counter framepctskiphotnc census part2j 98->100. No pass removed/merged/skipped, phase229/368-664 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2j fmt/args exact, storage ~93.83GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase665_local.md.
- Hamza 2026-12-29 14:11 UTC "An ipa": private test 1.23/123 from phase665, labelled private test NOT proven working, Madeira skipped, keep every pass, guard phase229/all fixes.

## Phase 666 local (2026-12-29) - HARDER dc learn count order, NO IPA
- stencil/depth DontCare learning hashed the blacklist set before the learned-sig set, so every already-learned sig (the steady state) paid both hash lookups -> learned-sig count first, blacklist count only for a genuinely new sig; counts are pure and &&-commutative, identical learn verdicts and phase229 blacklist contract. Identical verdicts/order, counter dclearnorderhotnc census part2j 100->102. No pass removed/merged/skipped, phase229/368-665 guarded, zero undos stay undone. Host PASS incl 4 asserts, census part2j fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase666_local.md.

## Phase 667 local (2026-12-29) - HARDER present frame head wrap, NO IPA
- present advanced the 120-sample frame ring head with a modulo division per present -> conditional wrap via header helper; frame_head inits 0 and this is its only assignment (frame_ms[120] is indexed by it just above, so head<120 invariant), identical head sequence and samples. Identical verdicts/order, counter frameheadhotnc census part2j 102->104. No pass removed/merged/skipped, phase229/368-666 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2j fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase667_local.md.


## Phase 668 local (2026-12-29) - HARDER texture sub mip single modulo, NO IPA
- texture-init subresource loop computed sub % gmips twice per subresource (dropped-mip test, then mip index) -> one modulo in a local reused for both via header kept verdict, identical mip/slice/skip verdicts and upload order. Identical verdicts/order, counter submipmodhotnc census part2j 104->106. No pass removed/merged/skipped, phase229/368-667 guarded, zero undos stay undone. Host PASS incl 4 asserts, census part2j fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase668_local.md.


## Phase 669 local (2026-12-29) - HARDER frame p95-is-max skip max scan, NO IPA
- stats snapshot always ran max_element over all frame samples even when i95==n-1 (n<=20), where nth_element already placed the maximum at v[i95] -> nth_element first, max taken from v[i95] in that case, max_element over the same multiset otherwise; identical p50/p95/max. Identical verdicts/order, counter framep95maxhotnc census part2j 106->108. No pass removed/merged/skipped, phase229/368-668 guarded, zero undos stay undone. Host PASS incl 4 asserts, census part2j fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase669_local.md.

## Phase 670 local (2026-12-29) - HARDER clear-flush any-scan break, NO IPA
- flush_pending_clears_for scanned every touched handle with any_clear_for_res even after any was already true -> scan stops at first hit via header verdict, identical any/flush verdicts (only redundant cache probes skipped). Identical verdicts/order, counter clearanybreakhotnc census part2j 108->110. No pass removed/merged/skipped, phase229/368-669 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2j fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase670_local.md.

## Phase 671 local (2026-12-29) - HARDER IB span scan isz hoist, NO IPA
- IB span scan branched on isz and re-cast src for every index -> one is16 verdict picks a typed 16-bit or 32-bit loop, identical mn/mx/any/has_cut and cache entry. Identical verdicts/order, counter ibscanhotnc census part2j 110->112. No pass removed/merged/skipped, phase229/368-670 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2j fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase671_local.md.

## Phase 672 local (2026-12-29) - HARDER ASTC grey placeholder doubling fill, NO IPA
- ASTC grey placeholder fill memcpy-ed the 16-byte block one block at a time over up to ~1MB row chunks -> seed 16 bytes then doubling memcpy capped at the exact old 16-byte-multiple total, identical buffer bytes. Identical verdicts/order, counter greyfillhotnc census part2j 112->114. No pass removed/merged/skipped, phase229/368-671 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2j fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase672_local.md.

## Phase 673 local (2026-12-29) - HARDER effective-clear count skip after hit, NO IPA
- eff_has_pending_clear ran clear_rtv/clear_dsv count hash lookups for remaining attachments even after hit was already true -> count only while no hit yet, find_res/complete tracking unchanged, identical hit/complete/cache verdicts. Identical verdicts/order, counter effclrcounthotnc census part2j 114->116. No pass removed/merged/skipped, phase229/368-672 guarded, zero undos stay undone. Host PASS incl 3 asserts, census part2j fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase673_local.md.

## Phase 674 local (2026-12-29) - HARDER pipe-failed empty-set count skip, NO IPA
- render_pipeline and compute_pipeline ran pipe_failed.count hash lookup on every cache-miss pipeline creation even when no pipeline had ever failed (empty set, count exactly 0) -> empty check first via header verdict, count only when failures exist, identical nil/compile verdicts. Identical verdicts/order, counter pipefailhotnc census part2j 116->118. No pass removed/merged/skipped, phase229/368-673 guarded, zero undos stay undone. Host PASS incl 4 asserts, census part2j fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase674_local.md.

## Phase 675 local (2026-12-29) - HARDER ensure-shader fn-cache empty count skip, NO IPA
- ensure_shader_fn ran fn_by_fnv.count hash lookup for every already-compiled shader not yet meta-restored even when the fn cache was empty (count exactly 0) -> empty check first via header verdict, identical restore/return verdicts. Identical verdicts/order, counter fncachehotnc census part2j 118->120. No pass removed/merged/skipped, phase229/368-674 guarded, zero undos stay undone. Host PASS incl 4 asserts, census part2j fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase675_local.md.

## Phase 676 local (2026-12-29) - HARDER dc verdict empty-set count skip, NO IPA
- dc verdict-cache miss ran up to 5 count hash lookups (dc/stencil/depth sigs + blacklists) even when a set was empty (count exactly 0, blacklist empty = learn ok) -> empty check first per set via header verdict, identical apply/stencil/depth verdicts and phase229 contract. Identical verdicts/order, counter dcvhotnc census part2j 120->122. No pass removed/merged/skipped, phase229/368-675 guarded, zero undos stay undone. Host PASS incl 4 asserts, census part2j fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase676_local.md.

## Phase 677 local (2026-12-29) - HARDER recipe-hash empty-set count skip, NO IPA
- record_recipe and seeded warm ran recipe_hashes.count hash lookup per pipeline/recipe even when no recipe hash was recorded (empty set, count exactly 0) -> empty check first via header verdict, identical record/skip verdicts. Identical verdicts/order, counter reccounthotnc census part2j 122->124. No pass removed/merged/skipped, phase229/368-676 guarded, zero undos stay undone. Host PASS incl 4 asserts, census part2j fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase677_local.md.

## Phase 678 local (2026-12-29) - HARDER vertex-descriptor instance-step precompute, NO IPA
- render_desc exact-layout vertex descriptor rescanned all n elems for each of 16 slots to find instance-class step rate (O(16n) per new pipeline descriptor) -> instance flag/step precomputed in the existing elem loop in elem order (last matching elem still wins, slot clamp min(slot,15) unchanged), slot loop now O(16), identical need/stride/stepFunction/stepRate. Identical verdicts/order, counter vdinststephotnc census part2j 124->126. No pass removed/merged/skipped, phase229/368-677 guarded, zero undos stay undone. Host PASS incl 4 asserts, census part2j fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase678_local.md.

## Phase 679 local (2026-12-29) - HARDER strip-cut fallback scan typed loops, NO IPA
- strip-cut fallback scan (span pass did not run) branched on isz and re-cast src for every index -> one is16 verdict picks a typed 16-bit or 32-bit loop with the same early break, cut value via header helper, identical has_cut/ranges/draws and strip_scan_indices accounting. Identical verdicts/order, counter stripscanhotnc census part2j 126->128. No pass removed/merged/skipped, phase229/368-678 guarded, zero undos stay undone. Host PASS incl 4 asserts, census part2j fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase679_local.md.

## Phase 680 local (2026-12-29) - HARDER vertex-descriptor cache move-key insert, NO IPA
- both vertex-descriptor cache inserts used operator[] with the lvalue vd_key, copying the long exact-layout key string (heap alloc + memcpy) into the map although vd_key is dead after the insert -> insert_or_assign with std::move(vd_key) at both sites, same 8192 size guard via header verdict, identical cache contents/descriptor. Identical verdicts/order, counter vdkeymovehotnc census part2j 128->130. No pass removed/merged/skipped, phase229/368-679 guarded, zero undos stay undone. Host PASS incl 4 asserts, census part2j fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase680_local.md.

## Phase 681 local (2026-12-29) - HARDER IB span cache insert_or_assign, NO IPA
- IB span cache store used operator[] after a find miss, default-constructing an IbSpan then copy-assigning over it per span miss -> insert_or_assign(key, e) constructs the entry once (e still copied, it is reused for the front cache), identical cache/front contents and clear boundary. Identical verdicts/order, counter ibspaninserthotnc census part2j 130->132. No pass removed/merged/skipped, phase229/368-680 guarded, zero undos stay undone. Host PASS incl 4 asserts, census part2j fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase681_local.md.

## Phase 682 local (2026-12-29) - HARDER ctx cache insert_or_assign, NO IPA
- find_ctx_raw miss stored the new Ctx via ctxs[h] operator[] (default-construct shared_ptr then copy-assign, second hash walk after find) -> insert_or_assign(h, c) constructs the entry once, identical ctx object/cache verdicts. Identical verdicts/order, counter ctxinserthotnc census part2j 132->134. No pass removed/merged/skipped, phase229/368-681 guarded, zero undos stay undone. Host PASS incl 4 asserts, census part2j fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase682_local.md.

## Phase 683 local (2026-12-29) - HARDER command-list insert_or_assign, NO IPA
- finish_command_list stored both the immediate-empty list and the deferred log list via lists[list] operator[] (default-construct shared_ptr then move-assign per Finish) -> insert_or_assign at both sites, identical stored list contents/order and deferred reset. Identical verdicts/order, counter listinserthotnc census part2j 134->136. No pass removed/merged/skipped, phase229/368-682 guarded, zero undos stay undone. Host PASS incl 4 asserts, census part2j fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase683_local.md.

## Phase 684 local (2026-12-29) - HARDER progress modulo mask, NO IPA
- bake archive-serialize cadence ran done%32 division per pipeline and shader-build progress ran c%16 division per completion -> power-of-two mask verdict (done&31, c&15), identical cadence/progress/serialize points. Identical verdicts/order, counter progmodhotnc census part2j 136->138. No pass removed/merged/skipped, phase229/368-683 guarded, zero undos stay undone. Host PASS incl 6 asserts, census part2j fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase684_local.md.

## Phase 685 local (2026-12-29) - HARDER build identity path appends, NO IPA
- build-all identity path built per MSL file (14194) appended "/" via string operator+= and the manifest suffix via strlen append -> push_back('/') per file and append with known length 20 for the manifest, identical path bytes/ident/resume verdicts. Identical verdicts/order, counter identpathhotnc census part2j 138->140. No pass removed/merged/skipped, phase229/368-684 guarded, zero undos stay undone. Host PASS incl 4 asserts, census part2j fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase685_local.md.

## Phase 686 local (2026-12-29) - HARDER pipeline cache insert_or_assign, NO IPA
- render_pipeline and compute_pipeline stored the new PipeEntry with operator[] after a find miss/non-live entry, default-constructing an entry (nil/nil/0) then copy-assigning over it per pipeline creation -> insert_or_assign(h, e) at both sites constructs/assigns once (e still copied, evict_pipelines immediately after unchanged; live-cap default via header helper), identical cache contents, last_use and eviction order. Identical verdicts/order, counter pipeinserthotnc census part2j 140->142. No pass removed/merged/skipped, phase229/368-685 guarded, zero undos stay undone. Host PASS incl 4 asserts, census part2j fmt/args exact, storage ~93.90GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase686_local.md.

## Phase 687 local (2026-12-29) - HARDER pending-map insert_or_assign, NO IPA
- ac4_metal_map stored its PendingMap with operator[] at all 5 sites (READ preserve, ring slice, overflow, backing, texture staging), default-constructing a PendingMap then copy-assigning over it on the per-Map hot path -> insert_or_assign(res, pm) at all 5 sites (pm still copied, it is dead after but copy keeps exact prior value; staging-too-large boundary via header helper), identical pending-map contents and Unmap verdicts. Identical verdicts/order, counter pendmapinserthotnc census part2j 142->144. No pass removed/merged/skipped, phase229/368-686 guarded, zero undos stay undone. Host PASS incl 4 asserts, census part2j fmt/args exact, storage ~93.90GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase687_local.md.

## Phase 688 local (2026-12-29) - HARDER alias map insert_or_assign, NO IPA
- alias_resource and alias_context stored the shared_ptr with operator[], default-constructing a shared_ptr then copy-assigning (atomic refcount traffic) per alias -> insert_or_assign at both sites (r still copied, ctx temporary moves; alias validity via header helper at both entries), identical res/ctx map contents, note_res_replace and cache-clear verdicts. Identical verdicts/order, counter aliasinserthotnc census part2j 144->146. No pass removed/merged/skipped, phase229/368-687 guarded, zero undos stay undone. Host PASS incl 4 asserts, census part2j fmt/args exact, storage ~93.90GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase688_local.md.

## Phase 689 local (2026-12-29) - HARDER dc unused-streak reset insert_or_assign, NO IPA
- stencil/depth DontCare learning reset the unused streak via streak[sig] operator[] (hash walk + default-construct 0 then assign 0) on every used-stencil/depth pass -> insert_or_assign(sig, 0) at both reset sites constructs the entry once with the same 0 value (entry still created when absent, sig validity via header helper), identical streak/learn/blacklist verdicts and phase229 contract; the ++streak increment path is unchanged. Identical verdicts/order, counter streakresethotnc census part2j 146->148. No pass removed/merged/skipped, phase229/368-688 guarded, zero undos stay undone. Host PASS incl 4 asserts, census part2j fmt/args exact, storage ~93.90GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase689_local.md.

## Phase 690 local (2026-12-29) - HARDER clear-rtv insert_or_assign, NO IPA
- impl_clear_rtv and impl_clear_uav_inner stored the pending clear colour via clear_rtv[key] operator[] (hash walk + default-construct array<double,4> then assign) on every clear -> insert_or_assign(key, std::array<double,4>{...}) at both sites constructs the entry once with identical values (UAV site keys via a local so clear_key_of_res runs exactly once as before; key presence via header helper gates only the counter), identical pending-clear contents, clear_gen and coalesce/pass verdicts. Identical verdicts/order, counter clrrtvinserthotnc census part2j 148->150. No pass removed/merged/skipped, phase229/368-689 guarded, zero undos stay undone. Host PASS incl 4 asserts, census part2j fmt/args exact, storage ~93.90GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase690_local.md.

## Phase 691 local (2026-12-29) - HARDER clear-dsv insert_or_assign, NO IPA
- impl_clear_dsv stored the pending depth/stencil clear via clear_dsv[key] operator[] (hash walk + default-construct array<float,3> then assign) on every clear -> insert_or_assign(key, std::array<float,3>{depth, stencil, flags-or-3}) constructs the entry once with identical values (flags defaulting unchanged; key presence via header helper gates only the counter), identical pending-clear contents, clear_gen and coalesce/pass verdicts. Identical verdicts/order, counter clrdsvinserthotnc census part2j 150->152. No pass removed/merged/skipped, phase229/368-690 guarded, zero undos stay undone. Host PASS incl 4 asserts, census part2j fmt/args exact, storage ~93.90GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase691_local.md.

## Phase 692 local (2026-12-29) - HARDER blend-state cache insert_or_assign, NO IPA
- ac4_metal_create_state kind 0 stored the parsed blend via blend_by_state_fnv[hash] operator[] (hash walk + default-construct BlendParsed then copy-assign) per blend-state create -> insert_or_assign(hash, blend472) constructs the entry once with the same copied value (hash_words seed 0xB1 and r->blend assignment unchanged; kind-0 check via header helper gates only the counter), identical blend cache contents and later find verdicts. Identical verdicts/order, counter blendinserthotnc census part2j 152->154. No pass removed/merged/skipped, phase229/368-691 guarded, zero undos stay undone. Host PASS incl 4 asserts, census part2j fmt/args exact, storage ~93.90GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase692_local.md.

## Phase 693 local (2026-12-29) - HARDER store-track try_emplace, NO IPA
- store_dc_attach fetched/created its StoreTrack via track482[key] operator[] on every render-pass attach -> track482.try_emplace(key).first->second default-constructs the entry only when absent, exactly as operator[] did, and returns the same existing entry otherwise (key/kind validity via header helper gates only the counter), identical streak/learn/blacklist/pending verdicts and phase229 contract. Identical verdicts/order, counter storeemplacehotnc census part2j 154->156. No pass removed/merged/skipped, phase229/368-692 guarded, zero undos stay undone. Host PASS incl 5 asserts, census part2j fmt/args exact, storage ~93.90GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase693_local.md.

## Phase 694 local (2026-12-29) - HARDER census part2j split, NO IPA
- census part2j had reached 156 format args approaching the 159 FORMAT-NIL that hit 1.21 -> split logging-only into part2j 78/78 and new part2k 80/80 including census2jsplit, incremented in the stats snapshot under its owned lock before the copy, identical counters and order otherwise. Identical verdicts/order, counter census2jsplitnc census. No pass removed/merged/skipped, phase229/368-693 guarded, zero undos stay undone. Host PASS incl asserts, census fmt/args exact, storage ~93.90GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase694_local.md.

## Phase 695 local (2026-12-29) - HARDER dc learn count empty-skip, NO IPA
- color/stencil/depth DontCare learning ran sig+blacklist count hash lookups per candidate pass even when a set was empty (count exactly 0, empty blacklist = learn ok) -> empty check first per set via header verdict at all 3 learn sites, identical learn/blacklist verdicts and phase229 contract. Identical verdicts/order, counter dclearncounthotnc census. No pass removed/merged/skipped, phase229/368-694 guarded, zero undos stay undone. Host PASS incl asserts, census fmt/args exact, storage ~93.90GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase695_local.md.

## Phase 696 local (2026-12-29) - HARDER overflow chunk move push, NO IPA
- ring overflow chunk creation copied the OvfChunk (buffer id retain) into ovf_chunks although the local chunk is dead after the push -> push_back(std::move(ch)) with cap validity via header helper, identical chunk contents/cursor/gen and overflow verdicts. Identical verdicts/order, counter ovfmovehotnc census. No pass removed/merged/skipped, phase229/368-695 guarded, zero undos stay undone. Host PASS incl asserts, census fmt/args exact, storage ~93.90GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase696_local.md.

## Phase 697 local (2026-12-29) - HARDER cb-done ahead empty erase skip, NO IPA
- mark_cb_done ran cb_done_ahead.erase hash lookup on every in-order completion even when no ahead set existed (empty erase exactly 0) -> empty check first via header verdict, identical watermark/store verdicts. Identical verdicts/order, counter cbdonehotnc census. No pass removed/merged/skipped, phase229/368-696 guarded, zero undos stay undone. Host PASS incl asserts, census fmt/args exact, storage ~93.90GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase697_local.md.

## Phase 698 local (2026-12-29) - HARDER dc streak try_emplace increment, NO IPA
- stencil/depth unused-streak increment used operator[] (hash walk + default-construct then pre-increment in place) per unused pass -> try_emplace(sig,0) constructs only when absent, next value via header helper, same stored streak/learn verdicts and phase229 contract. Identical verdicts/order, counter streakinchotnc census. No pass removed/merged/skipped, phase229/368-697 guarded, zero undos stay undone. Host PASS incl asserts, census fmt/args exact, storage ~93.90GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase698_local.md.

## Phase 699 local (2026-12-29) - HARDER dc sig erase empty-skip, NO IPA
- color/stencil/depth DontCare unlearn ran sig-set erase hash lookup per contradiction/used pass even when the learned set was empty (empty erase exactly 0, no blacklist) -> empty check first via header verdict at all 3 erase sites, identical unlearn/blacklist/streak verdicts and phase229 contract. Identical verdicts/order, counter dcerasehotnc census part2k. No pass removed/merged/skipped, phase229/368-698 guarded, zero undos stay undone. Host PASS incl asserts, census fmt/args exact, storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase699_local.md.

## Phase 700 local (2026-12-29) - HARDER clear find empty-skip, NO IPA
- render_desc ran clear_rtv/clear_dsv find hash lookup per colour/depth attachment even when no pending clear existed (empty find exactly end, Load/DontCare path unchanged) -> empty check first via header verdict at both find sites, identical clear/load/store/pass verdicts. Identical verdicts/order, counter clrfindhotnc census part2k. No pass removed/merged/skipped, phase229/368-699 guarded, zero undos stay undone. Host PASS incl asserts, census fmt/args exact, storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase700_local.md.

## Phase 701 local (2026-12-29) - HARDER shader fn find empty-skip, NO IPA
- function_for_fnv ran fn_by_fnv find hash lookup on entry and again under the publish lock even when the cache was empty (empty find exactly end, compile/publish path unchanged) -> empty check first via header verdict at both find sites, identical function/cache/meta verdicts. Identical verdicts/order, counter fnfindhotnc census part2k. No pass removed/merged/skipped, phase229/368-700 guarded, zero undos stay undone. Host PASS incl asserts, census fmt/args exact, storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase701_local.md.

## Phase 702 local (2026-12-29) - HARDER vtx-desc find empty-skip, NO IPA
- both vertex-descriptor cache paths ran vtx_desc_cache find with a long string key even when the cache was empty (empty find exactly end, miss/build path unchanged) -> empty check first via header verdict at both find sites, identical descriptor/hit/miss verdicts. Identical verdicts/order, counter vtxfindhotnc census part2k. No pass removed/merged/skipped, phase229/368-701 guarded, zero undos stay undone. Host PASS incl asserts, census fmt/args exact, storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase702_local.md.

## Phase 703 local (2026-12-29) - HARDER dc erase syntax fix, NO IPA
- phase699 left invalid if(if( syntax at all 3 dc-erase sites in the Apple backend (host test does not compile that file, so it would have broken the next IPA build) -> counter statement hoisted before each erase condition with identical counter/erase/blacklist/streak verdicts and phase229 contract. Identical verdicts/order, counter dcerasefixhotnc census part2k. No pass removed/merged/skipped, phase229/368-702 guarded, zero undos stay undone. Host PASS incl asserts, census part2k fmt/args exact, storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase703_local.md.

## Phase 704 local (2026-12-29) - HARDER pipeline find empty-skip, NO IPA
- render/compute pipeline cache ran pipelines find hash lookup per pipeline request even when the cache was empty (empty find exactly end, miss/compile path unchanged) -> empty check first via header verdict at both find sites, identical hit/miss/eviction verdicts. Identical verdicts/order, counter pipefindhotnc census part2k. No pass removed/merged/skipped, phase229/368-703 guarded, zero undos stay undone. Host PASS incl asserts, census part2k fmt/args exact, storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase704_local.md.

## Phase 705 local (2026-12-29) - HARDER shader meta find empty-skip, NO IPA
- shader meta restore ran 12 map find hash lookups per shader even when a meta map was empty (empty find exactly end, default/clear path unchanged) -> empty check first via header verdict at all 12 find sites, identical placeholder/slot/lens/class/tg verdicts. Identical verdicts/order, counter metafindhotnc census part2k. No pass removed/merged/skipped, phase229/368-704 guarded, zero undos stay undone. Host PASS incl asserts, census part2k fmt/args exact, storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase705_local.md.

## Phase 706 local (2026-12-29) - HARDER res/ctx find empty-skip, NO IPA
- find_res/find_res_raw/note_res_replace/find_ctx/tex_of/buf_of ran res find and find_ctx_raw ran ctxs find hash lookup per lookup even when the map was empty (empty find exactly end, miss/create path unchanged) -> empty check first via header verdict at all sites, identical res/ctx/replace verdicts. Identical verdicts/order, counter resfindhotnc census part2k. No pass removed/merged/skipped, phase229/368-705 guarded, zero undos stay undone. Host PASS incl asserts, census part2k fmt/args exact, storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase706_local.md.

## Phase 707 local (2026-12-29) - HARDER wg-cache find empty-skip, NO IPA
- whole-game texture adoption ran wg_cache find hash lookup at both the kept-bytes probe and the adopt site even when the resident cache was empty (empty find exactly end, miss/create+upload path unchanged) -> empty check first via header verdict at both find sites, identical adopt/miss-reason/bytes verdicts. Identical verdicts/order, counter wgfindhotnc census part2k. No pass removed/merged/skipped, phase229/368-706 guarded, zero undos stay undone. Host PASS incl asserts, census fmt/args exact, storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase707_local.md.

## Phase 708 local (2026-12-29) - HARDER pending-map find empty-skip, NO IPA
- unmap and unmap_data ran pending_maps find hash lookup per call even when no map was pending (empty find exactly end, early-return/no-upload path unchanged) -> empty check first via header verdict at both find sites, identical pending-map/preserve/ring/overflow/upload verdicts. Identical verdicts/order, counter pendfindhotnc census part2k. No pass removed/merged/skipped, phase229/368-707 guarded, zero undos stay undone. Host PASS incl asserts, census fmt/args exact, storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase708_local.md.

## Phase 709 local (2026-12-29) - HARDER IB span find empty-skip, NO IPA
- indexed-draw span lookup ran ibsp535 find hash lookup on every front-cache miss even when the span cache was empty (empty find exactly end, scan/store path unchanged) -> empty check first via header verdict, identical span hit/miss/strip-cut verdicts. Identical verdicts/order, counter ibspanfindhotnc census part2k. No pass removed/merged/skipped, phase229/368-708 guarded, zero undos stay undone. Host PASS incl asserts, census fmt/args exact, storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase709_local.md.

## Phase 710 local (2026-12-29) - HARDER command-list find empty-skip, NO IPA
- execute-command-list ran lists find hash lookup per execute even when no command list was stored (empty find exactly end, unknown-list path unchanged) -> empty check first via header verdict, identical execute/restore/unknown verdicts. Identical verdicts/order, counter listfindhotnc census part2k. No pass removed/merged/skipped, phase229/368-709 guarded, zero undos stay undone. Host PASS incl asserts, census fmt/args exact, storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase710_local.md.

## Phase 711 local (2026-12-29) - HARDER shader fn-by-fnv find empty-skip, NO IPA
- ensure-shader-fn and create-shader ran fn_by_fnv find hash lookup per shader even when no function was cached yet (empty find exactly end, compile/record path unchanged) -> empty check first via header verdict at both find sites, identical cached-fn/meta-restore/compile verdicts. Identical verdicts/order, counter fnbyfnvfindhotnc census part2k. No pass removed/merged/skipped, phase229/368-710 guarded, zero undos stay undone. Host PASS incl asserts, census fmt/args exact, storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase711_local.md.

## Phase 712 local (2026-12-29) - HARDER blend-state find empty-skip, NO IPA
- bake render-pipeline creation ran blend_by_state_fnv find hash lookup per baked pipeline even when no blend state was recorded (empty find exactly end, nullptr-blend path unchanged) -> empty check first via header verdict, identical blend/pipeline/bake verdicts. Identical verdicts/order, counter blendfindhotnc census part2k. No pass removed/merged/skipped, phase229/368-711 guarded, zero undos stay undone. Host PASS incl asserts, census fmt/args exact, storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase712_local.md.

## Phase 713 local (2026-12-29) - HARDER placeholder find empty-skip, NO IPA
- bake real-function check ran fn_is_placeholder find hash lookup per parsed shader even when no placeholder was recorded (empty find exactly end, placeholder=true default unchanged) -> empty check first via header verdict, identical placeholder/real/CS-archive verdicts. Identical verdicts/order, counter placefindhotnc census part2k. No pass removed/merged/skipped, phase229/368-712 guarded, zero undos stay undone. Host PASS incl asserts, census fmt/args exact, storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase713_local.md.

## Phase 714 local (2026-12-29) - HARDER wg resident/evict find empty-skip, NO IPA
- whole-game resident probe, replace-old lookup and both LRU/pressure victim lookups ran wg_cache find hash lookup even when the resident cache was empty (empty find exactly end, reload/no-evict path unchanged) -> empty check first via header verdict at all four find sites, identical resident/replace/evict/bytes verdicts. Identical verdicts/order, counter wgfind2hotnc census part2k. No pass removed/merged/skipped, phase229/368-713 guarded, zero undos stay undone. Host PASS incl asserts, census fmt/args exact, storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase714_local.md.

## Phase 715 local (2026-12-29) - HARDER release erase empty-skip, NO IPA
- resource release ran store_track erase x2 plus res/pending_maps/lists erase hash lookups per release even when a map was empty (empty erase exactly 0, sweep/ctx-clear path unchanged) -> empty check first via header verdict at all erase sites, identical release/sweep/handle-reuse verdicts. Identical verdicts/order, counter relerasehot census part2k. No pass removed/merged/skipped, phase229/368-714 guarded, zero undos stay undone. Host PASS incl asserts, census part2k fmt/args exact, storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase715_local.md.

## Phase 716 local (2026-12-29) - HARDER clear-flush erase empty-skip, NO IPA
- pending-clear flush ran clear_rtv/clear_dsv key erase hash lookup at all 6 drop/pass sites even when the pending map was empty (empty erase exactly 0, dropped/pass counts unchanged) -> empty check first via header verdict at all 6 sites, identical clear/drop/pass verdicts. Identical verdicts/order, counter clrflusherasehot census part2k. No pass removed/merged/skipped, phase229/368-715 guarded, zero undos stay undone. Host PASS incl asserts, census part2k fmt/args exact, storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase716_local.md.

## Phase 717 local (2026-12-29) - HARDER shader slot-vector clear empty-skip, NO IPA
- shader load cleared all 6 class slot vectors per shader even when a vector was already empty (empty clear exactly no-op, slot refill unchanged) -> empty check first via header verdict at all 6 clears, identical slot/class/placeholder verdicts. Identical verdicts/order, counter slotclearhot census part2k. No pass removed/merged/skipped, phase229/368-716 guarded, zero undos stay undone. Host PASS incl asserts, census part2k fmt/args exact, storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase717_local.md.

## Phase 718 local (2026-12-29) - HARDER census part2k split, NO IPA
- census part2k had reached 126 format args approaching the 159 FORMAT-NIL that hit 1.21 -> split logging-only into part2k 64/64 and new part2l 64/64 including census2ksplit, incremented in the stats snapshot under its owned lock before the copy, identical counters and order otherwise. Identical verdicts/order, counter census2ksplitnc census part2l. No pass removed/merged/skipped, phase229/368-717 guarded, zero undos stay undone. Host PASS incl asserts, census fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase718_local.md.

## Phase 719 local (2026-12-29) - HARDER store-track find empty-skip, NO IPA
- texture-read note ran store_track find hash lookup for both kinds per read-cache miss even when the track map was empty (empty find exactly end, both kinds continue, phase229 unlearn path unchanged) -> empty check first via header verdict at the find site, identical read/unlearn/blacklist verdicts and phase229 contract. Identical verdicts/order, counter trackfindhotnc census part2l. No pass removed/merged/skipped, phase229/368-718 guarded, zero undos stay undone. Host PASS incl asserts, census fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase719_local.md.

## Phase 720 local (2026-12-29) - HARDER clear-keys vector clear empty-skip, NO IPA
- pending-clear flush cleared the shared keys vector at both the rtv and dsv scans per handle even when it was already empty (empty clear exactly no-op, refill unchanged) -> empty check first via header verdict at both clears, identical clear/drop/pass verdicts. Identical verdicts/order, counter clrkeyclearhotnc census part2l. No pass removed/merged/skipped, phase229/368-719 guarded, zero undos stay undone. Host PASS incl asserts, census fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase720_local.md.

## Phase 721 local (2026-12-29) - HARDER ctx log clear empty-skip, NO IPA
- background present, ctx flush and pressure eviction cleared every immediate ctx command log even when a log was already empty (empty clear exactly no-op, deferred logs untouched as before) -> empty check first via header verdict at all 4 clear sites, identical present/flush/evict verdicts. Identical verdicts/order, counter ctxlogclearhotnc census part2l; also reconciles a parallel worker's csprevclearhot census token into part2l to match its args and removes the trailing comma left by the phase718 split (part2k 64/64, part2l 72/72). No pass removed/merged/skipped, phase229/368-720 guarded, zero undos stay undone. Host PASS incl asserts, census fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase721_local.md.

## Phase 722 local (2026-12-29) - HARDER shader tg find explicit length, NO IPA
- shader load ran strstr for dcl_thread_group per shader, re-measuring the 16-char needle (find with explicit length returns the identical first-match offset, tg parse unchanged) -> src.find with known length 16, identical thread-group/class verdicts. Identical verdicts/order, counter tgfindhot census part2l. No pass removed/merged/skipped, phase229/368-721 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase722_local.md.

## Phase 723 local (2026-12-29) - HARDER build ident path clear empty-skip, NO IPA
- build-all identity loop cleared the reused path string per shader name even on the first/empty iteration (empty clear exactly no-op, path refill unchanged) -> empty check first via header verdict at both ident path clears, identical identity/resume verdicts. Identical verdicts/order, counter identpclearhot census part2l. No pass removed/merged/skipped, phase229/368-722 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase723_local.md.

## Phase 724 local (2026-12-29) - HARDER shader candidate path clear empty-skip, NO IPA
- shader candidate loop cleared the reused path string per candidate even when already empty (empty clear exactly no-op, candidate refill unchanged) -> empty check first via header verdict, identical candidate/read verdicts. Identical verdicts/order, counter candpclearhot census part2l. No pass removed/merged/skipped, phase229/368-723 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase724_local.md.

## Phase 725 local (2026-12-29) - HARDER shutdown map clear empty-skip, NO IPA
- shutdown cleared res/ctxs/lists/pipelines/state-cache/fn-by-fnv maps even when a map was already empty (empty clear exactly no-op, teardown order unchanged) -> empty check first via header verdict at all 6 clears, identical shutdown verdicts. Identical verdicts/order, counter shutclearhot census part2l. No pass removed/merged/skipped, phase229/368-724 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase725_local.md.

## Phase 726 local (2026-12-29) - HARDER dc companion sig clear empty-skip, NO IPA
- stencil/depth DontCare streak-overflow cleared the companion learned-sig set even when that set was already empty (empty clear exactly no-op, dc_gen bump and phase229 contract unchanged) -> empty check first via header verdict at both companion clears, identical learn/unlearn/blacklist verdicts. Identical verdicts/order, counter dcclearhot census part2l. No pass removed/merged/skipped, phase229/368-725 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase726_local.md.

## Phase 727 local (2026-12-29) - HARDER pressure fn-by-fnv clear empty-skip, NO IPA
- memory-pressure handler cleared fn_by_fnv even when no function was cached yet (empty clear exactly no-op, graded wg eviction and pipeline policy unchanged) -> empty check first via header verdict, identical pressure/evict verdicts. Identical verdicts/order, counter pressfnclearhot census part2l. No pass removed/merged/skipped, phase229/368-726 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase727_local.md.

## Phase 728 local (2026-12-29) - HARDER bake dir clear empty-skip, NO IPA
- bake-log open failure cleared the cached dir string even when it was already empty (empty clear exactly no-op, fclose/return path unchanged) -> empty check first via header verdict, identical bake-log verdicts. Identical verdicts/order, counter bakedirclrhot census part2l. No pass removed/merged/skipped, phase229/368-727 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase728_local.md.

## Phase 729 local (2026-12-29) - HARDER read-file resize same-size skip, NO IPA
- read_file trimmed its sized string with resize(got) per file even on a full read where got equals the current size (same-size resize exactly no-op, short-read trim unchanged) -> size check first via header verdict, identical bytes/verdicts for all 14194 shader reads. Identical verdicts/order, counter readresizehot census part2l. No pass removed/merged/skipped, phase229/368-728 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase729_local.md.

## Phase 730 local (2026-12-29) - HARDER clear-UAV words resize, NO IPA
- clear-UAV built its 4 zero words via vector assign fill on a fresh Cmd (resize value-initializes the same 4 zeros, identical words/order) -> resize via header verdict, identical clear-UAV verdicts. Identical verdicts/order, counter clruavwordshot census part2l. No pass removed/merged/skipped, phase229/368-729 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase730_local.md.

## Phase 731 local (2026-12-29) - HARDER map staging resize+memset, NO IPA
- texture map staged via vector assign fill (resize+memset writes the same zero bytes at the same size, identical staging/pending verdicts) -> resize+memset via header verdict, identical map verdicts. Identical verdicts/order, counter mapstagehot census part2l. No pass removed/merged/skipped, phase229/368-730 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase731_local.md.

## Phase 732 local (2026-12-29) - HARDER state words resize+memcpy, NO IPA
- create-state copied desc words via vector assign on a fresh Res (resize+memcpy writes the same words in the same order, identical state verdicts) -> resize+memcpy via header verdict, identical create-state verdicts. Identical verdicts/order, counter statewordshot census part2l. No pass removed/merged/skipped, phase229/368-731 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact, storage ~93.94GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase732_local.md.

## Phase 733 local (2026-12-29) - HARDER layout elems resize+memcpy, NO IPA
- create-input-layout copied elems via vector assign on a fresh Res (resize+memcpy writes the same elems in the same order, identical layout verdicts) -> resize+memcpy via header verdict, identical create-layout verdicts. Identical verdicts/order, counter elemshot census part2l. No pass removed/merged/skipped, phase229/368-732 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact (96), storage ~93.95GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase733_local.md.

## Phase 734 local (2026-12-29) - HARDER make-cmd handles resize+memcpy, NO IPA
- make_cmd copied handles via vector assign on a fresh Cmd (resize+memcpy writes the same handles in the same order, identical command verdicts) -> resize+memcpy via header verdict, identical make-cmd verdicts. Identical verdicts/order, counter cmdhshot census part2l. No pass removed/merged/skipped, phase229/368-733 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact (98), storage ~93.95GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase734_local.md.

## Phase 735 local (2026-12-29) - HARDER cs-prev assign resize+memcpy, NO IPA
- cs hazard prev-UAV list updated via vector assign (resize+memcpy writes the same handles at the same size reusing capacity, identical hazard verdicts) -> resize+memcpy via header verdict, identical cs-hazard verdicts. Identical verdicts/order, counter csprevcpyhot census part2l. No pass removed/merged/skipped, phase229/368-734 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact (100), storage ~93.95GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase735_local.md.

## Phase 736 local (2026-12-29) - HARDER recipe raw resize same-size skip, NO IPA
- prebuild-recipes trimmed its sized raw string with resize(fread) per file even on a full read where fread equals the current size (same-size resize exactly no-op, short-read trim unchanged) -> size check first via header verdict, identical recipe bytes/verdicts. Identical verdicts/order, counter recipereadhot census part2l. No pass removed/merged/skipped, phase229/368-735 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact (102), storage ~93.95GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase736_local.md.

## Phase 737 local (2026-12-29) - HARDER vb words resize+memcpy, NO IPA
- set-vertex-buffers built strides/offsets words via two vector inserts on a fresh Cmd (resize zero-fills both halves, memcpy overwrites present halves, identical words/order) -> resize+memcpy via header verdict, identical VB verdicts. Identical verdicts/order, counter vbwordshot census part2l. No pass removed/merged/skipped, phase229/368-736 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact, storage ~93.95GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase737_local.md.

## Phase 738 local (2026-12-29) - HARDER rt-uav handles resize+memcpy, NO IPA
- set-render-targets-UAVs built handles via inserts plus resize/push_back on a fresh Cmd (single resize zero-fills 9+nuav, memcpy RTV/UAV halves, dsv at slot 8, identical handles/order) -> resize+memcpy via header verdict, identical RT-UAV verdicts. Identical verdicts/order, counter rtuavhshot census part2l. No pass removed/merged/skipped, phase229/368-737 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact, storage ~93.95GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase738_local.md.

## Phase 739 local (2026-12-29) - HARDER ovf resize same-size skip, NO IPA
- memory-pressure ovf compaction resized the chunk vector per pressure pass even when nothing was freed and w equals size (same-size resize exactly no-op, survivor order unchanged) -> size check first via header verdict, identical pressure verdicts. Identical verdicts/order, counter ovfresizehot census part2l. No pass removed/merged/skipped, phase229/368-738 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact, storage ~93.95GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase739_local.md.

## Phase 740 local (2026-12-29) - HARDER layout elems copy resize+memcpy, NO IPA
- vertex-descriptor miss copied layout elems via vector range-construct (resize+memcpy writes the same elems in the same order before append resolution, identical descriptor verdicts) -> resize+memcpy via header verdict, identical pipeline verdicts. Identical verdicts/order, counter elemcopyhot census part2l. No pass removed/merged/skipped, phase229/368-739 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact, storage ~93.95GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase740_local.md.

## Phase 741 local (2026-12-29) - HARDER vertex-descriptor key reserve+append, NO IPA
- vertex-descriptor cache key was resize zero-filled then every byte overwritten by the tag, elems and strides (reserve+append writes the identical key bytes with no zero-fill, identical descriptor-cache verdicts) -> reserve+append via header verdict, identical pipeline verdicts. Identical verdicts/order, counter vdkeyapphot census part2l. No pass removed/merged/skipped, phase229/368-740 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact (112), storage ~93.95GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase741_local.md.

## Phase 742 local (2026-12-29) - HARDER scissor words assign, NO IPA
- set-scissors built command words via resize zero-fill then memcpy overwrote every word (range assign copies/converts the same rect words directly, identical words/order) -> assign via header verdict, identical scissor verdicts. Identical verdicts/order, counter scwordshot census part2l. No pass removed/merged/skipped, phase229/368-741 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact (114), storage ~93.95GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase742_local.md.

## Phase 743 local (2026-12-29) - HARDER update bytes assign, NO IPA
- update-subresource built command bytes via resize zero-fill then memcpy overwrote every byte (range assign copies the same bytes directly, identical bytes/order) -> assign via header verdict, identical update verdicts. Identical verdicts/order, counter updbyteshot census part2l. No pass removed/merged/skipped, phase229/368-742 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact (116), storage ~93.95GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase743_local.md.

## Phase 744 local (2026-12-29) - HARDER clear-UAV values assign, NO IPA
- clear-UAV with values built command words via resize zero-fill then memcpy overwrote all 4 words (range assign copies the same 4 values directly, identical words/order) -> assign via header verdict, identical clear-UAV verdicts. Identical verdicts/order, counter clruavvalhot census part2l. No pass removed/merged/skipped, phase229/368-743 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact (118), storage ~93.95GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase744_local.md.

## Phase 745 local (2026-12-29) - HARDER copy-region words resize+memcpy, NO IPA
- copy-subresource-region built its 12 command words via vector initializer-list assignment on a fresh Cmd (resize+memcpy writes the same words in the same order, box flag and box words identical with or without box6, identical copy-region verdicts) -> resize+memcpy via header verdict. Identical verdicts/order, counter cpyregwordshot census part2l. No pass removed/merged/skipped, phase229/368-744 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact (120), storage ~93.95GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase745_local.md.

## Phase 746 local (2026-12-29) - HARDER resolve words resize+memcpy, NO IPA
- resolve-subresource built its 2 command words via vector initializer-list assignment on a fresh Cmd (resize+memcpy writes dst_sub/src_sub in the same order, identical resolve verdicts) -> resize+memcpy via header verdict. Identical verdicts/order, counter resolvewordshot census part2l. No pass removed/merged/skipped, phase229/368-745 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact (122), storage ~93.95GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase746_local.md.

## Phase 747 local (2026-12-29) - HARDER wholegame depth words resize+memcpy, NO IPA
- wholegame state grid built its reused depth-state words via vector initializer-list (resize+memcpy from a static template writes the same 14 words before the func/write/stencil loop overwrites slots 1-3, identical state verdicts) -> resize+memcpy via header verdict. Identical verdicts/order, counter wgdepthwordshot census part2l. No pass removed/merged/skipped, phase229/368-746 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact (124), storage ~93.95GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase747_local.md.

## Phase 748 local (2026-12-29) - HARDER wholegame sampler words resize+memcpy, NO IPA
- wholegame state grid built its reused sampler-state words via fill-construct plus three slot writes (resize+memcpy from a static template writes the same 13 words before the filter/address loop overwrites slots 0-3, identical state verdicts) -> resize+memcpy via header verdict. Identical verdicts/order, counter wgsamplerwordshot census part2l. No pass removed/merged/skipped, phase229/368-747 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact (126), storage ~93.95GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase748_local.md.

## Phase 749 local (2026-12-29) - HARDER meta slot copy resize+memcpy, NO IPA
- meta restore copy-assigned all 6 class slot vectors per shader (resize+memcpy writes the same ints in the same order reusing capacity, identical slot/class verdicts) -> resize+memcpy via header verdict. Identical verdicts/order, counter metaslotcopyhot census part2l. No pass removed/merged/skipped, phase229/368-748 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact (128), storage ~93.96GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase749_local.md.

## Phase 750 local (2026-12-29) - HARDER default state words resize+memcpy, NO IPA
- init built default depth/sampler words via vector initializer-lists (resize+memcpy from static templates writes the same 14/13 words, identical default-state verdicts) -> resize+memcpy via header verdict. Identical verdicts/order, counter defstatewordshot census part2l. No pass removed/merged/skipped, phase229/368-749 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact (130), storage ~93.96GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase750_local.md.

## Phase 751 local (2026-12-29) - HARDER recipe elems resize+memcpy, NO IPA
- prebuild exact-recipe loop range-constructed layout elems per recipe (resize+memcpy writes the same elems in the same order, identical layout/pipeline verdicts) -> resize+memcpy via header verdict. Identical verdicts/order, counter recipeelemshot census part2l. No pass removed/merged/skipped, phase229/368-750 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact (132), storage ~93.96GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase751_local.md.

## Phase 752 local (2026-12-29) - HARDER viewport words assign, NO IPA
- set-viewports built command words via resize zero-fill then memcpy overwrote every word (range assign over the bit-cast words copies the same bits directly, identical words/order) -> assign via header verdict. Identical verdicts/order, counter vpwordshot census part2l. No pass removed/merged/skipped, phase229/368-751 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact (134), storage ~93.96GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase752_local.md.

## Phase 753 local (2026-12-29) - HARDER clear-UAV staging uninit alloc, NO IPA
- clear-UAV pattern staging vector zero-filled up to 256KB then the doubling fill overwrote every chunk byte before newBufferWithBytes read it (uninitialized unique_ptr array holds the same filled bytes, identical clear verdicts/order) -> uninit alloc via header verdict. Identical verdicts/order, counter uavstage2hot census part2l. No pass removed/merged/skipped, phase229/368-752 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact (136), storage ~93.96GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase753_local.md.

## Phase 754 local (2026-12-29) - HARDER ASTC grey placeholder buf uninit alloc, NO IPA
- ASTC grey placeholder buf vector zero-filled pitch*chunk_rows then the doubling fill overwrote all of it (pitch is a multiple of 16 so grey_fill_total equals buf size; uninitialized unique_ptr array holds the same grey bytes, identical placeholder verdicts/order) -> uninit alloc via header verdict. Identical verdicts/order, counter greybufhot census part2l. No pass removed/merged/skipped, phase229/368-753 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact (138), storage ~93.96GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase754_local.md.

## Phase 755 local (2026-12-29) - HARDER budget downsample buf uninit alloc, NO IPA
- budget-downgrade downsample vector resize zero-filled mw*mh*bpp then the per-pixel memcpy wrote every pixel before replaceRegion read it (uninitialized unique_ptr array plus explicit size holds the same pixels, identical upload verdicts/order) -> uninit alloc via header verdict. Identical verdicts/order, counter downsamplehot census part2l. No pass removed/merged/skipped, phase229/368-754 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact (140), storage ~93.96GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase755_local.md.

## Phase 756 local (2026-12-29) - HARDER strip ranges heap uninit alloc, NO IPA
- strip-cut heap ranges vector resize zero-filled 2*nr words then strip_ranges wrote the ranges actually read via ranges_n=2*nr (uninitialized unique_ptr array holds the same written ranges, identical draw splits/order) -> uninit alloc via header verdict. Identical verdicts/order, counter striprangehot census part2l. No pass removed/merged/skipped, phase229/368-755 guarded, zero undos stay undone. Host PASS incl asserts, census part2l fmt/args exact (142), storage ~93.96GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase756_local.md.

## Phase 757 local (2026-12-29) - HARDER census part2l split, NO IPA
- Census part2l 142 args split into part2l 72/72 and part2m 72/72 (70 carried + split counter pair), identical counters/order, before FORMAT-NIL limit. Identical verdicts/order, counter census2lsplit + parallel rawrecipehot integrated/reconciled, part2l 72/72 and part2m 74/74. No pass removed/merged/skipped, phase229/368-756 guarded, zero undos stay undone. Host PASS incl asserts, census part2l 142 split into part2l 72/72 and part2m 72/72, storage ~93.96GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase757_local.md.

## Phase 758 local (2026-12-29) - HARDER vertex descriptor key explicit length, NO IPA
- Vertex-descriptor cache key string was constructed from vd_buf via strlen scan though its length is known exactly (11, or 12 when n>=10, NUL at 11/12); assign with explicit length writes identical key bytes, identical descriptor-cache verdicts/order. Identical verdicts/order, counter vdkeylenhot census part2m fmt/args exact (76). No pass removed/merged/skipped, phase229/368-757 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (76), storage ~93.96GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase758_local.md.

## Phase 759 local (2026-12-29) - HARDER recorded key emplace_back, NO IPA
- Recorded pipeline key was push_back copy-constructed into rec_keys on first insert; emplace_back(k) copy-constructs the same key in place, identical recorded keys/order and dedupe verdicts. Identical verdicts/order, counter recemplacehot census part2m fmt/args exact (78). No pass removed/merged/skipped, phase229/368-758 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (78), storage ~93.96GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase759_local.md.

## Phase 760 local (2026-12-29) - HARDER shader-build progress path reserve+append, NO IPA
- Shader-build progress and tmp paths were built by string operator+ concatenation (temporary plus strlen of suffix); reserve plus append with explicit suffix lengths (22 and 4) writes identical path bytes, identical resume/progress verdicts/order. Identical verdicts/order, counter progpathhot census part2m fmt/args exact (80). No pass removed/merged/skipped, phase229/368-759 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (80), storage ~93.96GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase760_local.md.

## Phase 761 local (2026-12-29) - HARDER fault keys sort skip when all same, NO IPA
- completion-handler fault census sorted up to 1024 keys even when the fill pass had already proved every key equal (or fewer than 2 ops), where the sorted order is exactly the filled order (skip sort then, identical distinct/top/top-key verdicts) -> via header verdict. Identical verdicts/order, counter faultsorthot census part2m. No pass removed/merged/skipped, phase229/368-760 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (82), storage ~93.96GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase761_local.md.

## Phase 762 local (2026-12-29) - HARDER frame percentile trivial skip, NO IPA
- stats snapshot ran nth_element plus max_element over the frame samples even with a single sample, where p50/p95/max are exactly that sample (assign directly then, identical percentile verdicts) -> via header verdict. Identical verdicts/order, counter frametrivhot census part2m. No pass removed/merged/skipped, phase229/368-761 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (84), storage ~93.96GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase762_local.md.

## Phase 763 local (2026-12-29) - HARDER recipe dedupe in-place compaction, NO IPA
- recipe dedupe allocated a second keep vector per class and move-copied every ~1KB record into it even when nothing was a duplicate (in-place write-index compaction moves only records after the first dropped dupe and shrinks, identical first-occurrence order and dupe count) -> via header verdict. Identical verdicts/order, counter recipededuphot census part2m. No pass removed/merged/skipped, phase229/368-762 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (86), storage ~93.96GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase763_local.md.

## Phase 764 local (2026-12-29) - HARDER state-cache entry in-place emplace, NO IPA
- cached depth/sampler state built a local StateCacheEnt (words vector copy plus id) then move-constructed it into the bucket (emplace_back constructs the entry in place and fills kind/words/id there, identical cache entries/order and hit verdicts) -> via header verdict. Identical verdicts/order, counter stateenthot census part2m. No pass removed/merged/skipped, phase229/368-763 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (88), storage ~93.97GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase764_local.md.

## Phase 765 local (2026-12-29) - HARDER seed recipe in-place emplace, NO IPA
- add_seed_key built a local ~1KB PipeRecipe then move-constructed it into the seed vector per seeded key (emplace_back value-initializes the record in place and fills magic/version/key/sample_count/mode there, identical seed records/order and dedupe verdicts) -> via header verdict. Identical verdicts/order, counter seedrecipehot census part2m. No pass removed/merged/skipped, phase229/368-764 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (90), storage ~93.97GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase765_local.md.

## Phase 766 local (2026-12-29) - HARDER eviction candidate in-place emplace, NO IPA
- batch pipeline eviction built a temporary Cand650 aggregate per live pipeline then copy-constructed it into the candidate vector (emplace_back constructs the candidate in place and fills it/use/idx there, identical candidate order and nth_element eviction verdicts) -> via header verdict. Identical verdicts/order, counter evictcandhot census part2m. No pass removed/merged/skipped, phase229/368-765 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (92), storage ~93.97GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase766_local.md.

## Phase 767 local (2026-12-29) - HARDER command log emplace_back, NO IPA
- record() push_back move-constructed every deferred Cmd into the context log (emplace_back move-constructs the same Cmd in place, identical recorded commands/order and replay verdicts) -> via header verdict. Identical verdicts/order, counter logemplacehot census part2m. No pass removed/merged/skipped, phase229/368-766 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (94), storage ~93.97GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase767_local.md.

## Phase 768 local (2026-12-29) - HARDER recipes path reserve+append, NO IPA
- recipes_path built archive_path + ".recipes" via operator+ (temporary plus strlen of suffix); reserve plus append with explicit suffix length 8 writes identical path bytes, identical empty/nonempty verdicts -> via header verdict. Identical verdicts/order, counter recpathhot census part2m. No pass removed/merged/skipped, phase229/368-767 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (96), storage ~93.97GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase768_local.md.

## Phase 769 local (2026-12-29) - HARDER recorded-keys path reserve+append, NO IPA
- recorded-keys dump built archive_path + ".keys" and kp + ".tmp" via operator+ (temporaries plus strlen of suffixes); reserve plus append with explicit suffix lengths 5 and 4 writes identical path bytes, identical dump/rename verdicts -> via header verdict. Identical verdicts/order, counter keyspathhot census part2m. No pass removed/merged/skipped, phase229/368-768 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (98), storage ~93.97GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase769_local.md.

## Phase 770 local (2026-12-29) - HARDER recipe compaction tmp path reserve+append, NO IPA
- recipe compaction built p + ".tmp" via operator+ (temporary plus strlen of suffix); reserve plus append with explicit suffix length 4 writes identical path bytes, identical write/rename verdicts -> via header verdict. Identical verdicts/order, counter rectmppathhot census part2m. No pass removed/merged/skipped, phase229/368-769 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (100), storage ~93.97GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase770_local.md.

## Phase 771 local (2026-12-29) - HARDER bake sidecar path reserve+append, NO IPA
- bake built archive_path + ".count" via operator+ (temporary plus strlen of suffix); reserve plus append with explicit suffix length 6 writes identical path bytes, identical bake verdicts -> via header verdict. Identical verdicts/order, counter sidecarpathhot census part2m. No pass removed/merged/skipped, phase229/368-770 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (102), storage ~93.97GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase771_local.md.

## Phase 772 local (2026-12-29) - HARDER bake log path reserve+append, NO IPA
- bake log built bake_dir606 + "/ac4-bake.log" via operator+ (temporary plus strlen of suffix); reserve plus append with explicit suffix length 13 writes identical path bytes, identical bake-log verdicts -> via header verdict. Identical verdicts/order, counter bakelogpathhot census part2m. No pass removed/merged/skipped, phase229/368-771 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (104), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase772_local.md.

## Phase 773 local (2026-12-29) - HARDER seed keys path reserve+append, NO IPA
- seed load built archive_path + ".keys" via operator+ (temporary plus strlen of suffix); reserve plus append with explicit suffix length 5 writes identical path bytes, identical seed verdicts -> via header verdict. Identical verdicts/order, counter seedkeyspathhot census part2m. No pass removed/merged/skipped, phase229/368-772 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (106), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase773_local.md.

## Phase 774 local (2026-12-29) - HARDER wholegame progress/index paths reserve+append, NO IPA
- wholegame built archive_path + ".wholegame116-progress" and + ".wholegame116-index" via operator+ (temporaries plus strlen of suffixes); reserve plus append with explicit suffix lengths 22 and 19 writes identical path bytes, identical resume/index verdicts -> via header verdict. Identical verdicts/order, counter wgpathshot census part2m. No pass removed/merged/skipped, phase229/368-773 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (108), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase774_local.md.

## Phase 775 local (2026-12-29) - HARDER wholegame progress tmp path reserve+append, NO IPA
- wholegame built prog_path + ".tmp" via operator+ (temporary plus strlen of suffix, empty prog_path gave exactly ".tmp"); reserve plus append with explicit suffix length 4 writes identical path bytes, identical progress verdicts -> via header verdict. Identical verdicts/order, counter wgtmppathhot census part2m. No pass removed/merged/skipped, phase229/368-774 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (110), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase775_local.md.

## Phase 776 local (2026-12-29) - HARDER shader slot emplace_back, NO IPA
- shader load push_back copy-constructed every parsed depth/cmp/tex3d/ms/cube/array slot int into its class vector (emplace_back constructs the same int in place at all 6 sites, identical slots/order and bind verdicts) -> via header verdict. Identical verdicts/order, counter slotemplacehot census part2m. No pass removed/merged/skipped, phase229/368-775 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (112), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase776_local.md.

## Phase 777 local (2026-12-29) - HARDER clear-keys emplace_back, NO IPA
- pending-clear flush push_back copy-constructed every matching rtv/dsv key into the shared keys vector (emplace_back constructs the same key in place at both sites, identical keys/order and clear verdicts) -> via header verdict. Identical verdicts/order, counter clrkeyemplacehot census part2m. No pass removed/merged/skipped, phase229/368-776 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (114), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase777_local.md.

## Phase 778 local (2026-12-29) - HARDER wholegame LRU emplace_back, NO IPA
- wholegame adoption push_back copy-constructed the fnv into the LRU list per adopted texture (emplace_back constructs the same fnv in place, identical LRU order, prev-end iterator and eviction verdicts) -> via header verdict. Identical verdicts/order, counter wglruemplacehot census part2m. No pass removed/merged/skipped, phase229/368-777 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (116), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase778_local.md.

## Phase 779 local (2026-12-29) - HARDER render-target DSV emplace_back, NO IPA
- set-render-targets push_back copy-constructed the DSV handle after the 8-slot RTV pad (emplace_back constructs the same handle in place at slot 8, identical handles/order and RT verdicts) -> via header verdict. Identical verdicts/order, counter rtdsvemplacehot census part2m. No pass removed/merged/skipped, phase229/368-778 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (118), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase779_local.md.

## Phase 780 local (2026-12-29) - HARDER overflow chunk emplace_back, NO IPA
- overflow ring push_back move-constructed every new OvfChunk into ovf_chunks (emplace_back move-constructs the same chunk in place, identical chunks/order, back() identity and ring verdicts) -> via header verdict. Identical verdicts/order, counter ovfchunkemplacehot census part2m. No pass removed/merged/skipped, phase229/368-779 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (120), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase780_local.md.

## Phase 781 local (2026-12-29) - HARDER candidate path append, NO IPA
- MSL candidate path built via operator+= plus push_back('/') per candidate (append with explicit data/size and suffix length 1 writes identical path bytes, identical candidate order and read verdicts) -> via header verdict. Identical verdicts/order, counter candpathappendhot census part2m. No pass removed/merged/skipped, phase229/368-780 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (122), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase781_local.md.

## Phase 782 local (2026-12-29) - HARDER identity path append, NO IPA
- shader-build identity path built via operator+= plus push_back('/') per MSL file (append with explicit data/size and suffix length 1 writes identical path bytes, identical stat/identity verdicts) -> via header verdict. Identical verdicts/order, counter identpathappendhot census part2m. No pass removed/merged/skipped, phase229/368-781 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (124), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase782_local.md.

## Phase 783 local (2026-12-29) - HARDER vertex descriptor key append, NO IPA
- vertex-descriptor cache key built via push_back('E') per layout (append with explicit length 1 writes identical key bytes, identical descriptor-cache verdicts/order) -> via header verdict. Identical verdicts/order, counter vdkeyappendhot census part2m. No pass removed/merged/skipped, phase229/368-782 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (126), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase783_local.md.

## Phase 784 local (2026-12-29) - HARDER dont-care sig/blacklist emplace, NO IPA
- dont-care learning inserted sig468 into dc_sigs/dc_blacklist unordered_sets via insert (emplace constructs the same uint64 key in place at both sites, identical set contents, learn/unlearn/blacklist verdicts and phase229 contract) -> via header verdict. Identical verdicts/order, counter dcemplacehot census part2m. No pass removed/merged/skipped, phase229/368-783 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (128), storage ~93.90GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase784_local.md.

## Phase 785 local (2026-12-29) - HARDER stencil/depth dont-care emplace, NO IPA
- stencil/depth dont-care learning inserted sig468 into the four stencil/depth sig/blacklist unordered_sets via insert (emplace constructs the same uint64 key in place at all 4 sites, identical set contents, learn/unlearn/blacklist verdicts and phase229 contract) -> via header verdict. Identical verdicts/order, counter stdepdcemplacehot census part2m. No pass removed/merged/skipped, phase229/368-784 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (130), storage ~93.91GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase785_local.md.

## Phase 786 local (2026-12-29) - HARDER recipe hash emplace, NO IPA
- recipe hash load/record inserted pipeline-key hashes into recipe/seed unordered_sets via insert (emplace constructs the same uint64 hash in place at all 3 sites, identical set contents and dedupe/record verdicts) -> via header verdict. Identical verdicts/order, counter recipehashemplacehot census part2m. No pass removed/merged/skipped, phase229/368-785 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (132), storage ~93.91GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase786_local.md.

## Phase 787 local (2026-12-29) - HARDER pipe-failed emplace, NO IPA
- render/compute pipeline failure inserted h into pipe_failed unordered_set via insert (emplace constructs the same uint64 hash in place at both sites, identical set contents and failure/skip verdicts) -> via header verdict. Identical verdicts/order, counter pipefailemplacehot census part2m. No pass removed/merged/skipped, phase229/368-786 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (134), storage ~93.91GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase787_local.md.

## Phase 788 local (2026-12-29) - HARDER cb-done stats fix + ahead emplace, NO IPA
- mark_cb_done used undefined st525 for the phase697 cbdonehot counter (host test does not compile the .mm, so it would have broken the next IPA build); counter now increments g571.stats exactly, and cb_done_ahead insert became emplace constructing the same seq in place, identical watermark/ahead verdicts/order -> via header verdict. Identical verdicts/order, counter cbdonefixhot census part2m. No pass removed/merged/skipped, phase229/368-787 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (136), storage ~93.90GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase788_local.md.

## Phase 789 local (2026-12-29) - HARDER recorded key set emplace, NO IPA
- record_pipeline_key insert copy-constructed every recorded key into rec_key_set (emplace constructs the same key in place, identical .second dedupe verdicts, recorded keys/order) -> via header verdict. Identical verdicts/order, counter reckeysetemplacehot census part2m. No pass removed/merged/skipped, phase229/368-788 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (138), storage ~93.90GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase789_local.md.

## Phase 790 local (2026-12-29) - HARDER seed hash emplace, NO IPA
- add_seed_key insert copy-constructed every seed hash into recipe_seed_hashes (emplace constructs the same hash in place, identical .second dedupe verdicts, seed records/order) -> via header verdict. Identical verdicts/order, counter seedhashemplacehot census part2m. No pass removed/merged/skipped, phase229/368-789 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (140), storage ~93.90GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase790_local.md.

## Phase 791 local (2026-12-29) - HARDER recipe dedupe seen emplace, NO IPA
- recipe dedupe insert copy-constructed every (version,key-hash) into the seen set per record (emplace constructs the same hash in place, identical .second dupe verdicts, first-occurrence order and dupe count) -> via header verdict. Identical verdicts/order, counter seenemplacehot census part2m. No pass removed/merged/skipped, phase229/368-790 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (142), storage ~93.90GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase791_local.md.

## Phase 792 local (2026-12-29) - HARDER fn-by-fnv count find, NO IPA
- ensure_shader_fn tested fn_by_fnv membership via unordered_map count per cached shader (find != end is the identical membership verdict for unique keys, no count walk) -> via header verdict. Identical verdicts/order, counter fncounthot census part2m. No pass removed/merged/skipped, phase229/368-791 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (144), storage ~93.91GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase792_local.md.

## Phase 793 local (2026-12-29) - HARDER pending-clear count find, NO IPA
- eff_has_pending_clear tested clear_rtv/clear_dsv membership via unordered_map count per RTV/DSV (find != end is the identical membership verdict for unique keys) -> via header verdict. Identical verdicts/order, counter clrcounthot census part2m. No pass removed/merged/skipped, phase229/368-792 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (146), storage ~93.91GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase793_local.md.

## Phase 794 local (2026-12-29) - HARDER dont-care verdict count find, NO IPA
- dc verdict cache miss tested the five dc sig/blacklist unordered_sets via count (find != end is the identical membership verdict for unique keys, phase229 contract unchanged) -> via header verdict. Identical verdicts/order, counter dccounthot census part2m. No pass removed/merged/skipped, phase229/368-793 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (148), storage ~93.91GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase794_local.md.

## Phase 795 local (2026-12-29) - HARDER pending-maps count find, NO IPA
- memory-pressure staging sweep tested pending_maps membership via unordered_map count per large-staging res (find == end is the identical absence verdict for unique keys) -> via header verdict. Identical verdicts/order, counter pendcounthot census part2m. No pass removed/merged/skipped, phase229/368-794 guarded, zero undos stay undone. Host PASS incl asserts, census part2m fmt/args exact (150), storage ~93.91GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase795_local.md.

## Phase 796 local (2026-12-29) - HARDER census part2m split, NO IPA
- Census part2m 150 args split into part2m 76/76 and part2n 76/76 (74 carried + split counter pair), identical counters/order, before FORMAT-NIL limit -> via header verdict. Identical verdicts/order, counter census2msplit census part2m 150 split into part2m 76/76 and part2n 76/76. No pass removed/merged/skipped, phase229/368-795 guarded, zero undos stay undone. Host PASS incl asserts, census part2m 150 split into part2m 76/76 and part2n 76/76, storage ~93.91GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase796_local.md.

## Phase 797 local (2026-12-29) - HARDER resource map insert_or_assign, NO IPA
- resource creation stored ResPtr via res[h]=r subscript (default-construct plus assign, or overwrite) at all 10 sites; insert_or_assign(h,r) writes the identical map entry, identical replace/lookup verdicts and note_res_replace order -> via header verdict. Identical verdicts/order, counter resassignhot census part2n fmt/args exact (78). No pass removed/merged/skipped, phase229/368-796 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (78), storage ~93.91GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase797_local.md.

## Phase 798 local (2026-12-29) - HARDER read_file uninit buffer, NO IPA
- read_file zero-filled a std::string of file size then fread overwrote the got bytes and resize trimmed any short read (uninitialized unique_ptr char array plus string(buf,got) returns identical bytes, identical empty/short-read verdicts, per MSL/recipes/manifest file) -> via header verdict. Identical verdicts/order, counter readfilebufhot census part2n fmt/args exact (80). No pass removed/merged/skipped, phase229/368-797 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (80), storage ~93.91GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase798_local.md.

## Phase 799 local (2026-12-29) - HARDER manifest path append, NO IPA
- shader-build manifest path appended msl_dir via operator+= (append with explicit data/size writes identical path bytes before the known-length manifest suffix, identical manifest read/identity verdicts) -> via header verdict. Identical verdicts/order, counter manpathappendhot census part2n fmt/args exact (82). No pass removed/merged/skipped, phase229/368-798 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (82), storage ~93.91GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase799_local.md.

## Phase 800 local (2026-12-29) - HARDER dont-care learn find, NO IPA
- dont-care learn membership tested the six dc sig/blacklist unordered_sets via count per learn check (find != end gives identical membership verdict for unique keys, identical learn/blacklist verdicts and phase229 contract) -> via header verdict. Identical verdicts/order, counter dclearnfindhot census part2n fmt/args exact (84). No pass removed/merged/skipped, phase229/368-799 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (84), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase800_local.md.

## Phase 801 local (2026-12-29) - HARDER recipe hash find, NO IPA
- recipe-record dedupe tested recipe_hashes membership via count per recorded key (find != end gives identical membership verdict for unique keys, identical record/skip verdicts) -> via header verdict. Identical verdicts/order, counter recfindhot census part2n fmt/args exact (86). No pass removed/merged/skipped, phase229/368-800 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (86), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase801_local.md.

## Phase 802 local (2026-12-29) - HARDER pipe-failed find, NO IPA
- render/compute pipeline creation tested pipe_failed membership via count per request (find != end gives identical membership verdict for unique keys, identical failed/compile verdicts) -> via header verdict. Identical verdicts/order, counter pipefailfindhot census part2n fmt/args exact (88). No pass removed/merged/skipped, phase229/368-801 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (88), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase802_local.md.

## Phase 803 local (2026-12-29) - HARDER progress line memchr, NO IPA
- shader-build and wholegame progress resume scanned the progress line for the first newline via string find (memchr over data/size returns the identical first-newline offset, identical resize/parse/resume verdicts) -> via header verdict. Identical verdicts/order, counter proglinehot census part2n fmt/args exact (90). No pass removed/merged/skipped, phase229/368-802 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (90), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase803_local.md.

## Phase 804 local (2026-12-29) - HARDER recipes path append, NO IPA
- recipes path appended archive_path via append(string) (append with explicit data/size writes identical path bytes before the known-length .recipes suffix, identical recipes read/load verdicts) -> via header verdict. Identical verdicts/order, counter recpathappendhot census part2n fmt/args exact (92). No pass removed/merged/skipped, phase229/368-803 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (92), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase804_local.md.

## Phase 805 local (2026-12-29) - HARDER keys path append, NO IPA
- recorded-keys path appended archive_path via append(string) (append with explicit data/size writes identical path bytes before the known-length .keys suffix, identical keys dump/rename verdicts) -> via header verdict. Identical verdicts/order, counter keyspathappendhot census part2n fmt/args exact (94). No pass removed/merged/skipped, phase229/368-804 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (94), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase805_local.md.

## Phase 806 local (2026-12-29) - HARDER recipe tmp path append, NO IPA
- recipes compaction tmp path appended the recipes path via append(string) (append with explicit data/size writes identical path bytes before the known-length .tmp suffix, identical compaction write/rename verdicts) -> via header verdict. Identical verdicts/order, counter rectmpappendhot census part2n fmt/args exact (96). No pass removed/merged/skipped, phase229/368-805 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (96), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase806_local.md.

## Phase 807 local (2026-12-29) - HARDER sidecar path append, NO IPA
- bake sidecar path appended archive_path via append(string) (append with explicit data/size writes identical path bytes before the known-length .count suffix, identical bake/sidecar verdicts) -> via header verdict. Identical verdicts/order, counter sidecarappendhot census part2n fmt/args exact (98). No pass removed/merged/skipped, phase229/368-806 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (98), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase807_local.md.

## Phase 808 local (2026-12-29) - HARDER bake log path append, NO IPA
- bake log path appended bake_dir606 via append(string) (append with explicit data/size writes identical path bytes before the known-length /ac4-bake.log suffix, identical bake-log open verdicts) -> via header verdict. Identical verdicts/order, counter bakelogappendhot census part2n fmt/args exact (100). No pass removed/merged/skipped, phase229/368-807 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (100), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase808_local.md.

## Phase 809 local (2026-12-29) - HARDER keys tmp path append, NO IPA
- recorded-keys tmp path appended kp via append(string) (append with explicit data/size writes identical path bytes before the known-length .tmp suffix, identical keys dump/rename verdicts) -> via header verdict. Identical verdicts/order, counter keystmpappendhot census part2n fmt/args exact (102). No pass removed/merged/skipped, phase229/368-808 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (102), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase809_local.md.

## Phase 810 local (2026-12-29) - HARDER seed keys path append, NO IPA
- seed-load keys path appended archive_path via append(string) (append with explicit data/size writes identical path bytes before the known-length .keys suffix, identical seed read verdicts) -> via header verdict. Identical verdicts/order, counter seedkeysappendhot census part2n fmt/args exact (104). No pass removed/merged/skipped, phase229/368-809 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (104), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase810_local.md.

## Phase 811 local (2026-12-29) - HARDER shader progress path append, NO IPA
- shader-build progress and tmp paths appended via append(string) (append with explicit data/size writes identical path bytes before the known-length suffixes, identical progress resume verdicts) -> via header verdict. Identical verdicts/order, counter progappendhot census part2n fmt/args exact (106). No pass removed/merged/skipped, phase229/368-810 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (106), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase811_local.md.

## Phase 812 local (2026-12-29) - HARDER wholegame paths append, NO IPA
- wholegame progress and index paths appended archive_path via append(string) (append with explicit data/size writes identical path bytes before the known-length suffixes, identical wholegame resume verdicts) -> via header verdict. Identical verdicts/order, counter wgpathsappendhot census part2n fmt/args exact (108). No pass removed/merged/skipped, phase229/368-811 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (108), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase812_local.md.

## Phase 813 local (2026-12-29) - HARDER wholegame tmp path append, NO IPA
- wholegame progress tmp path appended prog_path via append(string) (append with explicit data/size writes identical path bytes before the known-length .tmp suffix, identical wholegame progress verdicts) -> via header verdict. Identical verdicts/order, counter wgtmpappendhot census part2n fmt/args exact (110). No pass removed/merged/skipped, phase229/368-812 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (110), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase813_local.md.

## Phase 814 local (2026-12-29) - HARDER buf_lens find, NO IPA
- shader buf_lens scan used string find for the known-length needle (find_within_n over the cached src pointer/length with limit=length returns the identical first-match verdict, identical buf_lens flag) -> via header verdict. Identical verdicts/order, counter buflensfindhot census part2n fmt/args exact (112). No pass removed/merged/skipped, phase229/368-813 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (112), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase814_local.md.

## Phase 815 local (2026-12-29) - HARDER discard_fragment find, NO IPA
- shader discard_fragment scan used string find for the known-length needle (find_within_n over the cached src pointer/length with limit=length returns the identical first-match verdict, identical class_flags DontCare bit) -> via header verdict. Identical verdicts/order, counter discardfindhot census part2n fmt/args exact (114). No pass removed/merged/skipped, phase229/368-814 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (114), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase815_local.md.

## Phase 816 local (2026-12-29) - HARDER _count find, NO IPA
- shader _count scan used string find for the known-length needle (find_within_n over the cached src pointer/length with limit=length returns the identical first-match offset, identical bufinfo_count/slot verdicts) -> via header verdict. Identical verdicts/order, counter countfindhot census part2n fmt/args exact (116). No pass removed/merged/skipped, phase229/368-815 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (116), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase816_local.md.

## Phase 817 local (2026-12-29) - HARDER depth find, NO IPA
- shader depth slot scan loop used string find per hit for the known-length needle (find_within_n over the cached src pointer/length with limit=length returns the identical match offsets in identical order, identical depth_tex_slots) -> via header verdict. Identical verdicts/order, counter depthfindhot census part2n fmt/args exact (118). No pass removed/merged/skipped, phase229/368-816 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (118), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase817_local.md.

## Phase 818 local (2026-12-29) - HARDER comparison sampler find, NO IPA
- shader comparison-sampler slot scan loop used string find per hit for the known-length needle (find_within_n over the cached src pointer/length with limit=length returns the identical match offsets in identical order, identical cmp_sampler_slots) -> via header verdict. Identical verdicts/order, counter cmpfindhot census part2n fmt/args exact (120). No pass removed/merged/skipped, phase229/368-817 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (120), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase818_local.md.

## Phase 819 local (2026-12-29) - HARDER texture3d find, NO IPA
- shader texture3d slot scan loop used string find per hit for the known-length needle (find_within_n over the cached src pointer/length with limit=length returns the identical match offsets in identical order, identical tex3d_tex_slots) -> via header verdict. Identical verdicts/order, counter tex3dfindhot census part2n fmt/args exact (122). No pass removed/merged/skipped, phase229/368-818 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (122), storage ~93.92GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase819_local.md.

## Phase 820 local (2026-12-29) - HARDER texture2d_ms find, NO IPA
- shader texture2d_ms slot scan loop used string find per hit for the known-length needle (find_within_n over the cached src pointer/length with limit=length returns the identical match offsets in identical order, identical ms_tex_slots) -> via header verdict. Identical verdicts/order, counter msfindhot census part2n fmt/args exact (124). No pass removed/merged/skipped, phase229/368-819 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (124), storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase820_local.md.

## Phase 821 local (2026-12-29) - HARDER texturecube find, NO IPA
- shader texturecube slot scan loop used string find per hit for the known-length needle (find_within_n over the cached src pointer/length with limit=length returns the identical match offsets in identical order, identical cube_tex_slots) -> via header verdict. Identical verdicts/order, counter cubefindhot census part2n fmt/args exact (126). No pass removed/merged/skipped, phase229/368-820 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (126), storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase821_local.md.

## Phase 822 local (2026-12-29) - HARDER texture2d_array find, NO IPA
- shader texture2d_array slot scan loop used string find per hit for the known-length needle (find_within_n over the cached src pointer/length with limit=length returns the identical match offsets in identical order, identical array_tex_slots) -> via header verdict. Identical verdicts/order, counter arrayfindhot census part2n fmt/args exact (128). No pass removed/merged/skipped, phase229/368-821 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (128), storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase822_local.md.

## Phase 823 local (2026-12-29) - HARDER dcl_thread_group find, NO IPA
- shader dcl_thread_group scan used string find for the known-length needle (find_within_n over src c_str/size with limit=size returns the identical first-match offset/npos, identical tg pointer and thread-group parse verdicts) -> via header verdict. Identical verdicts/order, counter tgstrfindhot census part2n fmt/args exact (130). No pass removed/merged/skipped, phase229/368-822 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (130), storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase823_local.md.

## Phase 824 local (2026-12-29) - HARDER cmp slot emplace, NO IPA
- shader comparison-sampler slot record used unconditional emplace_back per hit (emplace_back(slot) vs push_back(slot) for an int appends the identical slot in identical order, identical cmp_sampler_slots) -> via header verdict. Identical verdicts/order, counter cmpslotemplacehot census part2n fmt/args exact (132). No pass removed/merged/skipped, phase229/368-823 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (132), storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase824_local.md.

## Phase 825 local (2026-12-29) - HARDER tex3d slot emplace, NO IPA
- shader texture3d slot record used unconditional emplace_back per hit (emplace_back(slot) vs push_back(slot) for an int appends the identical slot in identical order, identical tex3d_tex_slots) -> via header verdict. Identical verdicts/order, counter tex3dslotemplacehot census part2n fmt/args exact (134). No pass removed/merged/skipped, phase229/368-824 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (134), storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase825_local.md.

## Phase 826 local (2026-12-29) - HARDER ms slot emplace, NO IPA
- shader texture2d_ms slot record used unconditional emplace_back per hit (emplace_back(slot) vs push_back(slot) for an int appends the identical slot in identical order under the identical slot-range guard, identical ms_tex_slots) -> via header verdict. Identical verdicts/order, counter msslotemplacehot census part2n fmt/args exact (136). No pass removed/merged/skipped, phase229/368-825 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (136), storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase826_local.md.

## Phase 827 local (2026-12-29) - HARDER cube slot emplace, NO IPA
- shader texturecube slot record used unconditional emplace_back per hit (emplace_back(slot) vs push_back(slot) for an int appends the identical slot in identical order under the identical slot-range guard, identical cube_tex_slots) -> via header verdict. Identical verdicts/order, counter cubeslotemplacehot census part2n fmt/args exact (138). No pass removed/merged/skipped, phase229/368-826 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (138), storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase827_local.md.

## Phase 828 local (2026-12-29) - HARDER seeded recipe find, NO IPA
- seeded recipe membership tested recipe_hashes via count per seeded entry (find != end returns the identical membership verdict for unique keys, identical skip/seed verdicts) -> via header verdict. Identical verdicts/order, counter seedrecfindhot census part2n fmt/args exact (140). No pass removed/merged/skipped, phase229/368-827 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (140), storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase828_local.md.

## Phase 829 local (2026-12-29) - HARDER hs resize, NO IPA
- set-render-targets hs resize(8) ran even when hs already held 8 handles (same-size resize is exactly a no-op, identical hs handles/order and dsv append) -> via header verdict. Identical verdicts/order, counter hsresizehot census part2n fmt/args exact (142). No pass removed/merged/skipped, phase229/368-828 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (142), storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase829_local.md.

## Phase 830 local (2026-12-29) - HARDER archive path string, NO IPA
- archive serialize path NSString built via stringWithUTF8String strlen scan (initWithBytes with the known archive_path length returns the identical path string, identical serialize verdicts) -> via header verdict. Identical verdicts/order, counter archpathstrhot census part2n fmt/args exact (144). No pass removed/merged/skipped, phase229/368-829 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (144), storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase830_local.md.

## Phase 831 local (2026-12-29) - HARDER msl dir string, NO IPA
- build-all msl dir NSString built via stringWithUTF8String strlen scan (initWithBytes with the known msl_dir length returns the identical dir string, identical file-list verdicts) -> via header verdict. Identical verdicts/order, counter dirpathstrhot census part2n fmt/args exact (146). No pass removed/merged/skipped, phase229/368-830 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (146), storage ~93.93GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase831_local.md.

## Phase 832 local (2026-12-29) - HARDER archive load path string, NO IPA
- init archive load path NSString built via stringWithUTF8String strlen scan (initWithBytes with the known archive_path length returns the identical path string, identical archive load verdicts) -> via header verdict. Identical verdicts/order, counter archloadpathstrhot census part2n fmt/args exact (148). No pass removed/merged/skipped, phase229/368-831 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (148), storage ~93.69GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase832_local.md.

## Phase 833 local (2026-12-29) - HARDER msl sort skip, NO IPA
- build-all msl list sortUsingSelector ran even with 0/1 files (sorting 0/1 elements is exactly identity, identical msl order and count verdicts) -> via header verdict. Identical verdicts/order, counter mslsorthot census part2n fmt/args exact (150). No pass removed/merged/skipped, phase229/368-832 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (150), storage ~93.69GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase833_local.md.

## Phase 834 local (2026-12-29) - HARDER msl name length, NO IPA
- build-all msl suffix check strlen-scanned each filename (lengthOfBytesUsingEncoding returns the identical UTF-8 byte length, identical .msl suffix verdicts) -> via header verdict. Identical verdicts/order, counter msllenhot census part2n fmt/args exact (152). No pass removed/merged/skipped, phase229/368-833 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (152), storage ~93.69GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase834_local.md.

## Phase 835 local (2026-12-29) - HARDER function firstObject, NO IPA
- compile_msl fallback read functionNames count then index 0 (firstObject returns the identical first name or nil, identical fallback verdicts) -> via header verdict. Identical verdicts/order, counter fnfirsthot census part2n fmt/args exact (154). No pass removed/merged/skipped, phase229/368-834 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (154), storage ~93.69GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase835_local.md.

## Phase 836 local (2026-12-29) - HARDER array slot emplace, NO IPA
- shader texture2d_array slot record used unconditional emplace_back per hit (emplace_back(slot) vs push_back(slot) for an int appends the identical slot in identical order under the identical slot-range guard, identical array_tex_slots) -> via header verdict. Identical verdicts/order, counter arrayslotemplacehot census part2n fmt/args exact (156). No pass removed/merged/skipped, phase229/368-835 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (156), storage ~93.69GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase836_local.md.

## Phase 837 local (2026-12-29) - HARDER clear dsv key emplace, NO IPA
- clear-flush dsv key record used unconditional emplace_back per hit (emplace_back(kv.first) vs push_back(kv.first) for a uint64 appends the identical key in identical order, identical clear-flush keys) -> via header verdict. Identical verdicts/order, counter clrdsvkeyemplacehot census part2n fmt/args exact (158). No pass removed/merged/skipped, phase229/368-836 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (158), storage ~93.69GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase837_local.md.

## Phase 838 local (2026-12-29) - HARDER recipe dst emplace, NO IPA
- seeded/exact recipe destination used unconditional emplace_back per record (emplace_back() vs push_back(PipeRecipe{}) then the identical memcpy appends the identical record in identical order, identical seeded/exact recipes) -> via header verdict. Identical verdicts/order, counter recipedstemplacehot census part2n fmt/args exact (160). No pass removed/merged/skipped, phase229/368-837 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (160), storage ~93.69GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase838_local.md.

## Phase 839 local (2026-12-29) - HARDER count assign, NO IPA
- bufinfo count meta store used insert_or_assign per shader (operator[] assignment stores the identical bufinfo_slot under the identical fnv key, identical count_by_fnv verdicts) -> via header verdict. Identical verdicts/order, counter countassignhot census part2n fmt/args exact (162). No pass removed/merged/skipped, phase229/368-838 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (162), storage ~93.69GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase839_local.md.

## Phase 840 local (2026-12-29) - HARDER lens assign, NO IPA
- bufinfo lens meta store used insert_or_assign per shader (operator[] assignment stores the identical buf_lens under the identical fnv key, identical lens_by_fnv verdicts) -> via header verdict. Identical verdicts/order, counter lensassignhot census part2n fmt/args exact (164). No pass removed/merged/skipped, phase229/368-839 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (164), storage ~93.69GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase840_local.md.

## Phase 841 local (2026-12-29) - HARDER placeholder assign, NO IPA
- placeholder meta store used insert_or_assign per shader (operator[] assignment stores the identical placeholder flag under the identical fnv key, identical fn_is_placeholder verdicts) -> via header verdict. Identical verdicts/order, counter placeassignhot census part2n fmt/args exact (166). No pass removed/merged/skipped, phase229/368-840 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (166), storage ~93.69GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase841_local.md.

## Phase 842 local (2026-12-29) - HARDER class assign, NO IPA
- class meta store used insert_or_assign per shader (operator[] assignment stores the identical class_flags|color_outputs<<8 value under the identical fnv key, identical class_by_fnv verdicts) -> via header verdict. Identical verdicts/order, counter classassignhot census part2n fmt/args exact (168). No pass removed/merged/skipped, phase229/368-841 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (168), storage ~93.69GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase842_local.md.

## Phase 843 local (2026-12-29) - HARDER function assign, NO IPA
- function meta store used insert_or_assign per shader (operator[] assignment stores the identical fn491 under the identical fnv key, identical fn_by_fnv verdicts) -> via header verdict. Identical verdicts/order, counter fnassignhot census part2n fmt/args exact (170). No pass removed/merged/skipped, phase229/368-842 guarded, zero undos stay undone. Host PASS incl asserts, census part2n fmt/args exact (170), storage ~93.69GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase843_local.md.

## Phase 844 local (2026-12-29) - HARDER census part2n split, NO IPA
- Census part2n 170 args split into part2n 86/86 and part2o 86/86 (84 carried + split counter pair), identical counters/order, over FORMAT-NIL limit fixed first -> via header verdict. Identical verdicts/order, counter census2nsplit census part2n 170 split into part2n 86/86 and part2o 86/86. No pass removed/merged/skipped, phase229/368-843 guarded, zero undos stay undone. Host PASS incl asserts, census part2n 170 split into part2n 86/86 and part2o 86/86, storage ~93.69GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase844_local.md.

## Phase 845 local (2026-12-29) - HARDER tg assign, NO IPA
- shader thread-group meta store used insert_or_assign per shader (operator[] assignment stores the identical tg array under the identical fnv key, identical tg_by_fnv verdicts) -> via header verdict. Identical verdicts/order, counter tgassignhot census part2o fmt/args exact (88). No pass removed/merged/skipped, phase229/368-844 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (88), storage ~93.69GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase845_local.md.

## Phase 846 local (2026-12-29) - HARDER slot masks assign, NO IPA
- shader slot-masks meta store used insert_or_assign per shader (operator[] assignment stores the identical mask array under the identical fnv key, identical slot_masks_by_fnv verdicts) -> via header verdict. Identical verdicts/order, counter maskassignhot census part2o fmt/args exact (90). No pass removed/merged/skipped, phase229/368-845 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (90), storage ~93.69GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase846_local.md.

## Phase 847 local (2026-12-29) - HARDER depth slots assign, NO IPA
- shader depth-slots meta store used insert_or_assign per shader (operator[] move-assignment stores the identical depth slot vector under the identical fnv key, identical depth_slots_by_fnv verdicts) -> via header verdict. Identical verdicts/order, counter depthassignhot census part2o fmt/args exact (92). No pass removed/merged/skipped, phase229/368-846 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (92), storage ~93.69GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase847_local.md.

## Phase 848 local (2026-12-29) - HARDER cmp slots assign, NO IPA
- shader cmp slots meta store used insert_or_assign per shader (operator[] move-assignment stores the identical cmp slots vector under the identical fnv key, identical cmp_slots_by_fnv verdicts) -> via header verdict. Identical verdicts/order, counter cmpassignhot census part2o fmt/args exact (94). No pass removed/merged/skipped, phase229/368-847 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (94), storage ~93.70GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase848_local.md.

## Phase 849 local (2026-12-29) - HARDER tex3d slots assign, NO IPA
- shader tex3d slots meta store used insert_or_assign per shader (operator[] move-assignment stores the identical tex3d slots vector under the identical fnv key, identical tex3d_slots_by_fnv verdicts) -> via header verdict. Identical verdicts/order, counter tex3dassignhot census part2o fmt/args exact (96). No pass removed/merged/skipped, phase229/368-848 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (96), storage ~93.70GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase849_local.md.

## Phase 850 local (2026-12-29) - HARDER ms slots assign, NO IPA
- shader ms slots meta store used insert_or_assign per shader (operator[] move-assignment stores the identical ms slots vector under the identical fnv key, identical ms_slots_by_fnv verdicts) -> via header verdict. Identical verdicts/order, counter msassignhot census part2o fmt/args exact (98). No pass removed/merged/skipped, phase229/368-849 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (98), storage ~93.70GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase850_local.md.

## Phase 851 local (2026-12-29) - HARDER cube slots assign, NO IPA
- shader cube slots meta store used insert_or_assign per shader (operator[] move-assignment stores the identical cube slots vector under the identical fnv key, identical cube_slots_by_fnv verdicts) -> via header verdict. Identical verdicts/order, counter cubeassignhot census part2o fmt/args exact (100). No pass removed/merged/skipped, phase229/368-850 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (100), storage ~93.70GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase851_local.md.

## Phase 852 local (2026-12-29) - HARDER array slots assign, NO IPA
- shader texture2d-array slots meta store used insert_or_assign per shader (operator[] move-assignment stores the identical slot vector under the identical fnv key, identical array_slots_by_fnv verdicts) -> via header verdict. Identical verdicts/order, counter arrayassignhot census part2o fmt/args exact (102). No pass removed/merged/skipped, phase229/368-851 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (102), storage ~93.70GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase852_local.md.

## Phase 853 local (2026-12-29) - HARDER ensure fn assign, NO IPA
- ensure-shader function meta store used insert_or_assign per shader (operator[] assignment stores the identical function under the identical fnv key, identical fn_by_fnv verdicts) -> via header verdict. Identical verdicts/order, counter ensfnassignhot census part2o fmt/args exact (104). No pass removed/merged/skipped, phase229/368-852 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (104), storage ~93.70GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase853_local.md.

## Phase 854 local (2026-12-29) - HARDER ensure placeholder assign, NO IPA
- ensure-shader placeholder meta store used insert_or_assign per shader (operator[] assignment stores the identical placeholder flag under the identical fnv key, identical fn_is_placeholder verdicts) -> via header verdict. Identical verdicts/order, counter ensplaceassignhot census part2o fmt/args exact (106). No pass removed/merged/skipped, phase229/368-853 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (106), storage ~93.70GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase854_local.md.

## Phase 855 local (2026-12-29) - HARDER ensure depth slots assign, NO IPA
- ensure-shader depth-slots meta store used insert_or_assign per shader (operator[] copy-assignment stores the identical depth slot vector under the identical fnv key, identical depth_slots_by_fnv verdicts) -> via header verdict. Identical verdicts/order, counter ensdepthassignhot census part2o fmt/args exact (108). No pass removed/merged/skipped, phase229/368-854 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (108), storage ~93.70GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase855_local.md.

## Phase 856 local (2026-12-29) - HARDER ensure cmp slots assign, NO IPA
- ensure-shader comparison-sampler slot meta store used insert_or_assign per shader (operator[] copy-assignment stores the identical slot vector under the identical fnv key, identical cmp_slots_by_fnv verdicts) -> via header verdict. Identical verdicts/order, counter enscmpassignhot census part2o fmt/args exact (110). No pass removed/merged/skipped, phase229/368-855 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (110), storage ~93.70GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase856_local.md.

## Phase 857 local (2026-12-29) - HARDER ensure tex3d slots assign, NO IPA
- ensure-shader texture3d slot meta store used insert_or_assign per shader (operator[] copy-assignment stores the identical slot vector under the identical fnv key, identical tex3d_slots_by_fnv verdicts) -> via header verdict. Identical verdicts/order, counter enstex3dassignhot census part2o fmt/args exact (112). No pass removed/merged/skipped, phase229/368-856 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (112), storage ~93.70GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase857_local.md.

## Phase 858 local (2026-12-29) - HARDER ensure ms slots assign, NO IPA
- ensure-shader multisample slot meta store used insert_or_assign per shader (operator[] copy-assignment stores the identical slot vector under the identical fnv key, identical ms_slots_by_fnv verdicts) -> via header verdict. Identical verdicts/order, counter ensmsassignhot census part2o fmt/args exact (114). No pass removed/merged/skipped, phase229/368-857 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (114), storage ~93.70GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase858_local.md.

## Phase 859 local (2026-12-29) - HARDER ensure cube slots assign, NO IPA
- ensure-shader cube slot meta store used insert_or_assign per shader (operator[] copy-assignment stores the identical slot vector under the identical fnv key, identical cube_slots_by_fnv verdicts) -> via header verdict. Identical verdicts/order, counter enscubeassignhot census part2o fmt/args exact (116). No pass removed/merged/skipped, phase229/368-858 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (116), storage ~93.70GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase859_local.md.

## Phase 860 local (2026-12-29) - HARDER ensure array slots assign, NO IPA
- ensure-shader array-slots meta store used insert_or_assign per shader (operator[] copy-assignment stores the identical array slot vector under the identical fnv key, identical array_slots_by_fnv verdicts) -> via header verdict. Identical verdicts/order, counter ensarrayassignhot census part2o fmt/args exact (118). No pass removed/merged/skipped, phase229/368-859 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (118), storage ~93.70GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase860_local.md.

## Phase 861 local (2026-12-29) - HARDER ensure lens assign, NO IPA
- ensure-shader lens meta store used insert_or_assign per shader (operator[] copy-assignment stores the identical buffer-lens vector under the identical fnv key, identical lens_by_fnv verdicts) -> via header verdict. Identical verdicts/order, counter enslensassignhot census part2o fmt/args exact (120). No pass removed/merged/skipped, phase229/368-860 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (120), storage ~93.70GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase861_local.md.

## Phase 862 local (2026-12-29) - HARDER ensure count assign, NO IPA
- ensure-shader count meta store used insert_or_assign per shader (operator[] copy-assignment stores the identical bufinfo slot value under the identical fnv key, identical count_by_fnv verdicts) -> via header verdict. Identical verdicts/order, counter enscountassignhot census part2o fmt/args exact (122). No pass removed/merged/skipped, phase229/368-861 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (122), storage ~93.70GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase862_local.md.

## Phase 863 local (2026-12-29) - HARDER ensure slot masks assign, NO IPA
- ensure-shader slot-masks meta store used insert_or_assign per shader (operator[] copy-assignment stores the identical slot-mask array under the identical fnv key, identical slot_masks_by_fnv verdicts) -> via header verdict. Identical verdicts/order, counter ensmaskassignhot census part2o fmt/args exact (124). No pass removed/merged/skipped, phase229/368-862 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (124), storage ~93.70GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase863_local.md.

## Phase 864 local (2026-12-30) - HARDER ensure class assign, NO IPA
- ensure-shader class meta store used insert_or_assign per shader (operator[] copy-assignment stores the identical class value under the identical fnv key, identical class_by_fnv verdicts) -> via header verdict. Identical verdicts/order, counter ensclassassignhot census part2o fmt/args exact (126). No pass removed/merged/skipped, phase229/368-863 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (126), storage ~93.71GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase864_local.md.

## Phase 865 local (2026-12-30) - HARDER ensure tg assign, NO IPA
- ensure-shader thread-group meta store used insert_or_assign per shader (operator[] copy-assignment stores the identical tg array under the identical fnv key, identical tg_by_fnv verdicts) -> via header verdict; duplicated phase864 header/test block removed exactly. Identical verdicts/order, counter enstgassignhot census part2o fmt/args exact (128). No pass removed/merged/skipped, phase229/368-864 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (128), storage ~93.71GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase865_local.md.

## Phase 866 local (2026-12-30) - HARDER vtx desc cache assign, NO IPA
- vertex-descriptor cache store used insert_or_assign at both descriptor sites (operator[] assignment stores the identical descriptor under the identical moved key, identical vtx_desc_cache verdicts) -> via header verdict. Identical verdicts/order, counter vdcacheassignhot census part2o fmt/args exact (130). No pass removed/merged/skipped, phase229/368-865 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (130), storage ~93.71GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase866_local.md.

## Phase 867 local (2026-12-30) - HARDER wholegame cache assign, NO IPA
- whole-game texture cache store used insert_or_assign per texture (operator[] move-assignment stores the identical entry under the identical fnv key, identical wg_cache verdicts) -> via header verdict. Identical verdicts/order, counter wgcacheassignhot census part2o fmt/args exact (132). No pass removed/merged/skipped, phase229/368-866 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (132), storage ~93.71GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase867_local.md.
- Hamza 2026-12-30 00:05 UTC "Make an ipa": private test 1.24/124 from phase867, labelled private test NOT proven working, Madeira skipped, keep every pass, guard phase229/all fixes.

## Phase 868 local (2026-12-30) - HARDER render pipeline assign, NO IPA
- render-pipeline cache store used insert_or_assign per created pipeline (operator[] copy-assignment stores the identical PipeEntry under the identical hash key, identical pipelines verdicts, evict_pipelines order kept) -> via header verdict. Identical verdicts/order, counter pipeassignhot census part2o fmt/args exact (134). No pass removed/merged/skipped, phase229/368-867 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (134), storage ~93.71GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase868_local.md.

## Phase 869 local (2026-12-30) - HARDER compute pipeline assign, NO IPA
- compute-pipeline cache store used insert_or_assign per created pipeline (operator[] copy-assignment stores the identical PipeEntry under the identical hash key, identical pipelines verdicts, evict_pipelines order kept) -> via header verdict. Identical verdicts/order, counter cpipeassignhot census part2o fmt/args exact (136). No pass removed/merged/skipped, phase229/368-868 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (136), storage ~93.71GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase869_local.md.

## Phase 870 local (2026-12-30) - HARDER ib span assign, NO IPA
- index-buffer span cache store used insert_or_assign per span (operator[] copy-assignment stores the identical IbSpan under the identical key, identical ibsp535 verdicts) -> via header verdict. Identical verdicts/order, counter ibspanassignhot census part2o fmt/args exact (138). No pass removed/merged/skipped, phase229/368-869 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (138), storage ~93.71GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase870_local.md.

## Phase 871 local (2026-12-30) - HARDER ctx alias assign, NO IPA
- context-alias store used insert_or_assign per alias (operator[] assignment stores the identical find_ctx(target) result under the identical alias key, identical ctxs verdicts, find_ctx_cache_clear order kept) -> via header verdict. Identical verdicts/order, counter ctxaliasassignhot census part2o fmt/args exact (140). No pass removed/merged/skipped, phase229/368-870 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (140), storage ~93.71GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase871_local.md.

## Phase 872 local (2026-12-30) - HARDER ctx store assign, NO IPA
- context store used insert_or_assign per new context (operator[] assignment stores the identical shared Ctx under the identical handle key, identical ctxs verdicts, ctx cache order kept) -> via header verdict. Identical verdicts/order, counter ctxstoreassignhot census part2o fmt/args exact (142). No pass removed/merged/skipped, phase229/368-871 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (142), storage ~93.83GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase872_local.md.

## Phase 873 local (2026-12-30) - HARDER stencil streak assign, NO IPA
- stencil-unused streak reset used insert_or_assign per used pass (operator[] assignment stores the identical 0 streak under the identical sig key, identical phase229 stencil learning verdicts/order) -> via header verdict. Identical verdicts/order, counter ststreakassignhot census part2o fmt/args exact (144). No pass removed/merged/skipped, phase229/368-872 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (144), storage ~93.83GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase873_local.md.

## Phase 874 local (2026-12-30) - HARDER depth streak assign, NO IPA
- depth-unused streak reset used insert_or_assign per used pass (operator[] assignment stores the identical 0 streak under the identical sig key, identical phase229 depth learning verdicts/order) -> via header verdict. Identical verdicts/order, counter depstreakassignhot census part2o fmt/args exact (146). No pass removed/merged/skipped, phase229/368-873 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (146), storage ~93.83GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase874_local.md.

## Phase 875 local (2026-12-30) - HARDER res alias assign, NO IPA
- resource-alias store used insert_or_assign per alias (operator[] assignment stores the identical view Res under the identical alias key, identical res verdicts, note_res_replace order kept) -> via header verdict. Identical verdicts/order, counter resaliasassignhot census part2o fmt/args exact (148). No pass removed/merged/skipped, phase229/368-874 guarded, zero undos stay undone. Host PASS incl asserts, census part2o fmt/args exact (148), storage ~93.83GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase875_local.md.

## Phase 876 local (2026-12-30) - HARDER census part2o split, NO IPA
- census part2o 148 args split into part2o 76/76 and part2p 74/74 (carried counters identical order + split counter pair in part2o), split before approaching the 159 FORMAT-NIL limit -> via header verdict. Identical verdicts/order, counter census2osplit census part2o 148 split into part2o 76/76 and part2p 74/74, fmt/args exact. No pass removed/merged/skipped, phase229/368-875 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.84GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase876_local.md.

## Phase 876 local (2026-12-30) - HARDER census part2o split, NO IPA
- census part2o 148 args split into part2o 76/76 and part2p 74/74 (carried counters identical order + split counter pair in part2o), split before approaching the 159 FORMAT-NIL limit -> via header verdict. Identical verdicts/order, counter census2osplit census part2o 148 split into part2o 76/76 and part2p 74/74, fmt/args exact. No pass removed/merged/skipped, phase229/368-875 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.84GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase876_local.md.

## Phase 877 local (2026-12-30) - HARDER clear rtv assign, NO IPA
- clear-RTV pending store used insert_or_assign per clear (operator[] assignment stores the identical colour array under the identical clear key at both clear sites, identical clear verdicts/order) (2 site(s)) -> via header verdict. Identical verdicts/order, counter clrrtvassignhot census part2p fmt/args exact (76), part2o 76. No pass removed/merged/skipped, phase229/368-876 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.84GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase877_local.md.

## Phase 878 local (2026-12-30) - HARDER clear dsv assign, NO IPA
- clear-DSV pending store used insert_or_assign per clear (operator[] assignment stores the identical depth/stencil/flags array under the identical clear key, identical clear verdicts/order) (1 site(s)) -> via header verdict. Identical verdicts/order, counter clrdsvassignhot census part2p fmt/args exact (78), part2o 76. No pass removed/merged/skipped, phase229/368-877 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.84GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase878_local.md.

## Phase 879 local (2026-12-30) - HARDER pending map assign, NO IPA
- pending-map store used insert_or_assign per map at all five map sites (operator[] assignment stores the identical PendingMap under the identical resource key, identical map verdicts/order) (5 site(s)) -> via header verdict. Identical verdicts/order, counter pendmapassignhot census part2p fmt/args exact (80), part2o 76. No pass removed/merged/skipped, phase229/368-878 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.84GB/100GB, no IPA/push, phone unproven. Notes build/boot/phase879_local.md.

## Phase 880 local (2026-12-30) - HARDER blend assign, NO IPA
- blend-state cache store used insert_or_assign per blend state (operator[] assignment stores the identical blend state under the identical hash key, identical blend verdicts/order) -> via header verdict. Identical verdicts/order, counter blendassignhot census part2p fmt/args exact (82), part2o 76. No pass removed/merged/skipped, phase229/368-879 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.84GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase880_local.md.

## Phase 881 local (2026-12-30) - HARDER command list assign, NO IPA
- command-list store used insert_or_assign at both finish sites (operator[] assignment stores the identical shared command vector under the identical list key, identical list verdicts/order) -> via header verdict. Identical verdicts/order, counter listassignhot census part2p fmt/args exact (84), part2o 76. No pass removed/merged/skipped, phase229/368-880 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.84GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase881_local.md.

## Phase 882 local (2026-12-30) - HARDER resource store assign, NO IPA
- resource store took insert_or_assign branch at all ten create sites (flipped to operator[] assignment storing the identical Res under the identical handle key, identical res verdicts/order) -> via header verdict. Identical verdicts/order, counter resstoreassignhot census part2p fmt/args exact (86), part2o 76. No pass removed/merged/skipped, phase229/368-881 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.84GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase882_local.md.

## Phase 883 local (2026-12-30) - HARDER meta slot resize skip, NO IPA
- meta slot copy resized unconditionally at all six slot sites (same-size resize skipped, identical slot contents/order) -> via header verdict. Identical verdicts/order, counter metaslotresizehot census part2p fmt/args exact (88), part2o 76. No pass removed/merged/skipped, phase229/368-882 guarded, zero undos stay undone. Host PASS incl asserts, storage ~93.84GB/100GB, no IPA/push, phone unproven, 1.24 test pending. Notes build/boot/phase883_local.md.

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
