# Phase 798 local - HARDER read_file uninit buffer, NO IPA

- read_file zero-filled a std::string of file size then fread overwrote the got bytes and resize trimmed any short read (uninitialized unique_ptr char array plus string(buf,got) returns identical bytes, identical empty/short-read verdicts, per MSL/recipes/manifest file) -> via header verdict.
- Counter readfilebufhot census part2n fmt/args exact (80).
- No render pass removed/merged/skipped; phase229/368-797 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.91GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge readfilebufhot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
