# phase450 - HARDER attach locals, local only
Hamza harder/full; 1.22 sent, NO IPA here. No pass
removed/merged/skipped. Storage ~93.55GB/100GB
(last full check phase446), dirty build_fast +
untracked untouched, no push.
Evidence: attach loop read pixelFormat/width/height/
sampleCount + bpp_for_mtl ~20x/RTV, ~25x DS per pass.
Fix: read once into locals per attachment, identical
values/bytes/verdicts. Counter attachnc part2e
20->22. Phase229/368-449 guarded, zero undos undone.
Host PASS incl 3 asserts; census 2c91/2d150/2e22;
shim 94 = HEAD. Phone unproven; judge attachnc
nocopy>>miss err/disc same-or-better later test
else undo 450 exactly.
