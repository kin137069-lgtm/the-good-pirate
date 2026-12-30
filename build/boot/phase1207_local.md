# Phase 1207 local - Preceding-frame diagnostic logging, NO IPA

- Logging only for the present immediately before a nowrite blit: previous swap passes (0 vs present), clear-pass vs load-only, Load vs DontCare load actions, previous commit_state 0/1/2/other and previous taint, naming what frame left the swap unwritten; previous-frame tallies stored at each present, no behaviour change, 910/911/229 guarded. Counters in census part2p17 58/58. Logging only, no behaviour change. Judge on next test Hamza explicitly asks for; census present not FORMAT-NIL.
- 1.27 verdict evidence: still same, faultnear6->0 (910 works, keep), nowrite13->15, 911 hold only1/15, 910 cap12 recover0, err14 disc30 torn19, census all present FORMAT-NIL0, counters engaged.
- No render pass removed/merged/skipped; phase229/368-1206 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact, part2p17 58/58, split before 91. Storage ~95.11GB/100GB. No IPA, nothing pushed, phone unproven. 1.27 test done, still same; diagnostic pending.
