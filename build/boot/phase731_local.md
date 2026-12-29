# Phase 731 local - HARDER map staging resize+memset, NO IPA

- texture map staged via vector assign fill (resize+memset writes the same zero bytes at the same size, identical staging/pending verdicts) -> resize+memset via header verdict, identical map verdicts.
- Counter mapstagehot census part2l, fmt/args exact (92).
- No render pass removed/merged/skipped; phase229/368-730 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.94GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge mapstagehot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
