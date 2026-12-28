# phase373 - keep passes, speed them: eff-stride state_fnv cache - NO IPA before 380
Hamza 2026-12-28: "Keep the pases and speed them up",
test IPA at phase380. No pass removed/merged/skipped;
373 of the road to 380. Storage checked first
92,063,849,018 B (~92.06GB/100GB), nothing deleted,
dirty tools untouched.

Evidence (code + 1.19 worst CB 113 passes/1084 draws/
13018 binds gpu7761ms): phase372 cached blend-words
hash + layout need[16] in the Res, but pipeline_for_ctx
still ran the 16-slot eff loop, stride census and
hash_words(eff,16) on every draw although consecutive
draws repeat the same blend/layout/strides.

Fix: final state_fnv + stride-census deltas cached in
Ctx keyed by held blend/layout ResPtr identity (handle
reuse cannot serve stale) + exact strides[16]
(ac4_metal_eff_hash_hit host-tested). Hit replays the
identical census deltas so stride_zero/big/lt_need
totals are unchanged; miss path exact prior. vl still
filled every draw for a compile-miss descriptor.
Counter effhash hits/miss census part2c next to pipehash.
Phase229/356-372 + menu/sound/control/all14194/
wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 5 phase373 asserts;
apple.mm shim syntax 0 errors. No IPA built/packaged/
uploaded/sent, nothing pushed, derived local only,
phone unproven; judge effhash hits>>miss err/disc
same-or-better on phase380 test, else undo exactly.
Encode CPU only.
