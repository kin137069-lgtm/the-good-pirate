# Phase 736 local - HARDER recipe raw resize same-size skip, NO IPA

- prebuild-recipes trimmed its sized raw string with resize(fread) per file even on a full read where fread equals the current size (same-size resize exactly no-op, short-read trim unchanged) -> size check first via header verdict, identical recipe bytes/verdicts.
- Counter recipereadhot census part2l, fmt/args exact (102).
- No render pass removed/merged/skipped; phase229/368-735 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.95GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge recipereadhot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
