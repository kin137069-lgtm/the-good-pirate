# Phase 735 local - HARDER cs-prev assign resize+memcpy, NO IPA

- cs hazard prev-UAV list updated via vector assign (resize+memcpy writes the same handles at the same size reusing capacity, identical hazard verdicts) -> resize+memcpy via header verdict, identical cs-hazard verdicts.
- Counter csprevcpyhot census part2l, fmt/args exact (100).
- No render pass removed/merged/skipped; phase229/368-734 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.95GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge csprevcpyhot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
