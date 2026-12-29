# phase644 - HARDER shader compile entry C-string
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.81GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: shader compile built a std::string entry per load (14194) plus a placeholder string concat, while compile_msl only ever read entry.c_str() -> entry passed as const char* stack buffer, placeholder name built in a stack buffer via fmt appends, identical entry bytes/verdicts.
Counter entrycstrhotnc census part2i 128->130;
fmt %llu count == arg casts verified.
Phase229/368-643 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge entrycstrhotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 644 exactly. No IPA/push.
