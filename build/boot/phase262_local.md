# phase262 local - GetExitCodeThread error bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,623,391,766B (~91.62GB/100GB) checked
first, under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked next after phase260; parallel phase261
(a3a26f7, FreeLibrary) had already landed, so this is
phase262 on top, no sweep/collision.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-261 bounds kept
exactly; phase120 stays undone. Valid GetExitCodeThread
calls (issued thread and GetCurrentThread pseudo handle,
phase257) and bad-handle failures are exact prior.

Proven mismatch from code: ac4_k32_GetExitCodeThread set
ERROR_INVALID_HANDLE(6) for both failure modes, including
a valid/pseudo handle with only the 4-byte out unreadable
- the same conflation phases259/260 fixed in
GetFileSizeEx/GetFileInformationByHandle. Bad out alone
is ERROR_INVALID_PARAMETER.

Fix: ac4_metal_exit_code_thread_error in metal_backend.h
(inlined in kernel32); bad handle stays FALSE/6 checked
first, valid/pseudo handle + unreadable out now FALSE/87,
nothing written either way.

Host: metal_backend_test PASS incl 4 phase262 asserts
(all handle/out combinations), kernel32.c syntax-only
rc0 (gnu11). Phone FPS/blocks NOT proven, occurrence in
1.18/1.19 unproven, no IPA until sure it works / Hamza
named test.
