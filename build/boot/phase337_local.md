# phase337 local - shutdown how bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,689,007,332 B (~91.69GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-336 bounds kept
exactly; phase120 stays undone. shutdown with a
documented how, and the uninitialised check's
precedence, keep prior flow exactly.

Proven mismatch from code: both shutdown shims
(WS2_32 ordinal22 via WSA_FAIL, WSOCK32 ordinal22)
never read arg1 how, so a how outside the documented
SD_RECEIVE(0)/SD_SEND(1)/SD_BOTH(2), e.g. 3 or -1,
returned WSAENETDOWN(10050); documented error for an
invalid how is WSAEINVAL(10022).

Fix: ac4_metal_shutdown_how_ok in metal_backend.h
(inlined in both bootshims ordinal22 shutdowns after
wsa_ready); other how now fails 10022, exact prior
otherwise.

Host: metal_backend_test PASS incl 5 phase337 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase337, same local-only pattern. Tasked as phase336;
parallel phase336 cbfbd5a was editing the same files,
waited for it to land and renumbered, none of its work
swept. Not blocked, no plain-words ask needed.
