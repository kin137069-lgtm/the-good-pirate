# phase301 local - WSARecvFrom buffers array bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,720,774,238 B (~91.72GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. A parallel agent landed the identical
phase301 helper/asserts in the same files mid-work; the
duplicate helper definition was removed so exactly one
copy remains, no collision/sweep.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-300 bounds kept
exactly (incl phase279 bytes-recvd, phase287 lpFlags and
phase286 lpFromlen checks, all before this check's
write); phase120 stays undone. WSARecvFrom with
dwBufferCount 0 (any pointer) or a fully readable
declared WSABUF array keeps prior offline flow
(bytes-recvd zero written, WSANOTINITIALISED before
startup, else WSAENETDOWN 10050 / SOCKET_ERROR).

Proven mismatch from code: WSARecvFrom(s,lpBuffers,
dwBufferCount,lpNumberOfBytesRecvd,lpFlags,lpFrom,
lpFromlen,...) checked arg3 (phase279), arg4 (phase287)
and arg6 (phase286), but arg1/arg2 lpBuffers array
(8-byte WSABUF entries) was never checked; a declared
array that is NULL or does not fit guest memory still
returned WSAENETDOWN instead of WSAEFAULT - same span
pattern phases289-300 fixed, mirror of phase300
WSASendTo.

Fix: ac4_metal_wsa_recvfrom_buffers_ok in
metal_backend.h (inlined in bootshims via gok, which
rejects NULL and span overflow; count*8 overflow gated
count>0x1fffffff); nonzero count whose array does not
fit guest now fails WSAEFAULT(10014)/SOCKET_ERROR before
any write, nothing written.

Host: metal_backend_test PASS incl 5 phase301 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Not blocked, no plain-words ask needed.
