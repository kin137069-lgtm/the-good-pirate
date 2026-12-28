# phase284 local - accept addrlen out bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,703,216,908 B (~91.70GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as phase283; a parallel phase283
(e2c93ae, getpeername) was editing the same files at
start, so this waited for its commit and renumbered to
phase284, no collision/sweep.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-283 bounds kept
exactly; phase120 stays undone. accept with NULL or
readable addrlen keeps prior offline flow
(WSANOTINITIALISED before startup, else WSAENETDOWN
10050 / SOCKET_ERROR).

Proven mismatch from code: accept(s,addr,addrlen) was
generic WSA_FAIL at WS2_32 ordinal1, arg2 addrlen never
checked; non-NULL unreadable addrlen still returned
WSAENETDOWN, caller garbage as accepted-address length -
same optional-out pattern phases263-283 fixed.

Fix: ac4_metal_accept_len_ok in metal_backend.h
(inlined in bootshims); non-NULL unreadable arg2 now
fails WSAEFAULT(10014)/SOCKET_ERROR, nothing written.

Host: metal_backend_test PASS incl 5 phase284 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
