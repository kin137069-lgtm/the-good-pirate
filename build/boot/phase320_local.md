# phase320 local - getnameinfo salen bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,785,683,203 B (~91.79GB/100GB)
checked first under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as phase319; a parallel phase319
(getnameinfo outs, e26b65a) landed mid-work, so waited
for its commit, renumbered this to phase320, none of
its work swept.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-319 bounds kept
exactly; phase120 stays undone. getnameinfo with
salen>=16 keeps prior flow (AF_INET numeric success,
other family 11001 with host/serv cleared, phase170
string-fit and phases316-319 checks kept).

Proven mismatch from code: getnameinfo checked arg0 sa
(phase316), the declared host/serv spans (phases317-318)
and that an output was requested (phase319), but never
arg1 salen; it was ignored, so a declared length below
sizeof(sockaddr_in)=16 (even 0) still read family/port/
address from the 16-byte sa, cleared and wrote host/serv
and returned success 0 (or 11001) from bytes beyond the
declared sockaddr, instead of WSAEINVAL before any write.

Fix: ac4_metal_getnameinfo_salen_ok in metal_backend.h
(inlined in bootshims on arg1, before any write, after
the phase316-319 checks); salen<16 now fails
WSAEINVAL(10022), nothing written.

Host: metal_backend_test PASS incl 5 phase320 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase320, same local-only pattern. Not blocked, no
plain-words ask needed.
