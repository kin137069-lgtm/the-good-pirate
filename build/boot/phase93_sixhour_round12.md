# Phase93 — six-hour fix round 12 (integration/regression, NO IPA)
Started 2026-12-21 ~23:53 UTC. No IPA before 03:25 UTC Dec 22;
no Drive/artifact download, device unproven. Storage
98.145GB/100GB (98145084887 B measured), headroom 1.855GB.
Rounds 1-11 f3b1f94..3c3ddfd vs 0.90 base 190bcb4.
CI 50929494539 (3c3ddfd round11) QUEUED at check (one batched
gh run list). BLOCKER this round: a system execution-risk
notice on the repo-content tool result forbids running
git/build/test/edit inside it without Hamza's plain-words
approval, so the two proven fixes below are specified exact
but NOT applied, host tests NOT rerun, nothing committed/
pushed. Audit/packaging-prep/test-matrix done read-only.

## 1. Full diff audit rounds1-11 vs 0.90 (behaviour/verdict/risk)
R1 declared-slot binds (binds_pf; risk parser miss=extra bind
only, unparsed=full scan), immediate Cmd recording removed
(deferred exact), decoupled present bound1 (blits_new/
blit_retry), clear coalesce v1, slow-CB log + passes/attach/
copy/maps_pf, ring_full. Risk: present queue order, dirty retry.
R2 resource-keyed pended clears + matching-only flush +
DSV flags (clear_pend/drop, brk_*), ring inflight-skip +
touched-mask + overflow pool32MB (ring_ovf/back), PS-UAV
placeholder, spaced slot parser, ASTC over-budget mip_drop
(ph_srv, pipe_fail_vs/ps). Risk: clear flush completeness.
R3 log gate lock-free, per-draw hoist, buf_lens mask+cache
(lens_skip), pipeline-key cache+word hash, find_ctx cache,
OM dedup, cb_stale aggregate, big_ps counter, copy_bytes
complete (om_dedup/cb_stale/big_ps). Risk: cache invalidation
(alias/shutdown audited), lens zero for undeclared (exact).
R4 guest-Low ini at fx0 10 keys->0 (guest_low, added R6),
big_ps quad/geo, attach ld/st split, bpp fixes. Risk: guest
quality visual change (intended Low), display/VSync untouched.
R5 guest-Low write+section-delete suppression, GetString 0,
shadow_ps_create. Risk: in-game quality changes at fx0 do
not persist (documented, host preset governs).
R6 per-handle file lock+pin, ASTC sidecar lock, Bink
ShouldSkip/Goto/Wait, audio bounded catch-up 8 + queue truth
(au_queue_ms/au_underrun_new), present bound2, load_* split,
bink/guest_low/uplay_save_wr. Risk: pin protocol, catch-up
burst bounded by ring16384+queue cap4.
R7 exact tex_bytes, ASTC budget drop at Low, ram_split/live/
destroys/pad/fixed/ovf/guest arena, drawable pool3
(drawable_wait_max), release erases clears/lists, pressure
frees ovf/staging/fn (pressure_freed_mb), archive err
accounting, pipe_fail first/distinct, recipe op_a pack,
building progress kept on fail, marker needs archive.
Risk: budget gate timing shifts, pressure fn recompile.
R8 content: array/cube/3D/MS view subsets + desc word d,
clear key mip/slice+double+fallback narrow (content=),
depth copy/resolve (depth_copy), format map 88/90/91/92/93,
blend SRC1, sampler filter/border, cube-array,
PixelFormatView usage, downgrade downsample, scissor/vp
reset, strip-cut split, adjacency/patch skip, packed vertex
formats, ClearUAV pattern, copyRegion box. Risk: widest
surface; vertex enum broke CI R8/R9 (fixed R10, unproven
until R11 CI runs).
R9 input source merge touch0/GC1, touch triggers+look pad,
deadzone, multi-touch, lifecycle clearTransient, audio
foreground restart, thermal counter only, fpsCap fiction
removed (=0), settings next-launch truth+clamps, Uplay clock
at guest entry, mouse clamp, packet-on-change, GCKeyboard/
Mouse (ctrl2=). Risk: GC API names compile (CI pending),
GCMouse deltaY sign device-unproven.
R10 translator gather swizzle/component, ulong structured/
TGSM bounds, atomic OOB drop+cmp_exch (39 MSL regen local,
manifest sha256 3a5ca4ad..., 14194 verify), archive dirty-
gate serialize (build= arch_mb/add_ok/ser_ms/ser_skip/
fncomp/build_ms/prebuild_ms/recipes_exact_total/dupes/
cmp_lod/gs_fb/hsds_fb), MSL identity invalidation (archive+
markers deleted on change, keys/recipes kept), recipe dedupe
compaction, progress label truth. Risk: first launch full
rebuild (intended), identity written before rebuild done
(audited safe: markers absent/arch>0 gates force resume).
R11 condvar waits (wake), lock-free CS hash + re-init clear
(cs/cont/cs_wait_ms), Darwin QoS (thr/prio), heap coalesce+
realloc-inplace+zero-out-of-glock (coal/realloc_ip/frag),
setvbuf256KB read handles, read histogram+forge/pck census
(rdh/forge_rd/pck/gfsdk), audio adaptive poll, GFSDK log
sample. Risk: lost wakeup (all signal paths broadcast under
glock; SetEvent/ReleaseSemaphore/overlapped/thread-exit
audited; ReleaseMutex not imported by guest, no path),
QoS BACKGROUND starvation (Win32 idle semantics; prio
counters judge), coalesce VA merge (protect reset on reuse).

