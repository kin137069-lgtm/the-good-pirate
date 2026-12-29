# Phase 714 local - HARDER wg resident/evict find empty-skip, NO IPA

- whole-game resident probe, replace-old lookup and both LRU/pressure victim lookups ran wg_cache find hash lookup even when the resident cache was empty (empty find exactly end, reload/no-evict path unchanged) -> empty check first via header verdict at all four find sites, identical resident/replace/evict/bytes verdicts.
- Counter wgfind2hotnc census part2k, fmt/args exact (120/120).
- No render pass removed/merged/skipped; phase229/368-713 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.93GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge wgfind2hotnc nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
