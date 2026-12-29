# phase404 - keep passes, speed them: shader Res no-copy at draw, local only
Hamza: keep the passes and speed them up; phase400
private test 1.21/121 sent, NO further IPA until sure
it works or Hamza explicitly asks again. No pass
removed/merged/skipped. Storage 93,262,662,064 bytes
(~93.26GB/100GB) checked 2026-12-29, nothing
deleted, dirty tools/build_fast.sh + untracked join
tools/phase101_budget.py untouched, derived local,
nothing pushed.

Evidence (code): impl_draw resolved VS+PS via
cached_res every draw, which returns the per-ctx
shader_res slot BY VALUE - two shared_ptr atomic
refcount inc/dec pairs per draw even on a cache hit -
although every downstream consumer (pipeline_for_ctx,
apply_render_state, fetch_oob_guard, note_scene_draw)
already takes const ResPtr&, the draw runs under
g_mu (sole replay entry), and no downstream path
reassigns the VS/PS shader_res slots (grep: only
release/replace clear_slot and stage_res_of GS/HS
lazy fill touch shader_res; pipeline/apply
cached_res layout/blend/depth/raster only; the
phase384 PSO-plan hit also returns before any
ensure_shader_fn copy).

Fix: ac4_metal_shader_res_cached in the header.
Hit = exact cached_res hit condition (h && slot_h
== h, incl. a cached null for an unknown handle):
reference the slot in place, replay res_cache_hits
exact. Miss = exact prior cached_res (find_res +
slot fill; h==0 clears the slot) held in a local.
Identical Res identity/fnv/fn downstream.
Counter shres nocopy/miss census part2c next to
fxgen. Phase229/356/360/361/363-366/368-403 +
menu/sound/control/all14194/wholegame/save/640x360
guarded; zero-counter undos (391) stay undone.

Host metal_backend_test PASS incl 5 phase404 asserts
(cc test+metal_backend.c+metal_format.c); census
part2c format/args 167/167; apple.mm shim syntax 94
errors = HEAD 70a4828 under clang++-23 -D__APPLE__
-Itools/metal-shim -fblocks -ferror-limit=0, zero
in new code. Encode CPU only, phone unproven;
judge shres nocopy>>miss with err/disc same-or-better
on a later test Hamza asks for, else undo phase404
exactly. No IPA built/packaged/uploaded/sent,
nothing pushed.
