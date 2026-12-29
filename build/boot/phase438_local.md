# phase438 - keep passes, speed them: clear-scan OM Res raw read, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Storage
93,417,895,523 bytes (~93.42GB/100GB) checked
2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code): scan_om in the clear-scan miss path
copied a ResPtr via find_res for each of up to 64
OM UAV slots per draw, although it only reads
null/kind/resource in-call to set clr_complete and
the clear key - the raw contract phases 419/422/437
already applied to srv/cs_uav/OM-UAV resolvers.

Fix: Res* via find_res_raw, identical Res identity,
null exact null, clr_complete/clear key exact prior.
Fresh resolve stays fresh: the phase391 OM UAV cache
undo is NOT revived, no slot/cache added. Counter
clromnc nocopy/miss census part2d next to omuavnc,
138->140 args. Phase229/356/360/361/363-366/
368-437 + menu/sound/control/all14194/wholegame/
save/640x360 guarded; zero-counter undos (391:
357/358/359/362/367) stay undone, present-source/
swap-write logging kept.

Host metal_backend_test PASS incl 3 phase438
asserts (cc test+metal_backend.c+metal_format.c);
census 2c91/2d140/2e8 format/args exact; apple.mm
shim syntax 94 errors = HEAD d677dd6 under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU
only, phone unproven; judge clromnc nocopy>>miss
with err/disc same-or-better on a later test Hamza
asks for, else undo phase438 exactly. No IPA
built/packaged/uploaded/sent, nothing pushed.
