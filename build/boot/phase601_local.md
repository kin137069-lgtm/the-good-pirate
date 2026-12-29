# phase601 - HARDER build-all ident path reuse
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.82GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Parallel worker landed 598-600 first;
renumbered above theirs, theirs untouched.
Evidence: identity loop allocated+reserved a
fresh std::string path per MSL file (14194)
for the phase597 stat -> one reserved buffer
cleared/refilled, same path bytes/stat/ident.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter buildpathhotnc census part2h 114->116;
fmt %llu count == arg casts verified (116).
Phase229/368-600 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge buildpathhotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 601 exactly. No IPA/push.
