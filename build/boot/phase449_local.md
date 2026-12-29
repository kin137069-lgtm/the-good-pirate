# phase449 - HARDER clear/res key cache, local only
Hamza harder/full; 1.22 sent, NO IPA here. No pass
removed/merged/skipped. Storage ~93.55GB/100GB,
dirty build_fast + untracked untouched, no push.
Evidence: clear_key_of/res_key re-found Res per call
(clear in-pass RTV scan, flush view scan over all
G.res, hazard/release, attach fallback).
Fix: direct-mapped 512 cache handle+res_gen ->
key+res+has_res; subset/resource immutable in Res,
replace/release bump res_gen (sole sites), identical
key/res, clear_key census replayed. Counter
clrkeycache part2e 18->20. Phase229/368-448 guarded.
Host PASS incl 4 asserts; census 2c91/2d150/2e20;
shim 94 = HEAD. Phone unproven; judge hits>>miss
err/disc same-or-better later Hamza test else undo.
