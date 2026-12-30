# Phase 1739 local - Nodrawable-bothsum8 diagnostic logging, NO IPA

- Logging only inside nodrawable presents: current+previous swap passes/clears/loads/DontCare sum==8, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum8 state; no behaviour change, 910/911/229 guarded. Counters in census part2p140 60/60. Every pass kept. Judge on next test Hamza explicitly asks for; census present not FORMAT-NIL.
- 1.27 verdict: still same, faultnear6->0 (910 keep), nowrite13->15, 911 hold only1/15, 910 cap12 recover0, err14 disc30 torn19, census FORMAT-NIL0.
- No pass removed/merged/skipped; phase229/368-1738 guarded incl swap910/911; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact (163 parts, max 91), all parts <=91, split before 91. Storage ~95.78GB/100GB. No IPA, nothing pushed, phone unproven.
