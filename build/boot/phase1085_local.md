# Phase 1085 local - Dead depth/stencil attachment declaration removal, NO IPA

- Pass-begin still declared da456/sa456 after phase1080 replaced every use with pd.depthAttachment/pd.stencilAttachment direct; dead declarations removed exact, descriptor/load/store/clear/order identical, phase229/356 guarded. Counter da456dead1085 in census part2p10 66/66. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1084 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p10 66/66 <=91, split before 91. Storage ~94.65GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
