# phase406 - keep passes, speed them: PSO layout/blend Res no-copy, local only
Hamza: keep the passes and speed them up; phase400
private test 1.21/121 sent, NO further IPA until sure
it works or Hamza explicitly asks again. No pass
removed/merged/skipped. Storage 93,263,723,711 bytes
(~93.26GB/100GB) checked 2026-12-29, nothing
deleted, dirty tools/build_fast.sh + untracked join
tools/phase101_budget.py untouched, derived local,
nothing pushed.

Evidence (code): pipeline_for_ctx resolved layout
and blend via cached_res on every phase384 PSO-plan
miss, which returns the per-ctx layout_res/blend_res
slot BY VALUE - two shared_ptr atomic refcount
inc/dec pairs per miss even on a cache hit -
although the Res are only read (desc_fnv/elems/
blend words; the eff identity hold copies from the
reference the same as from the local), the draw
runs under g_mu, and nothing in pipeline_for_ctx/
render_pipeline reassigns either slot (grep: slots
written only by cached_res fill here and
release/replace clear_slot in every ctx).

Fix: ac4_metal_pso_res_cached in the header. Hit =
exact cached_res hit condition (h && slot_h == h,
incl. a cached null for an unknown handle):
reference the slot in place, replay res_cache_hits
exact. Miss = exact prior cached_res (find_res +
slot fill, h==0 clears the slot) held in a local.
Identical Res identity/key/eff hold either way.
Counter psores nocopy/miss census part2c next to
uavgen. Phase229/356/360/361/363-366/368-405 +
menu/sound/control/all14194/wholegame/save/640x360
guarded; zero-counter undos (391: 357/358/359/362/
367) stay undone.

Host metal_backend_test PASS incl 5 phase406 asserts
(cc test+metal_backend.c+metal_format.c); census
part2c format/args 171/171; apple.mm shim syntax 94
errors = HEAD c46047f under clang++-23 -D__APPLE__
-Itools/metal-shim -fblocks -ferror-limit=0, zero
in new code. Encode CPU only, phone unproven;
judge psores nocopy>>miss with err/disc same-or-
better on a later test Hamza asks for, else undo
phase406 exactly. No IPA built/packaged/uploaded/
sent, nothing pushed.
