# Phase 885 local - HARDER map staging resize skip, NO IPA

- texture map staging resized unconditionally (same-size resize skipped, identical staging contents/order, memset kept) -> via header verdict.
- Counter mapstageresizehot census part2p fmt/args exact (92), part2o 76.
- No render pass removed/merged/skipped; phase229/368-884 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.84GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed. 1.24 test pending.
- Judge mapstageresizehot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
