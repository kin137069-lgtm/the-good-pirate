# phase286 local - WSARecvFrom fromlen out bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,703,559,622 B (~91.70GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as phase285; a parallel phase285
(ff242d2, recvfrom fromlen) was editing the same files
at start, so this waited for its commit and renumbered
to phase286, no collision/sweep. (PLAN/README entries
for phase285 added here; ff242d2 omitted them.)

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-285 bounds kept
exactly; phase120 stays undone. WSARecvFrom with NULL
or readable lpFromlen keeps prior offline flow
(bytes-recvd zero, WSANOTINITIALISED before startup,
else WSAENETDOWN 10050 / SOCKET_ERROR).

Proven mismatch from code: WSARecvFrom(s,bufs,count,
bytesRecvd,flags,lpFrom,lpFromlen,...) bounded arg3 in
phase279 but arg6 lpFromlen was never checked; non-NULL
unreadable lpFromlen still returned WSAENETDOWN, caller
garbage as sender-address length - same optional-out
pattern phases263-285 fixed.

Fix: ac4_metal_wsa_recvfrom_fromlen_ok in
metal_backend.h (inlined in bootshims); non-NULL
unreadable arg6 now fails WSAEFAULT(10014)/SOCKET_ERROR
before any write, nothing written.

Host: metal_backend_test PASS incl 5 phase286 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
