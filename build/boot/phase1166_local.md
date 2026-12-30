# Phase 1166 local - PS UAV shader alias removal, NO IPA

- PS UAV block re-aliased psh_in into psh per draw; alias removed exact, psh_in direct at UAV gen/plan/placeholder/class sites (psh_in unchanged), UAV binds/order identical. Counter pshalias1166 in census part2p14 60/60. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1165 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact every part2* <=91, part2p14 60/60, split before 91. Storage ~94.96GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
