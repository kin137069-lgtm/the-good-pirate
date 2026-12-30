# Phase 1070 local - Cflags alias removal, NO IPA

- Depth block re-aliased pending-clear flags into cflags931 per pass; alias removed exact, flag expression direct (cl448 unchanged until erase, after which flags unused), depth/stencil clear actions/order identical, phase229/356 guarded. Counter cflagsalias1070 in census part2p9 80/80. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1069 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p9 80/80 <=91, split before 91. Storage ~94.64GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
