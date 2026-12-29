# phase417 - keep passes, speed them: scene-census verdict cache, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed, NO further IPA until
sure it works or Hamza explicitly asks again. No
pass removed/merged/skipped. Storage 93,277,085,416
bytes (~93.28GB/100GB) checked 2026-12-29, nothing
deleted, dirty tools/build_fast.sh + untracked join
tools/phase101_budget.py untouched, derived local,
no push.

Evidence (code): note_scene_draw re-resolved raster/
depth/blend (3 cached-handle checks, find_res on
mismatch) and re-derived cull/depth/blend-on census
verdicts on every encoded draw (~340k draws in
1.20), although verdicts read only Res fields
written once at create_state (words assigned there,
raster/blend parsed there; grep-proven sole writes)
and resolved Res identity is named by handle +
cached slot handle/ptr + res_gen (release/replace
reset slots in every ctx and bump res_gen; create
under a previously-unknown handle bumps it via
note_res_replace).

Fix: ac4_metal_scene_verdict_hit in the header;
identical identity+res_gen replays cached verdicts
with the exact scene_state nocopy/miss census delta
of the fill, any mismatch runs the exact prior
resolution and refills. Counter scenegen skip/miss
census part2d next to cbgen, 96->98 args. Shutdown
invalidates. Phase229/368-416 guarded, zero-counter
undos from phase391 stay undone, present-source/
swap-write logging kept, menu/sound/control/
all14194/wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 5 phase417
asserts; census 2c91/2d98/2e8 format/args exact;
apple.mm shim syntax 94 errors = HEAD db8ed33,
zero in new code. Encode CPU only, phone unproven;
judge scenegen skip>>miss with err/disc same-or-
better on a later test Hamza asks for, else undo
phase417 exactly. No IPA built/packaged/uploaded/
sent, nothing pushed.
