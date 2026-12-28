# phase331 local - WSAGetOverlappedResult initialisation bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,721,452,339 B (~91.72GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-330 bounds kept
exactly; phase120 stays undone. WSAGetOverlappedResult
while Winsock is initialised keeps prior flow (both outs
zeroed, FALSE/WSA_IO_INCOMPLETE 996; bad pointers
WSAEFAULT, phases277/302 precedence kept).

Proven mismatch from code: WSAGetOverlappedResult never
called wsa_ready, unlike WSAIoctl and the other socket
ops, so before any successful WSAStartup (or after the
last WSACleanup) it still wrote cbTransferred/flags and
returned FALSE with WSA_IO_INCOMPLETE(996), although the
documented error then is WSANOTINITIALISED(10093).

Fix: ac4_metal_wsa_overlapped_ready_ok in
metal_backend.h (inlined in bootshims as the existing
wsa_ready check, after the phase277/302 pointer checks);
uninitialised now fails FALSE/10093 writing nothing.

Host: metal_backend_test PASS incl 5 phase331 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase331, same local-only pattern. Tasked as phase330;
parallel phase330 2561967 landed first, renumbered,
none of its work swept. Not blocked, no plain-words
ask needed.
