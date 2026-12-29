# phase629 - HARDER shader-load find explicit lengths
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.81GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: shader load ran 9 src.find(const char*) scans per shader (14194 loads, class loops per hit) each re-measuring needle length via strlen -> find(needle,pos,known_len) with verified lengths 27/16/21/5/24/9/12/11/15, identical match positions and slot lists.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter findlenhotnc census part2i 98->100;
fmt %llu count == arg casts verified.
Phase229/368-628 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge findlenhotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 629 exactly. No IPA/push.
