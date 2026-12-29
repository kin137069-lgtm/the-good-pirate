# phase453 - HARDER class property locals, local only
Hamza harder/full; 1.22/122 sent, NO IPA here.
No pass removed/merged/skipped. Storage ~93.79GB
/100GB, nothing deleted, dirty build_fast +
untracked untouched, derived local, no push.
Evidence: bind_srv_sampler wrong-class else-if
chain read t.textureType up to 4x per declared
SRV slot + t.pixelFormat; render+CS depth loops
read pixelFormat 2x (verdict+log), tex3d loops
textureType 2x, per class slot per draw/dispatch;
store_dc_attach read width/height/pixelFormat in
shape compare and again in assign per pass attach.
Fix: each property once into locals (bind_srv only
the properties its class masks need, never adding
a read), identical verdicts/logs/shape, nil exact.
Counter clspropnc census part2e 26->28.
Phase229/368-452 guarded, zero undos stay undone.
Host PASS incl 3 asserts; census 2e28 fmt/args
exact; shim 94 errors = HEAD zero new. Phone
unproven; judge clspropnc nocopy>>miss err/disc
same-or-better on later Hamza-asked test else
undo 453 exactly. No IPA built/sent, no push.
