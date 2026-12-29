# phase455 - HARDER CS fill counts, local only
Hamza harder/full; 1.22/122 sent, NO IPA here.
No pass removed/merged/skipped. Storage ~93.79GB
/100GB, nothing deleted, dirty build_fast +
untracked untouched, derived local, no push.
Evidence: phase388 CS plan fill re-scanned 14 CB +
31 SRV + 16 sampler + 15 UAV slots counting bound
handles the bind loops directly above had just
walked (76 slot re-reads per CS plan miss).
Fix: accumulate the four counts inside the bind
loops with the exact fill predicates (CB h&&res,
SRV/sampler/UAV handle non-zero; no bind-loop
callee mutates those handle arrays, only Res
caches), identical replay388 values.
Counter csfillnc census part2e 30->32 (miss stays
0: plan-hit path never reaches fill).
Phase229/368-454 guarded, zero undos stay undone.
Host PASS incl 3 asserts; census 2e32 fmt/args
exact; shim 94 errors = HEAD zero new. Phone
unproven; judge csfillnc nocopy>0 err/disc
same-or-better on later Hamza-asked test else
undo 455 exactly. No IPA built/sent, no push.
