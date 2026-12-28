# phase322 local - getaddrinfo node/service bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,786,419,092 B (~91.79GB/100GB)
checked first under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as phase321; a parallel phase321
(getnameinfo flags, 69c4d55) was already editing at
start, so waited for its commit, renumbered this to
phase322, none of its work swept.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-321 bounds kept
exactly; phase120 stays undone. getaddrinfo with either
node or service given keeps prior flow (localhost/numeric
loopback success, remote 11001 with *res cleared,
phases312-315 pointer checks kept).

Proven mismatch from code: getaddrinfo checked each
pointer individually (phases312-315) but never that at
least one of node/service was given; with both NULL,
node stayed empty, the local test passed and a loopback
success (port 0) returned, although at least one of the
two must be non-NULL.

Fix: ac4_metal_getaddrinfo_node_service_ok in
metal_backend.h (inlined in bootshims after the
phases312-315 checks); both NULL now fails 11001
(EAI_NONAME class, same as the remote path) with *res
cleared (slot proven readable by phase315), before
any alloc.

Host: metal_backend_test PASS incl 5 phase322 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase322, same local-only pattern. Not blocked, no
plain-words ask needed.
