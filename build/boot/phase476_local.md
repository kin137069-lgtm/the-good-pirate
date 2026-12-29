# phase476 - HARDER prebuild recipe locals
Hamza harder/full; 1.22/122 sent, NO IPA here.
No pass removed/merged/skipped. Storage
~93.76GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: prebuild seed/exact/seeded vectors grow realloc per push; dedupe keep realloc; compaction fwrite per record + exact+seeded size 2x; exact loop vs/ps_fnv + sample_count re-reads; seeded loop cs/vs/ps_fnv re-reads x2 each.
Fix: locals/branch/memcpy/raw once,
identical Cmd words/hs/bytes/order,
verdicts and counters (new counter aside).
Counter prebuildnc census part2e 72->74;
fmt %llu count == arg casts verified.
Phase229/368-475 guarded, zero undos undone.
Host PASS incl 3 asserts; shim zero new
vs 21-error local clang baseline.
Phone unproven; judge prebuildnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 476 exactly. No IPA/push.
