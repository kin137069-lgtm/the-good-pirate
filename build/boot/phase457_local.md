# phase457 - HARDER render_desc locals, local only
Hamza harder/full; 1.22/122 sent, NO IPA here.
No pass removed/merged/skipped. Storage ~93.79GB
/100GB, nothing deleted, dirty build_fast +
untracked untouched, derived local, no push.
Tasked 456; parallel 456 landed mid-work and a
parallel identical 457 header collided/deduped,
renumbered 457, none swept.
Evidence: render_desc att.pixelFormat re-read 19x
per RT in integer-format blend chain (just
assigned), d.rasterSampleCount read back,
vd.attributes[i]/vd.layouts[idx] subscripts
3-4x per elem/slot exact+generic,
vs.vertexAttributes array+count per generic elem.
Fix: locals once each, identical descriptor
fields/order/verdicts, no read added.
Counter descpropnc census part2e 34->36 (miss 0:
render_desc always takes locals path).
Phase229/368-456 guarded, zero undos stay undone.
Host PASS incl 3 asserts; census 2e36 fmt/args
36/36 exact; shim 80 errors = baseline zero new.
Phone unproven; judge descpropnc nocopy>0
err/disc same-or-better on later Hamza-asked test
else undo 457 exactly. No IPA built/sent, no push.
