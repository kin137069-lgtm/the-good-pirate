# phase246 local - HeapAlloc/Free/ReAlloc/Size flags bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 (built from phase230)
delivered, Hamza test still pending. Storage
91,377,504,703B (~91.38GB/100GB) checked first, under
limit, nothing deleted. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229
DontCare fix, phase231 traffic logging, phases233-245
bounds kept exactly; phase120 stays undone. Valid
documented-flag calls are exact prior.

Proven mismatch from code: HeapAlloc/Free/ReAlloc/Size
only ever read the HEAP_ZERO_MEMORY(8) and
HEAP_REALLOC_IN_PLACE_ONLY(0x10) bits, so any unknown
dwFlags bit succeeded on a real arena block. Documented
masks are Alloc NO_SERIALIZE(1)|GENERATE_EXCEPTIONS(4)|
ZERO_MEMORY(8), Free/Size NO_SERIALIZE only, ReAlloc
Alloc mask|REALLOC_IN_PLACE_ONLY.

Fix: ac4_metal_heap_flags_ok in metal_backend.h
(inlined in kernel32) gates all four; invalid now
HeapAlloc/ReAlloc NULL/87, HeapFree FALSE/87 (no free,
counted as a free fail as before), HeapSize -1/87
ERROR_INVALID_PARAMETER. No heap state changes otherwise.

Host: metal_backend_test PASS incl 7 phase246 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
