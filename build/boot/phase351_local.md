# phase351 local - getaddrinfo dash-service bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage ~91.69GB/100GB checked under limit,
nothing deleted. Dirty tools/build_fast.sh + untracked
join tools/phase101_budget.py untouched. Tasked as
phase351 after phase350 a56e558; no parallel phase351+
landed while working, none of its work swept.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-350 bounds kept
exactly; phase120 stays undone. NULL service and every
service not starting with '-' (numeric, documented alias
phase348, unknown name) keep prior flow exactly.

Proven mismatch from code: a service string starting
with '-' was never bounded - it is not all-digits so the
phase344 range check passed it, no documented alias
begins with '-', atoi("-1") gave -1 and the uint16_t
cast wrapped it to port 65535 with a loopback success
returned, although Microsoft getaddrinfo docs make
pServiceName either a service name alias from the
services file or a (non-negative) port number string; a
leading '-' is neither and does not resolve,
EAI_NONAME/WSAHOST_NOT_FOUND(11001), same class as the
phase344/349/350 bounds.

Fix: ac4_metal_getaddrinfo_service_sign_ok in
metal_backend.h, inlined in bootshims getaddrinfo
before any alloc; a present dash-leading service now
fails 11001 with *res cleared (slot proven readable
phase315), NULL/non-dash service exact prior.

Host: metal_backend_test PASS incl 4 phase351 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase351, same local-only pattern. Not blocked, no
plain-words ask needed.
