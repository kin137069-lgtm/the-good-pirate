# Phase 966 local - color clear rgba once, NO IPA

- Attachment sink: color clear re-indexed cl->second[0..3] per attachment/pass; array base read once (clr966) exact, identical clear colour/order, swap910/911 untouched, every pass kept. Counter clrrgba966 Counter census part2p5 56/56. Judge nocopy>0, census present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24/1.25 on next explicitly-asked test; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-965 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p5 56/56 (split before 91). Storage ~94.45GB/100GB. No IPA, nothing pushed, phone unproven. 1.25 test pending.
