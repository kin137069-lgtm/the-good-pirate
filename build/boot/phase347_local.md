# phase347 local - getaddrinfo numericserv flag mask fix - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,692,403,768 B (~91.69GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as phase346; parallel phase346 667b631
landed while inspecting, waited and renumbered, none of
its work swept.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-346 bounds kept
exactly; phase120 stays undone. Flags without
AI_NUMERICSERV, unknown bits and FQDN+CANONNAME keep
prior flow exactly.

Proven mismatch from code: documented AI_NUMERICSERV
(0x08) was outside the phase339/345 AI_* mask 0xfcd07,
so the bootshims flags check rejected it
EAI_BADFLAGS/WSAEINVAL(10022) before the phase343
numeric-service handling further down could ever run,
making that handling unreachable; the phase339 host
assert even treated 0x08 as an unknown bit.

Fix: mask widened to 0xfcd0f in
ac4_metal_getaddrinfo_flags_ok (metal_backend.h) and
its bootshims getaddrinfo inline; the documented bit
now reaches phase343 exactly as intended (numeric
service exact prior success flow, NULL/empty/non-numeric
service EAI_NONAME 11001), every other readable flags
value unchanged. The phase339 assert now points at the
truly unknown bit 0x10, intent preserved.

Host: metal_backend_test PASS incl 6 phase347 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase347, same local-only pattern. Not blocked, no
plain-words ask needed.
