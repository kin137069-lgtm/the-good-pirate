# Phase 829 local - HARDER hs resize, NO IPA

- set-render-targets hs resize(8) ran even when hs already held 8 handles (same-size resize is exactly a no-op, identical hs handles/order and dsv append) -> via header verdict.
- Counter hsresizehot census part2n fmt/args exact (142).
- No render pass removed/merged/skipped; phase229/368-828 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.93GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge hsresizehot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
