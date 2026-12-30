# Phase 1056 local - PS-res alias removal, NO IPA

- Dc-sig block re-aliased c.shader_res_h/c.shader_res into psrh984/psr984 per pass; aliases removed exact, c.shader_res_h/c.shader_res direct (c unchanged in dc-sig block), dc sig/DontCare verdicts/order identical, phase229 guarded. Counter psresalias1056 in census part2p9 52/52. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1055 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p9 52/52 <=91, split before 91. Storage ~94.63GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
