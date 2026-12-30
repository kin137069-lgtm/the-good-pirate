# Phase 1151 local - Scissor rt0 alias removal, NO IPA

- Apply-render-state re-aliased eff_first_tex(eff) into rt0 per scissor draw; alias removed exact, pure eff_first_tex direct at scissor-clip verdict (eff const), scissor binds/order identical. Counter rt0alias1151 in census part2p13 72/72. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1150 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact every part <=91, part2p13 72/72, split before 91. Storage ~94.95GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
