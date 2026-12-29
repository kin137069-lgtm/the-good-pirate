# Phase 733 local - HARDER layout elems resize+memcpy, NO IPA

- create-input-layout copied elems via vector assign on a fresh Res (resize+memcpy writes the same elems in the same order, identical layout verdicts) -> resize+memcpy via header verdict, identical create-layout verdicts.
- Counter elemshot census part2l, fmt/args exact (96).
- No render pass removed/merged/skipped; phase229/368-732 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.95GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge elemshot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
