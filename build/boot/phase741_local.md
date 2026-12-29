# Phase 741 local - HARDER vertex-descriptor key reserve+append, NO IPA

- vertex-descriptor cache key was resize zero-filled then every byte overwritten by the tag, elems and strides (reserve+append writes the identical key bytes with no zero-fill, identical descriptor-cache verdicts) -> reserve+append via header verdict, identical pipeline verdicts.
- Counter vdkeyapphot census part2l, fmt/args exact (112).
- No render pass removed/merged/skipped; phase229/368-740 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.95GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge vdkeyapphot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
