# Phase 1098 local - Depth sample-count alias removal, NO IPA

- Depth block re-aliased conditional t.sampleCount into tsc450 per pass; alias removed exact, conditional sampleCount direct (t unchanged in depth block), sample/MSAA/DontCare eligibility/order identical, phase229/356 guarded. Counter dtscalias1098 in census part2p11 50/50. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1097 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p11 50/50 <=91, split before 91. Storage ~94.66GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
