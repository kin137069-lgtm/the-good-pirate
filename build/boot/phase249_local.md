# phase249 local - LocalFree failure error bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 (built from phase230)
delivered, Hamza test still pending. Storage
91,579,403,438B (~91.58GB/100GB) checked, under limit,
nothing deleted. Dirty tools/build_fast.sh + untracked
join tools/phase101_budget.py untouched. A parallel
phase248 landed first (8976348, VirtualFree dwFreeType
bound); this is phase249 on top, no collision.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229
DontCare fix, phase231 traffic logging, phases233-248
bounds kept exactly; phase120 stays undone. Valid
LocalFree calls are exact prior.

Proven mismatch from code: ac4_k32_LocalFree returned
the handle on failure (invalid pointer, double-free)
but never called set_err, so a following GetLastError
reported whatever stale code an earlier call left.
Documented LocalFree failure is the handle return plus
extended error information via GetLastError; success
returns NULL. NULL input also returns NULL and is kept
exact prior (no error written), as is a successful free.

Fix: ac4_metal_local_free_error in metal_backend.h
(inlined in kernel32 as `if(r) set_err(...)`) gates the
error write; invalid/double-free now returns the handle
with ERROR_INVALID_HANDLE(6), nothing freed. No heap
state changes otherwise.

Host: metal_backend_test PASS incl 6 phase249 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
