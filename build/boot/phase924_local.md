# Phase 924 local - dead attached texture stores removed, NO IPA

- Attachment sink: attached[8]/attached_ds locals retained every color/depth texture per pass under ARC then were only (void) cast at return (pass snapshot uses eff.tex exact since phase364, att.texture retains for the pass); dead stores removed exact, identical descriptor/pass identity/order, swap910/911 untouched, every pass kept. Counter attachdead924 census part2p3 53/53. Judge nocopy>0, part2p3 present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24 on next explicitly-asked test; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-923 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p3 53/53 (split before 91). Storage ~93.87GB/100GB. No IPA, nothing pushed, phone unproven.
