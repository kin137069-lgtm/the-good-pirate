# phase599 - HARDER shader class-slot bounded scans
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.82GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: load_shader_function depth/cmp/tex3d/ms/cube/array slot loops ran unbounded src.find/rfind over the whole MSL source per keyword hit then discarded matches >48/64 away -> bounded find/rfind within exactly that window, earliest/latest in-window match identical, farther matches were continue-discarded anyway; per shader of 14194.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter classscanboundhotnc census part2h 110->112;
fmt %llu count == arg casts verified.
Phase229/368-598 guarded, zero undos undone.
Host PASS incl asserts.
Phone unproven; judge classscanboundhotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 599 exactly. No IPA/push.
