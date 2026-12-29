# phase551 - HARDER impl-dispatch remaining hot locals
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.79GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: impl_dispatch cs-plan/cstail/hz/clr-scan remaining G.* x130 re-walks
-> local ref once per fn, no handler in scope.
Fix: locals/refs once, identical
verdicts/bytes/order/counters (new aside).
Counter dispatchhot2nc census part2g 82->84;
fmt %llu count == arg casts verified.
Phase229/368-550 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge dispatchhot2nc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 551 exactly. No IPA/push.
