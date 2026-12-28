# phase336 local - getaddrinfo hints socktype bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,688,539,882 B (~91.69GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-335 bounds kept
exactly; phase120 stays undone. getaddrinfo with no
hints, an unreadable ai_socktype word, or a documented
socktype keeps prior flow exactly.

Proven mismatch from code: getaddrinfo never checked
hints ai_socktype (offset +8), so a hints socktype
outside the documented set (0 unspecified, SOCK_STREAM
1, SOCK_DGRAM 2, SOCK_RAW 3, SOCK_RDM 4, SOCK_SEQPACKET
5), e.g. 6 or -1, was copied into the result and a
loopback success returned; documented error for an
unsupported socket type is
EAI_SOCKTYPE/WSAESOCKTNOSUPPORT(10044).

Fix: ac4_metal_getaddrinfo_socktype_ok in
metal_backend.h (inlined in bootshims after the
phase335 family check); other readable socktype now
fails 10044 with *res cleared (slot proven readable
phase315) before any alloc, exact prior otherwise.

Host: metal_backend_test PASS incl 5 phase336 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase336, same local-only pattern. Tasked next after
phase334; parallel phase335 6fd9615 landed first,
renumbered, none of its work swept. Not blocked, no
plain-words ask needed.
