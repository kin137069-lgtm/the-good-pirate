# Phase 1150 local - Viewport att0 alias removal, NO IPA

- Apply-render-state re-aliased eff_first_tex(eff_in) into att0 per draw; alias removed exact, pure eff_first_tex direct at viewport/scissor-off verdicts (eff_in unchanged in block), viewport/scissor binds/order identical. Counter att0alias1150 in census part2p13 70/70. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1149 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact every part <=91, part2p13 70/70, split before 91. Storage ~94.95GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
