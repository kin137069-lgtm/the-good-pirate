# phase352 local - getaddrinfo canonname only when requested - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,693,759,088 B (~91.69GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked next after phase350; parallel phase351
11c9add landed while inspecting, waited and renumbered,
none of its work swept.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-351 bounds kept
exactly; phase120 stays undone. Success address, port,
flags, family, socktype and protocol are exact prior in
every case; only ai_canonname publication changes.

Proven mismatch from code: getaddrinfo always allocated
and published an ai_canonname string, although Microsoft
docs make ai_canonname valid only when AI_CANONNAME
(0x02) or AI_FQDN (0x20000) is set in the hints ai_flags;
without either bit, including no hints at all, the member
is NULL. A guest written against the documented contract
could read a canonical name it never requested.

Fix: ac4_metal_getaddrinfo_canonname_wanted in
metal_backend.h, inlined in bootshims getaddrinfo; the
canon string is allocated/published only with readable
hints carrying AI_CANONNAME or AI_FQDN, otherwise
ai_canonname is NULL. Canon allocation was last, so the
ai/sa result addresses are unchanged.

Host: metal_backend_test PASS incl 6 phase352 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase352, same local-only pattern. Not blocked, no
plain-words ask needed.
