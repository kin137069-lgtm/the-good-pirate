# phase606 - HARDER bake-log cached append handle
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.82GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: ac4_bake_log fopen+fclose + path
alloc per line -> cached append handle under
same mutex, reopen on dir change/open
failure, fflush+fsync per line kept. Launch
trim precedes first bake line; append mode
writes at current EOF.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter bakeloghotnc census part2h 124->126;
fmt %llu count == arg casts verified (126).
Phase229/368-605 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge bakeloghotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 606 exactly. No IPA/push.
