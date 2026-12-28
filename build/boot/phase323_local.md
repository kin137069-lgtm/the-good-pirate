# phase323 local - WSAStartup version bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,786,639,321 B (~91.79GB/100GB)
checked first under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as next after phase321; a parallel
phase322 (getaddrinfo node/service, a4f6e57) had already
landed, so renumbered this to phase323, none of its work
swept.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-322 bounds kept
exactly; phase120 stays undone. WSAStartup with a
documented version (1.0/1.1/2.0/2.1/2.2) keeps prior
flow (WSADATA written, refcount bumped, success).

Proven mismatch from code: WSAStartup (WS2_32 ordinal115)
only rejected major>2 or 2.minor>2, so version 0.x (and
1.2+) was accepted, the refcount bumped and success
returned, although the documented requested versions are
1.0/1.1 and 2.0/2.1/2.2 (MAKEWORD(minor,major)).

Fix: ac4_metal_wsa_version_ok in metal_backend.h
(inlined in bootshims); an undocumented version now
fails WSAVERNOTSUPPORTED(10092) with no refcount bump
(WSADATA wVersion already written as highest supported
2.2, exact prior).

Host: metal_backend_test PASS incl 6 phase323 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase323, same local-only pattern. Not blocked, no
plain-words ask needed.
