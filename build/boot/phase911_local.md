# Phase 911 local - nowrite swap blit hold, NO IPA

- Proven sink: 1.24 swap415 nowrite13. Committed offscreen-only frame (commit_state1, swap passes0) blitted stale/unwritten swap; now hold blit (last drawable stays, screen identical, every pass kept), skip/none state0 last-good blit kept exact and counted. Counters swap911hold hold/keep census part2p2 73/73.
- Judge swap911hold>0, nowrite class falls, blocks/FPS vs 1.24 on next explicitly-asked test; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-910 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts where added; census audit every part fmt/args exact, all parts <=91 args (124 worked on device, 140/150 FORMAT-NIL in 1.24). Storage ~93.86GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed. 1.24 verdict: still same, swap415 load1504/clear827/dc0/blitdc0/nowrite13/faultnear6/torndc0.
