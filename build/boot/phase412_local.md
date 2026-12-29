# phase412 - keep passes, speed them: sampler Res no-copy, local only
Hamza: keep the passes and speed them up; phase400
private test 1.21/121 sent, NO further IPA until sure
it works or Hamza explicitly asks again. No pass
removed/merged/skipped. Storage 93,273,279,069 bytes
(~93.27GB/100GB) checked 2026-12-29, nothing deleted,
dirty tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code + 1.20 logs): sampler_res_of returned
the per-ctx sampler_res slot by value (shared_ptr
atomic refcount pair) on every call - bind_srv_sampler
per declared sampler slot and the comparison-sampler
loop per draw on bind-plan miss, plus the CS sampler
loops per dispatch - although every caller only reads
sampler_state/sampler_comparison, draw/dispatch runs
under g_mu, and the slot is written only at set time,
lazy fill in sampler_res_of, and reset on
release/replace in every ctx (grep-proven sites).
samp engaged 1870622 in 1.20, path proven hot.

Fix: sampler_res_of returns const ResPtr& referencing
the slot in place on the exact phase365 hit (incl.
cached null Res, ac4_metal_samp_res_nocopy); any miss
runs the exact prior find_res fill into the slot and
references the filled slot; h=0 exact prior null.
All 4 callers take const ResPtr&, identical
sampler_state/comparison/default/placeholder logic,
samp_res_cache_hits/miss meaning unchanged. Counter
sampresnc nocopy/miss census part2c next to vbgen.
Phase229/356/360/361/363-366/368-411 +
menu/sound/control/all14194/wholegame/save/640x360
guarded; zero-counter undos (391: 357/358/359/362/
367) stay undone (grep 0 in src/).

Host metal_backend_test PASS incl 5 phase412 asserts
(cc test+metal_backend.c+metal_format.c); census
part2c format/args 183/183 (HEAD 181/181, +2/+2);
apple.mm shim syntax 94 errors = HEAD 6125a05 under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero new. Encode CPU only, phone
unproven; judge sampresnc nocopy>>miss with err/disc
same-or-better on a later test Hamza asks for, else
undo phase412 exactly. No IPA built/packaged/
uploaded/sent, nothing pushed.
