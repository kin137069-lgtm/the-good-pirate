# phase259 local - GetFileSizeEx error bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,381,396,708B (~91.38GB/100GB) checked,
under limit, nothing deleted. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched. Tasked
as phase258; parallel phase258 (8cf2193, SetHandleCount)
landed during the run and swept this phase's header/test
edits into its commit, so this is phase259 on top: labels
renumbered, kernel32 change committed here, no collision.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-258 bounds kept
exactly; phase120 stays undone. Valid GetFileSizeEx calls
and bad-handle failures are exact prior.

Proven mismatch from code: ac4_k32_GetFileSizeEx set
ERROR_INVALID_HANDLE(6) for both failure modes, including
a valid file handle with only the 8-byte out pointer
unreadable - the split IsWow64Process (phase183/167)
already makes. Bad out alone is ERROR_INVALID_PARAMETER.

Fix: ac4_metal_file_size_ex_error in metal_backend.h
(inlined in kernel32); bad handle stays FALSE/6 checked
first, valid handle + unreadable out now FALSE/87,
nothing written either way.

Host: metal_backend_test PASS incl 4 phase259 asserts
(all handle/out combinations), kernel32.c syntax-only
rc0 (gnu11). Phone FPS/blocks NOT proven, occurrence in
1.18/1.19 unproven, no IPA until sure it works / Hamza
named test.
