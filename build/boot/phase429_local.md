# phase429 - keep passes, speed them: tex/buf_of raw Res read, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Storage
93,406,275,494 bytes (~93.41GB/100GB) checked
2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code): tex_of/buf_of copied the ResPtr
out of G.res on every call (shared_ptr atomic
refcount pair, plus owner copy) only to read
kind/tex/buf/format, and buf_view_offset/
view_num_stride/guest_buf_len each re-found and
copied Res+owner per buffer-view bind/lens call,
although all run under g_mu and G.res entries are
erased/replaced only under the same lock, so a raw
Res* read inside the call cannot race a reset.

Fix: find_res_raw + ac4_metal_res_raw_nocopy in
the header. tex_of/buf_of read raw from the map
iterator; owner-wanted calls assign the exact
prior ResPtr from that same iterator (one find,
identical identity; ASTC view-owner still exact
find_res). Null stored Res returns nil exact
prior. guest_buf_len walks the view chain raw,
identical owner/byte_width. Counter resrawnc
nocopy/owner census part2d next to rtresnc,
120->122 args. Phase229/368-428 +
menu/sound/control/all14194/wholegame/save/640x360
guarded; zero-counter undos (391: 357/358/359/362/
367) stay undone, present-source/swap-write logging
kept.

Host metal_backend_test PASS incl 4 phase429
asserts (cc test+metal_backend.c+metal_format.c);
census 2c91/2d122/2e8 format/args exact; apple.mm
shim syntax 94 errors = HEAD dbacb8c under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU
only, phone unproven; judge resrawnc nocopy>>owner
with err/disc same-or-better on a later test Hamza
asks for, else undo phase429 exactly. No IPA
built/packaged/uploaded/sent, nothing pushed.
