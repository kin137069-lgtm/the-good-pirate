# Phase 1341 local - Blit-errstate composition diagnostic logging, NO IPA

- Logging only inside blit presents: cb-errors, seg-discards, torn-skips, taint, cap and fault-near splits; no behaviour change, 910/911/229 guarded. Counters in census part2p48/9 54/54. Judge on next test Hamza explicitly asks for; census present not FORMAT-NIL. Also restored the missing comma after census2p46split1336_miss in AC4Perf.m left by phase1340 split, a real Apple compile breaker, no counter/order change.
- 1.27 verdict: still same, faultnear6->0 (910 keep), nowrite13->15, 911 hold only1/15, 910 cap12 recover0, err14 disc30 torn19, census FORMAT-NIL0.
- No pass removed/merged/skipped; phase229/368-1340 guarded incl swap910/911; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact part2p48/9 54/54 split before 91. Storage ~95.47GB/100GB. No IPA, nothing pushed, phone unproven.
