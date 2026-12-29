# Phase 682 local - HARDER ctx cache insert_or_assign, NO IPA

- find_ctx_raw miss ctxs[h] operator[] default-constructed then copy-assigned -> insert_or_assign(h, c), identical ctx/cache contents.
- Counter ctxinserthotnc census part2j 132->134, fmt/args exact.
- No render pass removed/merged/skipped; phase229/368-681 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts. Storage ~93.94GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge ctxinserthotnc nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
