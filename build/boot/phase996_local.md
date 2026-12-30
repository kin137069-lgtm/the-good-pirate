# Phase 996 local - depth has-stencil verdict once, NO IPA

- Attachment sink: depth stencil verdict phs539 re-read for stencil attach, census and stencil clear per pass (~111 passes/worst CB); verdict read once (hasstencil996, unchanged in depth block) exact, identical descriptor/clear/order, phase229 and swap910/911 untouched, every pass kept. Counter hasstencil996 census part2p6 62/62. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-995 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census audit exact part2p6 62/62 (split before 91). Storage ~94.47GB/100GB. No IPA, nothing pushed, phone unproven. 1.25 test pending.
