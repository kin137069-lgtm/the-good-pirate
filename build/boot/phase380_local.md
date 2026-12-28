# phase380 - keep passes, speed them: VB plan skip - test IPA at 380
Hamza 2026-12-28: "Keep the pases and speed them up",
"Send ipa test when you give arrive on phase380".
No pass removed/merged/skipped. Storage ~92.07GB/100GB
checked, nothing deleted, dirty tools untouched.
Phase379 landed parallel (7c19951 recorded-key cache)
and swept in this agent's PS UAV plan skip; guarded.

Evidence (code + 1.19 worst CB 113 passes/1084 draws/
13018 binds gpu7761ms): used19 placeholder scan + VB
loop (16 slots, Res/ring/guest_len derivation + bc
desired-state checks) ran every draw even on a
bind-plan hit, although consecutive draws repeat the
same layout/VB set and the live encoder already holds
exactly those vertex binds (bind-plan hit = SRV/CB
block skipped, nothing overwrote vertex indices 14-30;
CB binds slots<14, lens15 only on plan miss).

Fix: snapshot layout identity + used-mask + all 16
VB handle/offset/stride/Res/ring-offset; hit only on
bp_hit + identical inputs + res_gen match, cleared in
end_encoders with bind_plan/uav_plan. Miss is exact
prior used19+VB loops. Counter vbplan skip/miss census
part2c next to uavplan. Phase229/356-379 + menu/sound/
control/all14194/wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 5 phase380 asserts.
Private test 1.20/120 built from this phase on Hamza's
phase380 order; judge vbplan/uavplan/reckey + 356-378
counters vs 1.19 (err10-13 disc37 tornskip25 menu33
scene2-5.5), else undo ineffective exactly. Encode CPU
only, phone unproven until Hamza tests.
