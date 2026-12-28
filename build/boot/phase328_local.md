# phase328 local - WSACloseEvent initialisation bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,788,443,186 B (~91.79GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as phase327; a parallel phase327
(getnameinfo initialisation, 052a562) landed during the
run in the same files with the identical getnameinfo
bound, so waited for its commit and renumbered this to
phase328. That commit also swept in the duplicate
ac4_metal_getnameinfo_ready_ok definition and duplicate
phase327 asserts from the concurrent identical edits
(redefinition broke compilation); this phase removes
that duplicate exactly, no behaviour change, and sweeps
none of the parallel work otherwise.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-327 bounds kept
exactly; phase120 stays undone. WSACloseEvent while
Winsock is initialised keeps prior flow (live event
closes TRUE, bad handle WSAEINVAL).

Proven mismatch from code: WSACloseEvent never called
wsa_ready, unlike WSACreateEvent (phase325) and the
other socket ops, so before any successful WSAStartup
(or after the last WSACleanup) it still closed a live
event and returned TRUE (or WSAEINVAL for a bad
handle), although the documented error then is
WSANOTINITIALISED(10093).

Fix: ac4_metal_wsa_close_event_ready_ok in
metal_backend.h (inlined in bootshims as the existing
wsa_ready check); uninitialised now fails
FALSE/10093/WSANOTINITIALISED closing nothing.

Host: metal_backend_test PASS incl 5 phase328 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase328, same local-only pattern. Not blocked, no
plain-words ask needed.
