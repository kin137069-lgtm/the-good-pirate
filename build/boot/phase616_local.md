# phase616 - HARDER read_file fopen/fread instead of ifstream
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.83GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: read_file constructed std::ifstream (locale/streambuf machinery) per file for 14194 MSL sources plus recipes/manifest -> fopen/fseek/ftell/single fread; identical bytes, missing/empty = empty, short read trimmed to bytes read.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter readfilehotnc census part2h 144->146;
fmt %llu count == arg casts verified (146).
Phase229/368-615 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge readfilehotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 616 exactly. No IPA/push.
