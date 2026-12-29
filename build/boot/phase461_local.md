# phase461 - HARDER buffer prop locals, local only
Hamza harder/full; 1.22/122 sent, NO IPA here.
No pass removed/merged/skipped. Storage ~93.79GB
/100GB, nothing deleted, dirty build_fast +
untracked untouched, derived local, no push.
Evidence: indexed draw ib.storageMode+contents
in span block and again strip block, contents per
src, strip expr recomputed, ib.length marker;
rain/fog buf2 contents/length 2x; Map read/
rename/noov/backing ring+sb contents/length
2-3x (Map ~883k host); readback b.length/ring
contents/t.pixelFormat 2-3x.
Fix: locals once each, identical verdicts/bytes/
pointers, contents never read on private IB.
Counter bufpropnc census part2e 42->44.
Phase229/368-460 guarded, zero undos stay undone.
Host PASS incl 3 asserts; census 2e44 fmt/args
44/44 exact; shim 79 errors, zero new vs 80 base.
Phone unproven; judge bufpropnc nocopy>0 err/disc
same-or-better on later Hamza-asked test else
undo 461 exactly. No IPA built/sent, no push.
