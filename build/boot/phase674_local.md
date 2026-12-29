# Phase 674 local - HARDER pipe-failed empty-set count skip, NO IPA

- render_pipeline and compute_pipeline ran pipe_failed.count hash lookup on every cache-miss pipeline creation even when no pipeline had ever failed (empty set, count exactly 0) -> empty check first via header verdict, count only when failures exist, identical nil/compile verdicts.
- Counter pipefailhotnc census part2j 116->118, fmt/args exact.
- No render pass removed/merged/skipped; phase229/368-673 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts. Storage ~93.94GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge pipefailhotnc nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
