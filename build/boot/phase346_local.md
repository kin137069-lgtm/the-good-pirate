# phase346 local - getaddrinfo passive wildcard - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,692,050,030 B (~91.69GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Hamza confirmed the phase312 go-ahead; local
work continued from phase345 (parallel phase345 f4d6f72
had already landed when tasked next after phase344, so
renumbered with no collision, none of its work swept).

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-345 bounds kept
exactly; phase120 stays undone.

Proven mismatch from code: getaddrinfo never honoured
AI_PASSIVE (0x01) with a NULL node: node stayed empty,
the local test passed and loopback 127.0.0.1 was
returned, although Microsoft docs say a NULL pNodeName
with AI_PASSIVE set returns the wildcard address
0.0.0.0 (INADDR_ANY) for a listening socket, while NULL
without the bit returns loopback.

Fix: ac4_metal_getaddrinfo_passive_wildcard in
metal_backend.h, inlined in bootshims getaddrinfo;
readable passive flags with NULL node now select
INADDR_ANY. Node given (including empty), no hints,
unreadable flags word and bit clear keep exact prior
flow.

Host: metal_backend_test PASS incl 6 phase346 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase346, same local-only pattern. Not blocked, no
plain-words ask needed.
