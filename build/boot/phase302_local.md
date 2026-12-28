# phase302 local - WSAGetOverlappedResult lpOverlapped bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,721,170,180 B (~91.72GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as phase301; a parallel agent landed
the identical WSARecvFrom buffers fix as phase301
(bd210dd) mid-work, so this renumbered phase302 with the
next gap, no collision/sweep.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-301 bounds kept
exactly (incl phase277 arg2/arg4 outs check, before this
check's writes); phase120 stays undone.
WSAGetOverlappedResult with a readable lpOverlapped
keeps prior offline flow (cbTransferred/flags zero
written, WSA_IO_INCOMPLETE 996, FALSE).

Proven mismatch from code: WSAGetOverlappedResult(s,
lpOverlapped,lpcbTransfer,fWait,lpdwFlags) checked arg2
and arg4 outs (phase277), but arg1 lpOverlapped, a
required pointer, was never checked; NULL or a pointer
whose first word does not fit guest memory still wrote
both outs and returned 996 instead of WSAEFAULT - same
required-pointer pattern phases275-301 fixed.

Fix: ac4_metal_wsa_overlapped_ptr_ok in metal_backend.h
(inlined in bootshims via gok, which rejects NULL and
span overflow); NULL/unreadable arg1 now fails
WSAEFAULT(10014)/FALSE before any write, nothing
written.

Host: metal_backend_test PASS incl 5 phase302 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase302 (e.g. remaining unchecked WSA pointer args),
same local-only pattern. Not blocked, no plain-words
ask needed.
