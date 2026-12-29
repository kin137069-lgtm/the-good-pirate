# Phase 749 local - HARDER meta slot copy resize+memcpy, NO IPA

- meta restore copy-assigned all 6 class slot vectors per shader (resize+memcpy writes the same ints in the same order reusing capacity, identical slot/class verdicts) -> resize+memcpy via header verdict.
- Counter metaslotcopyhot census part2l, fmt/args exact (128).
- No render pass removed/merged/skipped; phase229/368-748 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.96GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge metaslotcopyhot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
