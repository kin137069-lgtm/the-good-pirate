# phase627 - HARDER shader-load fnv decimal manual digits
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.80GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: shader load ran snprintf %u format machinery per
shader (14194 build-all loads) for the decimal candidate
filename -> manual decimal digits, byte-identical fnvdec
incl 0 and UINT32_MAX.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter fnvdechotnc census part2i 94->96;
fmt %llu count == arg casts verified.
Phase229/368-626 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge fnvdechotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 627 exactly. No IPA/push.
