# phase277 local - WSAGetOverlappedResult outs bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,627,347,961B (~91.63GB/100GB) checked
under limit, nothing deleted. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched. Tasked
as next after phase275; parallel phase276 (4e3fddf,
GetAdaptersAddresses) had already landed, so this is
phase277, no collision/sweep.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-276 bounds kept
exactly; phase120 stays undone. WSAGetOverlappedResult
with both readable outs is exact prior (0/0 written,
WSA_IO_INCOMPLETE 996, return 0).

Proven mismatch from code: the shim signature is
(s,lpOverlapped,lpcbTransfer,fWait,lpdwFlags) but it wrote
the flags zero to arg3 (the fWait BOOL input, silently
skipped as 0/1) and never wrote arg4 lpdwFlags at all, so
the caller read its own garbage as flags; both required
outs were also silently skipped when NULL/unreadable and
996 still returned. net24_test encoded the same wrong
arg order (flags as arg3) and is corrected to the real
order.

Fix: ac4_metal_wsa_overlapped_outs_ok in metal_backend.h
(inlined in bootshims); flags zero now goes to arg4, and
NULL/unreadable either required out now fails
WSAEFAULT(10014), nothing written.

Host: metal_backend_test PASS incl 6 phase277 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks NOT
proven, occurrence in 1.18/1.19 unproven, no IPA until
sure it works / Hamza named test.
