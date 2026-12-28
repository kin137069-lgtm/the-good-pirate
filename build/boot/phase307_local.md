# phase307 local - recvfrom/WSARecvFrom from span bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,722,637,585 B (~91.72GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as phase306; parallel phase306
(3413974) landed mid-work, waited for its commit and
renumbered to phase307, no collision/sweep.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-306 bounds kept
exactly (incl phases285/286 fromlen checks, before this
check, and phase297 buf / phase301 buffers checks);
phase120 stays undone. recvfrom/WSARecvFrom with NULL
fromlen, *fromlen 0, or a fully readable declared from
span keeps prior offline flow.

Proven mismatch from code: recvfrom(s,buf,len,flags,
from,fromlen) (WS2_32 ordinal17) and WSARecvFrom(...,
lpFrom,lpFromlen,...) checked the fromlen pointer
itself (phases285/286) but never the declared from
span; when *fromlen is nonzero, a from that is NULL or
does not fit guest memory for that many bytes still
returned WSAENETDOWN(10050) instead of WSAEFAULT, same
span pattern phases289-306 fixed.

Fix: ac4_metal_recvfrom_from_ok in metal_backend.h
(inlined in bootshims via gok, which rejects NULL and
span overflow, on recvfrom arg4/arg5 and WSARecvFrom
arg5/arg6, before the WSARecvFrom bytes-recvd write);
nonzero declared span not fitting guest now fails
WSAEFAULT(10014)/SOCKET_ERROR before any write,
nothing written.

Host: metal_backend_test PASS incl 5 phase307 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase307 (e.g. remaining WSA overlapped/completion or
address-span outs in bootshims), same local-only
pattern. Not blocked, no plain-words ask needed.
