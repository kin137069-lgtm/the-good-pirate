# phase441 - keep passes, speed them: cgen bump Res raw read, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Tasked
as phase440; a parallel worker landed phase440
a1d5542 (OM UAV bind single resolve) mid-work,
waited, renumbered 441, none of its work swept.
Storage 93,419,506,597 bytes (~93.42GB/100GB)
checked 2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code): impl_copy_inner,
impl_copy_region_inner and impl_clear_uav_inner
each did buf_of(dst,&o) - owner ResPtr copy out
of G.res, shared_ptr atomic refcount pair per
copy/copyRegion/clearUAV - only to bump
o->content_gen when buf_of returned a buffer,
under g_mu, the raw contract of 419/422/437-440.

Fix: bump_content_gen_raw follows RK_VIEW
resource links via find_res_raw to the leaf owner
exactly as buf_of recurses (missing/null link =
no owner, exact prior untouched *owner), bumps
iff leaf exists and leaf->buf non-nil (exact prior
buf_of return && o condition). Identical owner
identity/content_gen, following buf_of/tex_of
calls untouched. Counter cgennc nocopy/miss
census part2d next to sc19nc, 144->146 args.
Phase229/356/360/361/363-366/368-440 +
menu/sound/control/all14194/wholegame/save/640x360
guarded; zero-counter undos (391: 357/358/359/362/
367) stay undone, present-source/swap-write logging
kept.

Host metal_backend_test PASS incl 4 phase441
asserts (cc test+metal_backend.c+metal_format.c);
census 2c91/2d146/2e8 format/args exact; apple.mm
shim syntax 94 errors = HEAD a1d5542 under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU
only, phone unproven; judge cgennc nocopy+miss =
copy/clear calls with err/disc same-or-better on a
later test Hamza asks for, else undo phase441
exactly. No IPA built/packaged/uploaded/sent,
nothing pushed.
