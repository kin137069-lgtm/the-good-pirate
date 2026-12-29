# phase472 - HARDER shader/layout/state create locals
Hamza harder/full; 1.22/122 sent, NO IPA here.
No pass removed/merged/skipped. Storage
~93.75GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: create_shader cached->second 2x;
layout elems data/size, per-elem e.slot 4x,
slot_class 3x, step_rate 3x, layout_step_max
read/write per inst elem; create_state
words data/size 2x each, blend re-read.
Fix: fn/elems/slot/sclass/step/step_max/
words/blend locals once, identical layout,
state, census verdicts and order.
Counter statecrenc census part2e 64->66.
Phase229/368-471 guarded, zero undos undone.
Host PASS incl 3 asserts; census 2e66 fmt/args
exact; shim zero new vs 89-error baseline.
Phone unproven; judge statecrenc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 472 exactly. No IPA/push.
