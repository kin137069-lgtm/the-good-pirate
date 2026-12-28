# phase361 - keep passes, speed them: res-replace stale-cache guard - NO IPA
Hamza 2026-12-28: "Keep the pases and speed them up",
1.19 improvements kept (phase229 guarded, not undone).
No pass removed/merged/skipped. 15-min stuck-check
respawn; no parallel phase361+ at start (HEAD 06b6f40
phase360), dirty tools/ untouched, none swept.

Evidence (code + 1.19 phase355): err10-13, fault top
key 028ab90024cb6659, disc37 tornskip25, worst CB
113 passes/1084 draws/13018 binds gpu7761ms. Phase359
named next class SRV texture lifetime. Proven hole:
res_gen (the bind-plan handle-reuse guard) bumped only
in ac4_metal_release. Every create_*/alias_resource
stored a fresh Res under its handle with no guard, so
overwriting/repointing a still-live handle (no release
in between; texture1d/3d create already anticipates a
live predecessor for resident-byte accounting, alias
repoint already cleared the IB cache in round13) left
handle-keyed caches serving the old object. Bind plan
hashes handle values only, so it hit and skipped the
SRV/sampler/class-placeholder rebind, keeping the
stale -- possibly wrong-class (depth/cube/ms/array/
tex3d/cmp) -- texture bound in the live encoder:
GPU fault/stall class err10-13. cached_res slots
(shader/layout/blend/depth/raster/ib) and CB/VB Res
caches likewise served the released-in-spirit object.

Fix: note_res_replace(h, r) before all 11 G.res stores
(swapchain, alias, buffer, texture2d/1d/3d, view,
shader, layout x2, state). Fresh handle (normal create)
or same object = exact prior, one hash find per create,
zero draw-path cost. Different object under a live
handle: res_gen++ (next draw rebinds desired state;
bc_*/cc_* identity caches encode only real changes),
IB cache + per-ctx Res caches naming handle/old object
dropped mirroring the release sweep, counter resrepl
in census part2c next to bindplan. Decision helper
ac4_metal_res_replace_stale host-tested. Phase229/
356/357/358/359/360 + sound/menu/control/all14194/
skip-hold/autostart guarded, no behaviour change on
the normal create path by construction.

Host metal_backend_test PASS incl 4 phase361 asserts;
metal_backend_apple.mm clang++ -fsyntax-only
(metal+ios shims) rc0. Storage 91,761,327,885 B
(~91.76GB/100GB) checked first, nothing deleted,
dirty tools untouched, no IPA built/packaged/
uploaded/sent, nothing pushed, derived local only.
Phone unproven until Hamza explicitly asks a named
private test; judge resrepl>0 with err/disc/tornskip
same or better = stale-bind class was live; resrepl=0
with err same = not this class, undo phase361 exactly
and isolate the next fault class. This does not claim
to fix scene fps/blocks (GPU-bound worst CB
gpu7761ms); it removes a proven stale-bind fault
source while keeping every pass.
