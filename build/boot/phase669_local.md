# Phase 669 local - HARDER frame p95-is-max skip max scan, NO IPA

    - stats snapshot always ran max_element over all frame samples even when i95==n-1 (n<=20), where nth_element already placed the maximum at v[i95] -> nth_element first, max taken from v[i95] in that case, max_element over the same multiset otherwise; identical p50/p95/max.
    - Counter framep95maxhotnc census part2j 106->108, fmt/args exact.
    - No render pass removed/merged/skipped; phase229/368-668 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
    - Host metal_backend_test PASS incl 4 new asserts. Storage ~93.94GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
    - Judge framep95maxhotnc nocopy>0 with err/disc/tornskip same-or-better vs 1.23 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
    