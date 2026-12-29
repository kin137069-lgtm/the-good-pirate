# phase610 - HARDER build-all suffix direct chars + worker UTF8 cache
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.83GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: build-all identity loop ran up to 3 strcmp per MSL name (14194) for the _vs/_ps/_cs suffix and each worker re-fetched f.UTF8String up to 3 times per file -> direct suffix chars (same bl>=7 guard, identical counts) + one cached const char* per worker file, identical parse/log bytes.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter buildnamehotnc census part2h 132->134;
fmt %llu count == arg casts verified (134).
Phase229/368-609 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge buildnamehotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 610 exactly. No IPA/push.
