# Phase 1075 local - Att alias removal, NO IPA

- Color loop re-aliased pd.colorAttachments[i] into att per attachment/pass; alias removed exact, pd.colorAttachments[i] direct (pd/i unchanged in loop body), descriptor/load/store/clear/order identical. Counter attalias1075 in census part2p9 90/90. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1074 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p9 90/90 <=91, split before 91. Storage ~94.64GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
