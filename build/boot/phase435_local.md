# phase435 - keep passes, speed them: lazy-fill Res direct to slot, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. A
parallel phase435 (VB/IB fill) was uncommitted in
the same tree mid-work, waited ~10min, it withdrew
before committing, none of its work swept, this
phase kept 435. Storage 93,409,618,445 bytes
(~93.41GB/100GB) checked 2026-12-29, nothing
deleted, dirty tools/build_fast.sh + untracked join
tools/phase101_budget.py untouched, derived local,
no push.

Evidence (code): rt_tex_of/srv_res_of/cs_uav_res_of
cache-miss lazy fills copied Res+owner ResPtr
through locals (find_res return copy + owner copy/
find_res + two slot copy-assigns + two local dtors)
on every miss, although the slots only need the
one held copy each - the phase434 set-time twin
those fills missed.

Fix: assign find_res straight into the Res slot
(move-assign), owner slot = find_res(resource) for
a view else the one necessary copy of the Res slot.
Identical Res/owner identity in every slot. Null
Res keeps exact prior null slots (counted miss).
Counter lazyfillnc nocopy/miss census part2d next
to setfillnc, 132->134 args. Phase229/356/360/361/
363-366/368-434 + menu/sound/control/all14194/
wholegame/save/640x360 guarded; zero-counter undos
(391: 357/358/359/362/367) stay undone,
present-source/swap-write logging kept.

Host metal_backend_test PASS incl 3 phase435
asserts (cc test+metal_backend.c+metal_format.c);
census 2c91/2d134/2e8 format/args exact; apple.mm
shim syntax 94 errors = HEAD 9a3af55 under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU
only, phone unproven; judge lazyfillnc nocopy>>miss
with err/disc same-or-better on a later test Hamza
asks for, else undo phase435 exactly. No IPA
built/packaged/uploaded/sent, nothing pushed.
