# Phase 657 local - HARDER shader meta restore empty-vector skip, NO IPA

- restore_shader_meta temp-empty-vector assign x6 on map miss -> skip when already empty, clear when nonempty, copy when found; identical slot lists.
- Counter metavecskiphotnc census part2j 82->84, fmt/args exact.
- No render pass removed/merged/skipped; phase229/368-656 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 3 new asserts. Storage ~93.82GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge metavecskiphotnc nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
