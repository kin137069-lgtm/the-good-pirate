# phase305 local - getpeername name span bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,722,223,141 B (~91.72GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Latest landed phase304 (c1674ff) checked at
start and before commit, no parallel collision/sweep.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-304 bounds kept
exactly (incl phase283 namelen check, before this check);
phase120 stays undone. getpeername with NULL namelen,
*namelen 0, or a fully readable declared name span
keeps prior offline flow.

Proven mismatch from code: getpeername(s,name,namelen)
(WS2_32 ordinal5) checked arg2 namelen itself
(phase283) but never the declared arg1 name span; when
*namelen is nonzero, a name that is NULL or does not
fit guest memory for that many bytes still returned
WSAENETDOWN(10050) instead of WSAEFAULT, same span
pattern phases289-304 fixed.

Fix: ac4_metal_getpeername_name_ok in metal_backend.h
(inlined in bootshims via gok, which rejects NULL and
span overflow); nonzero declared span not fitting guest
now fails WSAEFAULT(10014)/SOCKET_ERROR before any
write, nothing written.

Host: metal_backend_test PASS incl 5 phase305 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase305 (e.g. getsockname name span via *namelen on
WS2_32 ordinal6 + WSOCK32 ordinal5, recvfrom/
WSARecvFrom from span), same local-only pattern. Not
blocked, no plain-words ask needed.
