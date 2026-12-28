# phase316 local - getnameinfo sa bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,783,954,371 B (~91.78GB/100GB)
checked first under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as phase315; parallel phase315
(getaddrinfo res, e6cc0ec) landed mid-work, so waited,
renumbered this to phase316, none of its work swept.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-315 bounds kept
exactly; phase120 stays undone. getnameinfo with a
readable 16-byte sa keeps prior flow (AF_INET numeric
success, other family 11001 with host/serv cleared,
phase170 span checks kept).

Proven mismatch from code: getnameinfo never
distinguished a bad arg0 sa; NULL or a 16-byte sockaddr
not fitting guest memory returned 11001 (EAI_NONAME
class) after clearing the host/serv buffers, instead of
WSAEFAULT for a bad required in-pointer, same
required-pointer pattern phase315 fixed for getaddrinfo
arg3 res.

Fix: ac4_metal_getnameinfo_sa_ok in metal_backend.h
(inlined in bootshims via gok on arg0 16-byte sockaddr,
before any write); NULL/unreadable now fails
WSAEFAULT(10014), nothing written.

Host: metal_backend_test PASS incl 5 phase316 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase316, same local-only pattern. Not blocked, no
plain-words ask needed.
