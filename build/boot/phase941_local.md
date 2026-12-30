# Phase 941 local - census part2p3 split, NO IPA

- Census sink: part2p3 85 args inside proven FORMAT-NIL zone (124 works, 140 nil on device); split into part2p3 45/45 + part2p4 40/40 at storela921, identical counters/order, logging only, swap910/911 counters carried in part2p3 exact, every pass kept. Counter census part2p3 45/45 + part2p4 40/40. Judge nocopy>0, census present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24 on next explicitly-asked test; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-940 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p3 45/45 + part2p4 40/40 (split before 91). Storage ~94.43GB/100GB. No IPA, nothing pushed, phone unproven. 1.25 test pending.
