# Phase 910 local - fault-tainted swap blit hold, NO IPA

- Proven sink: 1.24 swap415 faultnear6, load1504/clear827/dc0/blitdc0/torndc0. Faulted CB partially writes swap; load-only composite keeps partial contents. CB error now taints swap; present holds blit (last drawable stays, every pass still encoded/committed) while tainted + committed frame has swap passes but no clear-pass rewrite, bounded 3 holds then blit+cap counter, clear-pass committed frame recovers. Counters swap910hold hold/recover/cap census part2p2 71/71.
- Judge swap910hold>0 with faultnear/blocks/FPS vs 1.24 on next explicitly-asked test; zero or worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-909 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts where added; census audit every part fmt/args exact, all parts <=91 args (124 worked on device, 140/150 FORMAT-NIL in 1.24). Storage ~93.86GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed. 1.24 verdict: still same, swap415 load1504/clear827/dc0/blitdc0/nowrite13/faultnear6/torndc0.
