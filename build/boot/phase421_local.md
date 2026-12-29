# phase421 - keep passes, speed them: strip ranges stack-first, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed, NO further IPA until
sure it works or Hamza explicitly asks again. No pass
removed/merged/skipped. Parallel phase422 (4cade14,
CS UAV Res+owner no-copy) was uncommitted in tree
mid-work, waited ~9min for it to land, none swept;
this phase keeps its 421 number on top of 422.
Storage 93,161,315,899 bytes (~93.16GB/100GB),
nothing deleted, dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched,
derived local, no push.

Evidence (code): phase420 ranges IB contents in
place, but a strip-cut draw still heap-allocated +
zero-filled ranges.resize(2*(indices/2+2)) uint32
(about 4 bytes/index, up to ~4MB at the 1M strip
cap) although only nr (start,count) pairs are ever
read by the split-draw loop. The range helpers
write only the first max_ranges runs and return the
total nr, so a small stack fill is exact whenever
nr fits.

Fix: fill a 64-range stack buffer first (one scan,
no heap); nr<=64 encodes from stack, nr>64 heap-
allocates exactly 2*nr and refills (second scan
only in that case). Identical ranges/nr/splits/
strip_cut census, 16-bit and 32-bit. Counter
striprng stack/heap census part2d next to stripnc,
106->108 args on phase422 base (2c91/2d108/2e8).
Phase229/368-420+422 guarded, zero-counter undos
(391) stay undone, present/swap logging kept.

Host metal_backend_test PASS incl 12 phase421
asserts (fit boundary 0/64/65, truncated stack
fill = full-fill prefix, exact refill = full fill,
16-bit and 32-bit); apple.mm shim syntax 94 errors
= HEAD 4cade14, zero new. Encode CPU only, phone
unproven; judge striprng stack+heap = stripnc with
stack dominant and err/disc same-or-better on a
later test Hamza asks for, else undo phase421
exactly. No IPA built/packaged/uploaded/sent.
