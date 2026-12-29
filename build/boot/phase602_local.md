# phase602 - HARDER shader-build filename fast parse
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.82GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: workers ran sscanf + up to 3 strcmp
per MSL file (14194) -> canonical-name fast
parse; non-canonical names fall back to the
exact prior sscanf verdict, so no name
changes meaning.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter shnamehotnc census part2h 116->118;
fmt %llu count == arg casts verified (118).
Phase229/368-601 guarded, zero undos undone.
Host PASS incl asserts.
Phone unproven; judge shnamehotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 602 exactly. No IPA/push.
