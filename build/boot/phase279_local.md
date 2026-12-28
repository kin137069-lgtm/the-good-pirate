# phase279 local - WSARecvFrom bytes-recvd out bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,701,723,799B (~91.70GB/100GB) checked
under limit, nothing deleted. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched. Tasked
next after phase277; parallel phase278 (951e0fe, WSASendTo)
had already landed, so this is phase279, no collision.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-278 bounds kept
exactly; phase120 stays undone. WSARecvFrom with a NULL or
readable lpNumberOfBytesRecvd keeps the prior offline flow
(0 written when readable, then WSAENETDOWN 10050 /
SOCKET_ERROR, or the not-ready SOCKET_ERROR), lpFlags now
untouched instead of clobbered with zero.

Proven mismatch from code: the shim signature is
(s,lpBuffers,dwBufferCount,lpNumberOfBytesRecvd,lpFlags,
lpFrom,lpFromlen,lpOverlapped,lpCompletionRoutine) but it
wrote the bytes-recvd zero to arg4 (lpFlags, an in/out
flags word) and never wrote arg3 lpNumberOfBytesRecvd at
all, so the caller read its own garbage as bytes received
and lost its flags - the same arg-order bug phases277/278
fixed in WSAGetOverlappedResult/WSASendTo; a non-NULL
unreadable arg3 was likewise skipped.

Fix: ac4_metal_wsa_recvfrom_bytes_ok in metal_backend.h
(inlined in bootshims); bytes-recvd zero now goes to arg3,
and a non-NULL unreadable arg3 now fails
WSAEFAULT(10014)/SOCKET_ERROR, nothing written.

Host: metal_backend_test PASS incl 5 phase279 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
