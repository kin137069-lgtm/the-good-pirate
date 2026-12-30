# Phase 1086 local - Depth format alias removal, NO IPA

- Depth block re-aliased (t!=nil)?(uint32_t)t.pixelFormat:0 into fmt450 per pass; alias removed exact, expression direct (t unchanged before bpp/depth-format verdicts), bpp/renderable verdicts/order identical, phase229/356 guarded. Counter dfmt450alias1086 in census part2p10 68/68. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1085 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p10 68/68 <=91, split before 91. Storage ~94.65GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
