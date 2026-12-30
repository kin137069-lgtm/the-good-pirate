# Phase 928 local - dsv slot verdict once, NO IPA

- Attachment sink: c.rt_res_h[8]==eff.dsv slot verdict evaluated twice per depth pass (~111 passes/worst CB); computed once (dsvslot928) and reused exact, identical clear-key census/verdicts, swap910/911 untouched, every pass kept. Counter dsvslot928 census part2p3 61/61. Judge nocopy>0, part2p3 present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24 on next explicitly-asked test; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-927 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p3 61/61 (split before 91). Storage ~93.87GB/100GB. No IPA, nothing pushed, phone unproven.
