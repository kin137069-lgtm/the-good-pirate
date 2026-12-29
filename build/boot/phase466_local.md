# phase466 - HARDER map/unmap/readback locals
Hamza harder/full; 1.22/122 sent, NO IPA here.
No pass removed/merged/skipped. Storage ~93.80GB
/100GB, nothing deleted, dirty build_fast +
untracked untouched, derived local, no push.
Evidence: Map backing return re-read b.contents
after ring-copy read; tex Map map_row_pitch 3x
and map_staging.size 3x; Unmap staging.size 2x;
UnmapData staging.size 4x, map_row_pitch 3x,
staging.data per repack row; readback pitch*h
computed 3x.
Fix: pitch/stage/data/pitch_h locals once,
identical pointers, bytes, pitch, verdicts.
Counter maprestnc census part2e 52->54.
Phase229/368-465 guarded, zero undos stay undone.
Host PASS incl 3 asserts; census 2e54 fmt/args
54/54 exact; shim zero new vs local baseline.
Phone unproven; judge maprestnc nocopy>0
err/disc same-or-better on later Hamza-asked test
else undo 466 exactly. No IPA built/sent, no push.
