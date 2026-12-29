# phase434 - keep passes, speed them: set-time Res fill direct to slot, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Tasked
as phase433; parallel phase433 (12ff651, ctx raw
read) was uncommitted in the same tree
mid-inspection, waited for it to land and renumbered
to 434, none of its work swept. Storage
93,408,554,874 bytes (~93.41GB/100GB) checked
2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code): replay CT_CB/CT_SRV/CT_UAV
set-miss fills copied the ResPtr through a local
(find_res return copy + slot copy-assign + local
dtor; CT_CB also via a CbBind copy-assign into
cur) on every actual bind change per slot,
although the slot/owner identity and ring snapshot
only need the one held copy each. The sampler fill
already assigned find_res straight into its slot.

Fix: assign find_res straight into the slot
(move-assign), read kind/resource/ring from the
slot, owner copy/find_res exact prior; CT_CB moves
the filled CbBind into cur. Identical Res/owner/
ring values in every slot. Null Res (unbound/
unknown handle) keeps exact prior null slots
(counted miss). Counter setfillnc nocopy/miss
census part2d next to ctxrawnc, 130->132 args.
Phase229/356/360/361/363-366/368-433 +
menu/sound/control/all14194/wholegame/save/640x360
guarded; zero-counter undos (391: 357/358/359/
362/367) stay undone, present-source/swap-write
logging kept.

Host metal_backend_test PASS incl 3 phase434
asserts (cc test+metal_backend.c+metal_format.c);
census 2c91/2d132/2e8 format/args exact; apple.mm
shim syntax 94 errors = HEAD 12ff651 under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU
only, phone unproven; judge setfillnc nocopy>>miss
with err/disc same-or-better on a later test Hamza
asks for, else undo phase434 exactly. No IPA
built/packaged/uploaded/sent, nothing pushed.
