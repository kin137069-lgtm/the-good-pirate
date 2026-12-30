# Phase 1080 local - Depth/stencil attachment alias removal, NO IPA

- Pass-begin block re-aliased pd.depthAttachment/pd.stencilAttachment into da456/sa456 per pass; aliases removed exact, pd.depthAttachment/pd.stencilAttachment direct (pd unchanged in ensure_render_encoder), descriptor/load/store/clear/order identical, phase229/356 guarded. Counter da456alias1080 in census part2p10 56/56. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1079 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p10 56/56 <=91, split before 91. Storage ~94.65GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
