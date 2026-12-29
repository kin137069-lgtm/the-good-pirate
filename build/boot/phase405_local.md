# phase405 - keep passes, speed them: UAV-plan generation shortcut, local only
Hamza: keep the passes and speed them up; phase400
private test 1.21/121 sent, NO further IPA until sure
it works or Hamza explicitly asks again. No pass
removed/merged/skipped. Tasked as phase404; parallel
phase404 532c266 landed during inspection, renumbered
to 405, none of its work swept. Storage 93,263,223,649
bytes (~93.26GB/100GB) checked 2026-12-29, nothing
deleted, dirty tools/build_fast.sh + untracked join
tools/phase101_budget.py untouched, derived local,
nothing pushed.

Evidence (code): the phase379 UAV plan re-compared
all 15 OM UAV handles on every draw although om_uav
mutates only in replay CT_RT_UAV (grep-proven sole
assignment site), where every actual handle change
bumps bind_input_gen (phase382), and clear-state
mints a fresh ctx uid. Consecutive draws repeat OM
UAV state (phase379 uav_plan_skip exists for exactly
that), so the compare was re-proving an unchanged
snapshot.

Fix: ac4_metal_uav_gen_hit in the header. Gen hit
(bind-plan hit + same ctx uid/bind_input_gen/PS
identity/res_gen) skips the compare and takes the
identical phase379 skip path; any mismatch runs the
exact prior 15-handle compare, and an exact hit or
fill refreshes the recorded identity. Counter uavgen
skip/miss census part2c next to shres. Phase229/356/
360/361/363-366/368-404 + menu/sound/control/
all14194/wholegame/save/640x360 guarded; zero-counter
undos (391: 357/358/359/362/367) stay undone.

Host metal_backend_test PASS incl 7 phase405 asserts
(cc test+metal_backend.c+metal_format.c); census
part2c format/args 169/169; apple.mm shim syntax 94
errors = HEAD 532c266 under clang++-23 -D__APPLE__
-Itools/metal-shim -fblocks -ferror-limit=0, zero
in new code. Encode CPU only, phone unproven;
judge uavgen skip>>miss with err/disc same-or-better
on a later test Hamza asks for, else undo phase405
exactly. No IPA built/packaged/uploaded/sent,
nothing pushed.
