# Phase 738 local - HARDER rt-uav handles resize+memcpy, NO IPA

- set-render-targets-UAVs built handles via inserts plus resize/push_back on a fresh Cmd (single resize zero-fills 9+nuav, memcpy RTV/UAV halves, dsv at slot 8, identical handles/order) -> resize+memcpy via header verdict, identical RT-UAV verdicts.
- Counter rtuavhshot census part2l, fmt/args exact (106).
- No render pass removed/merged/skipped; phase229/368-737 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.94GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge rtuavhshot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
