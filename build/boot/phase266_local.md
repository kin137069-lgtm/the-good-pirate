# phase266 local - SetFilePointer file-pointer-high in/out bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,624,861,237B (~91.62GB/100GB) checked
first, under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked next after phase264; parallel phase265
(7aa4ef4, GetFileSize) had already landed, so this is
phase266 on top, no sweep/collision.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-265 bounds kept
exactly; phase120 stays undone. SetFilePointer with a NULL
or readable lpDistanceToMoveHigh, bad handle
(INVALID_SET_FILE_POINTER/6), dir handle (5) and bad move
method (87) are exact prior.

Proven mismatch from code: ac4_k32_SetFilePointer read the
input high dword only `if(guest_ok(c,highp,4))` and wrote
the resulting high position only under the same check, so
a non-NULL lpDistanceToMoveHigh that did not fit guest
memory was silently ignored on both sides - the seek ran
with the low dword only, to the wrong offset, and still
returned ERROR_SUCCESS. Same optional in/out pattern
phase265 fixed in GetFileSize, except here the operation
itself went to the wrong place.

Fix: ac4_metal_file_pointer_high_ok in metal_backend.h
(inlined in kernel32); non-NULL unreadable
lpDistanceToMoveHigh now
INVALID_SET_FILE_POINTER/ERROR_INVALID_PARAMETER(87)
before any seek, checked after the bad-handle, dir and
bad-method paths so their errors stay exact.

Host: metal_backend_test PASS incl 5 phase266 asserts
(NULL/readable/unreadable combinations), kernel32.c
syntax-only rc0 (gnu11). Phone FPS/blocks NOT proven,
occurrence in 1.18/1.19 unproven, no IPA until sure it
works / Hamza named test.
