# phase440 - keep passes, speed them: OM UAV bind single resolve, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed, NO further IPA until
sure it works or Hamza explicitly asks again. No
pass removed/merged/skipped. Storage 93,418,964,991
bytes (~93.42GB/100GB) checked 2026-12-29, nothing
deleted, dirty tools/build_fast.sh + untracked join
tools/phase101_budget.py untouched, derived local,
no push. A parallel worker's cgen-bump hunks were
in the same tree mid-work; only OM-UAV hunks were
staged/committed, cgen left unstaged and unswept
for its worker to renumber/land.

Evidence (code): PS OM-UAV bind loop in
apply_render_state (uav-plan miss, per declared
slot) ran tex_of(h) + buf_of(h) +
buf_view_offset(h,b): up to 4 G.res hash finds
per slot, view recursion in each, although
phase437 om_uav_res_of resolves Res+owner raw
in <=2 finds, draw under g_mu, and CS already
derives t/b/boff from one resolve (phase422
cs_uav_tex_buf).

Fix: om_uav_tex_buf single raw resolve; usable
(owner not a view) t = view tex else owner tex,
b = owner buf, boff = phase127 view offset vs
guest len from owner byte_width, identical
binds/placeholders/note_tex_read; unusable
(owner itself a view) exact prior tex_of/
buf_of/buf_view_offset recursion. Fresh resolve
every call, phase391 OM UAV cache undo NOT
revived. Counter omuavbindnc nocopy/miss census
part2d next to sc19nc, 142->144 args staged.
Phase229/356/360/361/363-366/368-439 +
menu/sound/control/all14194/wholegame/save/
640x360 guarded; zero-counter undos (391:
357/358/359/362/367) stay undone, present-
source/swap-write logging kept.

Host metal_backend_test PASS incl 3 phase440
asserts (cc test+metal_backend.c+
metal_format.c, run with parallel cgen hunks
also in tree); census staged 2c91/2d144/2e8
format/args exact (146 in tree with cgen);
apple.mm shim syntax 94 errors = HEAD 046ed97
under clang++-23 -D__APPLE__ -Itools/metal-shim
-fblocks -ferror-limit=0, zero new. Encode CPU
only, phone unproven; judge omuavbindnc
nocopy>>miss with err/disc same-or-better on a
later test Hamza asks for, else undo phase440
exactly. No IPA built/packaged/uploaded/sent,
nothing pushed.
