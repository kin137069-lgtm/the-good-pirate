# Phase 1115 local - Default-sampler alias removal, NO IPA

- Bind-sampler re-aliased g575.default_sampler into def_samp487 per draw; alias removed exact, sampler direct (set only at init, unchanged in bind loop), sampler binds/order identical. Counter defsamp487alias1115 in census part2p11 84/84. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1114 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census audit exact every part <=91 (2b parser artifact from comment commas), part2p11 84/84, split before 91. Storage ~94.68GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
