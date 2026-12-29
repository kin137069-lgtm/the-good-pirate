# phase594 - HARDER shader-load sized read_file + lazy MSL candidate paths
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.82GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: read_file streamed every MSL source via ostringstream<<rdbuf + ss.str() copy, and load_shader_function built all 4 candidate paths (4-5 concats each) before trying the first -> sized single read (ate/tellg/resize/read, gcount-trimmed) + candidate path built only when reached + entry reserve/append, same paths/order/bytes. Parallel worker swept the .mm half into its phase592 commit without counter wiring; this phase lands the wiring (stats/helper/census/asserts) and renumbers comments 591->594, no parallel work reverted.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter shaderloadhotnc census part2h 100->102;
fmt %llu count == arg casts verified (102).
Phase229/368-593 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge shaderloadhotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 594 exactly. No IPA/push.
