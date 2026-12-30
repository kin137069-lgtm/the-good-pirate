# Phase 948 local - pass msaa verdict once, NO IPA

- Attachment sink: asc>1 MSAA verdict evaluated per pass (~111 passes/worst CB); computed once (passmsaa948) exact, identical msaa census, swap910/911 untouched, every pass kept. Counter passmsaa948 census part2p4 54/54. Judge nocopy>0, part2p4 present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24/1.25 on next explicitly-asked test; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-947 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p4 54/54 (split before 91). Storage ~94.44GB/100GB. No IPA, nothing pushed, phone unproven. 1.25 test pending.
