# phase613 - HARDER shader RDEF class single-pass scan
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.83GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: shader_class_flags ran 16 rdef_has scans over the RDEF line (strncmp at every position + word re-measure) per shader of 14194 -> single pass, word/flag table with known lengths, first-char gate + memcmp, early exit when all class bits set; substring-in-line verdict identical per word.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter rdefhotnc census part2h 138->140;
fmt %llu count == arg casts verified (140).
Phase229/368-612 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge rdefhotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 613 exactly. No IPA/push.
