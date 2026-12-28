# phase303 local - getsockopt optval span bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,721,478,721 B (~91.72GB/100GB)
checked first under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-302 bounds kept
exactly (incl phase281 optlen check, before this check);
phase120 stays undone. getsockopt with NULL optlen,
*optlen 0, or a fully readable declared optval span
keeps prior offline flow.

Proven mismatch from code: getsockopt(s,level,optname,
optval,optlen) checked arg4 optlen itself (phase281) but
never the declared arg3 optval span; when *optlen is
nonzero, an optval that is NULL or does not fit guest
memory for that many bytes still returned
WSAENETDOWN(10050) instead of WSAEFAULT, same span
pattern phases289-302 fixed.

Fix: ac4_metal_getsockopt_val_ok in metal_backend.h
(inlined in bootshims via gok, which rejects NULL and
span overflow); nonzero declared span not fitting guest
now fails WSAEFAULT(10014)/SOCKET_ERROR before any
write, nothing written.

Host: metal_backend_test PASS incl 5 phase303 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Not blocked, no plain-words ask needed.
