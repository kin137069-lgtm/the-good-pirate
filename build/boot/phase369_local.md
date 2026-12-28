# phase369 - keep passes, speed them: lens/class cached Res - NO IPA before 380
Hamza 2026-12-28: "Keep the pases and speed them up",
test IPA at phase380. No pass removed/merged/skipped;
369 of the road to 380. Storage checked first
91,718,879,648 B (~91.72GB/100GB), nothing deleted,
dirty tools untouched.

Evidence (code + 1.19 worst CB 113 passes/1084 draws/
13018 binds gpu7761ms): fill_buf_lens runs per draw
(PS) and per dispatch (CS) but its SRV branch still
buf_of+view_len_clamped (find_res x~4/slot: buf_of,
view_num_stride, guest_buf_len, buf_view_offset) for
every declared structured slot, and its OM UAV branch
did the same x7, although SRV Res+owner cached phase366
and OM UAV cached phase362; CS UAV branch got the
cached path phase368, render side never did. PS UAV
typed-class loop also tex_of per class slot per draw.

Fix: om_uav_res_of/om_uav_tex_of mirror phase368 CS
contract (hit decision ac4_metal_om_uav_cache_hit
host-tested, owner-is-view fallback tex_of/buf_of exact
prior, nil entry re-resolves, cache cleared release +
phase361 replace sweeps already). fill_buf_lens SRV
branch via srv_res_of, OM UAV branch via om_uav_res_of,
both view_len_from_res identical num/stride/guest/offset
(phase368 derivation); class loop via om_uav_tex_of.
Existing srv/omuav hit/miss counters prove landing on
phase380 test; identical lens/tex bound by construction.
Phase229/356-368 + menu/sound/control/all14194/
wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 5 phase369 asserts.
No IPA built/packaged/uploaded/sent, nothing pushed,
derived local only, phone unproven; judge srv/omuav
hits>>miss err/disc same-or-better on phase380 test,
else undo exactly. Encode CPU only.
