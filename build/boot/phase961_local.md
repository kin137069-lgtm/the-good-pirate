# Phase 961 local - color attach bytes twice once, NO IPA

- Attachment sink: abs925 * 2 load+store byte product evaluated per color attachment/pass (~111 passes/worst CB); computed once (abs961) exact, identical attach byte counters/actions, swap910/911 untouched, every pass kept. Counter attachbytes961 census part2p4 80/80. Judge nocopy>0, part2p4 present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24/1.25 on next explicitly-asked test; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-960 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p4 80/80 (split before 91). Storage ~94.45GB/100GB. No IPA, nothing pushed, phone unproven. 1.25 test pending.
