# Phase 1137 local - Fx-att-width alias removal, NO IPA

- Apply-render-state re-aliased conditional fx_att.width into fx_att_w452 per draw; alias removed exact, conditional width direct at all plan/viewport/scissor sites (fx_att unchanged in block), verdicts/order identical. Counter fxattwalias1137 in census part2p12 86/86. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1136 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p12 86/86 exact, split before 91. Storage ~94.93GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
