# Phase 755 local - HARDER budget downsample buf uninit alloc, NO IPA

- budget-downgrade downsample vector resize zero-filled mw*mh*bpp then the per-pixel memcpy wrote every pixel before replaceRegion read it (uninitialized unique_ptr array plus explicit size holds the same pixels, identical upload verdicts/order) -> uninit alloc via header verdict.
- Counter downsamplehot census part2l, fmt/args exact (140).
- No render pass removed/merged/skipped; phase229/368-754 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.96GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge downsamplehot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
