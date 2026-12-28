# phase263 local - ReleaseSemaphore previous-count out bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,623,789,408B (~91.62GB/100GB) checked,
under limit, nothing deleted. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched. Tasked
as phase262; parallel phase262 (18042c2,
GetExitCodeThread) was staged in the same files at start,
so this waited for its commit and renumbered to phase263
on top, no sweep/collision.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-262 bounds kept
exactly; phase120 stays undone. ReleaseSemaphore with a
NULL or readable lpPreviousCount, bad handle (FALSE/6),
bad count (FALSE/87) and over-maximum (FALSE/298) are
exact prior.

Proven mismatch from code: ac4_k32_ReleaseSemaphore wrote
the previous count only `if(guest_ok(c,prevp,4))`, then
released and returned TRUE even when a non-NULL
lpPreviousCount did not fit guest memory, so the caller
never got the previous count it asked for - the same
optional-out pattern phase180 fixed in Get/SetFileTime.

Fix: ac4_metal_semaphore_prev_ok in metal_backend.h
(inlined in kernel32); non-NULL unreadable previous-count
out now FALSE/ERROR_INVALID_PARAMETER(87) before any
release, count unchanged, checked after the phase237
count bounds so their errors stay exact.

Host: metal_backend_test PASS incl 5 phase263 asserts
(NULL/readable/unreadable combinations), kernel32.c
syntax-only rc0 (gnu11). Phone FPS/blocks NOT proven,
occurrence in 1.18/1.19 unproven, no IPA until sure it
works / Hamza named test.
