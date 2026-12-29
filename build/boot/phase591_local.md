# phase591 - HARDER dispatch cs-prev assign + clear-flush keys reserve vector realloc avoidance
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.82GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: impl_dispatch cs_prev_uav_res clear+push_back per changed dispatch realloc-grew the vector; flush_pending_clears_for keys vector grew by push_back per pending clear per handle -> assign() reusing capacity + reserve(upper bound) once, identical contents/order.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter vecassignhotnc census part2h 94->96;
fmt %llu count == arg casts verified (96).
Phase229/368-590 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge vecassignhotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 591 exactly. No IPA/push.
