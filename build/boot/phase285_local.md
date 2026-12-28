# phase285 local - recvfrom fromlen out bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,703,518,401 B (~91.70GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked next after phase283; parallel phase284
(a5adfbf, accept) had already landed, so this is
phase285, no collision/sweep.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-284 bounds kept
exactly; phase120 stays undone. recvfrom with NULL or
readable fromlen keeps prior offline flow
(WSANOTINITIALISED before startup, else WSAENETDOWN
10050 / SOCKET_ERROR).

Proven mismatch from code: recvfrom(s,buf,len,flags,from,
fromlen) was generic WSA_FAIL at WS2_32 ordinal17, arg5
fromlen never checked; non-NULL unreadable fromlen still
returned WSAENETDOWN, caller garbage as sender-address
length - same optional-out pattern phases263-284 fixed.

Fix: ac4_metal_recvfrom_len_ok in metal_backend.h
(inlined in bootshims); non-NULL unreadable arg5 now
fails WSAEFAULT(10014)/SOCKET_ERROR, nothing written.

Host: metal_backend_test PASS incl 5 phase285 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
