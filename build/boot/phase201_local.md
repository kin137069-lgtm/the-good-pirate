# phase201 local - co-init argument bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90,353,880,951 B (~90.35GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase200 e390c48. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: CoInitialize/CoInitializeEx returned
S_OK for every argument, including a non-NULL
pvReserved (documented must be NULL) and unknown
dwCoInit bits, so the guest believed COM was
initialised with a threading model that does not exist.

Fix: ac4_metal_co_init_ok in metal_backend.h (inlined
in bootshims); success now needs pvReserved NULL and,
for Ex, only COINIT_APARTMENTTHREADED(2)/
DISABLE_OLE1DDE(4)/SPEED_OVER_MEMORY(8) bits
(MULTITHREADED is 0); anything else fails E_INVALIDARG.
Valid calls exact prior. Guarded systems untouched,
phases 121-200 kept, phase120 undone.

Host: metal_backend_test PASS incl phase201 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
