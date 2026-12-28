# phase267 local - WideCharToMultiByte used-default-char out bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,624,893,742B (~91.62GB/100GB) checked
first, under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as phase266; parallel phase266 (8a3fc84,
SetFilePointer) was editing the same files at start, so
this waited for its commit and renumbered to phase267 on
top, no sweep/collision.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-266 bounds kept
exactly; phase120 stays undone. WideCharToMultiByte with
a NULL or readable lpUsedDefaultChar and the bad-src/
srclen/dstcap failures (0/87) are exact prior.

Proven mismatch from code: ac4_k32_WideCharToMultiByte
wrote the used-default flag only
`if(guest_ok(c,useddef,4))`, then returned the converted
byte count as success even when a non-NULL
lpUsedDefaultChar did not fit guest memory, so the caller
never learned whether a default character was substituted
- the same optional-out pattern phases263-266 fixed.

Fix: ac4_metal_used_default_char_ok in metal_backend.h
(inlined in kernel32); non-NULL unreadable
lpUsedDefaultChar now 0/ERROR_INVALID_PARAMETER(87)
before any conversion, nothing written, checked after
the bad-src/srclen/dstcap paths so their errors stay
exact.

Host: metal_backend_test PASS incl 5 phase267 asserts
(NULL/readable/unreadable combinations), kernel32.c
syntax-only rc0 (gnu11). Phone FPS/blocks NOT proven,
occurrence in 1.18/1.19 unproven, no IPA until sure it
works / Hamza named test.
