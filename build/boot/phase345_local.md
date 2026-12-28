# phase345 local - getaddrinfo IDN flag mask fix - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,691,378,070 B (~91.69GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-344 bounds kept
exactly; phase120 stays undone. Flags without
AI_DISABLE_IDN_ENCODING, unknown bits and
FQDN+CANONNAME keep prior flow exactly.

Proven mismatch from code: the phase339 documented
AI_* mask 0x7cd07 left out AI_DISABLE_IDN_ENCODING
(0x80000), which the Microsoft ADDRINFO ai_flags table
lists as a supported value (Windows 8+), so getaddrinfo
with that documented bit was rejected
EAI_BADFLAGS/WSAEINVAL(10022) instead of keeping the
prior loopback flow it had before phase339.

Fix: mask widened to 0xfcd07 in
ac4_metal_getaddrinfo_flags_ok (metal_backend.h) and
its bootshims getaddrinfo inline; the documented bit
now passes to exact prior flow, every other readable
flags value unchanged.

Host: metal_backend_test PASS incl 6 phase345 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase345, same local-only pattern. Tasked as phase344;
parallel phase344 f1bf356 landed first, waited and
renumbered, none of its work swept. Not blocked, no
plain-words ask needed.
