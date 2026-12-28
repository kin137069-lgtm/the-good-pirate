# phase261 local - FreeLibrary unknown-module error bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,623,026,733B (~91.62GB/100GB) checked,
under limit, nothing deleted. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched. Tasked
as phase260; parallel phase260 (443ce9c,
GetFileInformationByHandle) was editing the same files
uncommitted at start, so this waited for its commit and
renumbered to phase261 on top, no sweep/collision.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-260 bounds kept
exactly; phase120 stays undone. FreeLibrary NULL
(FALSE/6, phase241) and known-module (TRUE, no error
written) calls are exact prior.

Proven mismatch from code: ac4_k32_FreeLibrary returned
FALSE for a non-NULL unknown module handle but never set
last-error, so GetLastError reported a stale code.
Documented failure is FALSE plus extended error info;
unknown module is ERROR_MOD_NOT_FOUND(126), the code
LoadLibrary/GetModuleHandle/GetProcAddress already use
in this file for an unknown module.

Fix: ac4_metal_free_library_error in metal_backend.h
(inlined in kernel32); NULL stays FALSE/6, known module
stays TRUE, unknown module now FALSE/126.

Host: metal_backend_test PASS incl 6 phase261 asserts
(NULL/known/unknown combinations), kernel32.c
syntax-only rc0 (gnu11). Phone FPS/blocks NOT proven,
occurrence in 1.18/1.19 unproven, no IPA until sure it
works / Hamza named test.
