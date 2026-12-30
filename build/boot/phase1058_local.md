# Phase 1058 local - RT-res alias removal, NO IPA

- Pass-begin block re-aliased c.rt_res_h/c.rt_res into rth981/rtr981 per pass; aliases removed exact, c.rt_res_h/c.rt_res direct (c unchanged in ensure_render_encoder), clear keys/depth slot/order identical. Counter rtresalias1058 in census part2p9 56/56. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1057 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p9 56/56 <=91, split before 91. Storage ~94.63GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
