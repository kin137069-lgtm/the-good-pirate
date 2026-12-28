# phase383 - keep passes, speed them: fixed-state plan skip, local only
Hamza 2026-12-28: "Keep the pases and speed them up";
phase380 private test 1.20/120 sent, NO further IPA
until sure it works or Hamza explicitly asks again.
No pass removed/merged/skipped. Storage ~92.62GB/100GB
checked, nothing deleted, dirty tools untouched.
(Tasked as phase382; parallel phase382 70f15fb landed
mid-work, waited and renumbered, none of it swept.)

Evidence (code, worst 1.19 CB 1084 draws): after the
phase379-382 plan skips, apply_render_state still ran
the fixed-state head on every draw: depth/blend/raster
cached_res resolves (ResPtr copies), pass-used learning
(depth words + 8-index blend mask scan), then stencil/
cull/winding/fill/depth-bias/blend-colour/viewport/
scissor compares + finite_or/memcmp work, although
bc_* fixed state is written nowhere else in-encoder
(grep-proven: only this block + bc_reset) and
consecutive draws repeat the identical state.

Fix: exact input snapshot (depth/blend/raster handles
+ cached Res ptr/slot-h, stencil_ref, blend_factor,
nvp/vp[0], nsc/sc[0], attachment identity+size,
default-depth identity) + res_gen, live encoder only,
cleared in end_encoders with bind/uav/vb/cb plans.
Hit re-applies pass-used ORs (stencil/depth/color mask
post-fill values) and replays repeat census deltas
(res-cache, red-depth incl. folded depth encode,
red-blend-vp-sc incl. uncounted encodes via bc-change
detection, red-raster=4 always-performed compares,
depthclip/depth-bias/vp/sc census). Any input change
misses to the exact prior block. Placeholder 14/15
stays outside the plan (VB15/lens overwrite vertex
slot 15, so its bc state is not fixed-state-owned).
Counter fxplan skip/miss census part2c next to cbplan.
Phase229/356-382 + menu/sound/control/all14194/
wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 4 phase383 asserts;
apple.mm shim syntax rc0, zero errors. Encode CPU
only, phone unproven; judge fxplan skip>>miss with
err/disc same-or-better on a later test Hamza asks
for, else undo phase383 exactly. No IPA built/
packaged/uploaded/sent, nothing pushed.
