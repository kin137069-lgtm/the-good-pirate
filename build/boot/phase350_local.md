# phase350 local - getaddrinfo empty-service bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,693,475,539 B (~91.69GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked next after phase348; parallel phase349
faa92ad had already landed, renumbered, none of its work
swept.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-349 bounds kept
exactly; phase120 stays undone. NULL service and every
non-empty service (numeric, documented alias phase348,
unknown name) keep prior flow exactly.

Proven mismatch from code: an empty service string was
never distinguished from a NULL service - svc stayed
empty, atoi supplied port 0 and a loopback success
returned, although Microsoft getaddrinfo docs make
pServiceName either a service name alias from the
services file or a port number string, with only a NULL
meaning not provided; an empty string is neither and
does not resolve, EAI_NONAME/WSAHOST_NOT_FOUND(11001),
same class as the phase349 empty node.

Fix: ac4_metal_getaddrinfo_service_name_ok in
metal_backend.h, inlined in bootshims getaddrinfo
before any alloc; a present-but-empty service now fails
11001 with *res cleared (slot proven readable phase315),
NULL/non-empty service exact prior.

Host: metal_backend_test PASS incl 4 phase350 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase350, same local-only pattern. Not blocked, no
plain-words ask needed.
