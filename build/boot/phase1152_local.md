# Phase 1152 local - Scissor eff alias removal, NO IPA

- Apply-render-state re-aliased eff_in into eff per scissor draw; alias removed exact, eff_in direct at scissor-clip verdict (eff_in const ref), scissor binds/order identical. Counter effalias1152 in census part2p13 74/74. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1151 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact every part <=91, part2p13 74/74, split before 91. Storage ~94.95GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
