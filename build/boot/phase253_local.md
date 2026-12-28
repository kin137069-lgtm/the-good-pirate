# phase253 local - GetFullPathNameA/W name error bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 (built from phase230)
delivered, Hamza test still pending. Storage
91,379,539,863B (~91.38GB/100GB) checked, under limit,
nothing deleted. Dirty tools/build_fast.sh + untracked
join tools/phase101_budget.py untouched. A parallel
phase252 landed first (9f87d61, Move/Copy/RemoveDirectory
path error bound); this is phase253 on top, no collision.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229
DontCare fix, phase231 traffic logging, phases233-252
bounds kept exactly; phase120 stays undone. Readable-name
GetFullPathNameA/W calls are exact prior.

Proven mismatch from code: ac4_k32_GetFullPathNameA/W
returned 0 for an unreadable name string but never
called set_err, so a following GetLastError reported
whatever stale code an earlier call left. Documented
failure is 0 plus extended error information via
GetLastError.

Fix: ac4_metal_full_path_error in metal_backend.h
(inlined in kernel32 as set_err on the failure paths);
unreadable name now returns 0 with
ERROR_INVALID_PARAMETER(87), nothing written. Readable
name exact prior (fullpath_common unchanged).

Host: metal_backend_test PASS incl 4 phase253 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
