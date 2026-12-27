# phase175 local - affinity mask set - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90000636729B (~90.00GB/100GB)
measured, under limit, nothing deleted. Latest was
phase174 cedde58. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch (set twin of phase166 Get):
GetProcessAffinityMask reports system mask 0x3f
(6 processors), but SetProcessAffinityMask returned
TRUE and SetThreadAffinityMask returned previous
mask 0x3f for every mask, including 0 (no processor)
and bits outside the system mask, which Windows
rejects ERROR_INVALID_PARAMETER (thread form
returns 0).

Fix: ac4_metal_affinity_mask_ok in metal_backend.h
(inlined in kernel32): mask must name at least one
system processor and no others. Normal in-system
masks exact prior, guarded systems untouched,
phases 121-174 kept, phase120 stays undone.

Host: metal_backend_test PASS incl phase175 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
