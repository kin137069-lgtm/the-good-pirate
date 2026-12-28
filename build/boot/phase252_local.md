# phase252 local - Move/Copy/RemoveDirectory path error bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 (built from phase230)
delivered, Hamza test still pending. Storage
91,379,235,775B (~91.38GB/100GB) checked first, under
limit, nothing deleted. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.
Phase251 (ae1d5fd) was already on top of phase250, so
this is the next local phase252, no collision.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229
DontCare fix, phases231-251 bounds/logging kept exactly;
phase120 stays undone. Readable-path calls exact prior.

Proven mismatch from code: MoveFileA, CopyFileA and
RemoveDirectoryA returned FALSE for an unreadable path
string but never called set_err, so a following
GetLastError reported whatever stale code an earlier
call left. Documented failure is FALSE plus extended
error information via GetLastError.

Fix: ac4_metal_file_path_error in metal_backend.h
(inlined in kernel32 as set_err on the unreadable-path
paths); unreadable source/destination now returns FALSE
with ERROR_INVALID_PARAMETER(87), nothing moved/copied/
removed. Readable paths exact prior.

Host: metal_backend_test PASS incl 4 phase252 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
