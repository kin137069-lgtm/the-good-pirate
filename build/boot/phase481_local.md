# phase481 - HARDER clear/flush-pending locals
Hamza harder/full; 1.22/122 sent, NO IPA here.
No pass removed/merged/skipped. Storage
~93.76GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: rgba[0..2] re-reads across red/white/blue/black census + pending store; ct.pixelFormat x3 (depth/ASTC/log); swapchain_h x2; pass_nrtv/G.renc re-reads in in-pass scan + action; clear-key r->kind/resource x2 in both key paths; flush hs[i] x3 per handle and rv.second shared_ptr field walks per view scan.
Fix: locals/stats-ref/raw Res* once,
identical Cmd words/hs/bytes/order,
verdicts and counters (new counter aside).
Counter clearflushnc census part2e 82->84;
fmt %llu count == arg casts verified.
Phase229/368-480 guarded, zero undos undone.
Host PASS incl 3 asserts; shim 103 errors
= baseline count, zero new.
Phone unproven; judge clearflushnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 481 exactly. No IPA/push.
