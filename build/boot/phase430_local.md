# phase430 - keep passes, speed them: ensure-fn Res no-copy, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Tasked
as phase429; parallel phase429 (2b9bece, tex/buf_of
raw Res read) was uncommitted in the same tree
mid-inspection, waited for it to land and renumbered
to 430, none of its work swept. Storage
93,406,793,473 bytes (~93.41GB/100GB) checked
2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code): ensure_shader_fn took the shader
ResPtr BY VALUE (shared_ptr atomic refcount pair)
on every CS dispatch and every PSO-plan-miss draw
(VS+PS), and forwarded copies to restore_shader_meta
/ load_shader_function, only to read/mutate pointee
fields. Every caller holds its ResPtr for the whole
call (grep-proven: vs/ps/cs const refs in
pipeline_for_ctx/impl_dispatch, locals r in
function_for_fnv/create_shader; no temporary ever
passed), so const ResPtr& keeps the exact same Res
alive with identical identity, fn/meta mutation and
compile behaviour. Null Res still returns false
exact prior.

Fix: const ResPtr& on ensure_shader_fn /
restore_shader_meta / load_shader_function +
ac4_metal_ensure_fn_nocopy in the header. Counter
ensfnnc nocopy/miss census part2d next to resrawnc,
122->124 args. Phase229/356/360/361/363-366/368-429
+ menu/sound/control/all14194/wholegame/save/640x360
guarded; zero-counter undos (391: 357/358/359/362/
367) stay undone, present-source/swap-write logging
kept.

Host metal_backend_test PASS incl 3 phase430
asserts (cc test+metal_backend.c+metal_format.c);
census 2c91/2d124/2e8 format/args exact; apple.mm
shim syntax 94 errors = HEAD 2b9bece under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU
only, phone unproven; judge ensfnnc nocopy>>miss
with err/disc same-or-better on a later test Hamza
asks for, else undo phase430 exactly. No IPA
built/packaged/uploaded/sent, nothing pushed.
