# phase287 local - WSARecvFrom flags out bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,704,153,384 B (~91.70GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked next after phase285; parallel phase286
(b552260, WSARecvFrom fromlen) had already landed, so
this is phase287, no collision/sweep.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-286 bounds kept
exactly; phase120 stays undone. WSARecvFrom with NULL or
readable lpFlags keeps prior offline flow
(bytes-recvd zero, WSANOTINITIALISED before startup,
else WSAENETDOWN 10050 / SOCKET_ERROR).

Proven mismatch from code: WSARecvFrom(s,bufs,count,
bytesRecvd,lpFlags,lpFrom,lpFromlen,...) bounded arg3
in phase279 and arg6 in phase286 but arg4 lpFlags
(in/out) was never checked; non-NULL unreadable lpFlags
still returned WSAENETDOWN, caller garbage as receive
flags - same optional-out pattern phases263-286 fixed.

Fix: ac4_metal_wsa_recvfrom_flags_ok in metal_backend.h
(inlined in bootshims); non-NULL unreadable arg4 now
fails WSAEFAULT(10014)/SOCKET_ERROR before any write,
nothing written.

Host: metal_backend_test PASS incl 5 phase287 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
