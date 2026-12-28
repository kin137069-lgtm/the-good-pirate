# phase282 local - getsockname namelen out bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,702,709,766 B (~91.70GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as phase281; a parallel phase281
(149dfb6, getsockopt) was editing the same files at
start, so this waited for its commit and renumbered to
phase282, no collision/sweep.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-281 bounds kept
exactly; phase120 stays undone. getsockname with NULL or
readable namelen keeps prior offline flow
(WSANOTINITIALISED before startup, else WSAENETDOWN
10050 / SOCKET_ERROR), both WS2_32 ordinal6 and
WSOCK32 ordinal5 entry points.

Proven mismatch from code: getsockname(s,name,namelen)
was generic WSA_FAIL at both entry points, arg2 namelen
never checked; non-NULL unreadable namelen still
returned WSAENETDOWN, caller garbage as name length -
same optional-out pattern phases263-281 fixed.

Fix: ac4_metal_getsockname_len_ok in metal_backend.h
(inlined in bootshims, both entry points); non-NULL
unreadable arg2 now fails WSAEFAULT(10014)/SOCKET_ERROR,
nothing written.

Host: metal_backend_test PASS incl 5 phase282 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
