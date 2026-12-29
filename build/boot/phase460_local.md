# phase460 - HARDER tex prop locals, local only
Hamza harder/full; 1.22/122 sent, NO IPA here.
No pass removed/merged/skipped. Storage ~93.79GB
/100GB, nothing deleted, dirty build_fast +
untracked untouched, derived local, no push.
Tasked 456; parallel 456-459 landed mid-work,
renumbered 460, none swept.
Evidence: tex_slice_count textureType/arrayLength
2x each, copy dt.sampleCount 2x, copyRegion dt/st
sampleCount 3x, genmips t.pixelFormat 5x + vr/
owner tex getters, clear_uav t.pixelFormat 2x,
update bpp_for_mtl 3x, tex->buf st.textureType 2x.
Fix: locals once each, identical verdicts/
extents/pitch/counts, no read added on skip paths.
Counter texpropnc census part2e 40->42.
Phase229/368-459 guarded, zero undos stay undone.
Host PASS incl 3 asserts; census 2e42 fmt/args
42/42 exact; shim 80 errors = baseline zero new.
Phone unproven; judge texpropnc nocopy>0 err/disc
same-or-better on later Hamza-asked test else
undo 460 exactly. No IPA built/sent, no push.
