# phase354 local - gethostbyname empty-name bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage ~91.70GB/100GB checked under limit
(91,694,574,710 B at start; parallel phase353 measured
91,696,022,375 B), nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked next after phase352; parallel phase353
7bfcdef landed while inspecting, waited and renumbered,
none of its work swept.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-353 bounds kept
exactly; phase120 stays undone. NULL name keeps the exact
prior local form, non-empty names keep the exact prior
local/remote flow, and phase311 unreadable-name plus
wsa_ready precedence are unchanged.

Proven mismatch from code: gethostbyname treated an empty
name string like a NULL name (name stayed empty, the local
test !name[0] passed, hostent success returned), although
the documented name parameter is a host name or
dotted-address string and an empty string is neither,
failing WSAHOST_NOT_FOUND(11001), same class as the
phase349 empty getaddrinfo node.

Fix: ac4_metal_gethostbyname_name_value_ok in
metal_backend.h, inlined in bootshims gethostbyname after
the phase311 unreadable check and wsa_ready; a
present-but-empty name now fails 11001 returning NULL,
NULL/non-empty exact prior.

Host: metal_backend_test PASS incl 4 phase354 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase354, same local-only pattern. Not blocked, no
plain-words ask needed.
