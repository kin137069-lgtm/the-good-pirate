# Phase 1217 local - Present-dirty retry diagnostic logging, NO IPA

- Logging only inside presents that end still present-dirty (retry pending: no drawable, no encoder, or inflight bound): taint, commit_state 0/1/2/other, swap passes 0 vs present, clear-pass vs load-only, and previous outcome hold vs other, naming what stale swap contents the retry will blit next present; no behaviour change, 910/911/229 guarded. Counters in census part2p19 72/72. Logging only, no behaviour change. Judge on next test Hamza explicitly asks for; census present not FORMAT-NIL.
- 1.27 verdict evidence: still same, faultnear6->0 (910 works, keep), nowrite13->15, 911 hold only1/15, 910 cap12 recover0, err14 disc30 torn19, census all present FORMAT-NIL0, counters engaged.
- No render pass removed/merged/skipped; phase229/368-1216 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact, part2p19 72/72, split before 91. Storage ~95.12GB/100GB. No IPA, nothing pushed, phone unproven. 1.27 test done, still same; diagnostic pending.
