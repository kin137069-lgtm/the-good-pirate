# phase250 local - VirtualAlloc flAllocationType bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 (built from phase230)
delivered, Hamza test still pending. Storage
91,378,577,490B (~91.38GB/100GB) checked first, under
limit, nothing deleted. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.
Tasked as next after phase248; parallel phase249
(6bc59da, LocalFree error bound) had already landed,
so this is phase250 on top, no collision.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229
DontCare fix, phase231 traffic logging, phases233-249
bounds kept exactly; phase120 stays undone. Valid
VirtualAlloc calls are exact prior.

Proven mismatch from code: ac4_k32_VirtualAlloc only
required one of MEM_COMMIT(0x1000)/MEM_RESERVE
(0x2000)/MEM_RESET(0x80000), so unknown
flAllocationType bits (e.g. MEM_DECOMMIT 0x4000,
MEM_RELEASE 0x8000, MEM_FREE 0x10000) still allocated
a real reservation. Documented allocation types are
those three plus MEM_TOP_DOWN(0x100000),
MEM_WRITE_WATCH(0x200000), MEM_PHYSICAL(0x400000),
MEM_RESET_UNDO(0x1000000), MEM_LARGE_PAGES
(0x20000000): mask 0x21783000.

Fix: ac4_metal_virtual_alloc_type_ok in
metal_backend.h (inlined in kernel32) gates
VirtualAlloc; invalid now NULL/87
ERROR_INVALID_PARAMETER, no allocation.

Host: metal_backend_test PASS incl 8 phase250 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
