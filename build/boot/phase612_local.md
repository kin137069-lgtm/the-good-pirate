# phase612 - HARDER recipe split emplace-in-place + seed key-only read
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.83GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: prebuild split memcpy-ed each 1000B recipe into a local then copied it again into exact/seeded, and seed merge memcpy-ed full records just for magic+key -> emplace the destination record and memcpy straight into it, seed reads only magic+key fields from the bulk image, identical records/order/caps.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter recipeemplacehotnc census part2h 136->138;
fmt %llu count == arg casts verified (138).
Phase229/368-611 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge recipeemplacehotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 612 exactly. No IPA/push.
