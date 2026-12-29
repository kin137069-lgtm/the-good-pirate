# phase463 - HARDER view-create locals, local only
Hamza harder/full; 1.22/122 sent, NO IPA here.
No pass removed/merged/skipped. Storage ~93.80GB
/100GB, nothing deleted, dirty build_fast +
untracked untouched, derived local, no push.
Evidence: ac4_metal_create_view re-walked o->tex
~15x per SRV/RTV/UAV/DSV create; pixelFormat 6x,
textureType 7x, mipmapLevelCount 2x across the
subset-view and A8-swizzle blocks.
Fix: ot463/ofmt463/otype463 locals once, identical
subset verdicts, view type/format/slices, A8 view.
Counter viewcreatenc census part2e 46->48.
Phase229/368-462 guarded, zero undos stay undone.
Host PASS incl 3 asserts; census 2e48 fmt/args
48/48 exact; shim zero new vs local baseline.
Phone unproven; judge viewcreatenc nocopy>0
err/disc same-or-better on later Hamza-asked test
else undo 463 exactly. No IPA built/sent, no push.
