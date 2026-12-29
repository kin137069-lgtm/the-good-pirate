# phase395 - keep passes, speed them: VB-min scan skip, local only
Hamza 2026-12-28: "Keep the pases and speed them up";
phase380 private test 1.20/120 sent and tested, NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Tasked
as phase394; a parallel phase394 (df06b29 quarantine
verdict cache) landed mid-work, waited, removed my
intertwined edits, renumbered to 395, none of its
work swept. Storage 92,880,770,689 bytes
(~92.88GB/100GB) checked, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local,
nothing pushed.

Evidence (code): every encoded draw scanned all 16
VB slots (handle + held Res + bdesc.byte_width deref)
for the phase121 note_op vbmin fault-naming value,
although VB h/res mutate only in replay CT_VB
(grep-proven sole assignment site; phase386 skip =
identical handle + held Res, no change), release /
replace Res resets both bump res_gen, and bdesc is
written only at buffer create. Consecutive draws
repeat the same VB set, so the scan re-derived the
identical minimum every draw (~1084 draws worst
1.19 CB).

Fix: ac4_metal_vbmin_plan_hit in the header; per-ctx
vb_input_gen bumped on every CT_VB re-resolve (the
set_res_miss path; phase386 skip bumps nothing).
Cached vbmin keyed ctx uid + vb_input_gen + res_gen:
repeat skips the 16-slot scan and serves the exact
cached value to note_op; any gen change re-runs the
exact prior scan and refills. Clear-state mints a
fresh ctx uid; shutdown invalidates. Counter vbmin
skip/miss census part2c next to qplan.
Phase229/356/360/361/363-366/368-394 +
menu/sound/control/all14194/wholegame/save/640x360
guarded.

Host metal_backend_test PASS incl 5 phase395 asserts
(cc test+metal_backend.c+metal_format.c); census
part2c format/args 149/149; apple.mm shim syntax 94
errors = same count as HEAD phase394 under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU only,
phone unproven; judge vbmin skip>>miss with
err/disc same-or-better on a later test Hamza asks
for, else undo phase395 exactly. No IPA built/
packaged/uploaded/sent, nothing pushed.
