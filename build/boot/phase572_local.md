# phase572 - HARDER depth/sampler state make+cache remaining hot locals
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.81GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: make_depth_state/make_sampler_state/note_sampler_create/cached_depth_state/cached_sampler_state per state create G.* x7 re-walks -> local g572 ref once per fn, no handler/lambda capture, order unchanged.
Fix: local refs once per fn, identical
verdicts/bytes/order/counters (new aside).
Counter statecachehotnc census part2g 126->128;
fmt %llu count == arg casts verified.
Phase229/368-571 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge statecachehotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 572 exactly. No IPA/push.
