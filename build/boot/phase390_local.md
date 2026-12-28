# phase390 - keep passes, speed them: draw clear-scan skip, local only
Hamza 2026-12-28: "Keep the pases and speed them up";
phase380 private test 1.20/120 sent and tested, NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Phase389
landed parallel (609dae7 CS tail-plan), so this work
renumbered 389->390, none of its work swept. Storage
92,877,151,026 bytes (~92.88GB/100GB) checked, nothing
deleted, dirty tools untouched. Zero-counter undo +
present-logging step still pending Hamza Yes; this
phase does not replace it.

Evidence (code): with any clear pending, impl_draw
scanned all 192 reader slots (VS/PS SRV64 + OM UAV64)
on every draw, each slot any_clear_for_res linear
over both clear maps, although guest clears pend
across many draws (round2: next RT cleared while
live pass still drawing) and scan inputs change only
via bind_input_gen (VS/PS SRV + OM UAV handle sets,
phase382), res_gen (release/replace slot clears) and
clear-map mutations.

Fix: ac4_metal_clr_scan_hit + ac4_metal_clr_slot_ok
in the header; G.clear_gen bumped at all 13 clear-map
insert/erase sites (grep-verified: pass attach x2,
clear RTV/DSV insert x2, flush x6, clear-UAV insert,
release sweep x2). A prior scan with no hit and every
bound slot resolution-complete (cached Res present
under its handle, so no later create/lazy-fill can
change its key) is cached by ctx uid + bind_input_gen
+ clear_gen + res_gen: repeat skips the 192-slot
scan and replays clear_res_cache_hits. Any hit,
incomplete slot or gen change re-runs the exact prior
scan + flush; dispatch scan unchanged. Counter
clrscan skip/miss census part2c next to cstail.
Phase229/356-389 + menu/sound/control/all14194/
wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 9 phase390 asserts;
census part2c format/args 144/144; apple.mm shim
syntax 94 errors = same count as HEAD (phase389)
under -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU only,
phone unproven; judge clrscan skip>>miss with
err/disc same-or-better on a later test Hamza asks
for, else undo phase390 exactly. No IPA built/
packaged/uploaded/sent, nothing pushed.
