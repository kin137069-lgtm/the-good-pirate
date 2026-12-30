# Phase 962 local - depth attach bytes twice once, NO IPA

- Attachment sink: dbs926 * 2 load+store byte product evaluated per depth pass; computed once (dbs962) exact, identical attach byte counters/DontCare verdicts, phase229/356 and swap910/911 untouched, every pass kept. Counter dattachbytes962 census part2p4 82/82. Judge nocopy>0, part2p4 present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24/1.25 on next explicitly-asked test; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-961 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p4 82/82 (split before 91). Storage ~94.45GB/100GB. No IPA, nothing pushed, phone unproven. 1.25 test pending.
