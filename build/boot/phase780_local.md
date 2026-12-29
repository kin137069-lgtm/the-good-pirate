# Phase 780 local - HARDER overflow chunk emplace_back, NO IPA

- overflow ring push_back move-constructed every new OvfChunk into ovf_chunks (emplace_back move-constructs the same chunk in place, identical chunks/order, back() identity and ring verdicts) -> via header verdict.
- Counter ovfchunkemplacehot census part2m, fmt/args exact (120).
- No render pass removed/merged/skipped; phase229/368-779 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.92GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge ovfchunkemplacehot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