## 2. Interaction hunt (named pairs)
- guest-Low+SSAO/rain/fog: SSAO=0 alone killed dispatch+copy
  class (R5 matrix); host fog/rain CS skips stay as belt-and-
  braces. If guest never issues fog/rain CS at Low,
  fog_skip/rain_skip may read 0 on 0.91 — that is success,
  judge err_new/fps, not skip counts. VolFog guest0 + host
  skip redundant-safe. ShadowQuality0 shrinks CSM kernel;
  big_ps_quad/geo + shadow_ps_create judge scene.
- declared binds+placeholder: declared missing/wrong-kind
  still placeholder (CB/SRV/PS-UAV/class/depth/cmp); class
  placeholder loops run after bind_srv_sampler and overwrite
  typed classes; undeclared slots keep prior encoder state
  (shader cannot read them). VB buffer30-i overlap with
  structured 16..30 is pre-0.90 design, unchanged.
- clear coalesce+depth copy: flush matching (dst+src) before
  copy/copyRegion/resolve/dispatch/draw-alias/present;
  depth copy/resolve now encoded (depth_copy). PROVEN BUG
  (R7xR8): ac4_metal_release erases G.clear_rtv/dsv by raw
  handle h, but R8 keys are (res<<32|mip<<16|slice), so the
  erase NEVER matches: pended clears of a released resource
  survive forever (leak + stale clear if handle value is
  reused for a new resource). Exact fix: in release, erase
  every entry with ac4_metal_clear_key_res(k)==res_key(h)
  (compute before G.res.erase(h)), both maps. Host test:
  clear-key res extraction already asserted; add release-
  sweep model assert in metal_backend_test.
- decoupled present+bound2+drawable3: bound2 inflight pcb +
  compositor hold < pool3, nextDrawable cannot block guest
  behind seconds CBs; drawable_wait_max_ms judges. Exception
  paths decrement only own counted slot; format mismatch
  dirty=false permanent (no retry storm). Background returns
  before dirty set, 33ms pace kept.
- ring overflow+CB resolve: chunk gen=commit_seq_next;
  recycle only gen<=cb_done_upto AND >=3 presents; discarded
  CB (timeout/background) does not advance seq, chunk stays
  append-only current-gen (safe). cb_latest resolves owner
  ring_buf (ARC strong, survives pressure chunk erase;
  contents preserved). Past 32MB cap backing fallback +
  ring_back counter (corruption class returns only there).
