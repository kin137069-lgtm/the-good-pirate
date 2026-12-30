# Phase 908 local - census part2d FORMAT-NIL split, NO IPA

- 1.24 part2d (150 args, fmt/args exact in code) FORMAT-NIL every cycle; device-proven working max is 124 (1.20 part2c), 140/150 nil. Split part2d 150 into part2d 76/76 + part2d2 74/74 at submipnc, identical counters/order, logging only.
- Judge part2d+part2d2 present (not FORMAT-NIL) on next test Hamza explicitly asks for; if still nil undo exactly and split smaller.
- No render pass removed/merged/skipped; phase229/368-907 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts where added; census audit every part fmt/args exact, all parts <=91 args (124 worked on device, 140/150 FORMAT-NIL in 1.24). Storage ~93.86GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed. 1.24 verdict: still same, swap415 load1504/clear827/dc0/blitdc0/nowrite13/faultnear6/torndc0.
