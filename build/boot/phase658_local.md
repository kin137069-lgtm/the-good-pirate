# Phase 658 local - HARDER clear-flush keys vector reuse, NO IPA

- flush_pending_clears_for keys vector construct+reserve per handle -> one reserved vector cleared per handle/map; identical keys/order/clear passes.
- Counter clearkeyvechotnc census part2j 84->86, fmt/args exact.
- No render pass removed/merged/skipped; phase229/368-657 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 3 new asserts. Storage ~93.83GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge clearkeyvechotnc nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
