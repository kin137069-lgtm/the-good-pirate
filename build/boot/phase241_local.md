# phase241 local - FreeLibrary NULL bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 (phase232, built from
phase230) delivered, Hamza test still pending. Storage
91,341,927,533B (~91.34GB/100GB) checked first, under
limit, nothing deleted. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.
Collision handled: HEAD moved during this run from
phase239 176e2ac to phase240 b857c24 (IsValidLocale),
so this work renumbered phase240 -> phase241 on top.

Guarded: 1.18/1.19 gains and phase229 DontCare fix,
phase231 traffic logging, phases233-240 bounds kept
exactly; phase120 stays undone. This shim is not in the
render/menu/save path; every non-NULL FreeLibrary
handle is exact prior (known module TRUE, unknown
FALSE, no error-code change).

Proven mismatch from code: ac4_k32_FreeLibrary
returned module_name(arg)!=NULL, and module_name(0)
aliases the exe ("AC4BFSP.exe") for GetModuleHandle
semantics, so FreeLibrary(NULL) returned TRUE. The
GetProcAddress shim already documents that this alias
must not leak to other APIs. NULL is not a
loaded-module handle.

Fix: ac4_metal_free_library_ok in metal_backend.h
(inlined in kernel32) requires handle!=0. NULL now
returns FALSE with ERROR_INVALID_HANDLE (6).

Host: metal_backend_test PASS incl 6 phase241 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
