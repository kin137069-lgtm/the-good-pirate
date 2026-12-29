# phase443 - keep passes, speed them: genmips Res raw read, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Tasked
as phase442; a parallel worker landed identical
phase442 cb5a8bc mid-work (copy tex+buf single
resolve, same target picked independently), my
duplicate hunks withdrawn exactly, waited,
renumbered 443, none of its work swept.
Storage 93,435,598,864 bytes (~93.44GB/100GB)
checked 2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code): impl_generate_mips_inner did
tex_of(srv,nullptr,&owner) (owner ResPtr copy out
of G.res) plus find_res(srv) (view ResPtr copy) per
GenerateMips call - two shared_ptr atomic refcount
pairs - only to read vr/owner tex for the round18
view-subset census, under g_mu, raw contract of
419/422/437-442.

Fix: one raw RK_VIEW walk via find_res_raw mirrors
tex_of exactly: stop at first view with its own tex
(t = view tex, owner = its resource Res) else leaf
tex/owner; missing/null link = nil t, null owner
(exact prior untouched owner); vr = start Res
identity. Identical t/owner/vr/subset verdict,
res_raw owner census replayed exact per visited
level. Counter genmipnc nocopy/miss census part2d
next to copyresnc, 148->150 args. Phase229/356/
360/361/363-366/368-442 + menu/sound/control/
all14194/wholegame/save/640x360 guarded;
zero-counter undos (391: 357/358/359/362/367) stay
undone, present-source/swap-write logging kept.

Host metal_backend_test PASS incl 3 phase443
asserts (cc test+metal_backend.c+metal_format.c);
census 2c91/2d150/2e8 format/args exact (150/150
part2d counted); apple.mm shim syntax 94 errors =
HEAD cb5a8bc under clang++-23 -D__APPLE__
-Itools/metal-shim -fblocks -ferror-limit=0, zero
in new code. Encode CPU only, phone unproven;
judge genmipnc nocopy+miss = GenerateMips calls
with err/disc same-or-better on a later test Hamza
asks for, else undo phase443 exactly. No IPA
built/packaged/uploaded/sent, nothing pushed.
