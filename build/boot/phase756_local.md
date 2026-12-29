# Phase 756 local - HARDER strip ranges heap uninit alloc, NO IPA

- strip-cut heap ranges vector resize zero-filled 2*nr words then strip_ranges wrote the ranges actually read via ranges_n=2*nr (uninitialized unique_ptr array holds the same written ranges, identical draw splits/order) -> uninit alloc via header verdict.
- Counter striprangehot census part2l, fmt/args exact (142).
- No render pass removed/merged/skipped; phase229/368-755 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.96GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge striprangehot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
