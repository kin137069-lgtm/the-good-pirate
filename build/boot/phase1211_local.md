# Phase 1211 local - Event-gap diagnostic logging, NO IPA

- Logging only for presents since the last nowrite blit and 910 cap expiry: repeat gap within 2 presents vs farther, nowrite fault-near vs far, cross-event gap within 5 presents each way, and first-vs-repeat event, naming whether bad presents burst or arrive isolated over longer windows; last-event presents stored, no behaviour change, 910/911/229 guarded. Counters in census part2p18 54/54. Logging only, no behaviour change. Judge on next test Hamza explicitly asks for; census present not FORMAT-NIL.
- 1.27 verdict evidence: still same, faultnear6->0 (910 works, keep), nowrite13->15, 911 hold only1/15, 910 cap12 recover0, err14 disc30 torn19, census all present FORMAT-NIL0, counters engaged.
- No render pass removed/merged/skipped; phase229/368-1210 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact, part2p18 54/54, split before 91. Storage ~95.11GB/100GB. No IPA, nothing pushed, phone unproven. 1.27 test done, still same; diagnostic pending.
