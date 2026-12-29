# Phase 649 local - HARDER render pipeline key locals bug fix, NO IPA

- render_pipeline self-initialised vs/ps/ds/rt0 locals (indeterminate values in marker/bake logs and first/last pipe-fail stats) -> locals taken from the pipeline key (vs_fnv/ps_fnv/ds_format/rt_formats[0]), identical pipeline creation/cache verdicts and correct log/fail identity.
- Counter pipekeyhotnc census part2i 138->140, fmt/args exact.
- No render pass removed/merged/skipped; phase229/368-648 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 3 new asserts. Storage ~93.82GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge pipekeyhotnc nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
