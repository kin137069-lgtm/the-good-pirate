# phase402 - keep passes, speed them: cb_latest Res no-copy, local only
Hamza: keep the passes and speed them up; phase400
private test 1.21/121 sent, NO further IPA until sure
it works or Hamza explicitly asks again. No pass
removed/merged/skipped. Storage 93,261,602,389
bytes (~93.26GB/100GB) checked 2026-12-29, nothing
deleted, dirty tools/build_fast.sh + untracked join
tools/phase101_budget.py untouched, derived local,
nothing pushed.

Evidence (code): cb_latest copied the CbBind held
ResPtr (shared_ptr atomic refcount pair) on every
call -- bind_cb VS/PS declared slots on cb-plan
miss, CS CB loop on cs-plan miss, rain/fog loop
samples -- only to read ring_valid/ring_buf/
ring_offset, although the held Res is set at CT_CB
bind and reset on release/replace in every ctx
(grep-proven sites), so a held Res already names
the exact resource and cb_latest mutates none of it.

Fix: ac4_metal_cb_latest_cached in the header.
Held Res reads in place via .get() no copy,
res_cache_hits replayed exact; no held Res runs
exact prior find_res held in a local. Identical
ring slice, cb_stale census and buf_of fallback.
Counter cblatest nocopy/miss census part2c next
to hz. Phase229/356/360/361/363-366/368-401 +
menu/sound/control/all14194/wholegame/save/640x360
guarded; zero-counter undos (391) stay undone.

Host metal_backend_test PASS incl 2 phase402 asserts
(cc test+metal_backend.c+metal_format.c); census
part2c format/args 163/163; apple.mm shim syntax 94
errors = HEAD phase401, zero new. Encode CPU only,
phone unproven; judge cblatest nocopy>>miss with
err/disc same-or-better on a later test Hamza asks
for, else undo phase402 exactly. No IPA built/
packaged/uploaded/sent, nothing pushed.
