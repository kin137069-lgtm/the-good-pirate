# Phase 1218 local - Cap-load composition diagnostic logging, NO IPA

- Logging only inside 910 cap expiries: swap Load vs DontCare load actions, loads equal to swap passes vs other, previous-frame clear-pass and passes, and fault-near vs far, naming whether the cap blits a load-only frame with no clear rewrite ever arriving; no behaviour change, 910/911/229 guarded. Counters in census part2p19 84/84. Judge on next test Hamza explicitly asks for; census present not FORMAT-NIL.
- 1.27 verdict evidence: still same, faultnear6->0 (910 works, keep), nowrite13->15, 911 hold only1/15, 910 cap12 recover0, err14 disc30 torn19, census all present FORMAT-NIL0, counters engaged.
- No render pass removed/merged/skipped; phase229/368-1217 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact, part2p19 84/84, split before 91. Storage ~95.12GB/100GB. No IPA, nothing pushed, phone unproven. 1.27 diagnostic pending.
