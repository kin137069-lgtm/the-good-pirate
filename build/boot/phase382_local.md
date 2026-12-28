# phase382 - keep passes, speed them: bind-plan generation shortcut, local only
Hamza 2026-12-28: "Keep the pases and speed them up";
phase380 private test 1.20/120 sent, NO further IPA
until sure it works or Hamza explicitly asks again.
No pass removed/merged/skipped. Storage ~92.62GB/100GB
checked, nothing deleted, dirty tools untouched.

Evidence (code + 1.19 worst CB 113 passes/1084 draws/
13018 binds gpu7761ms): the bind-plan hash mixed every
declared VS/PS SRV/sampler handle + lens-feeding OM UAV
handle on every draw (up to ~90 mixes/draw) although
those handles mutate only in replay CT_SRV/CT_SAMPLER
(VS/PS) and CT_RT_UAV (grep-proven sole assignment
sites), and shader slot masks are set once at create.

Fix: per-ctx bind_input_gen bumped only on actual
handle change at those three sites; unique ctx_uid per
Ctx object (clear-state/deferred reset assign fresh
Ctx{} = fresh uid). Filled plan records uid/gen/VS/PS
shader identity; same uid+gen+shaders+res_gen in the
live encoder = declared inputs identical, hash skipped,
bp_hit exact (UAV/VB/CB plans unchanged). Any mismatch
= exact prior hash path; a hash hit refreshes the
shortcut identity so an undeclared-slot change does not
force the hash again next draw. Counter bpgen
skip/miss census part2c next to cbplan. Phase229 and
phases356-381 + menu/sound/control/all14194/wholegame/
save/640x360 guarded; nothing in 356-381 undone or
stacked on before Hamza's 1.20 logs arrive.

Host metal_backend_test PASS incl 6 phase382 asserts.
Encode CPU only, phone unproven; judge bpgen
skip>>miss with err/disc same-or-better on a later
test Hamza explicitly asks for, else undo phase382
exactly. No IPA built/packaged/uploaded/sent, nothing
pushed.
