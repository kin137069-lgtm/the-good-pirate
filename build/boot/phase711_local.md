# Phase 711 local - HARDER shader fn-by-fnv find empty-skip, NO IPA

- ensure-shader-fn and create-shader ran fn_by_fnv find hash lookup per shader even when no function was cached yet (empty find exactly end, compile/record path unchanged) -> empty check first via header verdict at both find sites, identical cached-fn/meta-restore/compile verdicts.
- Counter fnbyfnvfindhotnc census part2k, fmt/args exact (114/114).
- No render pass removed/merged/skipped; phase229/368-710 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.93GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge fnbyfnvfindhotnc nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
