# phase265 local - GetFileSize file-size-high out bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,624,575,944B (~91.62GB/100GB) checked,
under limit, nothing deleted. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched. Tasked
as phase264; parallel phase264 (92d9b13, CreateThread) was
staged in the same files at start, so this waited for its
commit and renumbered to phase265 on top, no sweep/collision.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-264 bounds kept
exactly; phase120 stays undone. GetFileSize with a NULL
or readable lpFileSizeHigh, bad handle
(INVALID_FILE_SIZE/6) and size failure
(INVALID_FILE_SIZE/87) are exact prior.

Proven mismatch from code: ac4_k32_GetFileSize wrote the
high size only `if(guest_ok(c,highp,4))`, then returned
the low size with ERROR_SUCCESS even when a non-NULL
lpFileSizeHigh did not fit guest memory, so the caller
never got the high size it asked for - the same
optional-out pattern phases263/264 fixed in
ReleaseSemaphore/CreateThread.

Fix: ac4_metal_file_size_high_ok in metal_backend.h
(inlined in kernel32); non-NULL unreadable lpFileSizeHigh
now INVALID_FILE_SIZE/ERROR_INVALID_PARAMETER(87),
nothing written, checked after the bad-handle and
size-failure paths so their errors stay exact.

Host: metal_backend_test PASS incl 5 phase265 asserts
(NULL/readable/unreadable combinations), kernel32.c
syntax-only rc0 (gnu11). Phone FPS/blocks NOT proven,
occurrence in 1.18/1.19 unproven, no IPA until sure it
works / Hamza named test.
