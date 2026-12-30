# Phase 1050 local - Ps-slot alias removal, NO IPA

- Dc-sig block re-aliased c.shader[AC4_STAGE_PS] into psh973 per pass; alias removed exact, slot direct (unchanged in dc-sig block), dc sig/DontCare verdicts/order identical, phase229 guarded. Counter pshalias1050 in census part2p8 82/82. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1049 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p8 82/82 <=91, split before 91. Storage ~94.63GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
