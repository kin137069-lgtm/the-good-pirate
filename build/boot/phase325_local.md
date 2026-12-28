# phase325 local - WSACreateEvent initialisation bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,787,368,945 B (~91.79GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked next after phase323; parallel phase324
(closesocket initialisation, 004ee00) had already landed,
so renumbered this to phase325, none of its work swept.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-324 bounds kept
exactly; phase120 stays undone. WSACreateEvent while
Winsock is initialised keeps prior flow (event issued
offline).

Proven mismatch from code: WSACreateEvent never called
wsa_ready, unlike socket/closesocket and the other socket
ops, so before any successful WSAStartup (or after the
last WSACleanup) it still issued an event handle and
returned success, although the documented error then is
WSANOTINITIALISED(10093) with WSA_INVALID_EVENT.

Fix: ac4_metal_wsa_create_event_ready_ok in
metal_backend.h (inlined in bootshims as the existing
wsa_ready check); uninitialised now fails
WSA_INVALID_EVENT(0)/WSANOTINITIALISED before any event
is issued.

Host: metal_backend_test PASS incl 5 phase325 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase325, same local-only pattern. Not blocked, no
plain-words ask needed.
