# Phase 788 local - HARDER cb-done stats fix + ahead emplace, NO IPA

- mark_cb_done used undefined st525 for the phase697 cbdonehot counter (host test does not compile the .mm, so it would have broken the next IPA build); counter now increments g571.stats exactly, and cb_done_ahead insert became emplace constructing the same seq in place, identical watermark/ahead verdicts/order -> via header verdict.
- Counter cbdonefixhot census part2m, fmt/args exact (136).
- No render pass removed/merged/skipped; phase229/368-787 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.90GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge cbdonefixhot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
