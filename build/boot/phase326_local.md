# phase326 local - getaddrinfo initialisation bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,787,766,200 B (~91.79GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as phase325; a parallel phase325
(WSACreateEvent initialisation, 2a59319) landed during
inspection in the same files, so waited for its commit
and renumbered this to phase326, none of its work swept.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-325 bounds kept
exactly; phase120 stays undone. getaddrinfo while
Winsock is initialised keeps prior flow (pointer checks
phases312-315 and node/service phase322 unchanged).

Proven mismatch from code: getaddrinfo never called
wsa_ready, unlike gethostbyname and the other socket
ops, so before any successful WSAStartup (or after the
last WSACleanup) it wrote *res, allocated and returned
a loopback success (or 11001), although the documented
error then is WSANOTINITIALISED(10093).

Fix: ac4_metal_getaddrinfo_ready_ok in metal_backend.h
(inlined in bootshims as the existing wsa_ready check,
after the pointer checks so their precedence is kept);
uninitialised now fails 10093/WSANOTINITIALISED before
any write/alloc.

Host: metal_backend_test PASS incl 5 phase326 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase326, same local-only pattern. Not blocked, no
plain-words ask needed.
