# phase609 - HARDER archive-serialize skip before NSString path
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.83GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: archive_serialize built the NSString path (and grabbed NSFileManager) before its not-dirty skip check, on every 512-batch serialize call most of which skip -> skip check first on the std::string path already held, NSString/dir creation only when really serializing, identical skip/serialize verdicts.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter archskiphotnc census part2h 130->132;
fmt %llu count == arg casts verified (132).
Phase229/368-608 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge archskiphotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 609 exactly. No IPA/push.
