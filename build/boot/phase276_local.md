# phase276 local - GetAdaptersAddresses size out bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,626,847,719B (~91.63GB/100GB) checked
under limit, nothing deleted. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched. Tasked
as phase275; a parallel phase275 (05cab74, GetDeviceData)
was editing at start, so this waited for its commit and
renumbered to phase276, no collision/sweep. PLAN/README
phase275 entries were missing from that commit and are
added here.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-275 bounds kept
exactly; phase120 stays undone. GetAdaptersAddresses
with a readable SizePointer is exact prior (0 written,
ERROR_NO_DATA 232 offline).

Proven mismatch from code: ac4_boot_GetAdaptersAddresses
wrote the size only `if(gok(c,arg(c,4),4))` and
otherwise still returned 232 with nothing written, so a
NULL/unreadable required SizePointer left the caller
reading its own garbage as the required size - the same
required-out pattern phase275 fixed.

Fix: ac4_metal_adapters_size_ok in metal_backend.h
(inlined in bootshims); NULL/unreadable SizePointer now
ERROR_INVALID_PARAMETER(87), nothing written.

Host: metal_backend_test PASS incl 5 phase276 asserts
(NULL/readable/unreadable combinations), bootshims.c
syntax-only rc0 (gnu11). Phone FPS/blocks NOT proven,
occurrence in 1.18/1.19 unproven, no IPA until sure it
works / Hamza named test.
