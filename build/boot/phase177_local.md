# phase177 local - priority class bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90000946509B (~90.00GB/100GB)
measured, under limit, nothing deleted. Latest was
phase176 7643d6a. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch (next to phase176 thread priority):
SetPriorityClass returned TRUE for every class
value, but Windows accepts only one priority class:
IDLE(0x40), BELOW_NORMAL(0x4000), NORMAL(0x20),
ABOVE_NORMAL(0x8000), HIGH(0x80) or REALTIME(0x100),
optionally with a single
PROCESS_MODE_BACKGROUND_BEGIN(0x100000) or
_END(0x200000); anything else fails
ERROR_INVALID_PARAMETER and leaves the class
unchanged.

Fix: ac4_metal_priority_class_ok in metal_backend.h
(inlined in kernel32 SetPriorityClass). Valid values
exact prior, guarded systems untouched, phases
121-176 kept, phase120 stays undone.

Host: metal_backend_test PASS incl phase177 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
