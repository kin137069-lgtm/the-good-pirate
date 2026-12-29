# phase459 - HARDER copyRegion fmt locals, local
Hamza harder/full; 1.22/122 sent, NO IPA here.
No pass removed/merged/skipped. Storage ~93.79GB
/100GB, nothing deleted, dirty build_fast +
untracked untouched, derived local, no push.
Evidence: copyRegion tex->tex dt.pixelFormat 4x,
buf->tex dt.pixelFormat 3x, tex->buf
st.pixelFormat 3x (ObjC getters per copy).
Fix: one fmt local per branch, identical
verdicts, extents, pitch and byte counts.
Counter regionfmtnc census part2e 38->40.
Phase229/368-458 guarded, zero undos stay undone.
Host PASS incl 3 asserts; census 2e40 fmt/args
exact. Phone unproven; judge regionfmtnc
nocopy>0 err/disc same-or-better on later
Hamza-asked test else undo 459 exactly.
No IPA built/sent, no push.
