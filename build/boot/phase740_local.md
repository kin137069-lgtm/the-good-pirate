# Phase 740 local - HARDER layout elems copy resize+memcpy, NO IPA

- vertex-descriptor miss copied layout elems via vector range-construct (resize+memcpy writes the same elems in the same order before append resolution, identical descriptor verdicts) -> resize+memcpy via header verdict, identical pipeline verdicts.
- Counter elemcopyhot census part2l, fmt/args exact (110).
- No render pass removed/merged/skipped; phase229/368-739 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.94GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge elemcopyhot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
