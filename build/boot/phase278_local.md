# phase278 local - WSASendTo bytes-sent out bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,664,814,500B (~91.66GB/100GB) checked under limit,
nothing deleted. Dirty tools/build_fast.sh + untracked
join tools/phase101_budget.py untouched. Tasked as
phase277; a parallel phase277 (eebf1f5,
WSAGetOverlappedResult) was editing the same files at
start, so this waited for its commit and renumbered to
phase278, no collision/sweep.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-277 bounds kept
exactly; phase120 stays undone. WSASendTo with a NULL or
readable lpNumberOfBytesSent keeps the prior offline
flow (0 written when readable, then WSAENETDOWN 10050 /
SOCKET_ERROR, or the not-ready SOCKET_ERROR).

Proven mismatch from code: the shim signature is
(s,lpBuffers,dwBufferCount,lpNumberOfBytesSent,dwFlags,
lpTo,iToLen,lpOverlapped,lpCompletionRoutine) but it
wrote the bytes-sent zero to arg4 (the dwFlags input
value, silently skipped for normal flag values) and
never wrote arg3 lpNumberOfBytesSent at all, so the
caller read its own garbage as bytes sent - the same
arg-order bug phase277 fixed in WSAGetOverlappedResult;
a non-NULL unreadable arg3 was likewise skipped.

Fix: ac4_metal_wsa_sendto_bytes_ok in metal_backend.h
(inlined in bootshims); bytes-sent zero now goes to
arg3, and a non-NULL unreadable arg3 now fails
WSAEFAULT(10014)/SOCKET_ERROR, nothing written.

Host: metal_backend_test PASS incl 5 phase278 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
