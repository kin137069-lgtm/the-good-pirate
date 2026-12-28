# phase332 local - WSASendTo/WSARecvFrom initialisation bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,682,537,507 B (~91.68GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-331 bounds kept
exactly; phase120 stays undone. WSASendTo/WSARecvFrom
while Winsock is initialised keep prior flow (bytes out
zeroed, SOCKET_ERROR/WSAENETDOWN; bad pointers WSAEFAULT,
phases278-309 precedence kept).

Proven mismatch from code: both wrote the bytes-sent/
received zero BEFORE wsa_ready, so before any successful
WSAStartup (or after the last WSACleanup) the out was
still written and only then WSANOTINITIALISED(10093)
returned, although nothing may be written then.

Fix: ac4_metal_wsa_sendrecv_ready_ok in
metal_backend.h (inlined in bootshims as the existing
wsa_ready check, moved before the bytes-out write in
both); uninitialised now fails SOCKET_ERROR/10093
writing nothing.

Host: metal_backend_test PASS incl 5 phase332 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase332, same local-only pattern. Tasked next after
phase330; parallel phase331 c5ca688 had already landed,
renumbered, none of its work swept. Not blocked, no
plain-words ask needed.
