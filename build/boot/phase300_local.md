# phase300 local - WSASendTo buffers array bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,720,247,477 B (~91.72GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked next after phase298; parallel phase299
(b577e8d, WSASendTo addr) had already landed, so this
renumbered phase300, no collision/sweep.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-299 bounds kept
exactly (incl phase278 bytes-sent and phase299 addr
checks, both before this check's write); phase120 stays
undone. WSASendTo with dwBufferCount 0 (any pointer) or
a fully readable declared WSABUF array keeps prior
offline flow (bytes-sent zero written, WSANOTINITIALISED
before startup, else WSAENETDOWN 10050 / SOCKET_ERROR).

Proven mismatch from code: WSASendTo(s,lpBuffers,
dwBufferCount,lpNumberOfBytesSent,dwFlags,lpTo,iToLen,
...) checked arg3 (phase278) and arg5/arg6 (phase299),
but arg1/arg2 lpBuffers array (8-byte WSABUF entries)
was never checked; a declared array that is NULL or
does not fit guest memory still returned WSAENETDOWN
instead of WSAEFAULT - same span pattern phases289-299
fixed.

Fix: ac4_metal_wsa_sendto_buffers_ok in metal_backend.h
(inlined in bootshims via gok, which rejects NULL and
span overflow; count*8 overflow gated count>0x1fffffff);
nonzero count whose array does not fit guest now fails
WSAEFAULT(10014)/SOCKET_ERROR before any write, nothing
written.

Host: metal_backend_test PASS incl 5 phase300 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Not blocked, no plain-words ask needed.
