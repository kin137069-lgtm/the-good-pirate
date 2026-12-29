# Phase 814 local - HARDER buf_lens find, NO IPA

- shader buf_lens scan used string find for the known-length needle (find_within_n over the cached src pointer/length with limit=length returns the identical first-match verdict, identical buf_lens flag) -> via header verdict.
- Counter buflensfindhot census part2n fmt/args exact (112).
- No render pass removed/merged/skipped; phase229/368-813 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.92GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge buflensfindhot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
