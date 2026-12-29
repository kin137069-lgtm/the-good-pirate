# phase595 - HARDER shader-meta publish insert-or-assign/move + find-only restore
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.82GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: function_for_fnv published 13 meta maps via operator[] (default-construct + copy, incl 6 slot-vector copies from a local Res dead after return) and restore_shader_meta used operator[] on 9 maps (inserting defaults/growing maps on missing fnv) plus count+operator[] double hash on count_by_fnv -> insert_or_assign everywhere (overwrite kept), slot vectors moved in function_for_fnv, copied in ensure_shader_fn where r lives, find-only restore returning identical defaults without insertion.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter shmetapubhotnc census part2h 102->104;
fmt %llu count == arg casts verified (104).
Phase229/368-594 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge shmetapubhotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 595 exactly. No IPA/push.
