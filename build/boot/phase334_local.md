# phase334 local - select timeout value bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,687,735,150 B (~91.69GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-333 bounds kept
exactly; phase120 stays undone. select with a
non-negative timeval keeps prior flow exactly.

Proven mismatch from code: select never checked the sign
of its timeval, so a negative tv_sec or tv_usec was
treated as an already-expired timeout, the timeval was
zeroed and success 0 returned, although the documented
error for a negative timeout value is WSAEINVAL(10022).

Fix: ac4_metal_select_timeout_value_ok in
metal_backend.h (inlined in bootshims after the phase288
timeval-span check); either field negative now fails
SOCKET_ERROR/WSAEINVAL before any write or sleep,
non-negative exact prior.

Host: metal_backend_test PASS incl 5 phase334 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase334, same local-only pattern. Tasked as next after
phase332; parallel phase333 4a02026 had already landed,
renumbered, none of its work swept. Not blocked, no
plain-words ask needed.
