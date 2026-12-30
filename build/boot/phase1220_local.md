# Phase 1220 local - Nowrite-load composition diagnostic logging, NO IPA

- Logging only inside nowrite blits: previous-frame swap Load vs DontCare actions, previous commit_state 1 vs other, holds outstanding vs none, taint age zero vs present, and present-dirty before the hold checks, naming exactly which 911 condition missed on the frame that left the swap unwritten; no behaviour change, 910/911/229 guarded. Counters in census part2p20 56/56. Judge on next test Hamza explicitly asks for; census present not FORMAT-NIL.
- 1.27 verdict evidence: still same, faultnear6->0 (910 works, keep), nowrite13->15, 911 hold only1/15, 910 cap12 recover0, err14 disc30 torn19, census all present FORMAT-NIL0, counters engaged.
- No render pass removed/merged/skipped; phase229/368-1219 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact, part2p20 56/56, split before 91. Storage ~95.12GB/100GB. No IPA, nothing pushed, phone unproven. 1.27 diagnostic pending.
