# Phase 918 local - pass-desc nil-slot reset skip, NO IPA

- Attachment sink: pass_desc_template wrote 8 fields x 10 attachments every pass (~111 passes/worst CB), mostly unused color slots. Nil-texture slot is already reset by induction (fresh descriptor defaults equal reset values, every setter sets texture first, reset nils texture on used slots), so nil slots skip exact and used slots reset exact; descriptor contents identical, swap910/911 untouched, every pass kept. Counter passdesc918 census part2p2 87/87. Judge nocopy>0, part2p2 present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-917 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p2 87/87 (split before 91). Storage ~93.87GB/100GB. No IPA, nothing pushed, phone unproven.
