# phase393 - keep passes, speed them: dispatch clear-scan skip, local only
Hamza 2026-12-28: "Keep the pases and speed them up";
phase380 private test 1.20/120 sent and tested, NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Tasked
as phase392; a parallel phase392 (62ecbd4 IB span
front cache) landed mid-inspection, waited and
renumbered to 393, none of its work swept. Storage
92,879,386,727 bytes (~92.88GB/100GB) checked,
nothing deleted, dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched,
derived local, nothing pushed.

Evidence (code): phase390 skipped the draw-side
192-slot pending-clear scan on a proven repeat, but
impl_dispatch still scanned all 128 CS reader slots
(CS SRV64 + CS UAV64) on every dispatch with any
clear pending, each bound slot cached_res_key +
any_clear_for_res linear over both clear maps,
although guest clears pend across many dispatches
and the scan inputs change only via CS SRV/CS UAV
handle sets (replay CT_SRV stage CS / CT_UAV are the
grep-proven sole assignment sites for srv[CS] and
cs_uav), res_gen (release/replace slot clears) and
clear-map mutations (clear_gen, phase390).

Fix: ac4_metal_cs_clr_scan_hit in the header, twin
of phase390; per-ctx cs_input_gen bumped only on
actual CS SRV/CS UAV handle change at those two
sites. A prior scan with no hit and every bound slot
resolution-complete (ac4_metal_clr_slot_ok: cached
Res present under its handle, so no later create or
lazy fill can change its key) is cached by ctx uid
+ cs_input_gen + clear_gen + res_gen: repeat skips
the 128-slot scan and replays clear_res_cache_hits.
Any hit, incomplete slot or gen change re-runs the
exact prior scan + flush; draw scan (390) unchanged.
Counter csclrscan skip/miss census part2c next to
clrscan. Phase229/356/360/361/363-366/368-392 +
menu/sound/control/all14194/wholegame/save/640x360
guarded.

Host metal_backend_test PASS incl 6 phase393 asserts
(cc test+metal_backend.c+metal_format.c); census
part2c format/args 145/145; apple.mm shim syntax 94
errors = same count as HEAD phase392 under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU only,
phone unproven; judge csclrscan skip>>miss with
err/disc same-or-better on a later test Hamza asks
for, else undo phase393 exactly. No IPA built/
packaged/uploaded/sent, nothing pushed.
