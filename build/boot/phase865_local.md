# Phase 865 local - HARDER ensure tg assign, NO IPA

- ensure-shader thread-group meta store used insert_or_assign per shader (operator[] copy-assignment stores the identical tg array under the identical fnv key, identical tg_by_fnv verdicts) -> via header verdict. Also removed exactly one duplicated phase864 header/test block swept in by a parallel edit (duplicate member would not compile); single copy kept, identical verdicts.
- Counter enstgassignhot census part2o fmt/args exact (128).
- No render pass removed/merged/skipped; phase229/368-864 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.71GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge enstgassignhot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
