# phase480 - HARDER init/background/command-list locals
Hamza harder/full; 1.22/122 sent, NO IPA here.
No pass removed/merged/skipped. Storage
~93.76GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: cfg max_live/cb_ring re-reads in init; G.device x12 across queue/ring/placeholders/archive/log; placeholder_buf + ring_seg_bytes readbacks; defaultManager x3 + archive_bytes x3; background ternary x3; finish deferred x2 + G.stats x6; execute extra shared_ptr copy cmds=cmds474 + G.stats x6 in replay loop.
Fix: locals/stats-ref once, cmds474 direct,
identical Cmd words/hs/bytes/order,
verdicts and counters (new counter aside).
Counter initcmdnc census part2e 80->82;
fmt %llu count == arg casts verified.
Phase229/368-479 guarded, zero undos undone.
Host PASS incl 3 asserts; shim 103 errors
= baseline count, zero new.
Phone unproven; judge initcmdnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 480 exactly. No IPA/push.
