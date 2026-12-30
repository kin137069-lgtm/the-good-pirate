# Phase 1083 local - Color format alias removal, NO IPA

- Color loop re-aliased (uint32_t)t.pixelFormat into fmt450 per attachment/pass; alias removed exact, (uint32_t)t.pixelFormat direct (t unchanged in loop body), bpp/renderable verdicts/order identical. Counter fmt450alias1083 in census part2p10 62/62. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1082 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p10 62/62 <=91, split before 91. Storage ~94.65GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
