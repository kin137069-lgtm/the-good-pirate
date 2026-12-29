# Phase 663 local - HARDER render-target pad resize, NO IPA

- set_render_targets push_back-looped zero pads up to 8 RTV slots -> single hs.resize(8) (hs holds min(n,8) RTVs, so resize only zero-pads or no-ops), identical hs contents/order incl DSV push after.
- Counter rtpadresizehotnc census part2j 94->96, fmt/args exact.
- No render pass removed/merged/skipped; phase229/368-662 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 3 new asserts. Storage ~93.83GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge rtpadresizehotnc nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
