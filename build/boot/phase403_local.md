# phase403 - keep passes, speed them: fx-plan generation shortcut, local only
Hamza: keep the passes and speed them up; phase400
private test 1.21/121 sent, NO further IPA until sure
it works or Hamza explicitly asks again. No pass
removed/merged/skipped. Tasked as phase402; parallel
phase402 e807c51 landed during inspection, renumbered
to 403, none of its work swept. Storage 93,262,074,602
bytes (~93.26GB/100GB) checked 2026-12-29, nothing
deleted, dirty tools/build_fast.sh + untracked join
tools/phase101_budget.py untouched, derived local,
nothing pushed.

Evidence (code): every draw re-compared the whole
phase383 fixed-state snapshot - ~15 identity compares
(depth/blend/raster handles, cached Res slot-h/ptr,
attachment, stencil, nvp/nsc) plus blend-factor,
viewport and scissor memcmps - although those inputs
are fully named by ctx uid + fx_input_gen (new,
bumped only on an actual depth/blend/raster handle,
stencil, blend-factor, nvp/vp[0] or nsc/sc[0] change
at the grep-proven sole replay CT_BLEND/CT_DEPTH/
CT_RASTER/CT_VP/CT_SC assignment sites; clear-state
and deferred reset mint a fresh Ctx uid), res_gen
(release/replace bump it and clear the cached Res
slots in every ctx) and the attachment/default-depth
identities, which are still compared directly.
Consecutive draws repeat fixed state (phase383
fx_plan_skip exists for exactly that), so the full
compare was re-proving an unchanged snapshot.

Fix: ac4_metal_fx_gen_hit in the header. Gen hit
skips the full compare and takes the identical
phase383 skip path (pass-used ORs + census replay);
any mismatch runs the exact prior full compare and
block. Fill records ctx uid + fx_input_gen only
when every bound state handle resolved at fill, so
a later create under a previously-unknown handle is
never masked (phase390 completeness class).
Counter fxgen skip/miss census part2c next to
cblatest. Phase229/356/360/361/363-366/368-402 +
menu/sound/control/all14194/wholegame/save/640x360
guarded; zero-counter undos (391: 357/358/359/362/
367) stay undone.

Host metal_backend_test PASS incl 7 phase403 asserts
(cc test+metal_backend.c+metal_format.c); census
part2c format/args 165/165; apple.mm shim syntax 94
errors = HEAD e807c51 under clang++-23 -D__APPLE__
-Itools/metal-shim -fblocks -ferror-limit=0, zero
in new code. Encode CPU only, phone unproven;
judge fxgen skip>>miss with err/disc same-or-better
on a later test Hamza asks for, else undo phase403
exactly. No IPA built/packaged/uploaded/sent,
nothing pushed.
