# Phase 753 local - HARDER clear-UAV staging uninit alloc, NO IPA

- clear-UAV pattern staging vector zero-filled up to 256KB then the doubling fill overwrote every chunk byte before newBufferWithBytes read it (uninitialized unique_ptr array holds the same filled bytes, identical clear verdicts/order) -> uninit alloc via header verdict.
- Counter uavstage2hot census part2l, fmt/args exact (136).
- No render pass removed/merged/skipped; phase229/368-752 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.96GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge uavstage2hot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
