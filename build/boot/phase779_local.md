# Phase 779 local - HARDER render-target DSV emplace_back, NO IPA

- set-render-targets push_back copy-constructed the DSV handle after the 8-slot RTV pad (emplace_back constructs the same handle in place at slot 8, identical handles/order and RT verdicts) -> via header verdict.
- Counter rtdsvemplacehot census part2m, fmt/args exact (118).
- No render pass removed/merged/skipped; phase229/368-778 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.92GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge rtdsvemplacehot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
