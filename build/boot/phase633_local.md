# phase633 - HARDER build-all manifest path buffer reuse
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.81GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: build-all identity allocated a fresh concat string for the shader_manifest.txt path (msl_dir + suffix) after the 14194-name ident loop -> reuse the reserved p601 ident path buffer (cleared/refilled, same path bytes, read_file verdict and ident fold unchanged).
Parallel worker phases renumbered above,
nothing of theirs reverted/overwritten.
Counter manpathhotnc census part2i 106->108;
fmt %llu count == arg casts verified.
Phase229/368-632 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge manpathhotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 633 exactly. No IPA/push.
