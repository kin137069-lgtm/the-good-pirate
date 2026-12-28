# phase330 local - WSAWaitForMultipleEvents initialisation bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,723,728,564 B (~91.72GB/100GB)
checked first under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-329 bounds kept
exactly; phase120 stays undone. WSAWaitForMultipleEvents
while Winsock is initialised keeps prior flow (valid event
array waits capped then WAIT_TIMEOUT, bad array/handle
WSAEINVAL).

Proven mismatch from code: WSAWaitForMultipleEvents never
called wsa_ready, unlike WSACreateEvent (phase325),
WSACloseEvent (phase328), WSAResetEvent (phase329) and
the other socket ops, so before any successful WSAStartup
(or after the last WSACleanup) it still validated the
event array and returned WAIT_TIMEOUT(258) after sleeping
(or WSAEINVAL for a bad array/handle), although the
documented error then is WSANOTINITIALISED(10093) with
WSA_WAIT_FAILED.

Fix: ac4_metal_wsa_wait_events_ready_ok in
metal_backend.h (inlined in bootshims as the existing
wsa_ready check); uninitialised now fails
WSA_WAIT_FAILED/10093/WSANOTINITIALISED without waiting.

Host: metal_backend_test PASS incl 5 phase330 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase330, same local-only pattern. Not blocked, no
plain-words ask needed.
