# phase623 - HARDER whole-game state grid word vector reuse
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.79GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: whole-game state grid heap-allocated a fresh depth word vector per combo (32) and sampler word vector per combo (50) -> one reused vector each with only the varying words rewritten, identical words, states built and count.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter wgstatehotnc census part2i 86->88;
fmt %llu count == arg casts verified.
Phase229/368-622 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge wgstatehotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 623 exactly. No IPA/push.
