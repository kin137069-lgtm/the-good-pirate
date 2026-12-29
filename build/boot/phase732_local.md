# Phase 732 local - HARDER state words resize+memcpy, NO IPA

- create-state copied desc words via vector assign on a fresh Res (resize+memcpy writes the same words in the same order, identical state verdicts) -> resize+memcpy via header verdict, identical create-state verdicts.
- Counter statewordshot census part2l, fmt/args exact (94).
- No render pass removed/merged/skipped; phase229/368-731 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.94GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge statewordshot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
