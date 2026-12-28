# phase251 local - GetTimeZoneInformation failure error bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 (built from phase230)
delivered, Hamza test still pending. Storage
91,378,890,979B (~91.38GB/100GB) checked, under limit,
nothing deleted. Dirty tools/build_fast.sh + untracked
join tools/phase101_budget.py untouched. A parallel
phase250 landed first (458289a, VirtualAlloc
flAllocationType bound); this is phase251 on top, no
collision.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229
DontCare fix, phase231 traffic logging, phases233-250
bounds kept exactly; phase120 stays undone. Valid
GetTimeZoneInformation calls are exact prior.

Proven mismatch from code: ac4_k32_GetTimeZoneInformation
returned TIME_ZONE_ID_INVALID(0xffffffff) for an
unreadable 172B buffer but never called set_err, so a
following GetLastError reported whatever stale code an
earlier call left. Documented failure is that return
plus extended error information via GetLastError;
success returns TIME_ZONE_ID_STANDARD(1) here.

Fix: ac4_metal_timezone_info_error in metal_backend.h
(inlined in kernel32 as set_err on the failure path)
gates the error write; unreadable buffer now returns
TIME_ZONE_ID_INVALID with ERROR_INVALID_PARAMETER(87),
nothing written. Readable buffer exact prior.

Host: metal_backend_test PASS incl 4 phase251 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
