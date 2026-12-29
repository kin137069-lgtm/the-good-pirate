# phase442 - keep passes, speed them: copy tex+buf single resolve, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. A
parallel worker landed identical phase442 hunks in
the tree mid-work; they were removed by that worker,
none swept, this commit is the single copy.
Storage 93,420,130,909 bytes (~93.42GB/100GB)
checked 2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code): impl_copy_inner ran buf_of+tex_of
per handle and impl_copy_region_inner ran
tex_of(owner ResPtr copy)+buf_of per handle - 2
G.res hash finds plus RK_VIEW recursion twice
(+ owner copy in copyRegion) for tex/buf/owner of
the same Res, under g_mu, raw contract 419/422/
437-441.

Fix: tex_buf_of single raw walk mirrors tex_of/
buf_of exactly: tex stops at an RK_VIEW with its
own tex (ASTC view, owner = its resource Res) else
leaf tex/owner (owner set even when leaf tex nil);
buf always walks RK_VIEW links to leaf buf;
missing/null link = nil tex/buf, null owner (exact
prior untouched owner). sub_mip_slice takes raw
const Res* (other callers pass .get(), they hold
their ResPtr). res_raw census replayed exact per
tex/buf walk level, owner class only in copyRegion.
Counter copyresnc nocopy/miss census part2d next
to cgennc, 146->148 args. Phase229/356/360/361/
363-366/368-441 + menu/sound/control/all14194/
wholegame/save/640x360 guarded; zero-counter
undos (391: 357/358/359/362/367) stay undone,
present-source/swap-write logging kept.

Host metal_backend_test PASS incl 3 phase442
asserts (cc test+metal_backend.c+metal_format.c);
census 2c91/2d148/2e8 format/args exact; apple.mm
shim syntax 94 errors = HEAD 2337b69 under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU
only, phone unproven; judge copyresnc nocopy+miss
= 2x(copy+copyRegion calls) with err/disc same-
or-better on a later test Hamza asks for, else
undo phase442 exactly. No IPA built/packaged/
uploaded/sent, nothing pushed.
