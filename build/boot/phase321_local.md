# phase321 local - getnameinfo flags bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,786,035,216 B (~91.79GB/100GB)
checked first under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked next after phase319; a parallel phase320
(getnameinfo salen, a7d863a) had already landed, so this
renumbered to phase321, none of its work swept.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-320 bounds kept
exactly; phase120 stays undone. getnameinfo with any
documented NI_* flag subset keeps prior flow.

Proven mismatch from code: getnameinfo checked arg0 sa
(phase316), the declared host/serv spans (phases317-318),
that an output was requested (phase319) and arg1 salen
(phase320), but never arg6 flags; it was ignored, so
unknown flag bits still cleared/wrote host/serv and
returned success 0 (or 11001). Documented NI_* flags are
NOFQDN 0x01, NUMERICHOST 0x02, NAMEREQD 0x04,
NUMERICSERV 0x08 and DGRAM 0x10 (mask 0x1f).

Fix: ac4_metal_getnameinfo_flags_ok in metal_backend.h
(inlined in bootshims on arg6, before any write, after
the phase316-320 checks); unknown bits now fail
WSAEINVAL(10022), nothing written.

Host: metal_backend_test PASS incl 5 phase321 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase321, same local-only pattern. Not blocked, no
plain-words ask needed.
