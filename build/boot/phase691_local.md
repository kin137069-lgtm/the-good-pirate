# Phase 691 local - HARDER clear-dsv insert_or_assign, NO IPA

- Pending depth/stencil clear stored via clear_dsv[key] operator[] default-construct+assign per clear -> insert_or_assign with std::array<float,3>, identical pending-clear contents/verdicts.
- Counter clrdsvinserthotnc census part2j 150->152, fmt/args exact.
- No render pass removed/merged/skipped; phase229/368-690 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts. Storage ~93.90GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge clrdsvinserthotnc nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
