# phase432 - keep passes, speed them: sub-mip owner Res no-copy, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Tasked
as phase431; parallel phase431 (af163e9, clear-key
Res raw read) was uncommitted in the same tree
mid-inspection, waited for it to land and renumbered
to 432, none of its work swept. Storage
93,407,898,121 bytes (~93.41GB/100GB) checked
2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code): sub_mip_slice took the owner
ResPtr BY VALUE (shared_ptr atomic refcount pair)
on every copyRegion/resolve/updateSubresource/
readback subresource decode (up to 2x per copy/
resolve), only to read kind/tdesc.mip_levels. It
was the last by-value ResPtr parameter in the
backend (grep-proven). Every caller holds its
owner in a local for the whole call (downer/sowner
in impl_copy_region_inner/impl_resolve, owner in
update/readback; no temporary ever passed), so
const ResPtr& keeps the exact same Res alive with
identical mip/slice decode. Null owner keeps exact
prior mips=1 (counted miss).

Fix: const ResPtr& on sub_mip_slice +
ac4_metal_sub_mip_nocopy in the header. Counter
submipnc nocopy/miss census part2d next to
clrkeync, 126->128 args. Phase229/356/360/361/
363-366/368-431 + menu/sound/control/all14194/
wholegame/save/640x360 guarded; zero-counter undos
(391: 357/358/359/362/367) stay undone,
present-source/swap-write logging kept.

Host metal_backend_test PASS incl 3 phase432
asserts (cc test+metal_backend.c+metal_format.c);
census 2c91/2d128/2e8 format/args exact; apple.mm
shim syntax 94 errors = HEAD af163e9 under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU
only, phone unproven; judge submipnc nocopy>>miss
with err/disc same-or-better on a later test Hamza
asks for, else undo phase432 exactly. No IPA
built/packaged/uploaded/sent, nothing pushed.
