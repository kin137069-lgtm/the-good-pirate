# Phase 787 local - HARDER pipe-failed emplace, NO IPA

- render/compute pipeline failure inserted h into pipe_failed unordered_set via insert (emplace constructs the same uint64 hash in place at both sites, identical set contents and failure/skip verdicts) -> via header verdict.
- Counter pipefailemplacehot census part2m, fmt/args exact (134).
- No render pass removed/merged/skipped; phase229/368-786 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.91GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge pipefailemplacehot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
