# Phase 1153 local - Depth Res alias removal, NO IPA

- Apply-render-state re-aliased *depth_p into depth per draw; alias removed exact, (*depth_p) direct at stencil/depth-used/depth-state verdicts (depth_p unchanged in block), depth binds/order identical, phase356 guarded. Counter depthalias1153 in census part2p13 76/76. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1152 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact every part <=91, part2p13 76/76, split before 91. Storage ~94.95GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
