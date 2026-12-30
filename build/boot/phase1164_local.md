# Phase 1164 local - Placeholder shader alias removal, NO IPA

- Placeholder loop re-aliased stage_i conditional shader into sh per stage; alias removed exact, conditional direct at placeholder/depth/cmp/tex3d/class/lens sites (stage_i/vsh_in/psh_in unchanged), placeholder binds/order identical. Counter shalias1164 in census part2p14 56/56. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1163 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact every part2* <=91, part2p14 56/56, split before 91. Storage ~94.96GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
