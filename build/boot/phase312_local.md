# phase312 local - getaddrinfo node bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,724,872,634 B (~91.72GB/100GB)
checked first under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as next after phase310; parallel
phase311 (gethostbyname name, edf1f2f) had already
landed, so renumbered this to phase312, no collision.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-311 bounds kept
exactly; phase120 stays undone. getaddrinfo with NULL
or a readable node keeps prior offline flow
(localhost/numeric loopback, remote 11001).

Proven mismatch from code: getaddrinfo never checked
arg0 node; gstr returns -1 for a non-NULL node outside
guest memory, leaving node empty, which the local test
(!node[0]) treated as localhost and returned a loopback
addrinfo success instead of WSAEFAULT, same
optional-pointer pattern phase311 fixed for
gethostbyname arg0.

Fix: ac4_metal_getaddrinfo_node_ok in metal_backend.h
(inlined in bootshims via gok on arg0 first byte, before
any write); non-NULL unreadable now fails
WSAEFAULT(10014), nothing written (not even *res).

Host: metal_backend_test PASS incl 5 phase312 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase312, same local-only pattern. Not blocked, no
plain-words ask needed.
