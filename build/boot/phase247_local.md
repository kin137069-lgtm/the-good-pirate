# phase247 local - LocalAlloc uFlags bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 (built from phase230)
delivered, Hamza test still pending. Storage
91,578,849,615B (~91.58GB/100GB) checked, under limit,
nothing deleted. Dirty tools/build_fast.sh + untracked
join tools/phase101_budget.py untouched. A parallel
phase246 landed first (79bed3c); this is phase247 on top.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229
DontCare fix, phase231 traffic logging, phases233-246
bounds kept exactly; phase120 stays undone. Valid
LocalAlloc calls are exact prior.

Proven mismatch from code: ac4_k32_LocalAlloc only ever
read LMEM_ZEROINIT(0x40), so any unknown uFlags bit
allocated anyway. Documented LMEM_VALID_FLAGS is 0x0f72
(MOVEABLE 2, NOCOMPACT 0x10, NODISCARD 0x20, ZEROINIT
0x40, DISCARDABLE 0xf00); LMEM_FIXED is 0, LPTR 0x40,
LHND 0x42. LMEM_MODIFY(0x80) is a LocalReAlloc flag,
not valid here.

Fix: ac4_metal_local_alloc_flags_ok in metal_backend.h
(inlined in kernel32) gates LocalAlloc; invalid now
NULL/87 ERROR_INVALID_PARAMETER, no allocation. No heap
state changes otherwise.

Host: metal_backend_test PASS incl 7 phase247 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
