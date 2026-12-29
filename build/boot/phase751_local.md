# Phase 751 local - HARDER recipe elems resize+memcpy, NO IPA

- prebuild exact-recipe loop range-constructed layout elems per recipe (resize+memcpy writes the same elems in the same order, identical layout/pipeline verdicts) -> resize+memcpy via header verdict.
- Counter recipeelemshot census part2l, fmt/args exact (132).
- No render pass removed/merged/skipped; phase229/368-750 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.96GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge recipeelemshot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
