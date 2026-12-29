# phase420 - keep passes, speed them: strip-cut no-copy, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Tasked
as phase419; parallel phase419 (21648f0, SRV
Res+owner no-copy) was uncommitted in tree during
inspection, waited for it to land and renumbered
to 420, none of its work swept.
Storage checked 2026-12-29 (see PLAN entry),
nothing deleted, dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched,
derived local, no push.

Evidence (code): a strip draw with a real cut index
(phase105 has_cut from the cached span pass) still
allocated a uint32 vector of the whole index run and
widening-copied every index into it on every such
draw, although ac4_metal_strip_ranges only reads
idx (header: runs of non-cut, min_count, truncation)
and the 32-bit copy was byte-identical to the IB
contents already in hand. Clean strips already cost
no copy (round14); only the cut path paid alloc+copy.

Fix: range the IB contents in place. 32-bit calls
ac4_metal_strip_ranges directly on src; 16-bit calls
new ac4_metal_strip_ranges16 (identical algorithm,
cut 0xffff) on src. Same ranges vector, same nr,
same strip_cut_draws/splits census, same split
draws; src reads are the exact prior element reads
(same pointer arithmetic/alignment as the copy loop
and span pass). Counter stripnc draws/indices
census part2d next to srvresnc, 102->104 args.
Phase229/356/360/361/363-366/368-419 +
menu/sound/control/all14194/wholegame/save/640x360
guarded; zero-counter undos (391: 357/358/359/362/
367) stay undone, present-source/swap-write
logging kept.

Host metal_backend_test PASS incl 11 phase420
asserts (cc test+metal_backend.c+metal_format.c;
16-bit ranges asserted equal to widened 32-bit form
incl min_count 2/3, max_ranges truncation, empty,
all-cut, trailing cut); census 2c91/2d104/2e8
format/args exact; apple.mm shim syntax 94 errors
= HEAD 21648f0 under clang++-23 -D__APPLE__
-Itools/metal-shim -fblocks -ferror-limit=0, zero
in new code. Encode CPU only, phone unproven;
judge stripnc draws/indices >0 with err/disc
same-or-better on a later test Hamza asks for,
else undo phase420 exactly. No IPA built/
packaged/uploaded/sent, nothing pushed.
