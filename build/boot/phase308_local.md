# phase308 local - select fd_set bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,723,444,078 B (~91.72GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-307 bounds kept
exactly (incl phase288 select timeout check, after this
check, and nonempty-readable-set WSAENOTSOCK, before
this check); phase120 stays undone. select with NULL
sets, readable empty sets, or a readable nonempty set
keeps prior offline flow.

Proven mismatch from code: select(nfds,readfds,
writefds,exceptfds,timeout) (WS2_32 ordinal18) checked
the arg4 timeval (phase288) but never arg1-arg3 fd_set
pointers; a non-NULL fd_set whose fd_count word does
not fit guest memory was silently treated as an empty
set, then timeout 0 returned instead of WSAEFAULT,
same optional-pointer pattern phase288 fixed.

Fix: ac4_metal_select_fdset_ok in metal_backend.h
(inlined in bootshims via gok on arg1-arg3, after the
nonempty-readable WSAENOTSOCK check, before the
phase288 timeout check/write/sleep); non-NULL
unreadable set now fails WSAEFAULT(10014)/SOCKET_ERROR
before any write, nothing written.

Host: metal_backend_test PASS incl 5 phase308 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase308 (e.g. remaining WSA overlapped/completion or
address-span outs in bootshims), same local-only
pattern. Not blocked, no plain-words ask needed.
