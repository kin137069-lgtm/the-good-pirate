# phase478 - HARDER whole-game/pressure/stats locals
Hamza harder/full; 1.22/122 sent, NO IPA here.
No pass removed/merged/skipped. Storage
~93.76GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: trim fn/pipe size + cap x2; whole-game e.fnv/blob_bytes/w/h/block re-reads per slice/mip (10279 entries) + td.textureType readback; recorded/dump rec_keys.size x2/x3; pressure/evict cap x2 + map_staging.capacity x2/res; stats r.kind/tex_bytes/alloc/byte_width re-reads + swap ResPtr copy per stats call.
Fix: locals/branch/memcpy/raw once,
identical Cmd words/hs/bytes/order,
verdicts and counters (new counter aside).
Counter wgstatsnc census part2e 76->78;
fmt %llu count == arg casts verified.
Phase229/368-477 guarded, zero undos undone.
Host PASS incl 3 asserts; shim zero new
vs 21-error local clang baseline.
Phone unproven; judge wgstatsnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 478 exactly. No IPA/push.
