# phase309 local - WSA arg7 lpOverlapped bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,723,444,078 B (~91.72GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked next after phase306; parallel phase307
(7261257) and phase308 (9fc4caa) landed mid-work, so this
renumbered to phase309, no collision/sweep. Note: the
phase308 commit also contains the WSABUF entry buf-span
bound (ac4_metal_wsa_buf_entry_ok, WSASendTo/WSARecvFrom)
swept in with its select fd_set bound; its note does not
mention it, recorded here.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-308 bounds kept
exactly; phase120 stays undone. WSAIoctl/WSASendTo/
WSARecvFrom with NULL or readable arg7 lpOverlapped
keeps prior offline flow.

Proven mismatch from code: WSAIoctl, WSASendTo and
WSARecvFrom never checked arg7 lpOverlapped; a non-NULL
overlapped pointer whose first word does not fit guest
memory still returned WSAENETDOWN(10050) instead of
WSAEFAULT, same optional-pointer pattern phase302 fixed
for WSAGetOverlappedResult arg1.

Fix: ac4_metal_wsa_overlapped_arg_ok in metal_backend.h
(inlined in bootshims via gok on arg7 in all three,
before any write); non-NULL unreadable now fails
WSAEFAULT(10014)/SOCKET_ERROR before any write, nothing
written.

Host: metal_backend_test PASS incl 5 phase309 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase309, same local-only pattern. Not blocked, no
plain-words ask needed.
