# Phase 1125 local - UAV-lens-mask alias removal, NO IPA

- Fill-buf-lens re-aliased buf_mask>>24 into uav_lens_mask488 per draw; alias removed exact, shifted mask direct (buf_mask unchanged), lens slots/order identical. Counter uavlensmask488alias1125 in census part2p12 62/62. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1124 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p12 62/62 exact, split before 91. Storage ~94.92GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
