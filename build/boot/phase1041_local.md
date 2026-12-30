# Phase 1041 local - Dc-gen alias removal, NO IPA

- Dc-verdict block re-aliased g561.dc_gen into dcgen974 per pass; alias removed exact, expression direct (dc_gen unchanged across hit check and store), verdict cache/order identical, phase229 guarded. Counter dcgenalias1041 in census part2p8 64/64. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1040 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p8 64/64 <=91, split before 91. Storage ~94.62GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
