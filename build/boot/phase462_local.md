# phase462 - HARDER tex-create locals, local only
Hamza harder/full; 1.22/122 sent, NO IPA here.
No pass removed/merged/skipped. Storage ~93.79GB
/100GB, nothing deleted, dirty build_fast +
untracked untouched, derived local, no push.
Evidence: texture create td.textureType ~10x,
arrayLength 7x, storageMode 4x, mipmapLevelCount
2x, is_depth_fmt 4x per create (wg adopt, fallback
retry, slices18, grey fill, upload loop).
Fix: locals once, updated at exact fallback
reassigns, identical descriptor/verdicts/bytes.
Counter texcreatenc census part2e 44->46.
Phase229/368-461 guarded, zero undos stay undone.
Host PASS incl 3 asserts; census 2e46 fmt/args
46/46 exact; shim 79 errors, zero new vs 80 base.
Phone unproven; judge texcreatenc nocopy>0
err/disc same-or-better on later Hamza-asked test
else undo 462 exactly. No IPA built/sent, no push.
