# Phase 757 local - HARDER census part2l split, NO IPA

- Census part2l 142 args split into part2l 72/72 and part2m 72/72 (70 carried + split counter pair), identical counters/order, before FORMAT-NIL limit. -> census split via header verdict.
- Parallel worker rawrecipehot (recipes raw file string resize zero-fill -> uninit unique_ptr char array + got-size, identical records/order) landed interleaved uncommitted as phase757; integrated and reconciled here, token moved to part2m to match its args (part2l 72/72, part2m 74/74).
- Counter census2lsplit + rawrecipehot census part2l 142 split into part2l 72/72 and part2m 72/72.
- No render pass removed/merged/skipped; phase229/368-756 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.96GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge census2lsplit nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
