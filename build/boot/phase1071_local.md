# Phase 1071 local - Dcl alias removal, NO IPA

- Depth clear block re-aliased cl448->second into dcl983 reference per pass; alias removed exact, cl448->second direct (cl448 unchanged until erase), clear depth/stencil values/order identical, phase229/356 guarded. Counter dclalias1071 in census part2p9 82/82. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1070 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p9 82/82 <=91, split before 91. Storage ~94.64GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
