# Phase 1130 local - Lens-h alias removal, NO IPA

- Fill-buf-lens re-aliased c.srv[stage][slot] into h per slot; alias removed exact, srv handle direct (srv_res_of mutates only cache, handle unchanged), lens slots/order identical. Counter lenshalias1130 in census part2p12 72/72. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1129 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p12 72/72 exact, split before 91. Storage ~94.93GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
