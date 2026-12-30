# Phase 892 local - HARDER elem copy resize skip, NO IPA

- elem-copy elems resized unconditionally (same-size resize skipped, identical elems contents/order) -> via header verdict.
- Counter elemcopyresizehot census part2p fmt/args exact (106), part2o 76.
- No render pass removed/merged/skipped; phase229/368-891 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.85GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed. 1.24 test pending.
- Judge elemcopyresizehot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
