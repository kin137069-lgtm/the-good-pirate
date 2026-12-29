# Phase 664 local - HARDER render-target/UAV handles bulk insert, NO IPA

- set_render_targets_uavs push_back-looped RTVs, zero pads and UAVs one handle at a time -> range insert + resize(8) pad + range/fill insert for UAVs, identical hs contents/order and cmd.a verdicts.
- Counter rtuavbulkhotnc census part2j 96->98, fmt/args exact.
- No render pass removed/merged/skipped; phase229/368-663 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 3 new asserts. Storage ~93.83GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge rtuavbulkhotnc nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
