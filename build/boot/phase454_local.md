# phase454 - HARDER pipeline/VB/IB prop locals, local
Hamza harder/full; 1.22/122 sent, NO IPA here.
No pass removed/merged/skipped. Storage ~93.79GB
/100GB, nothing deleted, dirty build_fast +
untracked untouched, derived local, no push.
Evidence: pipeline_for_ctx RT loop read pixelFormat
2x + sampleCount up to 3x per RTV per PSO plan
miss, DS branch pixelFormat/sampleCount 2x; VB
bind loop b.length for guest_len + bind guard per
slot per draw; IB ib.length for guest_len + offset
guard per indexed draw (ObjC property calls).
Fix: each property once into locals, exact prior
short-circuit order (no read added), identical
pipeline key/guest_len/verdicts, nil exact.
Counter keypropnc census part2e 28->30.
Phase229/368-453 guarded, zero undos stay undone.
Host PASS incl 3 asserts; census 2e30 fmt/args
exact; shim 94 errors = HEAD zero new. Phone
unproven; judge keypropnc nocopy>>miss err/disc
same-or-better on later Hamza-asked test else
undo 454 exactly. No IPA built/sent, no push.
