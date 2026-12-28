# phase333 local - freeaddrinfo initialisation bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,682,648,076 B (~91.68GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-332 bounds kept
exactly; phase120 stays undone. freeaddrinfo while
Winsock is initialised keeps prior flow (void return,
last-error untouched).

Proven mismatch from code: freeaddrinfo never called
wsa_ready, unlike getaddrinfo (phase326) and the other
socket ops, so before any successful WSAStartup (or
after the last WSACleanup) it silently succeeded with a
stale last-error, although the documented error then is
WSANOTINITIALISED(10093) via WSAGetLastError.

Fix: ac4_metal_freeaddrinfo_ready_ok in
metal_backend.h (inlined in bootshims as the existing
wsa_ready check); uninitialised now sets 10093, void
return kept, initialised exact prior.

Host: metal_backend_test PASS incl 5 phase333 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase333, same local-only pattern. Tasked as phase332;
parallel phase332 ee13d29 landed first, renumbered,
none of its work swept. Not blocked, no plain-words
ask needed.
