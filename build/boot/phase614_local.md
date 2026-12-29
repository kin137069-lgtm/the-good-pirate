# phase614 - HARDER parse-slot-masks known name lengths + memcmp
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.83GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: parse_slot_masks re-measured buffer/texture/sampler with a strlen loop for every [[ occurrence in every MSL source, then strncmp -> constant lengths 6/7/7 + memcmp; identical masks/found (memcmp reads exactly the name bytes strncmp compared on the NUL-terminated source).
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter slotnamehotnc census part2h 140->142;
fmt %llu count == arg casts verified (142).
Phase229/368-613 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge slotnamehotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 614 exactly. No IPA/push.
