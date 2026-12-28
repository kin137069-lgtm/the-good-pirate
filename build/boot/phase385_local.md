# phase385 - keep passes, speed them: fetch-guard cap plan skip, local only
Hamza 2026-12-28: "Keep the pases and speed them up";
phase380 private test 1.20/120 sent, NO further IPA
until sure it works or Hamza explicitly asks again.
No pass removed/merged/skipped. Storage ~92.63GB/100GB
checked, nothing deleted, dirty tools untouched.

Evidence (code, worst 1.19 CB 1084 draws): after the
phase379-384 plan skips, fetch_oob_guard still recomputed
all 16 slot caps on every encoded draw: per needed slot
stride clamp, guest-len/ring-avail, ObjC buffer length,
ResPtr copy, and a division in ac4_metal_vb_capacity,
plus the layout guard-cache check, although the caps
depend only on the layout guard arrays (or the generic
stride from layout elem_count / VS fn attrs) and the 16
VB binds, which repeat across consecutive draws.

Fix: exact input snapshot (layout handle+Res ptr, VS
Res+fn in generic mode unless the stride came from the
layout, per-slot VB handle/offset/stride/Res/ring-buf/
buf/ring-offset/byte-width/ring-valid) + res_gen. Hit
re-checks only the vertex span and instance spans
against the identical cached caps. Filled only on a
full pass where every needed bound slot resolves via
its cached Res (ring or backing, never the buf_of hash
path whose owner is not in the snapshot); the generic
0-attr unguarded case fills exact. Any input change
misses to the exact prior guard. Repeat census replayed
(guard-cache hit, generic draw, vb-res vertex delta,
inst vb-res prefix per slot so an early inst-OOB return
counts exactly as prior). Counter guardplan skip/miss
census part2c next to psoplan. Cleared on shutdown.
Phase229/356-384 + menu/sound/control/all14194/
wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 4 phase385 asserts;
census part2c format/args 134/134; apple.mm shim
headers absent in this session (Foundation.h not found,
pre-existing environment gap, no syntax verdict claimed
for apple.mm beyond diff review). Encode CPU only,
phone unproven; judge guardplan skip>>miss with
err/disc same-or-better on a later test Hamza asks
for, else undo phase385 exactly. No IPA built/
packaged/uploaded/sent, nothing pushed.
