# Phase 1168 local - Typed UAV shader alias removal, NO IPA

- PS typed-UAV block re-aliased psh_in into sh per draw; alias removed exact, psh_in direct at placeholder/class slot sites (psh_in unchanged), UAV placeholder binds/order identical. Counter uavshalias1168 in census part2p14 64/64. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26/1.27; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1167 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact every part <=91, part2p14 64/64, split before 91. Storage ~95.07GB/100GB. No IPA, nothing pushed, phone unproven. 1.27 test pending.
