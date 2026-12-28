# phase340 local - getaddrinfo hints tail bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,689,971,769 B (~91.69GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-339 bounds kept
exactly; phase120 stays undone. No hints, a hints tail not
fully readable and an all-zero tail keep prior flow exactly.

Proven mismatch from code: getaddrinfo never read hints
ai_addrlen/ai_canonname/ai_addr/ai_next (+16..+28), which
the documented hints contract requires to be zero/NULL, so
nonzero values were ignored and loopback success returned;
documented error is EAI_BADFLAGS/WSAEINVAL(10022).

Fix: ac4_metal_getaddrinfo_tail_ok in metal_backend.h
(inlined in bootshims getaddrinfo after the phase339 flags
check); other readable tail now fails 10022 with *res
cleared before any alloc, exact prior otherwise.

Host: metal_backend_test PASS incl 5 phase340 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase340, same local-only pattern. Not blocked, no
plain-words ask needed.
