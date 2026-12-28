# phase304 local - accept addr span bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,721,917,351 B (~91.72GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as phase303; a parallel agent landed
getsockopt optval as phase303 (2683e51) during the run,
so this renumbered phase304 with the next gap, no
collision/sweep.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-303 bounds kept
exactly (incl phase284 addrlen check, before this check);
phase120 stays undone. accept with NULL addrlen,
*addrlen 0, or a fully readable declared addr span
keeps prior offline flow.

Proven mismatch from code: accept(s,addr,addrlen)
checked arg2 addrlen itself (phase284) but never the
declared arg1 addr span; when *addrlen is nonzero, an
addr that is NULL or does not fit guest memory for that
many bytes still returned WSAENETDOWN(10050) instead of
WSAEFAULT, same span pattern phases289-303 fixed.

Fix: ac4_metal_accept_addr_ok in metal_backend.h
(inlined in bootshims via gok, which rejects NULL and
span overflow); nonzero declared span not fitting guest
now fails WSAEFAULT(10014)/SOCKET_ERROR before any
write, nothing written.

Host: metal_backend_test PASS incl 5 phase304 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase304 (e.g. getpeername/getsockname name span via
*namelen, recvfrom/WSARecvFrom from span), same
local-only pattern. Not blocked, no plain-words ask
needed.
