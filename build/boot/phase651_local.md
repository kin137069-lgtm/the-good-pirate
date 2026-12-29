# Phase 651 local - HARDER recipes load key-only read, NO IPA

- recipes_load_hashes copied each full ~1KB PipeRecipe record just to read magic/version/key hash -> magic+version+key memcpy only at record offsets (phase612 twin), identical hash sets and record order.
- Counter recloadkeyhotnc census part2i 142->144, fmt/args exact.
- No render pass removed/merged/skipped; phase229/368-650 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 3 new asserts. Storage ~93.82GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge recloadkeyhotnc nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
