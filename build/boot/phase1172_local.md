# Phase 1172 local - VB gen-hit compile fix, NO IPA

- Phase1170 removed the vb_gen_hit definition but the VB compare-loop guard still used it, which would have broken the next Apple build; pure gen-hit expression direct exact at that guard (inputs unchanged), completing phase1170, VB binds/order identical. Counter vbgenhitfix1172 in census part2p14 72/72. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26/1.27; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1171 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact every part <=91, part2p14 72/72, split before 91. Storage ~95.08GB/100GB. No IPA, nothing pushed, phone unproven. 1.27 test pending.
