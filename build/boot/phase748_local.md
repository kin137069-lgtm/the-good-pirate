# Phase 748 local - HARDER wholegame sampler words resize+memcpy, NO IPA

- wholegame state grid built its reused sampler-state words via fill-construct plus three slot writes (resize+memcpy from a static template writes the same 13 words before the filter/address loop overwrites slots 0-3, identical state verdicts) -> resize+memcpy via header verdict.
- Counter wgsamplerwordshot census part2l, fmt/args exact (126).
- No render pass removed/merged/skipped; phase229/368-747 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.95GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge wgsamplerwordshot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
