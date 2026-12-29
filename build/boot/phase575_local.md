# phase575 - HARDER create-tex1d/3d + state/view/shader/layout remaining hot locals
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.81GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: ac4_metal_create_texture1d/create_texture3d/create_state/view_mtl_format/create_shader/create_input_layout(_elems)/create_view per create G.* x27 re-walks -> local g575 ref once per fn, handler/lambda excluded where present, order unchanged.
Fix: local refs once per fn, identical
verdicts/bytes/order/counters (new aside).
Counter tex13dstatehotnc census part2g 132->134;
fmt %llu count == arg casts verified.
Phase229/368-574 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge tex13dstatehotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 575 exactly. No IPA/push.
