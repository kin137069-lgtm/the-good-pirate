# phase426 - keep passes, speed them: pass-first Res no-copy, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Tasked
as phase425; parallel phase425 (173cb5c, GS/HS
stage Res no-copy) landed mid-inspection in the
same tree, waited and renumbered to 426, none of
its work swept. Storage ~93.40GB/100GB checked
2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code): note_pass_draw, on the first
encoded draw of every pass, copied raster_res,
blend_res, shader_res[PS] and (with DS) depth_res
ResPtr slots BY VALUE (up to 4 shared_ptr atomic
refcount pairs per pass) only to read scissor/
blend/class_flags/fnv/words for the DontCare-learn
inputs, under g_mu. Slots are written only by
cached_res fills (fx/PSO/VS-PS paths), stage_res_of
lazy fill, and release/replace clear_slot in every
ctx (grep-proven), so no use can race a slot reset.

Fix: ac4_metal_pass_first_res_cached in the header,
exact prior ternary condition slot_h==h (incl.
0==0, whose slot value is referenced as-is). Hit
references the slot in place; miss exact prior
find_res held in a local. Identical Res identity
and DontCare-learn verdicts either way, no other
counter touched. Counter pass1nc nocopy/miss census
part2d next to gshsnc, 114->116 args. Phase229/356/
360/361/363-366/368-425 + menu/sound/control/
all14194/wholegame/save/640x360 guarded; zero-
counter undos (391: 357/358/359/362/367) stay
undone, present-source/swap-write logging kept.

Host metal_backend_test PASS incl 5 phase426
asserts (cc test+metal_backend.c+metal_format.c);
census 2c91/2d116/2e8 format/args exact; apple.mm
shim syntax 94 errors = HEAD 173cb5c under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU
only, phone unproven; judge pass1nc nocopy>>miss
with err/disc same-or-better on a later test Hamza
asks for, else undo phase426 exactly. No IPA
built/packaged/uploaded/sent, nothing pushed.
