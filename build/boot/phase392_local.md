# phase392 - keep passes, speed them: IB span front cache, local only
Hamza 2026-12-28: "Keep the pases and speed them up";
phase380 private test 1.20/120 sent and tested, NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. HEAD was
phase391 47da6cc (zero-counter undo + present-source
logging, guarded), no parallel worker landed, storage
92,878,810,207 bytes (~92.88GB/100GB) checked before
work, nothing deleted, dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched,
derived local, nothing pushed.

Evidence (code + 1.19): every indexed draw did an
unordered_map find on the phase105 IB span cache
(worst 1.19 CB 113 passes / 1084 draws / 13018 binds,
gpu7761ms) although the span verdict (mn/mx/any/
has_cut for the fetch-OOB guard + strip-cut split) is
fully named by owner uid + content gen + guest
offset/count/index size/strip, all stored exact in
the entry and already compared on a map hit.

Fix: direct-mapped 256-entry front cache keyed by
the same key (ac4_metal_ib_span_front_slot/hit in
the header), serving the identical entry only on
exact key/uid/content-gen/offset/count/isz/strip
match + cache-gen match. Cache gen bumped when the
backing map clears (>16384), invalidating every
front entry. Any mismatch takes the exact prior map
find; map hit and scan-insert both refill the front
slot. ib_span_hit/miss/saved census unchanged in
meaning (front hit counts as span hit, saved +=
indices exactly as map hit). Counter ibfront
hits/miss census part2c next to pres391. Phase229
and phases356/360/361/363-366/368-391 (incl. 390
clrscan, 391 undo + AC4PRES391 logging) guarded;
menu/sound/control/all14194/wholegame/save/640x360
guarded.

Host metal_backend_test PASS incl 11 phase392 asserts
(cc test+metal_backend.c+metal_format.c); census
part2c format/args 143/143; apple.mm shim syntax 94
errors = same count as HEAD phase391 under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU only,
phone unproven; judge ibfront hits>>miss with
err/disc same-or-better on a later test Hamza asks
for, else undo phase392 exactly. No IPA built/
packaged/uploaded/sent, nothing pushed.
