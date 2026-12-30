# Phase 3330 local - Blit-bothsum131 diagnostic logging, NO IPA

- Phase3330 local: Blit-bothsum131 diagnostic logging, NO IPA. Logging only inside blit presents: current+previous swap passes/clears/loads/DontCare sum==131, cap-expiry and present-dirty splits, naming stale-swap presents by write-sum131 state; no behaviour change, 910/911/229 guarded. Counters in census 2p507 68/68. Every pass kept.
- Known defect flagged, guarded code untouched: bothsum129 batch phases3304-3316 compares ==127 in Apple code despite sum==129 labels, duplicating bothsum127 threshold; repair needs ruling since it edits guarded phases. This batch uses correct ==131.
- 1.28 test pending; 1.27 verdict: still same, faultnear6->0 (910 keep), nowrite13->15, 911 hold only1/15, 910 cap12 recover0, err14 disc30 torn19, census FORMAT-NIL0.
- No pass removed/merged/skipped; phase229/368-3329 guarded incl swap910/911; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact, all parts <=91, split before 91. Storage ~95.93GB/100GB. No IPA, nothing pushed, phone unproven.
