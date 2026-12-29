# phase410 - keep passes, speed them: VB Res no-copy, local only
Hamza: keep the passes and speed them up; phase400
private test 1.21/121 sent, NO further IPA until sure
it works or Hamza explicitly asks again. No pass
removed/merged/skipped. Storage 93,265,832,494 bytes
(~93.27GB/100GB) checked 2026-12-29, nothing deleted,
dirty tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code + 1.20 logs): apply_render_state copied
c.vb[slot].res (shared_ptr atomic refcount pair) for
every bound slot on every draw, and fetch-guard
slot_cap copied it again per needed slot on guard
miss, although both only read ring_valid/ring_buf/
ring_offset/buf/bdesc.byte_width, draw runs under
g_mu, and vb[].res is written only in replay CT_VB
(grep-proven) and reset on release/replace in every
ctx. vbres engaged 578700 in 1.20, proving this VB
bind path hot on device; CS dispatch (dispatch0) and
fx-miss depth/raster copies rejected as judge paths.

Fix: both sites reference the slot in place
(const ResPtr&), identical ring/backing/guest_len,
res_cache_hits replayed exact on non-null, null slot
exact prior buf_of path. Counter vbresnc nocopy/miss
census part2c next to psogen. Phase229/356/360/361/
363-366/368-409 + menu/sound/control/all14194/
wholegame/save/640x360 guarded; zero-counter undos
(391: 357/358/359/362/367) stay undone.

Host metal_backend_test PASS incl 2 phase410 asserts;
census part2c format/args 179/179 (HEAD 177/177);
apple.mm shim syntax 94 errors = HEAD 8fd1c9c, zero
new. Encode CPU only, phone unproven; judge vbresnc
nocopy>>miss with err/disc same-or-better on a later
test Hamza asks for, else undo phase410 exactly. No
IPA built/packaged/uploaded/sent, nothing pushed.
