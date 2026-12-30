# Phase 1047 local - Swap-handle alias removal, NO IPA

- Color loop re-aliased g561.swapchain_h into swaph985 per pass; alias removed exact, g561.swapchain_h direct (unchanged in ensure_render_encoder), swap415/swap910 counts/store eligibility/order identical. Counter swaphalias1047 in census part2p8 76/76. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1046 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p8 76/76 <=91, split before 91. Storage ~94.62GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
