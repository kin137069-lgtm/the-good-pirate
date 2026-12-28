# phase324 local - closesocket initialisation bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,787,072,672 B (~91.79GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as phase323; a parallel phase323
(WSAStartup version, 1a6ebbb) landed during inspection,
so renumbered this to phase324, none of its work swept.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-323 bounds kept
exactly; phase120 stays undone. closesocket while
Winsock is initialised keeps prior flow (WSAENOTSOCK,
no socket ever created offline).

Proven mismatch from code: closesocket (WS2_32
ordinal3) never called wsa_ready, unlike socket and
the other socket ops, so before any successful
WSAStartup (or after the last WSACleanup) it returned
WSAENOTSOCK(10038) although the documented error then
is WSANOTINITIALISED(10093).

Fix: ac4_metal_closesocket_ready_ok in metal_backend.h
(inlined in bootshims as the existing wsa_ready check);
uninitialised now fails SOCKET_ERROR/WSANOTINITIALISED
before the WSAENOTSOCK path.

Host: metal_backend_test PASS incl 5 phase324 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase324, same local-only pattern. Not blocked, no
plain-words ask needed.
