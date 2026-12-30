# Phase 1087 local - Color bpp alias removal, NO IPA

- Color loop re-aliased bpp_for_mtl((uint32_t)t.pixelFormat) into bpp450 per attachment/pass for its single read in the attachment-byte product; alias removed exact, bpp expression direct into ac4_metal_attach913_bytes (t unchanged), attach bytes/census/order identical. Counter cbpp450alias1087 in census part2p10 70/70. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1086 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p10 70/70 <=91, split before 91. Storage ~94.65GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
