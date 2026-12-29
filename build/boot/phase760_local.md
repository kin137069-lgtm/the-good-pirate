# Phase 760 local - HARDER shader-build progress path reserve+append, NO IPA

- Shader-build progress and tmp paths were built by string operator+ concatenation (temporary plus strlen of suffix); reserve plus append with explicit suffix lengths (22 and 4) writes identical path bytes, identical resume/progress verdicts/order. -> explicit-length/in-place via header verdict.
- Counter progpathhot census part2m fmt/args exact (80).
- No render pass removed/merged/skipped; phase229/368-759 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.96GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge progpathhot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
