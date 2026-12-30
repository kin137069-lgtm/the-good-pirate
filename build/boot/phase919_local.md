# Phase 919 local - attach load-action known enum, NO IPA

- Attachment sink: attached_la[i] read back att.loadAction ObjC property immediately after writing it, per color attachment per pass (~111 passes/worst CB). Store the known MTLLoadAction enum directly exact in Clear/DontCare/Load branches; swap415 census and swap910 frame-clear counts identical, swap910/911 holds untouched, every pass kept. Counter attachla919 census part2p2 89/89. Judge nocopy>0, part2p2 present not FORMAT-NIL, swap415 classes unchanged in shape vs 1.24, err/disc same-or-better; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-918 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p2 89/89 (split next before 91). Storage ~93.87GB/100GB. No IPA, nothing pushed, phone unproven.
