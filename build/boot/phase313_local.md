# phase313 local - getaddrinfo service bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,783,071,374 B (~91.78GB/100GB)
checked first under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-312 bounds kept
exactly; phase120 stays undone. getaddrinfo with NULL
or a readable service keeps prior offline flow
(localhost/numeric loopback, remote 11001).

Proven mismatch from code: getaddrinfo checked arg0
node (phase312) but never arg1 service; gstr returns
-1 for a non-NULL service outside guest memory, leaving
svc empty, atoi gives port 0, and a loopback addrinfo
success returned instead of WSAEFAULT, same
optional-pointer pattern phase312 fixed for arg0.

Fix: ac4_metal_getaddrinfo_service_ok in metal_backend.h
(inlined in bootshims via gok on arg1 first byte, before
any write); non-NULL unreadable now fails
WSAEFAULT(10014), nothing written (not even *res).

Host: metal_backend_test PASS incl 5 phase313 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase313, same local-only pattern. Not blocked, no
plain-words ask needed.
