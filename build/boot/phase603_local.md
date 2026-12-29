# phase603 - HARDER whole-game index line snprintf
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.82GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: each index line (10279 textures)
went through chained ofstream << with hex/dec
toggles -> one snprintf + index.write,
byte-identical; prior stream formatting kept
as truncation fallback.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter wgindexhotnc census part2h 118->120;
fmt %llu count == arg casts verified (120).
Phase229/368-602 guarded, zero undos undone.
Host PASS incl asserts.
Phone unproven; judge wgindexhotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 603 exactly. No IPA/push.
