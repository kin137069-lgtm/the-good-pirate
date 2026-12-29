# Phase 652 local - HARDER stats top-4 early skip, NO IPA

- stats snapshot top-4 PS loops ran the 4-deep insertion scan for every ps_pixels/ps_indices entry -> entries at or below the current 4th value skip before the scan (bp stays descending, so they could never enter), identical top-4 fnv/pixel/index values.
- Counter statstop4hotnc census part2i 144->146, fmt/args exact.
- No render pass removed/merged/skipped; phase229/368-651 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 3 new asserts. Storage ~93.82GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge statstop4hotnc nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
