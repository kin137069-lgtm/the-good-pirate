# phase377 - keep passes, speed them: overflow-chunk bind verdict cache - NO IPA before 380
Hamza 2026-12-28: "Keep the pases and speed them up",
test IPA at phase380. No pass removed/merged/skipped;
377 of the road to 380. Storage checked first
92,071,519,534 B (~92.07GB/100GB), nothing deleted,
dirty tools untouched.

Evidence (code + 1.19 worst CB 113 passes/1084 draws/
13018 binds gpu7761ms): note_ring_bind runs on every
bc_set_buf and, for every non-ring buffer (VB/CB/UAV/
placeholder binds), linear-scanned ovf_chunks -- up to
32 chunks (64MB live cap / 2MB minimum chunk) -- to
find whether the bound buffer is an overflow chunk
whose recycle gen must advance. Membership changes at
exactly two sites (grep-proven): alloc push_back and
memory-pressure erase.

Fix: direct-mapped 256-entry verdict cache keyed by
raw buffer pointer (no retain), tagged with a
membership gen bumped at both membership sites, so a
hit verdict (chunk index, or -1 not-a-chunk) is exact
for the live chunk set even under pointer reuse.
Positive hits re-verify chunk identity and apply the
identical gen/last_present mutation; miss scans exact
prior and fills. Ring-segment path untouched.
Slot/hit helpers host-tested
(ac4_metal_ovf_bind_slot/hit). Counter ovfbind
hits/miss census part2c next to classmask
(format/args +2/+2).
Phase229/356-376 + menu/sound/control/all14194/
wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 6 phase377 asserts;
apple.mm shim syntax errors 21 at HEAD -> 21, zero new
(documented APPLE_BUILD.md command). No IPA built/
packaged/uploaded/sent, nothing pushed, derived local
only, phone unproven; judge ovfbind hits>>miss
err/disc same-or-better on phase380 test, else undo
exactly. Encode CPU only.
