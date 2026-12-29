# Phase 754 local - HARDER ASTC grey placeholder buf uninit alloc, NO IPA

- ASTC grey placeholder buf vector zero-filled pitch*chunk_rows then the doubling fill overwrote all of it (pitch is a multiple of 16 so grey_fill_total equals buf size; uninitialized unique_ptr array holds the same grey bytes, identical placeholder verdicts/order) -> uninit alloc via header verdict.
- Counter greybufhot census part2l, fmt/args exact (138).
- No render pass removed/merged/skipped; phase229/368-753 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.96GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge greybufhot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
