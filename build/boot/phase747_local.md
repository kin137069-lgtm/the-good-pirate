# Phase 747 local - HARDER wholegame depth words resize+memcpy, NO IPA

- wholegame state grid built its reused depth-state words via vector initializer-list (resize+memcpy from a static template writes the same 14 words before the func/write/stencil loop overwrites slots 1-3, identical state verdicts) -> resize+memcpy via header verdict.
- Counter wgdepthwordshot census part2l, fmt/args exact (124).
- No render pass removed/merged/skipped; phase229/368-746 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.95GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge wgdepthwordshot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
