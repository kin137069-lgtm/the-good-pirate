# Phase 886 local - HARDER layout elems resize skip, NO IPA

- input-layout elems copy resized unconditionally (same-size resize skipped, identical elems contents/order) -> via header verdict.
- Counter layoutelemsresizehot census part2p fmt/args exact (94), part2o 76.
- No render pass removed/merged/skipped; phase229/368-885 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.84GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed. 1.24 test pending.
- Judge layoutelemsresizehot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
