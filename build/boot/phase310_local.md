# phase310 local - WSASocketA arg3 lpProtocolInfo bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,724,252,816 B (~91.72GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-309 bounds kept
exactly; phase120 stays undone. WSASocketA with NULL or
readable arg3 lpProtocolInfo keeps prior offline flow.

Proven mismatch from code: WSASocketA(af,type,protocol,
lpProtocolInfo,g,dwFlags) never checked arg3
lpProtocolInfo; a non-NULL protocol-info pointer whose
first word does not fit guest memory still returned
WSAENETDOWN(10050) instead of WSAEFAULT, same
optional-pointer pattern phase309 fixed for arg7
lpOverlapped.

Fix: ac4_metal_wsa_socket_protoinfo_ok in
metal_backend.h (inlined in bootshims via gok on arg3,
before any write); non-NULL unreadable now fails
WSAEFAULT(10014)/SOCKET_ERROR before any write, nothing
written.

Host: metal_backend_test PASS incl 5 phase310 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase310, same local-only pattern. Not blocked, no
plain-words ask needed.
