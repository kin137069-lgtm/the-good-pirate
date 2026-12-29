# Phase 758 local - HARDER vertex descriptor key explicit length, NO IPA

- Vertex-descriptor cache key string was constructed from vd_buf via strlen scan though its length is known exactly (11, or 12 when n>=10, NUL at 11/12); assign with explicit length writes identical key bytes, identical descriptor-cache verdicts/order. -> explicit-length/in-place via header verdict.
- Counter vdkeylenhot census part2m fmt/args exact (76).
- No render pass removed/merged/skipped; phase229/368-757 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.96GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge vdkeylenhot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
