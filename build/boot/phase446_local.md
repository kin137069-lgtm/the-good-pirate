# phase446 - HARDER batch: miss-path raw, local only
Hamza 2026-12-29 06:43: phases harder/full, bigger
proven-sink batches. Private test 1.22/122 from
phase445 already sent on his "An ipa" order; NO IPA
in this phase. No pass removed/merged/skipped.
Storage 93,547,316,555 bytes (~93.55GB/100GB)
checked 2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code, one batch of 20 sites): cached_res
returned slot ResPtr by value (atomic pair + store
copy-assign + temp dtor) at 7 miss callers (fx
depth/raster, PSO layout/blend, VS/PS/CS shader);
13 find_res/buf_of miss stores (dc-sig PS,
cb_latest, VB-plan layout x2, pass-first
raster/blend/PS/depth, scene raster/depth/blend,
fetch-guard layout, IB-span owner) copied ResPtr
only to read fields in-call under g_mu.

Fix: cached_res returns slot const ResPtr&, callers
point at slot (identical identity, slot held by ctx,
refilled only on handle change at same entry sites);
miss stores -> find_res_raw / raw IB owner walk,
identical Res, null exact, IB res_raw owner census
replayed per walk level, per-site counters exact.
Counter missrawnc nocopy/miss census part2e 12->14
(part2d stays 150). Phase229/368-445 guarded,
zero-counter undos (391) stay undone, menu/sound/
control/all14194/wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 3 phase446
asserts; census 2c91/2d150/2e14 format/args exact;
apple.mm shim syntax 94 errors = HEAD, zero new.
Encode CPU only, phone unproven; judge missrawnc
nocopy>>miss with err/disc same-or-better on a
later test Hamza asks for, else undo phase446
exactly. No IPA built/packaged/uploaded/sent.
