# phase349 local - getaddrinfo empty-node bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,692,795,549 B (~91.69GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as phase348; parallel phase348 204e209
was editing at start, waited and renumbered, none of
its work swept.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-348 bounds kept
exactly; phase120 stays undone. NULL node (loopback /
AI_PASSIVE wildcard phase346) and every non-empty node
keep prior flow exactly.

Proven mismatch from code: an empty node string was
never distinguished from a NULL node - node stayed
empty, the local test (!node[0]) passed and a loopback
success returned, although Microsoft getaddrinfo docs
give only a NULL pNodeName the special loopback /
wildcard meaning; an empty string is a host name that
does not resolve, EAI_NONAME/WSAHOST_NOT_FOUND(11001).

Fix: ac4_metal_getaddrinfo_node_name_ok in
metal_backend.h, inlined in bootshims getaddrinfo
before any alloc; a present-but-empty node now fails
11001 with *res cleared (slot proven readable phase315),
NULL/non-empty node exact prior.

Host: metal_backend_test PASS incl 4 phase349 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase349, same local-only pattern. Not blocked, no
plain-words ask needed.
