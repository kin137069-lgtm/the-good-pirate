# Phase 1060 local - Rtv-limit loop fix, NO IPA

- Color loop still used rtvlim945 after phase1049 removed its definition, which would break the next Apple build; loop limit expression direct exact (eff const), color loop/attachments/order identical, phase1049 completed. Counter rtvlimfix1060 in census part2p9 60/60. Judge nocopy>0, census present not FORMAT-NIL, err/disc same-or-better vs 1.24/1.25/1.26; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-1059 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts; census part2p9 60/60 <=91, split before 91. Storage ~94.64GB/100GB. No IPA, nothing pushed, phone unproven. 1.26 test pending.
