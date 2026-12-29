# phase545 - HARDER ensure-cb snapshot + flush-pending-clears hot locals
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.79GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: ensure_cb cb_snap/op + flush_pending_clears clear-map/gen/res G.* x55 re-walks -> local refs once per fn (refs, so clear_gen mutations stay visible)
Fix: local refs once per fn/handler, identical
verdicts/bytes/order/counters (new aside).
Counter ensureflushhotnc census part2f 142->144;
fmt %llu count == arg casts verified.
Phase229/368-544 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge ensureflushhotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 545 exactly. No IPA/push.
