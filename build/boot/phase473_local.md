# phase473 - HARDER release slot-sweep locals
Hamza harder/full; 1.22/122 sent, NO IPA here.
No pass removed/merged/skipped. Storage
~93.75GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: release r truthiness/kind/tex
re-reads, tex_resident_bytes 2x, r->tex cast
per store-track kind; per-ctx sweeps do
shared_ptr == against r for cb/vb/sampler/
srv/uav/rt slots (~700 slots/ctx) and
cb/vb slot .h/.res indexed 3x per slot.
Fix: rraw/tex/resident locals, cb/vb refs,
raw-pointer compares (shared_ptr == is
stored-pointer ==, null guarded identical).
Counter releasenc census part2e 66->68.
Phase229/368-472 guarded, zero undos undone.
Host PASS incl 3 asserts; census 2e68 fmt/args
exact; shim zero new vs 89-error baseline.
Phone unproven; judge releasenc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 473 exactly. No IPA/push.
