# Phase 729 local - HARDER read-file resize same-size skip, NO IPA

- read_file trimmed its sized string with resize(got) per file even on a full read where got equals the current size (same-size resize exactly no-op, short-read trim unchanged) -> size check first via header verdict, identical bytes/verdicts for all 14194 shader reads.
- Counter readresizehot census part2l, fmt/args exact (88).
- No render pass removed/merged/skipped; phase229/368-728 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.94GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge readresizehot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
