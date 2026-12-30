# Phase 983 local - depth clear array base once, NO IPA

- Attachment sink: depth/stencil clear re-indexed cl->second[0]/[1] per pass; array base read once (dcl983) exact, identical clear depth/stencil/order, phase229 and swap910/911 untouched, every pass kept. Counter dclrarr983 census part2p5 82/82. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-982 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census audit exact every part, part2p5 82/82 (split before 91). Storage ~94.46GB/100GB. No IPA, nothing pushed, phone unproven. 1.25 test pending.
