# phase643 - HARDER shader-load source locals
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.81GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: shader-load class/slot parse re-called src.c_str()/src.size() ~20x per shader (14194 loads, per class-loop hit) -> one srcp/srcn local pair for the whole parse block, identical pointers/lengths/verdicts.
Counter srclocalshotnc census part2i 126->128;
fmt %llu count == arg casts verified.
Phase229/368-642 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge srclocalshotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 643 exactly. No IPA/push.
