# Phase 880 local - HARDER blend assign, NO IPA

- blend-state cache store used insert_or_assign per blend state (operator[] assignment stores the identical blend state under the identical hash key, identical blend verdicts/order) -> via header verdict.
- Counter blendassignhot census part2p fmt/args exact (82), part2o 76.
- No render pass removed/merged/skipped; phase229/368-879 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.84GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed. 1.24 test pending.
- Judge blendassignhot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
