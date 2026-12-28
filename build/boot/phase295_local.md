# phase295 local - recv buf span bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,718,034,238 B (~91.72GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as phase294; parallel phase294
(45aafb4, send buf) was editing the same files at
start, waited for its commit and renumbered, no
collision/sweep (its commit left this recv change
uncommitted in the tree).

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-294 bounds kept
exactly; phase120 stays undone. recv with len 0
(any pointer) or a fully readable declared buffer span
keeps prior offline flow (WSANOTINITIALISED before
startup, else WSAENETDOWN 10050 / SOCKET_ERROR).

Proven mismatch from code: recv(s,buf,len,flags) was a
generic WSA_FAIL (WS2_32 ordinal16), so arg1/arg2
buf/len were never checked; a declared buffer span
that is NULL or does not fit guest memory still
returned WSAENETDOWN instead of WSAEFAULT - same span
pattern phases289-294 fixed.

Fix: ac4_metal_recv_buf_ok in metal_backend.h
(inlined in bootshims via gok, which rejects NULL and
span overflow); nonzero declared span not fitting guest
now fails WSAEFAULT(10014)/SOCKET_ERROR before any
write, nothing written.

Host: metal_backend_test PASS incl 5 phase295 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
