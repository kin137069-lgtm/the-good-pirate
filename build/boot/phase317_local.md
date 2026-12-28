# phase317 local - getnameinfo host bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,784,664,642 B (~91.78GB/100GB)
checked first under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked after phase315; parallel phase316
(getnameinfo sa, 5d6f139) had already landed, so this
renumbered to phase317 with no collision.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-316 bounds kept
exactly; phase120 stays undone. getnameinfo with
hostlen 0 or a fully readable declared host span keeps
prior flow (AF_INET numeric success, other family 11001
with host/serv cleared, phase170 formatted-string fit
checks kept).

Proven mismatch from code: getnameinfo checked arg0 sa
(phase316) and formatted host string fit (phase170),
but never the declared arg2/arg3 host/hostlen span before
clearing buffers. A NULL host or a hostlen span not
fitting guest memory could clear serv first, write a
partial host prefix at the guest edge, then return 11001
for a non-AF_INET sa or WSAEFAULT only after those
writes, instead of WSAEFAULT for a bad declared out span
before any write.

Fix: ac4_metal_getnameinfo_host_ok in metal_backend.h
(inlined in bootshims via gok on arg2/arg3, after the
phase316 sa check and before any buffer clear); nonzero
unfitting declared host span now fails WSAEFAULT(10014),
nothing written.

Host: metal_backend_test PASS incl 5 phase317 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase317, same local-only pattern. Not blocked, no
plain-words ask needed.
