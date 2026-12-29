# phase529 - HARDER any-clear verdict cache + eff empty-count skip
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.78GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: any_clear_for_res linearly scanned
BOTH pending-clear maps per bound slot (draw
scan up to 192 slots; dispatch/flush twins),
same res repeated; clear_gen bumps at every
clear-map insert/erase (phase390 audit), so
(res,clear_gen) proves identical verdict.
Fix: direct-mapped 128-entry verdict cache,
miss = exact prior double scan + refill;
eff_has_pending_clear skips count() on empty
map (exactly 0; completeness find unchanged).
Counter anyclrnc census part2f 110->112;
fmt %llu count == arg casts verified (112).
Phase229/368-528 guarded, zero undos undone.
Host PASS incl 7 asserts.
Phone unproven; judge anyclrnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 529 exactly. No IPA/push.
