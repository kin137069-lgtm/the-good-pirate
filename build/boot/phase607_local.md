# phase607 - HARDER recipes-load-hashes bulk read
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.83GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: recipes_load_hashes still read the recipes file one 1000B record per fread (the phase605 bulk twin it missed, ~2.3MB on first record/prebuild) -> bulk read_file once and walk records in memory, same magic/version split into seed/exact hash sets, partial tail ignored, missing file = no hashes as fopen failure gave.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter recloadbulkhotnc census part2h 126->128;
fmt %llu count == arg casts verified (128).
Phase229/368-606 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge recloadbulkhotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 607 exactly. No IPA/push.
