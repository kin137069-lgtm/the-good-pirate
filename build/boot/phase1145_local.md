# Phase 1145 local - Depth-state alias removal, NO IPA

- Apply-render-state re-aliased chosen depth-stencil state into ds per draw; alias removed exact, state expression direct at compare/assign/bind (depth unchanged), depth binds/order identical. Counter dsalias1145 in census part2p13 60/60. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1144 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact every part <=91, part2p13 60/60, split before 91. Storage ~94.94GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
