# phase548 - HARDER ring-alloc + bc-reset hot locals
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.79GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: alloc_ring_slice ring/ovf + bc_reset_if_needed bc-cache G.* x54 re-walks
-> local ref once per fn, no handler in scope.
Fix: locals/refs once, identical
verdicts/bytes/order/counters (new aside).
Counter ringalloc2hotnc census part2g 74->76;
fmt %llu count == arg casts verified.
Phase229/368-547 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge ringalloc2hotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 548 exactly. No IPA/push.
