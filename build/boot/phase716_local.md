# Phase 716 local - HARDER clear-flush erase empty-skip, NO IPA

- pending-clear flush ran clear_rtv/clear_dsv key erase hash lookup at all 6 drop/pass sites even when the pending map was empty (empty erase exactly 0, dropped/pass counts unchanged) -> empty check first via header verdict at all 6 sites, identical clear/drop/pass verdicts.
- Counter clrflusherasehot census part2k, fmt/args exact.
- No render pass removed/merged/skipped; phase229/368-715 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.93GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge clrflusherasehot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
