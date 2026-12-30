# Phase 907 local - HARDER clear rtv rgba assign, NO IPA

- clear-RTV rgba memcpy into cmd.f (direct 4 float stores, identical rgba/order, rest of f untouched) -> via header verdict.
- Counter clrrtvrgbaassignhot census part2p fmt/args exact (136), part2o 76.
- No render pass removed/merged/skipped; phase229/368-906 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.86GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed. 1.24 test pending.
- Judge clrrtvrgbaassignhot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
