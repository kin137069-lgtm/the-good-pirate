# Phase 946 local - pass pixels casts once, NO IPA

- Attachment sink: pass_pixels recomputed aw*ah from NSUInteger after paw944/pah944 casts per pass; reuse casts exact, identical pixel census, swap910/911 untouched, every pass kept. Counter passpix946 census part2p4 50/50. Judge nocopy>0, part2p4 present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24/1.25 on next explicitly-asked test; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-945 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p4 50/50 (split before 91). Storage ~94.44GB/100GB. No IPA, nothing pushed, phone unproven. 1.25 test pending.
