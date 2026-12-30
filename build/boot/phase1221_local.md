# Phase 1221 local - Recover-frame composition diagnostic logging, NO IPA

- Logging only inside tainted presents: swap Load vs DontCare actions, loads equal to swap passes vs other, previous-frame Load vs DontCare, and holds at the cap bound vs below, naming whether any tainted frame ever carries the clear rewrite recover needs or only load-only frames until the cap; no behaviour change, 910/911/229 guarded. Counters in census part2p20 68/68. Judge on next test Hamza explicitly asks for; census present not FORMAT-NIL.
- 1.27 verdict evidence: still same, faultnear6->0 (910 works, keep), nowrite13->15, 911 hold only1/15, 910 cap12 recover0, err14 disc30 torn19, census all present FORMAT-NIL0, counters engaged.
- No render pass removed/merged/skipped; phase229/368-1220 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact, part2p20 68/68, split before 91. Storage ~95.12GB/100GB. No IPA, nothing pushed, phone unproven. 1.27 diagnostic pending.
