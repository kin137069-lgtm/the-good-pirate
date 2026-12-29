# phase604 - HARDER shader-load candidate path reuse
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.82GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: stage_name re-ran per candidate,
fresh path string per try, std::to_string
alloc for decimal candidate -> stage cached,
one reserved path buffer cleared per try,
decimal fnv via stack snprintf. Same paths,
order and first-hit.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter shpathhotnc census part2h 120->122;
fmt %llu count == arg casts verified (122).
Phase229/368-603 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge shpathhotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 604 exactly. No IPA/push.
