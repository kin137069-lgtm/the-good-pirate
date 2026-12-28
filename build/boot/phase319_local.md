# phase319 local - getnameinfo outs bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,785,275,446 B (~91.79GB/100GB)
checked first under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked next after phase317; a parallel phase318
(getnameinfo serv, d8758ca) had already landed, so this
renumbered to phase319 with no collision.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-318 bounds kept
exactly; phase120 stays undone. getnameinfo with either
hostlen or servlen nonzero keeps prior flow (AF_INET
numeric success, other family 11001 with buffers cleared,
phase170 string-fit and phases316-318 checks kept).

Proven mismatch from code: getnameinfo checked arg0 sa
(phase316) and the declared arg2/arg3 host and arg4/arg5
serv spans (phases317-318), but never that at least one
output buffer was requested; with hostlen 0 and servlen 0
it formatted the address and returned success 0, although
at least one of the node/service buffers must be non-NULL.

Fix: ac4_metal_getnameinfo_outs_ok in metal_backend.h
(inlined in bootshims on arg3/arg5 lengths, before any
write, after the phase316-318 checks); both lengths zero
now fails WSAEINVAL(10022), nothing written.

Host: metal_backend_test PASS incl 5 phase319 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase319, same local-only pattern. Not blocked, no
plain-words ask needed.
