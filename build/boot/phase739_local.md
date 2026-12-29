# Phase 739 local - HARDER ovf resize same-size skip, NO IPA

- memory-pressure ovf compaction resized the chunk vector per pressure pass even when nothing was freed and w equals size (same-size resize exactly no-op, survivor order unchanged) -> size check first via header verdict, identical pressure verdicts.
- Counter ovfresizehot census part2l, fmt/args exact (108).
- No render pass removed/merged/skipped; phase229/368-738 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.94GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge ovfresizehot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
