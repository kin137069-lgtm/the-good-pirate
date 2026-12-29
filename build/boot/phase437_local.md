# phase437 - keep passes, speed them: OM UAV Res raw read, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Storage
93,410,701,731 bytes (~93.41GB/100GB) checked
2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code): om_uav_res_of was the last
Res+owner resolver still copying both ResPtrs
(find_res copy + owner copy, uo=ur copy when not a
view) on every fill_buf_lens / om_uav_tex_of call,
although both callers only read fields in-call
(view_len_from_res already takes const Res*, tex
return is ObjC) - srv/cs_uav went raw in phases
419/422, OM UAV was left behind.

Fix: om_uav_res_of returns Res* via find_res_raw,
identical Res identity, null exact null, owner-is-
view fallback contract unchanged. Fresh resolve
stays fresh: the phase391 OM UAV cache undo is NOT
revived, no slot/cache added. Counter omuavnc
nocopy/miss census part2d next to vbibfillnc,
136->138 args. Phase229/356/360/361/363-366/
368-436 + menu/sound/control/all14194/wholegame/
save/640x360 guarded; zero-counter undos (391:
357/358/359/362/367) stay undone, present-source/
swap-write logging kept.

Host metal_backend_test PASS incl 3 phase437
asserts (cc test+metal_backend.c+metal_format.c);
census 2c91/2d138/2e8 format/args exact; apple.mm
shim syntax 94 errors = HEAD 888746e under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU
only, phone unproven; judge omuavnc nocopy>>miss
with err/disc same-or-better on a later test Hamza
asks for, else undo phase437 exactly. No IPA
built/packaged/uploaded/sent, nothing pushed.
