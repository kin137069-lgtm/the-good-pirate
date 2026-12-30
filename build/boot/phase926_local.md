# Phase 926 local - depth attachment msaa bytes once, NO IPA

- Attachment sink: db914*tsc450 product recomputed twice per depth pass (~111 passes/worst CB); computed once (dbs926) and reused, identical attach counters and DontCare verdicts (phase229/356 guarded), swap910/911 untouched, every pass kept. Counter dattachmsaa926 census part2p3 57/57. Judge nocopy>0, part2p3 present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24 on next explicitly-asked test; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-925 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p3 57/57 (split before 91). Storage ~93.87GB/100GB. No IPA, nothing pushed, phone unproven.
