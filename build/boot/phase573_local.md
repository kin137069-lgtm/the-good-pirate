# phase573 - HARDER shader compile/load + pipeline evict + archive remaining hot locals
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.81GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: compile_msl/load_shader_function/evict_pipelines_to/evict_pipelines/archive_add_render/archive_add_compute/archive_serialize per compile/evict/archive G.* x28 re-walks -> local g573 ref once per fn, no handler/lambda capture, order unchanged.
Fix: local refs once per fn, identical
verdicts/bytes/order/counters (new aside).
Counter pipearchivehotnc census part2g 128->130;
fmt %llu count == arg casts verified.
Phase229/368-572 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge pipearchivehotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 573 exactly. No IPA/push.
