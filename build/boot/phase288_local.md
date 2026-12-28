# phase288 local - select timeval out bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,704,461,998 B (~91.70GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-287 bounds kept
exactly; phase120 stays undone. select with NULL or a
readable 8-byte timeval keeps prior offline flow
(not-initialised, any-fd 10038, empty-set sleep-capped
timeout 0), checked after those paths so their errors
stay exact.

Proven mismatch from code: select(nfds,read,write,
except,timeval) (WS2_32 ordinal18) read/wrote the
8-byte timeval only if it fit guest memory; a non-NULL
unreadable timeval was silently ignored and timeout
success (0) still returned, caller garbage as remaining
time - same optional-out pattern phases263-287 fixed.

Fix: ac4_metal_select_timeout_ok in metal_backend.h
(inlined in bootshims); non-NULL unreadable arg4 now
fails WSAEFAULT(10014)/SOCKET_ERROR before any
write/sleep, nothing written.

Host: metal_backend_test PASS incl 5 phase288 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
