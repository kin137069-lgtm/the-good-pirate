# phase592 - HARDER state-cache entry move + whole-game wg-cache insert-or-assign move
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.82GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: cached_depth/sampler_state copied StateCacheEnt (incl words vector) into bucket via push_back(e) after e.words=w; wg cache copied WgTex via operator[]+assign per built texture -> push_back(std::move(e)) + insert_or_assign(move), identical entries/order.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter statemvhotnc census part2h 96->98;
fmt %llu count == arg casts verified (98).
Phase229/368-591 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge statemvhotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 592 exactly. No IPA/push.
