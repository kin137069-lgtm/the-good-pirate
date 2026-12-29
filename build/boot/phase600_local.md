# phase600 - HARDER progress small-file snprintf+fwrite
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.82GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: bake sidecar (every 32), shader-build progress (every 512-batch + final) and whole-game progress (every 64 textures) each constructed std::ofstream with chained << formatting/locale machinery for one short line -> snprintf identical bytes (hex ident lowercase, same fields/newline) + one fopen/fwrite/fclose, same tmp+rename order.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter progwritehotnc census part2h 112->114;
fmt %llu count == arg casts verified.
Phase229/368-599 guarded, zero undos undone.
Host PASS incl asserts.
Phone unproven; judge progwritehotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 600 exactly. No IPA/push.
