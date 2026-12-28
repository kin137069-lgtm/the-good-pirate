# phase255 local - SystemTimeToFileTime date bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,379,554,545B (~91.38GB/100GB) checked
first, under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Task was next after phase252; parallel phase253
(464876c) and phase254 (e357352) landed first, so this is
phase255 on top, no collision/sweep.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-254 bounds kept
exactly; phase120 stays undone. Valid-date
SystemTimeToFileTime calls are exact prior.

Proven mismatch from code: ac4_k32_SystemTimeToFileTime
used a fixed month table with Feb=29 (and 31 for 30-day
months) and allowed ss<=60, so impossible dates such as
2023-02-29, 1900-02-29, Apr 31 and second 60 converted
successfully, timegm normalising them into a different
day. Documented SYSTEMTIME is a real calendar date with
seconds 0-59.

Fix: ac4_metal_system_time_ok in metal_backend.h (inlined
in kernel32 with leap-year month lengths); impossible
dates now return FALSE with ERROR_INVALID_PARAMETER(87),
nothing written. Valid dates exact prior (conversion and
millisecond handling unchanged).

Host: metal_backend_test PASS incl 8 phase255 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/blocks NOT
proven, occurrence in 1.18/1.19 unproven, no IPA until sure
it works / Hamza named test.
