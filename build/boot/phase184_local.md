# phase184 local - thread setter handle bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90002348406B (~90.00GB/100GB)
measured, under limit, nothing deleted. Latest was
phase183 55952fc. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch: SetThreadAffinityMask and
SetThreadPriority reported success for every handle,
including NULL, file/event handles and garbage
(phase182 fixed the priority-boost twin only), but
Windows requires a thread handle (the
GetCurrentThread pseudo handle counts) and fails
ERROR_INVALID_HANDLE otherwise, so the guest
believed affinity/priority was set on a thread that
does not exist.

Fix: ac4_metal_thread_setter_ok in metal_backend.h
(inlined in kernel32 both setters); valid thread /
pseudo handles exact prior, guarded systems
untouched, phases 121-183 kept, phase120 undone.

Host: metal_backend_test PASS incl phase184 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
