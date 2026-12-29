# Phase 692 local - HARDER blend-state cache insert_or_assign, NO IPA

- Parsed blend stored via blend_by_state_fnv[hash] operator[] default-construct+copy-assign per blend create -> insert_or_assign(hash, blend472), identical cache contents/verdicts.
- Counter blendinserthotnc census part2j 152->154, fmt/args exact.
- No render pass removed/merged/skipped; phase229/368-691 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts. Storage ~93.90GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge blendinserthotnc nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
