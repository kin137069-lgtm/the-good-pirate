# phase344 local - getaddrinfo numeric port range bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,691,370,341 B (~91.69GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-343 bounds kept
exactly; phase120 stays undone. Non-numeric service and
numeric service 0..65535 keep prior flow exactly.

Proven mismatch from code: getaddrinfo never
range-checked a numeric service, so an all-digits port
above 65535 went through atoi and the uint16_t cast
wrapped it (65536 became port 0, 99999 became 34463)
and loopback success returned; a port number is
0..65535 and an out-of-range numeric service is
EAI_NONAME/WSAHOST_NOT_FOUND(11001).

Fix: ac4_metal_getaddrinfo_port_ok in metal_backend.h
(inlined in bootshims getaddrinfo after the phase343
numeric-serv check, accumulation capped above 65535 so
long digit strings cannot overflow); numeric above
65535 now fails 11001 with *res cleared before any
alloc, exact prior otherwise.

Host: metal_backend_test PASS incl 6 phase344 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase344, same local-only pattern. Tasked next after
phase342; parallel phase343 ef92a6f landed first,
renumbered, none of its work swept. Not blocked, no
plain-words ask needed.
