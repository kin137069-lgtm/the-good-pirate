# Phase93 — six-hour fix round 7 (memory/building, NO IPA)
Started 2026-12-21 ~23:23 UTC. No IPA before 03:25 UTC Dec 22;
code+host/CI only, Drive untouched, artifact NOT downloaded,
device unproven. Storage 98.14GB/100GB.
Rounds 1-6 f3b1f94,1d8c733,964bd71,c8c3944,28b7483,7559265.
CI 50924394621 (7559265 round6) completed SUCCESS (batched
check this round); artifact NOT downloaded.
Guard sound/menu/control/census/14194/save/guest-Low/Bink.

## 1. RAM model ram2138 gpu1446 tex470 rt234 buf503
Split: tex+rt+buf=1207 of gpu1446, remainder 239MB fixed/
unattributed; non-GPU 692MB had NO guest split in verdict.
Fixed backend (Low): ring 3x5MB (cbRing16) + placeholder_buf
16MB + placeholder_tex 1MB + tex3d 7.5MB + swap ~3MB +
ovf pool <=32MB retained + drawables. Guest: 2GB sparse
arena (heap512+VA512 commit, touched pages resident), image
79MB, lifted code, MSL/archive, sidecar index, audio ring
16384f, log caps 240/160KB, touch shell.
Proven accounting defects FIXED:
- tex_bytes was w*h*bpp*4/3 for all: single-mip +33%,
  array/MSAA undercounted, ASTC placeholder at bpp4 inflated
  ~12x (1024sq chain 5.59MB counted vs 626KB real 6x6), so
  budget gate fired on phantom bytes. Exact chain helpers
  (host-tested) for ASTC + mip/array/samples.
- Buffer +64KB pad every bind-0x8f buffer inside buf503,
  uncounted: pad_mb counter (pad itself is fault guard,
  untouched).
- Verdict ram_split: gpu/tex/rt/samp/buf/pad/fixed/ovf/
  guest_heap/guest_va (new ac4_arena_stats; dump existed,
  host-only caller), live b/t/v/s/sh counts, destroys,
  astc_ph_live (astc_ph=12 cumulative creates, not live).
Leak/bound audit: drawable (below), ovf pool never freed
(pressure now frees completed), pipeline LRU Low384 (not
512; settings), texture cache = guest-owned (no eviction
possible), buffer ring bounded, recipe file append-only
unbounded across sessions (prebuild reads all, walks cap
1024+1024; compaction NOT done, counter via recipes),
log buffers capped, fn_by_fnv retained after prebuild
(trim added), map_staging capacity retained after Unmap
(pressure shrink), pended clears + finished lists keyed by
dead handle retained (release now erases), blend_by_state/
fn metadata bounded by distinct states/14194, rec_keys cap
8192, pipe_failed unbounded distinct (counter added).
Drawable: round6 bound2 model assumed default 3-pool spare;
code capped maximumDrawableCount=2, so 2 queued blits +
compositor hold could block nextDrawable holding g_mu.
FIX pool=3 (+~3MB) + drawable_wait_max_ms verdict.

## 2. Texture streaming / ASTC / budget640
Sidecar: 10279 entries, index 329KB resident, file
3,008,806,832B not mmap'd; per hit malloc blob + fread
under lock (round6) + replaceRegion copy = 2 copies; BC
hash byte-loop FNV over all BC bytes per create (parallel,
unlocked). Upload CPU in load_texup_ms (round6).
Budget: round2 ASTC gate fired only want==0 (tex2); default
Low tex1 want=1 NEVER added over-budget drop, sampled ASTC
streamed past 640 unchecked. FIX helper: over budget adds
one drop cap2 any preset; under budget (menu) exact prior.
Non-ASTC sampled already halved to <=256 over budget. RT/DS
ungated (pass geometry), no guest-texture eviction exists:
resident can still exceed 640 via RT + under-drop sampled;
tex/rt/samp split judges. mip_drop needs gm>want, >512px,
nsubs>=gm. Placeholder12 = cumulative; live counter added.

## 3. Buffer/RT pools
No pool (round3: guest may hold views/SRVs across frames,
reuse=aliasing). Create/destroy rates were unmeasurable:
creates cumulative only. destroys + live counts now in
verdict; pooling only if rates+lifetime prove it on device.
RT census round4 stands (17 RGBA8 full etc, atlas
4096x1024+2048x512). Buffer pad_mb separates pad from data.

## 4. First-launch building 14194 + recipes1022
- 14194 shaders 4 workers batch512, archive serialize per
  batch (28x whole-archive writes, O(n^2) IO; size unknown
  device-only), CS pipelines archived, VS/PS compile-warm.
