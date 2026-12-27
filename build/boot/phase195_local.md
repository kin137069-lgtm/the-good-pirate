# phase195 local - free BSTR bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90111204247B (~90.11GB/100GB)
measured, under limit, nothing deleted. Latest was
phase194 3417c03. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch: SysFreeString was a no-op, so every
BSTR from SysAllocString/Len/ReAlloc leaked its heap
block forever (phase191 class).

Fix: ac4_metal_free_bstr_ok in metal_backend.h
(inlined in bootshims); really free bstr-4, the
length-prefix block start our allocs publish. NULL
is a legal no-op, bstr<4 cannot name a prefix, and
ac4_heap_free validates heap magic so garbage and
double-free stay no-ops. Return exact prior (void).
Guarded systems untouched, phases 121-194 kept,
phase120 undone.

Host: metal_backend_test PASS incl phase195 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
