# phase597 - HARDER build-all-shaders ident stat + msl capacity
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.82GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: ac4_metal_build_all_shaders identity loop called attributesOfItemAtPath per MSL file (14194 NSDictionary + path NSString builds) just for fileSize, and the msl NSMutableArray grew by doubling -> stat() size only (0 on failure as nil attributes gave; same sz for regular bundle files, ident is resume identity so any exotic mismatch only forces rebuild) + arrayWithCapacity:files.count.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter buildidenthotnc census part2h 106->108;
fmt %llu count == arg casts verified (108).
Phase229/368-596 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge buildidenthotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 597 exactly. No IPA/push.
