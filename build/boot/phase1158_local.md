# Phase 1158 local - SRV shader alias removal, NO IPA

- SRV/sampler bind re-aliased vsh_in/psh_in into vsh/psh per draw; aliases removed exact, inputs direct (unchanged in block), SRV/sampler binds/order identical. Counter vshpshalias1158 in census part2p13 86/86. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1157 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact every part <=91, part2p13 86/86, split before 91. Storage ~94.95GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
