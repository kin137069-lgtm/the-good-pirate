# phase608 - HARDER recipe seed/dedupe single-hash insert
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.83GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: add_seed_key and the compaction dedupe lambda each hashed every recipe key twice (count then insert, ~2300 keys per prebuild) -> single insert().second verdict, identical kept order/dupes/seed set.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter dedupehashhotnc census part2h 128->130;
fmt %llu count == arg casts verified (130).
Phase229/368-607 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge dedupehashhotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 608 exactly. No IPA/push.
