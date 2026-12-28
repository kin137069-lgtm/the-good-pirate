# phase339 local - getaddrinfo hints flags bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,689,295,586 B (~91.69GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-338 bounds kept
exactly; phase120 stays undone. No hints, an unreadable
ai_flags word and documented flag combinations keep prior
flow exactly.

Proven mismatch from code: getaddrinfo never read hints
ai_flags (+0) except copying it into the result, so unknown
flag bits outside the documented AI_* mask 0x7cd07
(PASSIVE 0x01, CANONNAME 0x02, NUMERICHOST 0x04, ALL
0x0100, ADDRCONFIG 0x0400, V4MAPPED 0x0800,
NON_AUTHORITATIVE 0x4000, SECURE 0x8000,
RETURN_PREFERRED_NAMES 0x10000, FQDN 0x20000, FILESERVER
0x40000), and AI_FQDN set together with AI_CANONNAME,
returned loopback success; documented error is
EAI_BADFLAGS/WSAEINVAL(10022) (mask and FQDN+CANONNAME
rule verified against Microsoft ADDRINFOA docs).

Fix: ac4_metal_getaddrinfo_flags_ok in metal_backend.h
(inlined in bootshims getaddrinfo after the phase338
protocol check); other readable flags now fail 10022 with
*res cleared before any alloc, exact prior otherwise.

Host: metal_backend_test PASS incl 6 phase339 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase339, same local-only pattern. Tasked as next after
phase336; parallel phase337 shutdown-how and phase338
getaddrinfo-protocol landed first, renumbered, none of
their work swept. Not blocked, no plain-words ask needed.
