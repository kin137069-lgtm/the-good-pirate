# phase433 - keep passes, speed them: ctx raw read, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Storage
93,408,557,359 bytes (~93.41GB/100GB) checked
2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code): find_ctx returned shared_ptr<Ctx>
BY VALUE (atomic refcount pair) on every D3D call
through apply_and_record (~10k calls/frame scene,
its own round3 comment), although every caller only
uses the Ctx in-call under AC4_LOCK and G.ctxs plus
the single-entry cache hold the shared_ptr for the
whole call. ctxs entries are written only by
find_ctx create + alias_context (which clears the
cache); shutdown clears via find_ctx_cache_clear.
Replay never re-enters guest code, so no alias/
shutdown can replace the entry mid-call.

Fix: find_ctx_raw returns raw Ctx* on the exact
prior cache hit (h && h==cache_h && cache_c) with
no copy; miss runs the exact prior map find/create
+ cache fill; h=0 keeps exact prior cache-clear +
dummy-entry path. Callers switched: apply_and_record,
set_deferred, flush, finish, execute-restore, map.
find_ctx kept for alias_context only (rare copy).
Counter ctxrawnc nocopy/miss census part2d next to
submipnc, 128->130 args. Phase229/356/360/361/
363-366/368-432 + menu/sound/control/all14194/
wholegame/save/640x360 guarded; zero-counter undos
(391: 357/358/359/362/367) stay undone,
present-source/swap-write logging kept.

Host metal_backend_test PASS incl 3 phase433
asserts (cc test+metal_backend.c+metal_format.c);
census 2c91/2d130/2e8 format/args exact; apple.mm
shim syntax 94 errors = HEAD 1f6d2d9 under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU
only, phone unproven; judge ctxrawnc nocopy>>miss
with err/disc same-or-better on a later test Hamza
asks for, else undo phase433 exactly. No IPA
built/packaged/uploaded/sent, nothing pushed.
