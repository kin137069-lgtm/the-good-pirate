# phase314 local - getaddrinfo hints bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,783,601,404 B (~91.78GB/100GB)
checked first under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as phase313; parallel phase313
(getaddrinfo service, 19b4550) landed mid-work, so
waited, renumbered this to phase314, none of its work
swept.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-313 bounds kept
exactly; phase120 stays undone. getaddrinfo with NULL
or a readable hints first word keeps prior offline flow
(localhost/numeric loopback, remote 11001, later hints
fields keep per-field fallbacks).

Proven mismatch from code: getaddrinfo checked arg0
node (phase312) and arg1 service (phase313) but never
arg2 hints; a non-NULL hints whose first word (ai_flags)
does not fit guest memory fell through the per-field
gok fallbacks to default flags/socktype/protocol and a
loopback addrinfo success returned instead of
WSAEFAULT, same optional-pointer pattern phase313
fixed for arg1.

Fix: ac4_metal_getaddrinfo_hints_ok in metal_backend.h
(inlined in bootshims via gok on arg2 first word, before
any write); non-NULL unreadable now fails
WSAEFAULT(10014), nothing written (not even *res).

Host: metal_backend_test PASS incl 5 phase314 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase314, same local-only pattern. Not blocked, no
plain-words ask needed.
