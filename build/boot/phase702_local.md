# Phase 702 local - HARDER vtx-desc find empty-skip, NO IPA

- both vertex-descriptor cache paths ran vtx_desc_cache find with a long string key even when the cache was empty (empty find exactly end, miss/build path unchanged) -> empty check first via header verdict at both find sites, identical descriptor/hit/miss verdicts.
- Counter vtxfindhotnc census part2k, fmt/args exact.
- No render pass removed/merged/skipped; phase229/368-701 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.92GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge vtxfindhotnc nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
