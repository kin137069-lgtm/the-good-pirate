# phase424 - keep passes, speed them: CS shader Res no-copy, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Tasked
as phase423; parallel phase423 (6bbbcb2, fx
depth/raster Res no-copy) landed mid-inspection,
waited and renumbered to 424, none of its work
swept. Storage ~93.16GB/100GB checked 2026-12-29,
nothing deleted, dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched,
derived local, no push.

Evidence (code): impl_dispatch resolved the CS
shader via cached_res on every dispatch, returning
the per-ctx shader_res[CS] ResPtr slot BY VALUE
(shared_ptr atomic refcount pair per dispatch even
on a hit), although downstream consumers take
const ResPtr& (cs_plan_inputs_same/fill,
ensure_class_masks) or only read fields, dispatch
runs under g_mu, and shader_res slots are written
only by cached_res fills, stage_res_of GS/HS lazy
fill, and release/replace clear_slot in every ctx
(grep-proven sites), so no use can race a slot
reset. Phase404 VS/PS twin; CS was the remaining
stage still copying.

Fix: ac4_metal_cs_shader_res_cached in the header,
exact cached_res hit condition (h && slot_h==h,
incl. cached null for an unknown handle). Hit
references the slot in place and replays
res_cache_hits exact; miss runs exact prior
cached_res held in a local. Identical Res
identity/fnv/fn downstream either way. Counter
csresnc nocopy/miss census part2d next to fxresnc,
110->112 args. Phase229/356/360/361/363-366/
368-423 + menu/sound/control/all14194/wholegame/
save/640x360 guarded; zero-counter undos (391:
357/358/359/362/367) stay undone, present-source/
swap-write logging kept.

Host metal_backend_test PASS incl 5 phase424
asserts (cc test+metal_backend.c+metal_format.c);
census 2c91/2d112/2e8 format/args exact; apple.mm
shim syntax 94 errors = HEAD 6bbbcb2 under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU
only, phone unproven; judge csresnc nocopy>>miss
with err/disc same-or-better on a later test Hamza
asks for, else undo phase424 exactly. No IPA
built/packaged/uploaded/sent, nothing pushed.
