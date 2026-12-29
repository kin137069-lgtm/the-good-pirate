# phase445 - keep passes, speed them: update Res raw read, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Tasked
as phase444; a parallel worker landed phase444
2fab194 mid-work (clear tex+key single raw resolve),
waited, renumbered 445, none of its work swept.
Storage 93,436,451,740 bytes (~93.44GB/100GB)
checked 2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code): impl_update_inner ran
buf_of(dst_h,&owner) (owner ResPtr copy out of
G.res) per UpdateSubresource and, on the texture
path, tex_of(dst_h,nullptr,&owner) re-walking the
same RK_VIEW chain with a second owner copy, under
g_mu, raw contract of 419/422/437-444.

Fix: one raw walk via find_res_raw (upd_res_of)
mirrors both exactly: buf/owner from leaf Res, tex
stops at first RK_VIEW with its own tex (owner =
its resource Res) else leaf tex/owner; owner = buf
owner iff buf non-nil (exact prior early return)
else tex owner; missing/null link = nil buf/tex,
null owner (exact prior untouched owner). res_raw
owner census replayed exact: buf walk levels
always, tex walk levels only when buf nil (exact
prior conditional tex_of). Counter updresnc
nocopy/miss census part2e next to clrresnc,
10->12 args (part2d stays 150). Phase229/356/360/
361/363-366/368-444 + menu/sound/control/all14194/
wholegame/save/640x360 guarded; zero-counter undos
(391: 357/358/359/362/367) stay undone, present-
source/swap-write logging kept.

Host metal_backend_test PASS incl 3 phase445
asserts (cc test+metal_backend.c+metal_format.c);
census 2c91/2d150/2e12 format/args exact (12/12
part2e counted); apple.mm shim syntax 94 errors =
HEAD 2fab194 under clang++-23 -D__APPLE__
-Itools/metal-shim -fblocks -ferror-limit=0, zero
in new code. Encode CPU only, phone unproven;
judge updresnc nocopy+miss = UpdateSubresource
calls with err/disc same-or-better on a later test
Hamza asks for, else undo phase445 exactly. No IPA
built/packaged/uploaded/sent, nothing pushed.
