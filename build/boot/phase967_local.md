# Phase 967 local - depth clear values once, NO IPA

- Attachment sink: depth/stencil clear re-indexed cl->second[0]/[1] per pass; values read once (dclr967/sclr967) exact, identical clear depth/stencil/order, phase229 and swap910/911 untouched, every pass kept. Counter depthclr967 Counter census part2p5 58/58. Judge nocopy>0, census present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24/1.25 on next explicitly-asked test; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-966 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p5 58/58 (split before 91). Storage ~94.45GB/100GB. No IPA, nothing pushed, phone unproven. 1.25 test pending.
