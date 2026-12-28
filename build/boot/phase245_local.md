# phase245 local - HeapCreate args bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 (built from phase230)
delivered, Hamza test still pending. Storage
91,373,317,053B (~91.37GB/100GB) checked, under limit,
nothing deleted. Dirty tools/build_fast.sh + untracked
join tools/phase101_budget.py untouched. A parallel
phase244 landed first (d187dd3); this is phase245 on top.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229
DontCare fix, phase231 traffic logging, phases233-244
bounds kept exactly; phase120 stays undone. Valid
HeapCreate calls are exact prior.

Proven mismatch from code: ac4_k32_HeapCreate never
read any argument, so unknown flOptions bits and
dwInitialSize greater than a nonzero dwMaximumSize
issued a heap handle anyway. Documented flOptions are
HEAP_NO_SERIALIZE(1), HEAP_GENERATE_EXCEPTIONS(4),
HEAP_CREATE_ENABLE_EXECUTE(0x40000); a fixed-size heap
(maximum nonzero) cannot start larger than its maximum.

Fix: ac4_metal_heap_create_ok in metal_backend.h
(inlined in kernel32) gates HeapCreate; invalid now
NULL/87 ERROR_INVALID_PARAMETER and no handle issued
(next_heap unchanged, so phase243/244 issued set is
not polluted). No heap state changes otherwise.

Host: metal_backend_test PASS incl 6 phase245 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
