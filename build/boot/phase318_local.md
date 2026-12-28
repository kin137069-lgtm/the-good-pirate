# phase318 local - getnameinfo serv bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,785,036,023 B (~91.79GB/100GB)
checked first under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as phase317; a parallel phase317
(getnameinfo host, 186e045) landed mid-work, so waited,
renumbered this to phase318, none of its work swept
(own duplicate host blocks removed exactly before its
commit landed).

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-317 bounds kept
exactly; phase120 stays undone. getnameinfo with
servlen 0 or a fully readable declared serv span keeps
prior flow (AF_INET numeric success, other family 11001
with host/serv cleared, phase170 string-fit checks kept).

Proven mismatch from code: getnameinfo checked arg0 sa
(phase316), the declared arg2/arg3 host span (phase317)
and the formatted serv string fit (phase170, AF_INET
path only), but never the declared arg4/arg5 serv span
before clearing buffers; a NULL serv or a servlen span
not fitting guest memory cleared host first, could write
a partial serv prefix at the guest edge, then returned
11001 for a non-AF_INET sa or WSAEFAULT only after those
writes, instead of WSAEFAULT before any write.

Fix: ac4_metal_getnameinfo_serv_ok in metal_backend.h
(inlined in bootshims via gok on arg4/arg5 declared
span, before any write, after the phase316/317 checks);
servlen nonzero with NULL/unfitting span now fails
WSAEFAULT(10014), nothing written.

Host: metal_backend_test PASS incl 5 phase318 asserts
(built with metal_backend.c + metal_format.c),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works or Hamza explicitly asks a named
test. Next: continue next small provable bound after
phase318, same local-only pattern. Not blocked, no
plain-words ask needed.
