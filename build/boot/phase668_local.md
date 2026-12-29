# Phase 668 local - HARDER texture sub mip single modulo, NO IPA

    - texture-init subresource loop computed sub % gmips twice per subresource (dropped-mip test, then mip index) -> one modulo in a local reused for both via header kept verdict, identical mip/slice/skip verdicts and upload order.
    - Counter submipmodhotnc census part2j 104->106, fmt/args exact.
    - No render pass removed/merged/skipped; phase229/368-667 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
    - Host metal_backend_test PASS incl 4 new asserts. Storage ~93.94GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
    - Judge submipmodhotnc nocopy>0 with err/disc/tornskip same-or-better vs 1.23 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
    