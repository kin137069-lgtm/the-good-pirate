# Phase 1242 local - Nodrawable-frame composition diagnostic logging, NO IPA

- Logging only inside nodrawable presents: taint, commit state, swap passes, clear-pass presence, holds outstanding and present-dirty before hold checks, naming whether drawable starvation coincides with taint or committed clear frames; no behaviour change, 910/911/229 guarded. Counters in census 2p25 58/58. Logging only, no behaviour change. Judge on next test Hamza explicitly asks for; census present not FORMAT-NIL.
- 1.27 verdict evidence: still same, faultnear6->0 (910 works, keep), nowrite13->15, 911 hold only1/15, 910 cap12 recover0, err14 disc30 torn19, census all present FORMAT-NIL0, counters engaged.
- No render pass removed/merged/skipped; phase229/368-1241 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact, 2p25 58/58, split before 91. Storage ~95.14GB/100GB. No IPA, nothing pushed, phone unproven. 1.27 test done, still same; diagnostic pending.
