# Phase 998 local - redundant stencil reset skip, NO IPA

- Attachment sink: depth block re-wrote psu539/psdc539=false per pass although both were reset false before the color loop and nothing in that loop writes them (~111 passes/worst CB); redundant writes skipped exact, identical stencil state/order, phase229 and swap910/911 untouched, every pass kept. Counter streset998 census part2p6 66/66. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-997 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census audit exact part2p6 66/66 (split before 91). Storage ~94.47GB/100GB. No IPA, nothing pushed, phone unproven. 1.25 test pending.
