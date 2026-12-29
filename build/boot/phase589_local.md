# phase589 - HARDER remaining ctx setter/clear/update/copy-region/resolve wrappers hot locals
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.82GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: 19 ctx entry wrappers (shader/cbuffers/srvs/samplers/uavs/layout/index/topology/blend/depth/raster/viewports/clear-rtv/dsv/uav/state/update/copy-region/resolve) had no local G ref/counter -> g589 ref once per fn, identical Cmd/order.
Fix: local refs/reserves once per fn, identical
verdicts/bytes/order/counters (new aside).
Counter ctxsethotnc census part2h 90->92;
fmt %llu count == arg casts verified (92).
Phase229/368-588 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge ctxsethotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 589 exactly. No IPA/push.
