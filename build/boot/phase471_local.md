# phase471 - HARDER swapchain/alias locals
Hamza harder/full; 1.22/122 sent, NO IPA here.
Parallel worker landed 467-470 mid-work; this
renumbered to 471, none of their work swept.
No pass removed/merged/skipped. Storage
~93.75GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: create_swapchain d->width/height 3x
each, r->mtl_format 4x, G.layer 3x; resize/
resize2 r->kind re-read after view hop;
set_drawable_source G.layer 6x.
Fix: dw/dh/fmt/layer/kind locals once,
identical descriptor, layer state, verdicts.
Also repaired 467-470 census AC4Log syntax:
stray closing parens after maprest/replay/
endenc/commitcb miss args and missing
semicolon after ensure miss; fmt/args same.
Counter swapnc census part2e 62->64.
Phase229/368-470 guarded, zero undos undone.
Host PASS incl 3 asserts; census 2e64 fmt/args
64/64 exact; shim zero new vs 89-error baseline.
Phone unproven; judge swapnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 471 exactly. No IPA/push.
