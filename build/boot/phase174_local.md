# phase174 local - HeapSetInformation guest bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90000739608B (~90.00GB/100GB)
measured, under limit, nothing deleted. Latest was
phase173 3d5c77d. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch (set twin of phase173):
HeapSetInformation returned TRUE for every
class/buffer/length without reading the buffer, so a
NULL/short/truncated compatibility buffer, a bad
compatibility value, or a bad class was success.

Fix: ac4_metal_heap_set_ok in metal_backend.h
(inlined via guest_ok in kernel32). Class 0 needs
the 4-byte buffer to fit guest, declared length
>= 4, value 0..2; class 1 (termination on
corruption) takes no buffer. Bad cases fail
ERROR_INVALID_PARAMETER. Normal documented calls
exact prior (LFH accepted, arena unchanged),
guarded systems untouched, phases 121-173 kept,
phase120 stays undone.

Host: metal_backend_test PASS incl phase174 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