- file locks+save: pin/flock/closing audited; close waits
  flock, fclose, pinned waiters abort on closing; slot reuse
  blocked while refs>0; save fsync blocks only its handle;
  setvbuf only rb handles, write/save flushing exact prior.
  Lock order: ac4_file_lock->glock only in CloseHandle
  non-file path; no glock->ac4_file_lock path found.
- Bink skip+audio catchup: independent (Bink movie audio
  still not decoded, open; Wwise catch-up bounded 8 quanta).
  Skip reduces decode load; bink=.../skip + au_underrun_new
  judge together on logos/attract.
- input merge+Uplay: GC B masked while suppressed (R9);
  touch B/Esc/mouse suppressed; clock from guest entry.
  Held-past-window: touch B/mouse do not register until
  re-press (intended); GC B can register on next element
  change after window (minor, supp counter judges).
- archive identity+manifest: identity = v93r10 count+bytes+
  names/sizes FNV + manifest FNV; manifest NOT in phase92
  packaging list (see §4) — without it mh=0 and identity
  still changes via 39 files' sizes (+28101B), but bundle
  shader_manifest.txt as R10 ordered. .keys/.recipes kept.
- wait condvar+APC: APCs same-thread only, check-once then
  condvar sleep exact; SleepEx alertable same. WFMOEx same.
- QoS+audio: audiocb thread is a guest thread (default prio
  unless guest sets it); adaptive poll [500us,5ms] + catch-up
  8 unchanged; if guest sets it <=-2 BACKGROUND could starve
  it — prio hi/lo + au_underrun_new judge, no pre-emptive
  change (guard sound).

## 3. Verdict/session length, caps, identity
AC4VERDICT literal 2583 chars, rendered ~2.6-3.0KB every
~10s; AC4PERF ~0.45KB/2s; AC4SESSION ~0.35KB/10s (also in
ac4.log). ac4.log growth ~550B/s, runtime cap 240KB trigger/
160KB tail keep (~5min retained), ac4-stderr.log same cap,
ac4-session.log trimmed 32KB tail, bake/crash/marker launch
trim 128KB. All sendable <256KB. No duplicate keys in
verdict format (checked); au_drift_ms and au_queue_ms carry
the same value (R6 renamed semantics, kept for parsers).
PROVEN GAP: verdict/session carry no build identity; launch
line has version but tail-trim can cut it. Exact fix: add
ver=<CFBundleShortVersionString>/<CFBundleVersion> to both
AC4VERDICT and AC4SESSION format+args in AC4Perf.m (bundle
info read once). Every R1-11 fix has a verdict field (§1).

