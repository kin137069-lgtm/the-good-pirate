# Phase 1088 local - Depth fmt450 compile-breaker fix, NO IPA

- Phase1086 removed the depth fmt450 definition but is_stencil_fmt(fmt450) still used it, which would have broken the next Apple build; format expression direct exact (t non-nil in block), stencil verdict/order identical, phase229/356 guarded. Counter fmt450fix1088 in census part2p10 72/72. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1087 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p10 72/72 <=91, split before 91. Storage ~94.66GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
