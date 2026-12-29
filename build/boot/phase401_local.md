# phase401 - keep passes, speed them: CS hazard verdict cache, local only
Hamza: keep the passes and speed them up; phase400
private test 1.21/121 sent by parallel worker, NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Tasked
as phase398; parallel 398/399/400 + 1.21 landed
during inspection, waited and renumbered to 401,
none of their work swept. Storage 92,900,272,471
bytes (~92.90GB/100GB) checked 2026-12-29, nothing
deleted, dirty tools/build_fast.sh + untracked join
tools/phase101_budget.py untouched, derived local,
nothing pushed.

Evidence (code): every encoded dispatch rebuilt the
round17 UAV hazard inputs - up to 80 cached_res_key
derivations (CS SRV64 + UAV16, hash find on any
unresolved slot), the prev/cur overlap scan
(<=16x80) and the prev-UAV rebuild (16 more
derivations) - although the verdict and next prev
set are fully named by ctx uid + cs_input_gen
(bumped on every actual CS SRV/UAV handle change at
the grep-proven sole replay CT_SRV/CT_UAV assignment
sites; clear-state mints a fresh uid), res_gen
(release/replace bump it and clear cached slots)
and the exact prev-UAV key set. Consecutive
dispatches repeat the same CS binds (fog/rain/blur
chains), so the identical verdict was re-derived
every dispatch.

Fix: ac4_metal_hz_plan_hit in the header. Cached
verdict (barrier/none/prev-empty) + next prev set
keyed by those inputs, prev set compared
element-wise (<=16): repeat skips derivation and
overlap, replays barrier/none and
clear_res_cache_hits census, applies the identical
next prev set (no rewrite when already equal).
Single barrier encode site, hit or miss. Fill only
when every consulted bound slot is
resolution-complete (ac4_metal_clr_slot_ok), so a
later create under a previously-unknown handle is
never masked (phase390 completeness class); any
mismatch/incomplete runs the exact prior scan.
Counter hz skip/miss census part2c next to ph1415.
Phase229/356/360/361/363-366/368-400 +
menu/sound/control/all14194/wholegame/save/640x360
guarded.

Host metal_backend_test PASS incl 5 phase401 asserts
(cc test+metal_backend.c+metal_format.c); census
part2c format/args 161/161; apple.mm shim syntax 94
errors = HEAD 2b4f5c4 under clang++-23 -D__APPLE__
-Itools/metal-shim -fblocks -ferror-limit=0, zero in
new code (barrier-scope shim errors pre-existing,
single site kept). Encode CPU only, phone unproven;
judge hz skip>>miss with err/disc same-or-better on
a later test Hamza asks for, else undo phase401
exactly. No IPA built/packaged/uploaded/sent,
nothing pushed.
