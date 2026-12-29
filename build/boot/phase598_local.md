# phase598 - HARDER archive stat/access remaining attrs+exists
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.82GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: archive_serialize/init/build-resume still built NSFileManager attributes NSDictionary + NSString paths just for fileSize/fileExists (phase597 twin left in archive paths, serialize per 512-batch) -> stat()/access() on the std::string path already held, 0/absent on failure as nil attrs/fileExists gave, same sz/exists for regular archive files.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter archstathotnc census part2h 108->110;
fmt %llu count == arg casts verified.
Phase229/368-597 guarded, zero undos undone.
Host PASS incl asserts.
Phone unproven; judge archstathotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 598 exactly. No IPA/push.
