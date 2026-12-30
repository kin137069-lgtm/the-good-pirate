# Phase 945 local - rtv loop limit once, NO IPA

- Attachment sink: dc-sig and color attach loop bound nrtv933&&i<8 evaluated per iteration/pass (~111 passes/worst CB); computed once (rtvlim945) exact, identical dc sig/attachments, swap910/911 untouched, every pass kept. Counter rtvlim945 census part2p4 48/48. Judge nocopy>0, part2p4 present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24/1.25 on next explicitly-asked test; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-944 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p4 48/48 (split before 91). Storage ~94.44GB/100GB. No IPA, nothing pushed, phone unproven. 1.25 test pending.
