# phase439 - keep passes, speed them: sc19 raster Res raw read, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Tasked
as phase438; a parallel worker landed the identical
clear-scan OM raw read as phase438 793a74e mid-work,
my duplicate header hunks were removed exactly,
none of its work swept, renumbered 439. Storage
93,417,893,933 bytes (~93.42GB/100GB) checked
2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code): the phase398 sc19 plan-miss path
copied the raster ResPtr (slot copy on cache match,
find_res copy otherwise, shared_ptr atomic refcount
pair per plan-miss draw) only to read raster.scissor
in-call, draw under g_mu - the raw contract of
phases 419/422/437/438.

Fix: slot match reads c.raster_res.get() in place,
mismatch find_res_raw; identical Res identity, null
stays null, sc19 verdict/plan fill exact prior,
phase398 plan untouched. Counter sc19nc nocopy/miss
census part2d next to clromnc, 140->142 args.
Phase229/356/360/361/363-366/368-438 +
menu/sound/control/all14194/wholegame/save/640x360
guarded; zero-counter undos (391: 357/358/359/362/
367) stay undone, present-source/swap-write logging
kept.

Host metal_backend_test PASS incl 3 phase439
asserts (cc test+metal_backend.c+metal_format.c);
census 2c91/2d142/2e8 format/args exact; apple.mm
shim syntax 94 errors = HEAD 793a74e under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU
only, phone unproven; judge sc19nc nocopy>>miss
with err/disc same-or-better on a later test Hamza
asks for, else undo phase439 exactly. No IPA
built/packaged/uploaded/sent, nothing pushed.
