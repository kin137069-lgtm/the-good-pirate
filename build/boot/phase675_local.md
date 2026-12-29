# Phase 675 local - HARDER ensure-shader fn-cache empty count skip, NO IPA

- ensure_shader_fn ran fn_by_fnv.count hash lookup for every already-compiled shader not yet meta-restored even when the fn cache was empty (count exactly 0) -> empty check first via header verdict, identical restore/return verdicts.
- Counter fncachehotnc census part2j 118->120, fmt/args exact.
- No render pass removed/merged/skipped; phase229/368-674 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts. Storage ~93.94GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge fncachehotnc nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