- fail19: progress file deleted even on fail + marker only
  ok==n => FULL 14194 recompile every launch. FIX keep
  completed progress (done=n ok/fail) on fail; resume
  returns same counts instantly, marker still withheld,
  failed compile on demand. Identity names+sizes (same-size
  MSL change stale: pre-existing, noted).
- arch25/19: archive_add err IGNORED + dirty set before
  add; serialize-fail cleared dirty before serialize so no
  retry. FIX err checked+arch_add_fail counter+log, dirty
  only on add success, dirty cleared only on serialize ok.
- pipe_fail2: only last pair recorded. FIX first pair +
  pipe_fail_distinct verdict.
- Recipe blend op_a LOST (stride7/RT, parse word o+6):
  exact recipes prebuilt alpha op=Add always. FIX pack op_a
  into mask word bits8+; old recipes decode Add exact prior.
  Host-tested.
- Markers: shaders-done skip never checked archive exists
  (deleted/corrupt archive + marker = claim built, sync
  recompile). FIX require archive>0. Recorded countOk read
  bundled bake's .count (108) as recorded proof. FIX delete
  .count when bundled bake ran. Bake-done/keys-done identity
  FNV+archive>0 audited ok. Prebuild every launch exact<=
  1024+seeded<=1024 vs live cap384: most evicted during
  prebuild, archive-hit cost device-only; trim after.
- Archive hit rate: pipe_hits vs sync_pipe verdict exists;
  archive size not logged (open).

## 5. Thermal/pressure/fps cap
pressure6: handler evicted pipelines to cap (no-op under
cap) + cleared immediate logs (empty since round1) = did
~nothing; pressure_level never read/decayed. FIX free
proven-dead: completed ovf chunks, map_staging >256KB
capacities, fn_by_fnv (trim precedent; shader Res hold own
fn, metadata kept); pressure_freed_mb verdict. Guest
resources/pipelines/clears untouched (phase78 storm proof).
Thermal: NO thermalState observer anywhere. fpsCap30 env
AC4_FPS_CAP has NO consumer: cap is fiction, menu30 is
vsync/guest. Neither implemented (unproven interaction);
counters first, Hamza judge.

## 6. Re-audit rounds1-6
Round6 CI success. Own-change risks: budget want2 only
over-budget new large sampled ASTC; tex_bytes truthful
(lower placeholder/single-mip, higher array/MSAA) shifts
gate timing; pressure fn clear may recompile MSL on next
new shader create; pool3 +3MB; progress-keep same-size
MSL stale (pre-existing identity); trim-after-prebuild
fn only (pipelines already cap-evicted in prebuild).
Guarded paths untouched.

## Changes (round7, code only, unproven on device)
1. Exact tex_bytes + ASTC budget drop at Low + ram_split/
   live/destroys/pad/fixed/ovf/guest-arena verdict.
2. Drawable pool3 + wait counter; release erases clears/
   lists; pressure frees ovf/staging/fn.
3. Archive add/serialize error accounting; pipe_fail
   first+distinct; recipe blend op_a pack.
4. Building progress kept on fail; shaders marker needs
   archive; .count writer confusion; trim after prebuild.
NOT done: RT/buffer pooling, recipe compaction, thermal/
fps-cap implementation, archive serialize batching change,
guest texture eviction (all unproven/device data first).

## Host tests
- metal_backend_test PASS incl round7 helpers (chain bytes
  5592404/626288, budget want, blend pack compat).
- astc_sidecar_test PASS; audio_backend_test PASS.
- kernel32_test 554/554 fx0, 554/554 unset, 464/464
  persist0+fx0.
- Apple .mm shim 0 errors; AC4Perf.m/AC4Game.mm shim
  20 = HEAD baseline 20 both. CI real SDK is proof.

## Open list (numbered)
1. CI round7 result; artifact NOT downloaded, no IPA
   before 03:25 UTC Dec22.
2. Device after 03:25 only: ram_split (pad/fixed/guest
   heap+va vs 692MB remainder), live/destroys rates,
   astc_ph_live, drawable_wait_max, pressure_freed,
   arch_add_fail + arch ok/fail, pipe_fail first/distinct,
   building time + fail count on relaunch (progress keep).
3. Archive size/hit-rate logging; serialize-per-batch cost.
4. Recipe file compaction bound; prebuild cap vs live384.
5. Thermal observer + real fps cap only with Hamza judge.
6. Pooling only if create/destroy + lifetime prove it.
7. Final: bump 0.90 -> 0.91, build IPA after 03:25 UTC.
