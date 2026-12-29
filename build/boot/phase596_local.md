# phase596 - HARDER parse-slot-masks single-pass scan
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.82GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: ac4_metal_parse_slot_masks ran 3 full strstr('[[...') scans over every MSL source (one per buffer/texture/sampler) at first-launch shader load -> single pass trying all 3 names at each '[[' occurrence; identical masks/found because name checks are independent OR-accumulation and the span consumed past '[[' (spaces/letters/'('/digits) contains no '[', so no examined occurrence is skipped. Host asserts cover limits 31/16 exclusion, spaced form, texturex/color non-matches.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter shparsehotnc census part2h 104->106;
fmt %llu count == arg casts verified (106).
Phase229/368-595 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge shparsehotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 596 exactly. No IPA/push.
