# phase618 - HARDER shader thread-group sscanf fast parse
Hamza harder/full; NO IPA here.
No pass removed/merged/skipped. Storage
~93.78GB/100GB, nothing deleted, dirty
build_fast + untracked untouched, no push.
Evidence: load_shader_function ran libc sscanf per MSL source with a dcl_thread_group comment (every CS shader of 14194) -> header digit parse with identical sscanf verdicts (literal head, whitespace, sign, exact commas, conversions count), same tg kept/rejected.
Fix: identical verdicts/bytes/order/counters
(new aside).
Counter tgparsehotnc census part2i 76->78;
fmt %llu count == arg casts verified.
Phase229/368-617 guarded, zero undos undone.
Host PASS incl 3 asserts.
Phone unproven; judge tgparsehotnc nocopy>0
err/disc same-or-better on later Hamza-asked
test else undo 618 exactly. No IPA/push.
