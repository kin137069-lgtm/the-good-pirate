# Phase 1213 local - Blit-composition diagnostic logging, NO IPA

- Logging only inside blit presents: clear-pass and load-only blits by taint, blits by commit_state 0 vs 1, after a hold vs other, fault-near vs far, and with holds outstanding vs none, naming which blits are clean rewrites and which carry tainted or stale swap contents; no behaviour change, 910/911/229 guarded. Counters in census part2p18 78/78. Logging only, no behaviour change. Judge on next test Hamza explicitly asks for; census present not FORMAT-NIL.
- 1.27 verdict evidence: still same, faultnear6->0 (910 works, keep), nowrite13->15, 911 hold only1/15, 910 cap12 recover0, err14 disc30 torn19, census all present FORMAT-NIL0, counters engaged.
- No render pass removed/merged/skipped; phase229/368-1212 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact, part2p18 78/78, split before 91. Storage ~95.11GB/100GB. No IPA, nothing pushed, phone unproven. 1.27 test done, still same; diagnostic pending.
