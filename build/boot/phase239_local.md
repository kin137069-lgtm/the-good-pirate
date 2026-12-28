# phase239 local - TerminateProcess handle bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 (phase232, built from
phase230) delivered, Hamza test still pending. Storage
91,095,336,660B (~91.10GB/100GB) checked first, under
limit, nothing deleted. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.
Collision handled: HEAD moved during this run from
phase237 9cf00cf to phase238 5a26049 (LockFileEx), so
this work renumbered phase238 -> phase239 and also adds
the PLAN/README phase238 entries that commit omitted.

Guarded: 1.18/1.19 gains and phase229 DontCare fix,
phase231 traffic logging, phases233-238 bounds kept
exactly; phase120 stays undone. This shim is not in the
render/menu/save path; a valid TerminateProcess on the
GetCurrentProcess pseudo handle is exact prior (log +
exit with the guest code).

Proven mismatch from code: ac4_k32_TerminateProcess
never read arg(c,0), so NULL, thread/file handles and
garbage all exited this process instead of failing as
documented (a process handle with PROCESS_TERMINATE
access is required). The only process handle this
runtime issues is the pseudo handle (phase183/185
precedent), so that alone succeeds.

Fix: ac4_metal_terminate_process_ok in metal_backend.h
(inlined in kernel32) requires handle==0xffffffff.
Rejects return FALSE with ERROR_INVALID_HANDLE (6)
and do not exit.

Host: metal_backend_test PASS incl 6 phase239 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
