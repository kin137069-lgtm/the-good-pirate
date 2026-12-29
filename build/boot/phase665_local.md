# Phase 665 local - HARDER frame percentile equal-index skip, NO IPA

- stats snapshot always ran the second nth_element for p50 even when i50==i95 (tiny sample counts), where v[i95] from the first nth_element already is the p50 sorted-order value -> skip only that redundant call, identical p50/p95/max.
- Counter framepctskiphotnc census part2j 98->100, fmt/args exact.
- No render pass removed/merged/skipped; phase229/368-664 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 3 new asserts. Storage ~93.83GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge framepctskiphotnc nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
