# Phase 819 local - HARDER texture3d find, NO IPA

- shader texture3d slot scan loop used string find per hit for the known-length needle (find_within_n over the cached src pointer/length with limit=length returns the identical match offsets in identical order, identical tex3d_tex_slots) -> via header verdict.
- Counter tex3dfindhot census part2n fmt/args exact (122).
- No render pass removed/merged/skipped; phase229/368-818 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.92GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge tex3dfindhot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
