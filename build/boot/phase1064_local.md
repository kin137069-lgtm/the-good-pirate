# Phase 1064 local - Single-sample alias removal, NO IPA

- Depth block re-aliased tsc450==1 into single932 per pass; alias removed exact, tsc450==1 direct (tsc450 unchanged in depth block), stencil/depth DontCare and store eligibility/order identical, phase229/356 guarded. Counter singlealias1064 in census part2p9 68/68. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1063 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p9 68/68 <=91, split before 91. Storage ~94.64GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
