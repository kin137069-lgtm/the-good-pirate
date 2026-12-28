# phase258 local - SetHandleCount cap bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,380,996,978B (~91.38GB/100GB) checked,
under limit, nothing deleted. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched. Tasked
next after phase256; parallel phase257 (b291468) landed
first, so this is phase258 on top, no collision/sweep.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-257 bounds kept
exactly; phase120 stays undone. Requests <=255 exact prior.

Proven mismatch from code: ac4_k32_SetHandleCount echoed
any requested count as available, but documented maximum
number of file handles is 255, so e.g. 256 or 0xffffffff
reported a handle table shape that cannot exist.

Fix: ac4_metal_set_handle_count in metal_backend.h
(inlined in kernel32); requests above 255 now report 255,
<=255 unchanged.

Host: metal_backend_test PASS incl 5 phase258 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/blocks NOT
proven, occurrence in 1.18/1.19 unproven, no IPA until sure
it works / Hamza named test.
