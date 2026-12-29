# Phase 774 local - HARDER wholegame progress/index paths reserve+append, NO IPA

- wholegame built archive_path + ".wholegame116-progress" and + ".wholegame116-index" via operator+ (temporaries plus strlen of suffixes); reserve plus append with explicit suffix lengths 22 and 19 writes identical path bytes, identical resume/index verdicts -> via header verdict.
- Counter wgpathshot census part2m, fmt/args exact (108).
- No render pass removed/merged/skipped; phase229/368-773 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.92GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge wgpathshot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
