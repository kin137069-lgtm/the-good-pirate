# phase425 - keep passes, speed them: GS/HS stage Res no-copy, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Storage
~93.40GB/100GB checked 2026-12-29, nothing deleted,
dirty tools/build_fast.sh + untracked join
tools/phase101_budget.py untouched, derived local,
no push.

Evidence (code + 1.20 logs): stage_res_of returned
the per-ctx shader_res[stage] ResPtr slot BY VALUE
(shared_ptr atomic refcount pair per GS/HS-bound
draw even on a hit; gshs engaged 2460 in 1.20),
although both callers only read fnv, the draw runs
under g_mu, and shader_res slots are written only
by cached_res fills, this lazy fill, and release/
replace clear_slot in every ctx (grep-proven), so
no use can race a slot reset. Phase404/424 VS/PS/CS
twin; GS/HS were the remaining stages still copying.

Fix: ac4_metal_stage_res_nocopy in the header,
exact phase375 hit condition (h && cached_h==h,
incl. cached null). Hit references the slot in
place, gshs_cache_hits exact; miss exact prior
find_res fill into the slot, then reference the
filled slot. Identical Res identity/fnv downstream
either way. Counter gshsnc nocopy/miss census
part2d next to csresnc, 112->114 args. Phase229/
356/360/361/363-366/368-424 + menu/sound/control/
all14194/wholegame/save/640x360 guarded; zero-
counter undos (391: 357/358/359/362/367) stay
undone, present-source/swap-write logging kept.

Host metal_backend_test PASS incl 5 phase425
asserts (cc test+metal_backend.c+metal_format.c);
census 2c91/2d114/2e8 format/args exact; apple.mm
shim syntax 94 errors = HEAD 8b03ee8 under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU
only, phone unproven; judge gshsnc nocopy>>miss
with err/disc same-or-better on a later test Hamza
asks for, else undo phase425 exactly. No IPA
built/packaged/uploaded/sent, nothing pushed.
