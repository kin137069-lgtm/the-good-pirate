# phase648 - HARDER shader entry NSString known length
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.84GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: shader compile built the entry NSString via stringWithUTF8String (strlen scan) per load (14194) although callers know the exact entry length (15 canonical, placeholder length from fmt cursor) -> initWithBytes:length: with known length, identical entry name string and function lookup verdict.
Counter entrynshotnc census part2i 136->138;
fmt %llu count == arg casts verified.
Phase229/368-647 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge entrynshotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 648 exactly. No IPA/push.
