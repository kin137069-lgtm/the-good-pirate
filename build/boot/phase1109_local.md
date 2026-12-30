# Phase 1109 local - SRV buf-mask alias removal, NO IPA

- Bind-SRV re-aliased parsed slot_buf_mask into buf_mask487 per draw; alias removed exact, mask expression direct (parsed/sh unchanged in bind loop, short-circuit order identical), srv/want-buf verdicts/order identical. Counter bufmask487alias1109 in census part2p11 72/72. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1108 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact every part2p* <=91, part2p11 72/72, split before 91. Storage ~94.67GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
