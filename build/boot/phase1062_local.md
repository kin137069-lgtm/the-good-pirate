# Phase 1062 local - Pass-size alias removal, NO IPA

- Pass census re-aliased (uint32_t)aw/ah into paw944/pah944 per pass; aliases removed exact, casts direct (aw/ah unchanged after attach loops), size bucket/snapshot/atlas/pixels/order identical. Counter passwhalias1062 in census part2p9 64/64. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1061 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p9 64/64 <=91, split before 91. Storage ~94.64GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
