# Phase 776 local - HARDER shader slot emplace_back, NO IPA

- shader load push_back copy-constructed every parsed depth/cmp/tex3d/ms/cube/array slot int into its class vector (emplace_back constructs the same int in place at all 6 sites, identical slots/order and bind verdicts) -> via header verdict.
- Counter slotemplacehot census part2m, fmt/args exact (112).
- No render pass removed/merged/skipped; phase229/368-775 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.92GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge slotemplacehot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
