# Phase 1204 local - 910 cap expiry diagnostic logging, NO IPA

- Logging only inside 910 taint/cap presents: tainted presents split by commit_state, clear-pass presence and swap passes, cap expiries split by holds (3 vs more), swap passes (1 vs more), fault age (within 2 presents vs farther) and blit outcome, naming why recover never fired before the cap; no behaviour change, 910/911/229 guarded. Counters in census part2p16 74/74. Logging only, no behaviour change. Judge on next test Hamza explicitly asks for; census present not FORMAT-NIL.
- 1.27 verdict evidence: still same, faultnear6->0 (910 works, keep), nowrite13->15, 911 hold only1/15, 910 cap12 recover0, err14 disc30 torn19, census all present FORMAT-NIL0, counters engaged.
- No render pass removed/merged/skipped; phase229/368-1203 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact, part2p16 74/74, split before 91. Storage ~95.10GB/100GB. No IPA, nothing pushed, phone unproven. 1.27 test done, still same.