## 4. Packaging preparation ONLY (dry-run listing, no IPA)
- tools/package_ipa.sh is the DATA-LESS path: it REJECTS
  msl/*.msl/pipeline_keys in bundle (exit4) — NOT the final
  bundled-MSL IPA path (phase80 note). Its expanded-plist
  guard (reject $(...) anywhere, require bundle id/version/
  executable, arm64 Mach-O) is the model; repack tool
  tools/repack_ipa_expanded_plist.py --verify-only enforces
  same + byte-identical non-plist entries.
- Final path = phase92_build.sh shape, but that script is
  STALE for 0.91: hardcodes CI run 50890262255 (0.90 objects),
  ci_dl92, TheGoodPirateFull92, assert "0.90", output
  TheGoodPirateFull-0.90.ipa, and omits shader_manifest.txt.
  Reusing it blindly packages 0.90 objects. Prepare
  phase93 variant at final: CI objects from the round-final
  successful run, ld64.lld-23 link minus AC4BootFnsStub,
  strip, adhoc_sign.py <exe> local.hamza.thegoodpirate.full
  src/ios/TheGoodPirate.entitlements + --verify (increased-
  memory-limit claim), plist expand bundle id/executable,
  assert no $( and version, zip entries exactly:
  Payload/TheGoodPirateFull.app/TheGoodPirateFull (+x)
  Payload/TheGoodPirateFull.app/Info.plist (expanded)
  Payload/TheGoodPirateFull.app/pipeline_keys.bin (6048B)
  Payload/TheGoodPirateFull.app/pipeline_recipes_seed.bin
  (779000B)
  Payload/TheGoodPirateFull.app/bink_pre/{TWIMTBP,
  abstergo_logo,ac4bf_logo,warning_disclaimer}.mp4 (4)
  Payload/TheGoodPirateFull.app/msl/*.msl x14194
  (170803893B raw, manifest bytes=170803893 sha256=
  3a5ca4ad5a7f889c34d682ecf3f742d00d9912a61e1ba83711c1b8caeddbfa9a)
  Payload/TheGoodPirateFull.app/msl/shader_census.txt (98B)
  Payload/TheGoodPirateFull.app/msl/shader_manifest.txt
  (125B, NEW vs 0.90)
  Total entries 14204 (0.90 was 14203), msl 14194, game
  .forge/.pck/.bk2 count 0. Derived never public; CI shell-
  safe only, artifact download only at final build step.
- Version bump exact spots (final only, NOT done): 
  src/ios/Info.plist CFBundleShortVersionString 0.90->0.91
  and CFBundleVersion 90->91 (only version strings in repo;
  0.90 in comments = proof history, keep). Packaging assert
  string updated to 0.91 in the phase93 script copy.
- Signature/entitlement: adhoc placeholder claiming
  com.apple.developer.kernel.increased-memory-limit
  (src/ios/TheGoodPirate.entitlements, only key); verify
  pages + entitlement readback; sideloader re-signs, App ID
  capability Gate B unchanged.
- Drive replace (final only): same file
  1EmElndiySVsg8I6G8zLJRrRA_s11DJGO replaced, remote size/MD5
  equal to local, link anyone-with-link only on Hamza order
  for that link; clean own intermediates after, keep prior
  stripped rollback. 0.90 IPA on disk 110254612B.
- Storage peak estimate final: CI objects + unstripped +
  stripped + IPA(~110MB) + zip staging; phase92 shape peak
  well under 1GB, headroom 1.855GB; check du before, clean
  own trash after. No download/extraction this round.

## 5. Test matrix for Hamza final (numbered, verdict-mapped)
1. First launch building: progress to 100%, label truth;
   build= build_ms/prebuild_ms arch_mb/add_ok/ser_skip,
   bake log ok/fail vs 14194, msl identity changed line.
2. Census: shaders 14194 built/skipped truthfully, marker
   only ok==n; built/cs_pipe/arch ok/fail, pipe_fail first/
   distinct, fncomp.
3. Menu: fps~30, presents/blits track; fps/blits_new/
   drawable_wait_max_ms, guest_low reads>0, [guest-low] lines.
4. Sound: menu+scene audio, no gaps; sound=OK submits/peak,
   au_queue_ms small, au_underrun_new ~0 after load.
5. Control: touch stick/buttons/LT/RT/look-drag camera,
   A confirm B back after Uplay window; control=OK ctrl2=
   pad/btn/trig/supp/conf/clamp, fpscap0.
6. Saving/loading: save+load slot, black screen duration;
   save_wr_kb>0, load_* split (rd/forge/wr/open/flush/wait/
   pipe/texup/commit/lock), io_lock_ms, uplay_save_wr.
7. Cutscene: logos/attract + in-game cutscene watchable,
   no white/black freeze; bink opens/doframe/decoded/skip,
   blits_new>0, watch=, frame_p50/p95.
8. Scene FPS/RAM/blocks: fps vs 3.5, ram vs cap2048, grey/
   white/blue blocks; fpsv/ramv/blocks, disc_new/err_new/
   skip_new, binds_per_frame/passes_pf/attach/copy_mb_pf,
   big_ps_quad/geo, shadow_ps_create, content=clearW/B/K,
   ph_srv/astc_ph_live, ram_split, ring_ovf/ring_back~0,
   fog_skip/rain_skip (may be 0 at guest-Low, §2), runtime=
   thr/prio/cs/cont/wake, rdh/forge_rd/pck, frag.
9. Relaunch: building skipped (markers+archive), menu fast;
   build_ms small, arch_mb stable, recipes exact_total/dupes,
   session previous line present.
10. Background resume: Control Center/home 30s, return, no
    stuck input/black; ctrl2 clears, bg presents/discards,
    sound resumes, blits_new resumes, thermal=.

## 6. CI status all rounds (batched check, no artifact dl)
R1+R2 50905666787 success; R3 50909532204 failure (infra
cancelled/no-steps shape); R4 50913208314 success; R5
50923036848 success; R6 50924394621 success; R7 50925140051
failure compile (@try/@catch, fixed R8); R8 50926316647
failure (vertex enum, fixed R10); R9 50927257221 failure
(same enum); R10 50928708779 failure (VC block capture,
fixed R11); R11 50929494539 QUEUED. Rounds8-11 code compile
NOT proven until R11 CI completes. No push this round
(blocker above + nothing applied).

## Round12b applied (Hamza ordered keep fixing; parent
authorized edit/test/commit; NO IPA before 03:25 UTC Dec22)
1. Pending-clear release sweep (§2): ac4_metal_release now
   computes clear_res=res_key(h) BEFORE G.res.erase(h) and
   sweeps both clear_rtv/clear_dsv erasing every entry with
   ac4_metal_clear_key_for_res(k,clear_res) (new header
   predicate on clear_key_res); G.lists.erase(h) kept.
   Host test: release-sweep model in metal_backend_test
   (all mip/slice of released res go both maps, other res
   stays, composite key != raw handle).
2. Build identity (§3): AC4BuildVer() in AC4Perf.m reads
   CFBundleShortVersionString/CFBundleVersion once
   (dispatch_once, ? fallback); ver=%@ added first field
   after AC4VERDICT and AC4SESSION (AC4Perf.m only;
   AC4Game guest-entry session line unchanged per spec).
Host tests PASS: metal_backend_test, kernel32_test
(AC4_INI_PERSIST=1: 607 checks 0 fail; =0: 517/0; link
recipe needs bink_video_stub.c, header recipe stale),
input_state_test, audio_backend_test, astc_sidecar_test,
dxbc2msl_test.py, pix45_raster --self-test.
Shim: metal_backend_apple.mm 0 errors; AC4Perf.m 23 =
HEAD baseline 23, none in new code. CI real SDK is proof.
CI 50929494539 (round11 3c3ddfd) still QUEUED at batched
check. Shell-safe push + dispatch of round12b commit
follows; its CI is the R8-12 compile proof. Device
unproven. Storage 98.145GB/100GB, own /tmp trash cleaned,
derived never public, no IPA/Drive/artifact.

## Open list (numbered)
1. DONE round12b: §2 sweep + §3 ver= applied, host tests
   + shim above, commit + shell-safe push/dispatch.
2. CI 50929494539 + round12b dispatch results (R8-12
   compile proof).
3. Final after 03:25 UTC only: version bump §4, phase93
   packaging script from final CI objects, IPA, verify
   entries14204/msl14194/game0/plist/signature, Drive
   replace same file, numbered test matrix §5 to Hamza.
4. Device judges: guest-Low scene effect, big_ps, load_*
   split, QoS, GCKeyboard/Mouse, GCMouse sign, depth copy.
5. Still open unproven: shadow-PS skip (Hamza visual judge),
   DontCare, UPLAY save persistence, Bink movie audio,
   sample_c_lz LOD, ftoi saturation, GS/HS/DS emulation.
