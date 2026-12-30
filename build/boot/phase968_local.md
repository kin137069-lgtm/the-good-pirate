# Phase 968 local - pass load/clear verdicts once, NO IPA

- Attachment sink: any_load/any_clear read separately for pass census and snapshot per pass; verdicts read once (pload968/pclear968) exact, identical census/snapshot/order, swap910/911 untouched, every pass kept. Counter passload968 Counter census part2p5 60/60. Judge nocopy>0, census present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24/1.25 on next explicitly-asked test; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-967 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p5 60/60 (split before 91). Storage ~94.45GB/100GB. No IPA, nothing pushed, phone unproven. 1.25 test pending.
