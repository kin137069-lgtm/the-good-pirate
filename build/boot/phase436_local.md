# phase436 - keep passes, speed them: VB/IB Res fill direct to slot, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Tasked
as phase435; a parallel phase435 (d047444, lazy-fill
direct) was uncommitted in the same tree
mid-inspection, this VB/IB work was withdrawn
exactly, waited for it to land and renumbered to
436, none of its work swept. Storage
93,410,134,907 bytes (~93.41GB/100GB) checked
2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code): replay CT_VB/CT_IB set-miss fills
copied the owner ResPtr through a local (buf_of
copy-assign into the local + slot copy-assign +
local dtor) on every actual VB/IB bind change,
although the slot only needs the one held copy.
Phase434 did CB/SRV/UAV set fills and phase435 the
lazy fills; VB/IB were the remaining set fills.

Fix: reset the slot, then buf_of writes the owner
straight into it. The reset is load-bearing: buf_of
leaves *owner untouched on unknown/null/view-
resource-miss, and the exact prior fresh local was
null there, so the slot ended null - reset keeps
that exact. Identical owner identity in the slot
either way; buf_of return still ignored, exact
prior. Counter vbibfillnc nocopy/miss census part2d
next to lazyfillnc, 134->136 args. Phase229/356/
360/361/363-366/368-435 + menu/sound/control/
all14194/wholegame/save/640x360 guarded;
zero-counter undos (391: 357/358/359/362/367) stay
undone, present-source/swap-write logging kept.

Host metal_backend_test PASS incl 3 phase436
asserts (cc test+metal_backend.c+metal_format.c);
census 2c91/2d136/2e8 format/args exact; apple.mm
shim syntax 94 errors = HEAD d047444 under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU
only, phone unproven; judge vbibfillnc nocopy>>miss
with err/disc same-or-better on a later test Hamza
asks for, else undo phase436 exactly. No IPA
built/packaged/uploaded/sent, nothing pushed.
