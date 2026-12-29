# phase458 - HARDER copy/resolve fmt locals, local
Hamza harder/full; 1.22/122 sent, NO IPA here.
No pass removed/merged/skipped. Storage ~93.79GB
/100GB, nothing deleted, dirty build_fast +
untracked untouched, derived local, no push.
Evidence: tex_reinterpret t.pixelFormat 4x;
impl_copy_inner dt.pixelFormat + st/dt width/
height getters per slice x mip iteration;
impl_resolve_tex dt/st pixelFormat 6x.
Fix: fmt/size/bpp locals + hoist once, identical
verdicts, copy extents and byte counts.
Counter copyfmtnc census part2e 36->38.
Phase229/368-457 guarded, zero undos stay undone.
Host PASS incl 3 asserts; census 2e38 fmt/args
exact. Phone unproven; judge copyfmtnc nocopy>0
err/disc same-or-better on later Hamza-asked test
else undo 458 exactly. No IPA built/sent, no push.
