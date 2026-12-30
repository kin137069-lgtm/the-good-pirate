# Phase 1179 local - Pipeline blend alias removal, NO IPA

- Pipeline-for-ctx re-aliased *blend_p into blend per draw; alias removed exact, (*blend_p) direct at eff-hit/hash/fill/render sites (blend_p unchanged after slot resolve, c.blend/member blend untouched), pipeline/order identical. Counter blendalias1179 in census part2p14 86/86. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26/1.27; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1178 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact every part <=91, part2p14 86/86, split before 91. Storage ~95.08GB/100GB. No IPA, nothing pushed, phone unproven. 1.27 test pending.
