# Phase 1095 local - Color sample-count alias removal, NO IPA

- Color loop re-aliased t.sampleCount into tsc450 per attachment/pass; alias removed exact, t.sampleCount direct (t unchanged in loop body), sample/MSAA/store eligibility/order identical. Counter ctscalias1095 in census part2p10 86/86. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1094 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p10 86/86 <=91, split before 91. Storage ~94.66GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
