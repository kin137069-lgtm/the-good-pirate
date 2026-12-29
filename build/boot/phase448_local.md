# phase448 - HARDER pass-begin batch, local only
Hamza harder/full; 1.22 sent, NO IPA here. No pass
removed/merged/skipped. Storage ~93.55GB/100GB,
dirty build_fast + untracked untouched, no push.
Evidence: per pass up to 5 dc set counts (color/
stencil/depth DontCare+blacklists) + clear_key_of
find per RTV + clear_key_of(dsv)/clear_dsv.find x2.
Fix: dc verdict direct-mapped cache by sig, gen
bumped on every learn mutation (sole site learn
block + streak clears), identical verdicts; DSV
key+find once; RTV/DSV key from held rt_res slot
when handle matches, clear_key census replayed
(slot path; non-slot 2nd DSV census dropped).
Counter dcvnc part2e 16->18. Phase229/356/368-447
guarded, zero undos stay undone.
Host PASS incl 5 asserts; census 2c91/2d150/2e18;
shim 94 = HEAD. Phone unproven; judge dcvnc hits
>>miss err/disc same-or-better on later Hamza test
else undo 448 exactly.
