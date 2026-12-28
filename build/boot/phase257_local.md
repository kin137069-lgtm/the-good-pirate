# phase257 local - GetExitCodeThread pseudo-handle bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,380,629,966B (~91.38GB/100GB) checked,
under limit, nothing deleted. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched. Tasked
as phase256; parallel phase256 (049b5a7) landed first, so
this is phase257 on top, no collision/sweep.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-256 bounds kept
exactly; phase120 stays undone. Issued-thread
GetExitCodeThread calls are exact prior.

Proven mismatch from code: ac4_k32_GetExitCodeThread only
accepted issued thread handles (handle_get), so the
GetCurrentThread pseudo handle 0xfffffffe - accepted by
the thread setters (phases182-184) - failed
FALSE/ERROR_INVALID_HANDLE. The calling thread is by
definition still running, so documented result is TRUE
with STILL_ACTIVE(259).

Fix: ac4_metal_exit_code_thread_ok in metal_backend.h
(inlined in kernel32); pseudo handle with a readable out
now writes 259 and returns TRUE. Issued threads, invalid
handles and unreadable outs exact prior (FALSE/6, nothing
written).

Host: metal_backend_test PASS incl 6 phase257 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/blocks NOT
proven, occurrence in 1.18/1.19 unproven, no IPA until sure
it works / Hamza named test.
