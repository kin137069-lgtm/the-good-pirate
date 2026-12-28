# phase335 local - getaddrinfo hints family bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,688,151,843 B (~91.69GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-334 bounds kept
exactly; phase120 stays undone. getaddrinfo with no
hints, an unreadable ai_family word, AF_UNSPEC or
AF_INET keeps prior flow exactly.

Proven mismatch from code: getaddrinfo never read hints
ai_family (offset +4), so a hints family other than
AF_UNSPEC(0)/AF_INET(2), e.g. AF_INET6(23), still
returned an AF_INET loopback success although this
offline shim only produces AF_INET results; documented
error for an unsupported family is
EAI_FAMILY/WSAEAFNOSUPPORT(10047). (inet_addr/inet_ntoa
and the byte-order helpers were checked and left alone:
documented errorless, so no initialisation bound is
provable there.)

Fix: ac4_metal_getaddrinfo_family_ok in
metal_backend.h (inlined in bootshims after the
phase326 initialisation and phase322 both-NULL checks);
other readable family now fails 10047 with *res cleared
(slot proven readable phase315) before any alloc,
exact prior otherwise.

Host: metal_backend_test PASS incl 5 phase335 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase335, same local-only pattern. Tasked as phase334;
parallel phase334 eb110f1 landed first, renumbered,
none of its work swept. Not blocked, no plain-words
ask needed.
