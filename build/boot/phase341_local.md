# phase341 local - getaddrinfo canonname/fqdn node bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,690,010,198 B (~91.69GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-340 bounds kept
exactly; phase120 stays undone. A node given, no hints,
an unreadable ai_flags word and flags without either bit
keep prior flow exactly; node+service both NULL keeps
phase322 11001 precedence.

Proven mismatch from code: getaddrinfo never checked
AI_CANONNAME (0x02) / AI_FQDN (0x20000) against a NULL
node, so with node NULL and a service given node stayed
empty, the local test passed and loopback success
returned; Microsoft getaddrinfo docs say pNodeName
cannot be NULL when either bit is set and the call fails
WSANO_RECOVERY(11003).

Fix: ac4_metal_getaddrinfo_canon_node_ok in
metal_backend.h (inlined in bootshims getaddrinfo after
the phase340 tail check); other readable flags now fail
11003 with *res cleared before any alloc, exact prior
otherwise.

Host: metal_backend_test PASS incl 6 phase341 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase341, same local-only pattern. Tasked as phase340;
parallel phase340 1d9397c landed first, renumbered, none
of its work swept. Not blocked, no plain-words ask needed.
