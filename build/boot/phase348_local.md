# phase348 local - getaddrinfo service-name port - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,692,764,544 B (~91.69GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked next after phase346; parallel phase347
9a1fa8e had already landed, renumbered, none of its work
swept.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-347 bounds kept
exactly; phase120 stays undone. Numeric and NULL
services and unknown service names keep prior flow
exactly.

Proven mismatch from code: Microsoft getaddrinfo docs
say pServiceName may be a service name alias for a port
number ("http" is an alias for port 80, values in the
Windows services file), but the shim ran atoi on every
service string, so "http"/"https"/"domain" all returned
loopback success with port 0.

Fix: ac4_metal_getaddrinfo_service_name_port in
metal_backend.h (case-insensitive documented alias table,
-1 for NULL/empty/numeric/unknown), inlined in bootshims
getaddrinfo port selection; a known alias now selects its
documented port, every other service string unchanged.

Host: metal_backend_test PASS incl 8 phase348 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase348, same local-only pattern. Not blocked, no
plain-words ask needed.
