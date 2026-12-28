# phase338 local - getaddrinfo hints protocol bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,689,371,495 B (~91.69GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-337 bounds kept
exactly; phase120 stays undone. getaddrinfo with no
hints, an unreadable ai_protocol word, or a protocol in
0..255 keeps prior flow exactly.

Proven mismatch from code: getaddrinfo never read hints
ai_protocol (offset 12) for validity, copying it into
the result at ai+12, so a protocol outside the IP
protocol-number range 0..255 (e.g. 256 or -1) returned
loopback success; documented error for an unsupported
protocol is WSAEPROTONOSUPPORT(10043). Continues the
hints sweep of phases335 (ai_family) and 336
(ai_socktype).

Fix: ac4_metal_getaddrinfo_protocol_ok in
metal_backend.h (inlined in bootshims getaddrinfo after
the phase336 socktype check); other readable protocol
now fails 10043 with *res cleared before any alloc,
exact prior otherwise.

Host: metal_backend_test PASS incl 5 phase338 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase338, same local-only pattern. Not blocked, no
plain-words ask needed.
