# Phase 1020 local - has-stencil alias removal, NO IPA

- Depth block re-aliased phs539 into hasstencil996 per depth pass; alias removed exact, phs539 direct (unchanged in depth block), descriptor/stencil-clear/order identical, phase229/356 guarded. Counter hasstencilalias1020 in census part2p7 64/64. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1019 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact all parts <=91. Storage ~94.60GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
