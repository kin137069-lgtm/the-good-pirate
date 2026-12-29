# phase396 - keep passes, speed them: scene-census state no-copy, local only
Hamza 2026-12-28: "Keep the pases and speed them up";
phase380 private test 1.20/120 sent and tested, NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Storage
92,881,287,983 bytes (~92.88GB/100GB) checked before
editing, nothing deleted, dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched,
derived local, nothing pushed.

Evidence (code + 1.20): note_scene_draw runs on every
encoded draw (~340k draws in 1.20) and copied the
raster/depth/blend ResPtr slots - 3 shared_ptr atomic
refcount pairs per draw - only to read cull bucket,
depth words and blend rt[0].enable, although the
cached slot already names the exact Res whenever its
handle matches (release/phase361 replace clear the
slots in every ctx, so a matching handle is never
stale) and nothing inside the census mutates those
slots.

Fix: ac4_metal_scene_state_cached in the header.
Matching cached handle reads the Res in place via
.get() with no copy; mismatch takes the exact prior
find_res, held in a *_store local for the census
duration. Identical census values either way.
Counter scenestate nocopy/miss (per slot, max 3 per
draw) census part2c next to vbmin.
Phase229/356/360/361/363-366/368-395 +
menu/sound/control/all14194/wholegame/save/640x360
guarded.

Host metal_backend_test PASS incl 5 phase396 asserts
(cc test+metal_backend.c+metal_format.c); census
part2c format/args 151/151; apple.mm shim syntax 94
errors = HEAD phase395 under clang++-23 -D__APPLE__
-Itools/metal-shim -fblocks -ferror-limit=0, zero in
new code. Encode CPU only, phone unproven; judge
scenestate nocopy>>miss with err/disc same-or-better
on a later test Hamza asks for, else undo phase396
exactly. No IPA built/packaged/uploaded/sent,
nothing pushed.
