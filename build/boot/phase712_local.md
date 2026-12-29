# Phase 712 local - HARDER blend-state find empty-skip, NO IPA

- bake render-pipeline creation ran blend_by_state_fnv find hash lookup per baked pipeline even when no blend state was recorded (empty find exactly end, nullptr-blend path unchanged) -> empty check first via header verdict, identical blend/pipeline/bake verdicts.
- Counter blendfindhotnc census part2k, fmt/args exact (116/116).
- No render pass removed/merged/skipped; phase229/368-711 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.93GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge blendfindhotnc nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
