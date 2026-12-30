# Phase 1110 local - Sampler mask alias removal, NO IPA

- Bind-sampler re-aliased parsed slot_samp_mask into samp_mask487 per draw; alias removed exact, mask expression direct (parsed/sh unchanged in bind loop), sampler slot iteration/order identical. Counter sampmask487alias1110 in census part2p11 74/74. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1109 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact every part2p* <=91, part2p11 74/74, split before 91. Storage ~94.67GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
