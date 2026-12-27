# phase193 local - processor feature bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90111181107B (~90.11GB/100GB)
measured, under limit, nothing deleted. Latest was
phase192 20f22f6. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch: IsProcessorFeaturePresent returned
TRUE for every feature except 0/1/21, including AVX/
AVX2/AVX512, XSAVE, 3DNow, ARM/PPC/Alpha features
and unknown ids, while CPUID here advertises plain
SSE2/SSE3/SSSE3/SSE4.1/SSE4.2 with no VEX (lifter
has no AVX), so guest dispatch could pick code
paths the lifter cannot execute.

Fix: ac4_metal_processor_feature_ok in
metal_backend.h (inlined in kernel32); TRUE only
for implemented x86 set CMPXCHG8B(2) MMX(3) SSE(6)
RDTSC(8) PAE(9) SSE2(10) SSE-DAZ(11) NX(12)
SSE3(13) CMPXCHG16B(14) SSSE3(36) SSE4.1(37)
SSE4.2(38), exact prior for those. Guarded systems
untouched, phases 121-192 kept, phase120 undone.

Host: metal_backend_test PASS incl phase193 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
