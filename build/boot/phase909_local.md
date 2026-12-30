# Phase 909 local - census part2p FORMAT-NIL split, NO IPA

- part2p had grown to 136 args (fmt/args exact), inside the 140/150 FORMAT-NIL zone proven in 1.24 (part2o140/part2d150 nil, 124 worked). Split part2p 136 into part2p 68/68 + part2p2 68/68, identical counters/order, logging only. Every census part now <=91 args exact (2a48 2b48 2c91 2d76 2d2-74 2e70 2f72 2g72 2h72 2i72 2j78 2k64 2l72 2m76 2n86 2o76 2p68 2p2-68); new counters go in part2p2, split before 91.
- Judge part2p+part2p2 present (not FORMAT-NIL) on next explicitly-asked test.
- No render pass removed/merged/skipped; phase229/368-908 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts where added; census audit every part fmt/args exact, all parts <=91 args (124 worked on device, 140/150 FORMAT-NIL in 1.24). Storage ~93.86GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed. 1.24 verdict: still same, swap415 load1504/clear827/dc0/blitdc0/nowrite13/faultnear6/torndc0.
