# Phase 650 local - HARDER pipeline eviction batch select, NO IPA

- pipeline eviction rescanned the whole live map for every evicted entry (O(n*k) on trim/memory-pressure) -> k>1 collects iterators once and nth_element-selects the exact k oldest by (last_use, iteration index), identical evicted set/order and eviction count; k<=1 keeps the exact prior scan.
- Counter evictbatchhotnc census part2i 140->142, fmt/args exact.
- No render pass removed/merged/skipped; phase229/368-649 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 3 new asserts. Storage ~93.82GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge evictbatchhotnc nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
