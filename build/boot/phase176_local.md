# phase176 local - thread priority bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90000903877B (~90.00GB/100GB)
measured, under limit, nothing deleted. Latest was
phase175 ca5e4ef. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch (next to phase175 affinity set):
SetThreadPriority returned TRUE for every priority
value and applied it to the host thread, but Windows
accepts only THREAD_PRIORITY_IDLE(-15), LOWEST(-2),
BELOW_NORMAL(-1), NORMAL(0), ABOVE_NORMAL(1),
HIGHEST(2) and TIME_CRITICAL(15); any other value
fails ERROR_INVALID_PARAMETER and leaves the thread
priority unchanged.

Fix: ac4_metal_thread_priority_ok in metal_backend.h
(inlined in kernel32 SetThreadPriority, validated
before stats/host apply). Valid values exact prior,
guarded systems untouched, phases 121-175 kept,
phase120 stays undone.

Host: metal_backend_test PASS incl phase176 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
