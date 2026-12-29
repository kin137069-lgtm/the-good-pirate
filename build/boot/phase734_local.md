# Phase 734 local - HARDER make-cmd handles resize+memcpy, NO IPA

- make_cmd copied handles via vector assign on a fresh Cmd (resize+memcpy writes the same handles in the same order, identical command verdicts) -> resize+memcpy via header verdict, identical make-cmd verdicts.
- Counter cmdhshot census part2l, fmt/args exact (98).
- No render pass removed/merged/skipped; phase229/368-733 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.95GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge cmdhshot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
