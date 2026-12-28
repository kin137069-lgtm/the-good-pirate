# phase289 local - WSAIoctl out-buffer bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,704,470,677 B (~91.70GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as phase288; parallel phase288
(76f1d9b, select timeval) was editing the same files at
start, waited for its commit and renumbered, no
collision/sweep. PLAN/README entries for phase288 added
here (its commit omitted them, as phase285's did).

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-288 bounds kept
exactly; phase120 stays undone. WSAIoctl with
cbOutBuffer 0 (any pointer) or a fully readable declared
output span keeps prior offline flow (bytes-returned
zero, WSANOTINITIALISED before startup, else
WSAENETDOWN 10050 / SOCKET_ERROR).

Proven mismatch from code: WSAIoctl(s,code,lpvInBuffer,
cbInBuffer,lpvOutBuffer,cbOutBuffer,lpcbBytesReturned,
...) bounded arg6 in phase280 but arg4/arg5
lpvOutBuffer/cbOutBuffer were never checked; a declared
output span that is NULL or does not fit guest memory
still returned WSAENETDOWN, caller garbage as the ioctl
output - same optional-out pattern phases263-288 fixed.

Fix: ac4_metal_wsa_ioctl_outbuf_ok in metal_backend.h
(inlined in bootshims via gok, which rejects NULL and
span overflow); nonzero declared span not fitting guest
now fails WSAEFAULT(10014)/SOCKET_ERROR before any
write, nothing written.

Host: metal_backend_test PASS incl 5 phase289 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
