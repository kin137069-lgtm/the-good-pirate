# phase280 local - WSAIoctl bytes-returned out bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage ~91.70GB/100GB checked under limit,
nothing deleted. Dirty tools/build_fast.sh + untracked
join tools/phase101_budget.py untouched. Tasked as
phase279; a parallel phase279 (9547086, WSARecvFrom) was
editing the same files at start, so this waited for its
commit and renumbered to phase280, no collision/sweep.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-279 bounds kept
exactly; phase120 stays undone. WSAIoctl with a NULL or
readable lpcbBytesReturned keeps the prior offline flow
(0 written when readable and ready, then WSAENETDOWN
10050 / SOCKET_ERROR, or the not-ready SOCKET_ERROR
before any write).

Proven mismatch from code: the shim signature is
(s,dwIoControlCode,lpvInBuffer,cbInBuffer,lpvOutBuffer,
cbOutBuffer,lpcbBytesReturned,lpOverlapped,
lpCompletionRoutine) but a non-NULL unreadable arg6
lpcbBytesReturned was silently skipped by the gok guard
and WSAENETDOWN(10050) still returned, so the caller
read its own garbage as bytes returned - the same
optional-out pattern phases263-279 fixed.

Fix: ac4_metal_wsa_ioctl_bytes_ok in metal_backend.h
(inlined in bootshims); a non-NULL unreadable arg6 now
fails WSAEFAULT(10014)/SOCKET_ERROR, nothing written.

Host: metal_backend_test PASS incl 5 phase280 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
