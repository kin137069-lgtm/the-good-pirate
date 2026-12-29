# Phase 763 local - HARDER recipe dedupe in-place compaction, NO IPA

- recipe dedupe allocated a second keep vector per class and move-copied every ~1KB record into it even when nothing was a duplicate (in-place write-index compaction moves only records after the first dropped dupe and shrinks, identical first-occurrence order and dupe count) -> via header verdict.
- Counter recipededuphot census part2m, fmt/args exact (86).
- No render pass removed/merged/skipped; phase229/368-762 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.96GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge recipededuphot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
