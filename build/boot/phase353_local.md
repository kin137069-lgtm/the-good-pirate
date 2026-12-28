# phase353 local - getnameinfo service name - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,696,022,375 B (~91.70GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as phase353 after phase352 bd78ae2;
no parallel phase landed while working.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-352 bounds kept
exactly; phase120 stays undone. Host string, error paths,
buffer checks (phases170/316-321/327) and the numeric
service string are exact prior whenever NI_NUMERICSERV
is set or the port has no name for that protocol.

Proven mismatch from code: getnameinfo always formatted
the service as a numeric port string, although Microsoft
docs make NI_NUMERICSERV (0x08) the bit requesting the
numeric form; without it the services-file service name
is returned when the port has one (80="http", reverse of
the phase348 alias table), NI_DGRAM (0x10) selecting the
UDP entry instead of the default TCP entry. A guest
written against the documented contract could read "80"
where Windows returns "http".

Fix: ac4_metal_getnameinfo_service_name in
metal_backend.h, inlined in bootshims getnameinfo; the
documented name (TCP by default, UDP with NI_DGRAM) is
formatted only with NI_NUMERICSERV clear, otherwise the
exact prior numeric string. The phase170 whole-string
fit check sees the name, so a too-small serv buffer
keeps failing instead of truncating.

Host: metal_backend_test PASS incl 9 phase353 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase353, same local-only pattern. Not blocked, no
plain-words ask needed.
