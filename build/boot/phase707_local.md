# Phase 707 local - HARDER wg-cache find empty-skip, NO IPA

- whole-game texture adoption ran wg_cache find hash lookup at both the kept-bytes probe and the adopt site even when the resident cache was empty (empty find exactly end, miss/create+upload path unchanged) -> empty check first via header verdict at both find sites, identical adopt/miss-reason/bytes verdicts.
- Counter wgfindhotnc census part2k, fmt/args exact.
- No render pass removed/merged/skipped; phase229/368-706 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.93GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge wgfindhotnc nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
