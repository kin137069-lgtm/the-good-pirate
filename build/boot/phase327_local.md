# phase327 local - getnameinfo initialisation bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,788,123,077 B (~91.79GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as next after phase325; parallel
phase326 (getaddrinfo initialisation, c5dcb1a) had already
landed, so this is phase327, none of its work swept.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-326 bounds kept
exactly; phase120 stays undone. getnameinfo while
Winsock is initialised keeps prior flow (pointer/span/
flags checks phases316-321 unchanged).

Proven mismatch from code: getnameinfo never called
wsa_ready, unlike getaddrinfo (phase326), gethostbyname
and the other socket ops, so before any successful
WSAStartup (or after the last WSACleanup) it cleared/
wrote host/serv and returned success 0 (or 11001),
although the documented error then is
WSANOTINITIALISED(10093).

Fix: ac4_metal_getnameinfo_ready_ok in metal_backend.h
(inlined in bootshims as the existing wsa_ready check,
after the pointer checks so their precedence is kept);
uninitialised now fails 10093/WSANOTINITIALISED before
any write.

Host: metal_backend_test PASS incl 5 phase327 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase327, same local-only pattern. Not blocked, no
plain-words ask needed.
