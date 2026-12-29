# Phase 764 local - HARDER state-cache entry in-place emplace, NO IPA

- cached depth/sampler state built a local StateCacheEnt (words vector copy plus id) then move-constructed it into the bucket (emplace_back constructs the entry in place and fills kind/words/id there, identical cache entries/order and hit verdicts) -> via header verdict.
- Counter stateenthot census part2m, fmt/args exact (88).
- No render pass removed/merged/skipped; phase229/368-763 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.97GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge stateenthot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly. 
