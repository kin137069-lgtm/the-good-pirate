# Phase 925 local - color attachment msaa bytes once, NO IPA

- Attachment sink: ab913*tsc450 product recomputed twice per color attachment/pass (~111 passes/worst CB); computed once (abs925) and reused for store/load+store byte counters, identical attach counters/load/store actions, swap910/911 untouched, every pass kept. Counter attachmsaa925 census part2p3 55/55. Judge nocopy>0, part2p3 present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24 on next explicitly-asked test; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-924 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p3 55/55 (split before 91). Storage ~93.87GB/100GB. No IPA, nothing pushed, phone unproven.
