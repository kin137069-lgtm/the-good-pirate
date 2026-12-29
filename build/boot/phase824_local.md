# Phase 824 local - HARDER cmp slot emplace, NO IPA

- shader comparison-sampler slot record used unconditional emplace_back per hit (emplace_back(slot) vs push_back(slot) for an int appends the identical slot in identical order, identical cmp_sampler_slots) -> via header verdict.
- Counter cmpslotemplacehot census part2n fmt/args exact (132).
- No render pass removed/merged/skipped; phase229/368-823 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.93GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge cmpslotemplacehot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
