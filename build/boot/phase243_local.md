# phase243 local - HeapSet/QueryInformation heap handle bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 (built from phase230)
delivered, Hamza test still pending. Storage
91,348,727,655B (~91.35GB/100GB) checked first, under
limit, nothing deleted. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.
Note: phase241/242 landed in parallel after phase240,
so this next local work is phase243 on top of phase242.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229
DontCare fix, phase231 traffic logging, phases233-242
bounds kept exactly; phase120 stays undone. Valid
issued-heap calls are exact prior.

Proven mismatch from code: ac4_k32_HeapSetInformation
and ac4_k32_HeapQueryInformation never read arg(c,0),
so NULL, garbage, or unissued heap handles succeeded
for an otherwise valid class/buffer. Issued heaps here
are AC4_PROCESS_HEAP+0x100*k, k<G.next_heap (process
heap k=0, HeapCreate k>=1, PEB ProcessHeap same base).

Fix: ac4_metal_heap_handle_ok in metal_backend.h
(inlined in kernel32) requires exactly an issued heap;
invalid heap now FALSE/87 ERROR_INVALID_PARAMETER,
consistent with these shims' existing invalid
class/buffer error. No heap state changes either way.

Host: metal_backend_test PASS incl 6 phase243 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
