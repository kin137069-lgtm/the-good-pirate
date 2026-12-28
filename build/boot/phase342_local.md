# phase342 local - getaddrinfo numeric-host bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,690,532,038 B (~91.69GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-341 bounds kept
exactly; phase120 stays undone. No hints, an unreadable
ai_flags word, flags without AI_NUMERICHOST and a numeric
node keep prior flow exactly.

Proven mismatch from code: getaddrinfo never checked
AI_NUMERICHOST (0x04) against the node, so with the bit
set and node NULL, empty or a name like "localhost" the
local test passed and loopback success returned; Microsoft
docs say pNodeName must contain a non-NULL numeric host
address string when the bit is set, otherwise EAI_NONAME/
WSAHOST_NOT_FOUND(11001) is returned.

Fix: ac4_metal_getaddrinfo_numeric_host_ok in
metal_backend.h (inlined in bootshims getaddrinfo after
the phase341 canon-node check, numeric judged by the
existing parse_ipv4); other readable flags now fail 11001
with *res cleared before any alloc, exact prior otherwise.

Host: metal_backend_test PASS incl 6 phase342 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase342, same local-only pattern. Tasked as next after
phase340; parallel phase341 69a556e landed first,
renumbered, none of its work swept. Not blocked, no
plain-words ask needed.
