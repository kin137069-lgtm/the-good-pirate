# phase397 - keep passes, speed them: eff pending-clear verdict cache, local only
Hamza 2026-12-28: "Keep the pases and speed them up";
phase380 private test 1.20/120 sent and tested, NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Tasked
as phase396; parallel phase396 bb203a0 landed
mid-inspection, waited and renumbered, none of its
work swept. Storage 92,881,297,363 bytes
(~92.88GB/100GB) checked 2026-12-29 00:32 UTC,
nothing deleted, dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched,
derived local, nothing pushed.

Evidence (code): ensure_render_encoder calls
eff_has_pending_clear on every draw (twice when the
pass breaks). While any clear was pending, each call
re-derived up to 9 clear keys - clear_key_of did
find_res plus res_key re-find, 2 hash finds per
RTV/DSV slot - plus clear-map counts, although the
verdict is fully named by the exact RTV[8]/nrtv/DSV
handles, clear_gen (bumped at every clear-map
insert/erase, grep-proven all sites) and res_gen
(release/replace bump it; view resource/vdesc/
view_kind are written only on a fresh Res at
create/alias). Phases390/393 cached the draw/dispatch
clear scans; this per-draw verdict was not cached.

Fix: ac4_metal_eff_clr_plan_hit in the header.
Cached verdict keyed by exact handles + clear_gen +
res_gen: repeat skips key derivation and returns the
identical verdict, any change re-runs the exact
prior scan. Fill only when every consulted nonzero
handle resolved to a Res, so a later create under a
previously-unknown handle is never masked (phase390
completeness class). clear_key_of now derives its
key from the single find_res result via
clear_key_of_res (res_key re-find removed, identical
key by construction). Empty clear maps keep the
exact prior early false, uncounted. Counter effclr
skip/miss census part2c next to scenestate.
Phase229/356/360/361/363-366/368-396 +
menu/sound/control/all14194/wholegame/save/640x360
guarded.

Host metal_backend_test PASS incl 6 phase397 asserts
(cc test+metal_backend.c+metal_format.c); census
part2c format/args 153/153; apple.mm shim syntax 94
errors = HEAD phase396 under clang++-23 -D__APPLE__
-Itools/metal-shim -fblocks -ferror-limit=0, zero in
new code. Encode CPU only, phone unproven; judge
effclr skip>>miss with err/disc same-or-better on a
later test Hamza asks for, else undo phase397
exactly. No IPA built/packaged/uploaded/sent,
nothing pushed.
