# phase423 - keep passes, speed them: fx depth/raster Res no-copy, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped.
Storage 93,161,788,050 bytes (~93.16GB/100GB)
checked 2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.
HEAD verified e3851b0 phase421 (422 below it), no
parallel phase423 in tree at start or before commit.

Evidence (code): apply_render_state fx-plan miss
copied the per-ctx depth_res/raster_res ResPtr slots
via cached_res (two shared_ptr atomic refcount
pairs) only to read words/depth_state/raster,
although the draw runs under g_mu and the slots are
written only by the cached_res fill there and
release/replace clear_slot in every ctx (grep-proven
sites: lines 1019-1020 clear, 4551/4567 fill), so no
use can race a slot reset, exactly as phase406
layout/blend. fx-plan hit path unchanged.

Fix: ac4_metal_fx_res_cached in the header, exact
cached_res hit condition (h && slot_h==h, incl.
cached null). Hit references the slot in place and
replays res_cache_hits exact (fx-plan replay[0]
delta reads it); miss runs exact prior cached_res
held in a local. Identical Res identity,
stencil/depth-used verdicts, raster parse and
fx-plan fill snapshot. Counter fxresnc nocopy/miss
census part2d next to csuavnc, 108->110 args.
Phase229/356/360/361/363-366/368-422 +
menu/sound/control/all14194/wholegame/save/640x360
guarded; zero-counter undos (391: 357/358/359/362/
367) stay undone, present-source/swap-write
logging kept.

Host metal_backend_test PASS incl 5 phase423
asserts; census 2c91/2d110/2e8 format/args exact;
apple.mm shim syntax 94 errors = HEAD, zero new.
Encode CPU only, phone unproven; judge fxresnc
nocopy>>miss with err/disc same-or-better on a
later test Hamza asks for, else undo phase423
exactly. No IPA built/packaged/uploaded/sent,
nothing pushed.
