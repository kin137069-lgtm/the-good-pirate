# phase315 local - getaddrinfo res bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,783,900,327 B (~91.78GB/100GB)
checked first under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-314 bounds kept
exactly; phase120 stays undone. getaddrinfo with a
readable arg3 res slot keeps prior offline flow (local
success, remote 11001 with *res=NULL written first).

Proven mismatch from code: getaddrinfo checked arg0
node (phase312), arg1 service (phase313) and arg2 hints
(phase314) but never arg3 res, the required result
out-pointer; a NULL res or one whose 4-byte slot does
not fit guest memory fell through to the phase164
fallback and returned 11001 (EAI_NONAME class) after
allocating, instead of WSAEFAULT for a bad required
out, same required-out pattern earlier phases fixed.

Fix: ac4_metal_getaddrinfo_res_ok in metal_backend.h
(inlined in bootshims via gok on arg3 4-byte slot,
before any write or alloc); NULL/unreadable now fails
WSAEFAULT(10014), nothing written.

Host: metal_backend_test PASS incl 5 phase315 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase315, same local-only pattern. Not blocked, no
plain-words ask needed.
