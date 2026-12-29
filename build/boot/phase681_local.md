# Phase 681 local - HARDER IB span cache insert_or_assign, NO IPA

- IB span cache operator[] default-constructed then copy-assigned per miss -> insert_or_assign(key, e), identical contents.
- Counter ibspaninserthotnc census part2j 130->132, fmt/args exact.
- No render pass removed/merged/skipped; phase229/368-680 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts. Storage ~93.94GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge ibspaninserthotnc nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
