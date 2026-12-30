# Phase 1136 local - View-len-clamped alias removal, NO IPA

- View-len-clamped re-aliased ac4_metal_view_len_bytes result into len per call; alias removed exact, pure len expression direct (gl/off/num/stride unchanged), clamp census/return/order identical. Counter viewlenclampalias1136 in census part2p12 84/84. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1135 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p12 84/84 exact, split before 91. Storage ~94.93GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
