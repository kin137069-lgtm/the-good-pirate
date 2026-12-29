# phase588 - HARDER ctx set-vertex-buffers/render-targets/render-targets-uavs Cmd vector reserve hot locals
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.82GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: set_vertex_buffers push_back strides+offsets 2n words with vector realloc growth, set_render_targets pad+Dsv hs realloc, set_render_targets_uavs 9+nuav hs push_back realloc -> reserve exact final size once per call, identical hs/words/order.
Fix: local refs/reserves once per fn, identical
verdicts/bytes/order/counters (new aside).
Counter cmdreservehotnc census part2h 88->90;
fmt %llu count == arg casts verified (90).
Phase229/368-587 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge cmdreservehotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 588 exactly. No IPA/push.
