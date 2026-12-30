# Phase 1084 local - Dt1003 compile-breaker fix, NO IPA

- Phase1081 left an invalid identifier in the Apple file (the alias name was substituted into the counter call), which would have broken the next Apple build; restored exact dt1003alias1081 counter call, t!=nil direct unchanged, descriptor/clear/DontCare/order identical, phase229/356 guarded. Counter dt1003fix1084 in census part2p10 64/64. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1083 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p10 64/64 <=91, split before 91. Storage ~94.65GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
