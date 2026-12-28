# phase366 - keep passes, speed them: SRV Res+owner cache - NO IPA
Hamza 2026-12-28: "Keep the pases and speed them up".
No pass removed/merged/skipped. Tasked as phase365;
parallel phase365 4e090f3 (sampler Res cache) landed
mid-work, waited and renumbered, none of its work swept.
NO IPA: Hamza choice pending (standing rule no IPA
until 1000% sure / he explicitly asks a named test).

Evidence (code + 1.19): worst CB 113 passes/1084 draws/
13018 binds gpu7761ms, err10-13 disc37 tornskip25.
bind_srv_sampler tex_of+buf_of+buf_view_offset did 3-5
hash finds per declared slot on every bind-plan miss,
class-placeholder loops (depth/tex3d/ms/cube/array)
re-tex_of'd the same SRV slots in the same draw, CS
loop resolved all 31 slots per dispatch + class loops
again. VB/CB/OM-UAV/sampler already had set-time Res
caches (round14/362/365); SRV never did.

Fix: per-ctx srv_res/srv_owner[6][64] filled at CT_SRV
set, lazy-fill miss exact prior, cleared on release +
phase361 replace sweeps (handle or Res/owner match).
srv_tex_buf/srv_tex_of derive tex/buf/offset zero
finds on hit (phase362 derivation, shared
ac4_metal_buf_view_off phase127 bound); owner-is-view
falls back to tex_of/buf_of recursion exact prior
(host-tested ac4_metal_srv_cache_usable); nil Res/owner
entry re-resolves instead of serving nil forever.
Counter srv hits/miss census part2c next to samp.
Identical tex/buf/offset bound by construction;
phase229/356-365 + menu/sound/control/all14194/
wholegame/save/640x360 guarded. fill_buf_lens still
resolves per lens slot (next sink candidate).

Host metal_backend_test PASS incl 4 phase366 asserts,
apple.mm syntax rc0 via metal shim. Storage
91,712,591,626 B (~91.71GB/100GB) checked, nothing
deleted, dirty tools untouched, no IPA built/packaged/
uploaded/sent, nothing pushed, derived local only.
Phone unproven until Hamza explicitly asks a named
private test; judge srv hits>>miss with err/disc same
or better = encode saving real; hits=0 or any visual
regression = undo phase366 exactly. Encode CPU only:
no scene-fps/blocks claim (GPU-bound worst CB).
