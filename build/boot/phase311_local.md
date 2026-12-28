# phase311 local - gethostbyname name bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,724,620,468 B (~91.72GB/100GB)
checked under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as phase310; a parallel agent was
mid-edit on phase310 (WSASocketA arg3 lpProtocolInfo)
when inspected, so waited for its commit f8209ed and
renumbered this to phase311, no collision/sweep.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-310 bounds kept
exactly; phase120 stays undone. gethostbyname with NULL
or a readable name keeps prior offline flow (local names
hostent, remote WSAHOST_NOT_FOUND).

Proven mismatch from code: gethostbyname never checked
arg0 name; gstr returns -1 for a non-NULL name outside
guest memory, leaving name empty, which the local test
(!name[0]) treated as localhost and returned a hostent
success instead of WSAEFAULT, same optional-pointer
pattern phase310 fixed for WSASocketA arg3.

Fix: ac4_metal_gethostbyname_name_ok in metal_backend.h
(inlined in bootshims via gok on arg0 first byte, before
any write); non-NULL unreadable now fails
WSAEFAULT(10014) returning NULL, nothing written.

Host: metal_backend_test PASS incl 5 phase311 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase311, same local-only pattern. Not blocked, no
plain-words ask needed.
