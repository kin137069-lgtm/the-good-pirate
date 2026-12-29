# phase574 - HARDER clear-rtv/dsv + flush-pending-clears-for + clear-uav-inner remaining hot locals
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.81GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: impl_clear_rtv/impl_clear_dsv/flush_pending_clears_for/impl_clear_uav_inner per clear G.* x23 re-walks -> local g574 ref once per fn, no handler/lambda capture, order unchanged.
Fix: local refs once per fn, identical
verdicts/bytes/order/counters (new aside).
Counter clear2hotnc census part2g 130->132;
fmt %llu count == arg casts verified.
Phase229/368-573 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge clear2hotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 574 exactly. No IPA/push.
