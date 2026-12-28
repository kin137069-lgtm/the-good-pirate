# phase365 - keep passes, speed them: sampler Res cache - NO IPA
Hamza 2026-12-28: "Keep the pases and speed them up".
No pass removed/merged/skipped. NO IPA: Hamza choice
pending (asked when next IPA; standing rule no IPA
until sure works / he explicitly asks a named test).

Evidence (code + 1.19): worst CB 113 passes/1084 draws/
13018 binds gpu7761ms, err10-13 disc37 tornskip25.
Sampler state was the last per-bind Res re-resolved by
hash find on every use: bind_srv_sampler declared slots
per bind-plan miss, cmp-placeholder scan per miss, and
the CS sampler loop all 16 slots per dispatch (phase360
cc-cache skips the encode, not the find_res). VB/CB/
OM-UAV got set-time Res caches (round14/362/363),
samplers never did. Sets << draws/dispatches.

Fix: per-ctx sampler_res[6][16]+handle filled at
CT_SAMPLER set (find_res once per set), lazy fill on
miss exact prior, cleared in release sweep and phase361
note_res_replace sweep (handle/clear_res/old-object
match, mirroring om_uav). All 4 use sites via
sampler_res_of; hit decision host-tested
ac4_metal_samp_cache_hit (0 handle never hits, default
sampler path exact prior). Counters samp hits/miss in
census part2c v100 next to efftex. Identical sampler
state bound by construction; phase229/356-364 +
menu/sound/control/all14194/wholegame/save/640x360
guarded.

Host metal_backend_test PASS incl 4 phase365 asserts.
Storage 91,712,118,806 B (~91.71GB/100GB) checked
first, nothing deleted, dirty tools untouched, no IPA
built/packaged/uploaded/sent, nothing pushed, derived
local only. Phone unproven until Hamza explicitly asks
a named private test; judge samp hits>>miss with
err/disc same or better = encode saving real; hits=0
or any visual regression = undo phase365 exactly.
Encode CPU only: no scene-fps/blocks claim (GPU-bound
worst CB); next sink faulting draw/resource isolation
for err10-13 if 357/359/361 counters come back zero.
