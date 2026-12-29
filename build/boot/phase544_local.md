# phase544 - HARDER commit-cb + completion-handler hot locals + duplicate st530 decl removed
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.79GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: commit_cb/handler hot locals G.* x85 re-walks -> local refs once per fn/handler (handler refs declared in-handler, no outer capture); duplicate phase530 st530 declaration in handler removed (would not compile)
Fix: local refs once per fn/handler, identical
verdicts/bytes/order/counters (new aside).
Counter cbcommithotnc census part2f 140->142;
fmt %llu count == arg casts verified.
Phase229/368-543 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge cbcommithotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 544 exactly. No IPA/push.
