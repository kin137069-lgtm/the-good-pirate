# Phase 959 local - pass color-no-ds verdict once, NO IPA

- Attachment sink: hascolor939 re-evaluated in the else-if after colords950 per pass (~111 passes/worst CB); color-no-ds verdict computed once (colnods959 = hascolor939 && !hasds943) exact, identical pass census, swap910/911 untouched, every pass kept. Counter colnods959 census part2p4 76/76. Judge nocopy>0, part2p4 present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24/1.25 on next explicitly-asked test; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-958 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p4 76/76 (split before 91). Storage ~94.44GB/100GB. No IPA, nothing pushed, phone unproven. 1.25 test pending.
