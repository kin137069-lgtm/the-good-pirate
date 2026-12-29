# Phase 820 local - HARDER texture2d_ms find, NO IPA

- shader texture2d_ms slot scan loop used string find per hit for the known-length needle (find_within_n over the cached src pointer/length with limit=length returns the identical match offsets in identical order, identical ms_tex_slots) -> via header verdict.
- Counter msfindhot census part2n fmt/args exact (124).
- No render pass removed/merged/skipped; phase229/368-819 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.93GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge msfindhot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
