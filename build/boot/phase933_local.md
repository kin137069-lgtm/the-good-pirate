# Phase 933 local - effective RTV count once, NO IPA

- Attachment sink: eff.nrtv read at both pass counters, dc-sig loop bound and mix, color attach loop bound and pass snapshot per pass (~111 passes/worst CB); read once (nrtv933) and reused exact, identical dc sig/attachments/snapshot, swap910/911 untouched, every pass kept. Counter nrtv933 census part2p3 71/71. Judge nocopy>0, part2p3 present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24 on next explicitly-asked test; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-932 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p3 71/71 (split before 91). Storage ~94.07GB/100GB. No IPA, nothing pushed, phone unproven.
