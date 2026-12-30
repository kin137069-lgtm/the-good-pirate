# Phase 1079 local - Depth-dc mirror removal, NO IPA

- Depth block mirrored pddc539 into depthdc997 per pass; mirror removed exact, pddc539 direct (reset false before color loop, set only in depth DontCare branch), depth load/store DontCare actions/order identical, phase229/356 guarded. Counter depthdcalias1079 in census part2p10 54/54. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1078 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p10 54/54 <=91, split before 91. Storage ~94.65GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
