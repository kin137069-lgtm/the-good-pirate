# Phase 1212 local - Hold-outcome diagnostic logging, NO IPA

- Logging only inside faulthold, nowritehold and tornskip presents: faulthold by clear-pass presence, swap passes 1 vs more and commit_state 1 vs other, nowritehold after a blit vs other, tornskip by taint and swap passes 0 vs present, naming what held frames contain and why recover does not fire on them; no behaviour change, 910/911/229 guarded. Counters in census part2p18 66/66. Logging only, no behaviour change. Judge on next test Hamza explicitly asks for; census present not FORMAT-NIL.
- 1.27 verdict evidence: still same, faultnear6->0 (910 works, keep), nowrite13->15, 911 hold only1/15, 910 cap12 recover0, err14 disc30 torn19, census all present FORMAT-NIL0, counters engaged.
- No render pass removed/merged/skipped; phase229/368-1211 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact, part2p18 66/66, split before 91. Storage ~95.11GB/100GB. No IPA, nothing pushed, phone unproven. 1.27 test done, still same; diagnostic pending.
