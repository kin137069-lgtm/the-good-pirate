# phase408 - keep passes, speed them: IB Res no-copy at indexed draw, local only
Hamza: keep the passes and speed them up; phase400
private test 1.21/121 sent, NO further IPA until sure
it works or Hamza explicitly asks again. No pass
removed/merged/skipped. Storage 93,264,661,084
bytes (~93.26GB/100GB) checked 2026-12-29, nothing
deleted, dirty tools/build_fast.sh + untracked join
tools/phase101_budget.py untouched, derived local,
nothing pushed.

Evidence (code): every indexed draw copied the
per-ctx ib_res slot into a local ResPtr (shared_ptr
atomic refcount pair), and the phase103 span scan
copied it again into ib_owner, although both only
read ring_valid/ring_buf/ring_offset/byte_width and
uid/content_gen, the draw runs under g_mu, and
nothing in the indexed block reassigns ib_res
(grep: written only in replay CT_IB and release/
replace clear_slot in every ctx; buf_of only reads).

Fix: ac4_metal_ib_res_cached in the header.
Matching cached handle (incl. a cached null, and
0==0) reads the slot in place via .get(), identical
Res identity, res_cache_hits replayed exact on the
ring path; mismatch serves the exact prior nullptr,
and a null span-scan owner still runs the exact
prior buf_of fill held in a local. Counter ibres
nocopy/miss census part2c next to effgen.
Phase229/356/360/361/363-366/368-407 +
menu/sound/control/all14194/wholegame/save/640x360
guarded; zero-counter undos (391: 357/358/359/362/
367) stay undone.

Host metal_backend_test PASS incl 5 phase408
asserts (cc test+metal_backend.c+metal_format.c);
census part2c format/args 175/175 (HEAD 173/173,
+2/+2); apple.mm shim syntax 94 errors = HEAD
d9a698b under clang++-23 -D__APPLE__
-Itools/metal-shim -fblocks -ferror-limit=0, zero
in new code. Encode CPU only, phone unproven;
judge ibres nocopy>>miss with err/disc same-or-
better on a later test Hamza asks for, else undo
phase408 exactly. No IPA built/packaged/uploaded/
sent, nothing pushed.
