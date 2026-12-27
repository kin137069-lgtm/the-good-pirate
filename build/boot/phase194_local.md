# phase194 local - realloc BSTR bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90111296528B (~90.11GB/100GB)
measured first, under limit, nothing deleted. Latest
was phase193 fdf6d85. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch: SysReAllocStringLen returned TRUE
doing nothing, so *pbstr kept the old (possibly NULL
or shorter) BSTR while the guest believed it now
held cch chars and could write past it.

Fix: ac4_metal_realloc_bstr_ok in metal_backend.h
(inlined in bootshims); really allocate 4+(cch+1)*2,
copy psz (NULL = zeroes), publish new BSTR, free old
block after the copy (psz may alias *pbstr). Success
needs out pointer fitting guest, source span fitting
when present and read, size fitting guest in 64-bit
(phase140 model), and the alloc; else FALSE with
*pbstr unchanged. Guarded systems untouched, phases
121-193 kept, phase120 undone.

Host: metal_backend_test PASS incl phase194 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
