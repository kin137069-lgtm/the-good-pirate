# Phase 836 local - HARDER array slot emplace, NO IPA

- shader texture2d_array slot record used unconditional emplace_back per hit (emplace_back(slot) vs push_back(slot) for an int appends the identical slot in identical order under the identical slot-range guard, identical array_tex_slots) -> via header verdict.
- Counter arrayslotemplacehot census part2n fmt/args exact (156).
- No render pass removed/merged/skipped; phase229/368-835 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.69GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge arrayslotemplacehot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
