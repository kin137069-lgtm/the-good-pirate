# phase281 local - getsockopt optlen out bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,702,352,884 B (~91.70GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked next after phase279; parallel phase280
(db805e3, WSAIoctl) landed first, so renumbered phase281.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phases233-280 bounds kept exactly; phase120 stays
undone. getsockopt with NULL or readable optlen keeps
prior offline flow (WSANOTINITIALISED before startup,
else WSAENETDOWN 10050 / SOCKET_ERROR).

Proven mismatch from code: getsockopt(s,level,optname,
optval,optlen) was generic WSA_FAIL, arg4 optlen never
checked; non-NULL unreadable optlen still returned
WSAENETDOWN, caller garbage as option length - same
optional-out pattern phases263-280 fixed.

Fix: ac4_metal_getsockopt_len_ok in metal_backend.h
(inlined in bootshims); non-NULL unreadable arg4 now
fails WSAEFAULT(10014)/SOCKET_ERROR, nothing written.

Host: metal_backend_test PASS incl 5 phase281 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
