# phase291 local - WSAIoctl in-buffer bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,716,964,916 B (~91.72GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as phase290; parallel phase290
(d145584, setsockopt optval) was editing the same files
at start, waited for its commit and renumbered, no
collision/sweep.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-290 bounds kept
exactly; phase120 stays undone. WSAIoctl with
cbInBuffer 0 (any pointer) or a fully readable declared
input span keeps prior offline flow (bytes-returned
zero, WSANOTINITIALISED before startup, else
WSAENETDOWN 10050 / SOCKET_ERROR).

Proven mismatch from code: WSAIoctl(s,code,lpvInBuffer,
cbInBuffer,lpvOutBuffer,cbOutBuffer,lpcbBytesReturned,
...) bounded arg6 in phase280 and arg4/arg5 out span in
phase289, but arg2/arg3 lpvInBuffer/cbInBuffer were
never checked; a declared input span that is NULL or
does not fit guest memory still returned WSAENETDOWN
instead of WSAEFAULT - same span pattern phases289-290
fixed.

Fix: ac4_metal_wsa_ioctl_inbuf_ok in metal_backend.h
(inlined in bootshims via gok, which rejects NULL and
span overflow); nonzero declared span not fitting guest
now fails WSAEFAULT(10014)/SOCKET_ERROR before any
write, nothing written.

Host: metal_backend_test PASS incl 5 phase291 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
