# phase624 - HARDER clear-UAV staging pattern doubling fill
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.79GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: clear-UAV buffer pattern staging filled up to 256KB one byte at a time (pat[i&15]) -> seed 16 pattern bytes then doubling memcpy, identical staging bytes (chunk is a multiple of 16 or the exact tail) and identical copies.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter uavstagehotnc census part2i 88->90;
fmt %llu count == arg casts verified.
Phase229/368-623 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge uavstagehotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 624 exactly. No IPA/push.
