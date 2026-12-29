# phase479 - HARDER sampler/state-cache/compile/archive locals
Hamza harder/full; 1.22/122 sent, NO IPA here.
No pass removed/merged/skipped. Storage
~93.76GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: aniso word x2 in note_sampler; state_cache[key] hash lookup x2 per cached depth/sampler create (scan+push); depth read/write mask words x2 in side loop; sampler lodMinClamp ObjC readback; compile_msl G.device/entry.c_str x4/functionNames array x2; archive x2 per add, defaultManager x3 per serialize.
Fix: locals/bucket-ref/array once,
identical Cmd words/hs/bytes/order,
verdicts and counters (new counter aside).
Bucket ref held across make_* only: neither
inserts into state_cache, no rehash path.
Counter statearchnc census part2e 78->80;
fmt %llu count == arg casts verified.
Phase229/368-478 guarded, zero undos undone.
Host PASS incl 3 asserts; shim 103 errors
= baseline count, zero new error types.
Phone unproven; judge statearchnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 479 exactly. No IPA/push.
