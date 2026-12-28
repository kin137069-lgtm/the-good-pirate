# phase244 local - HeapAlloc/Free/ReAlloc/Size heap handle bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 (built from phase230)
delivered, Hamza test still pending. Storage
91,376,642,377B (~91.38GB/100GB) checked first, under
limit, nothing deleted. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229
DontCare fix, phase231 traffic logging, phases233-243
bounds kept exactly; phase120 stays undone. Valid
issued-heap calls are exact prior.

Proven mismatch from code: ac4_k32_HeapAlloc,
HeapFree, HeapReAlloc and HeapSize never read arg(c,0),
so NULL, garbage, or unissued heap handles allocated,
freed, realloc'd, or sized real arena blocks. The only
heap sources are GetProcessHeap / PEB ProcessHeap
(AC4_PROCESS_HEAP, k=0) and HeapCreate
(AC4_PROCESS_HEAP+0x100*k, k<G.next_heap), the phase243
issued set; no RtlCreateHeap path exists in src/.

Fix: static heap_handle_ok in kernel32.c (phase243
ac4_metal_heap_handle_ok inlined) gates all four;
invalid heap now HeapAlloc/ReAlloc NULL/87, HeapFree
FALSE/87 (no free), HeapSize -1/87, consistent with
these shims' existing invalid-parameter errors.

Host: metal_backend_test PASS incl 6 phase244 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
