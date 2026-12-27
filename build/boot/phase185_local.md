# phase185 local - process handle bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90002518430B (~90.00GB/100GB)
measured, under limit, nothing deleted. Latest was
phase184 b16a24a. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch: Get/SetProcessAffinityMask and
SetPriorityClass ignored their handle entirely,
reporting success for NULL, thread/file handles and
garbage, but Windows requires a process handle and
fails ERROR_INVALID_HANDLE otherwise, so the guest
believed affinity/priority was read/set on a process
that does not exist. The only process handle this
runtime issues is the GetCurrentProcess pseudo
handle (phase183).

Fix: ac4_metal_process_handle_ok in metal_backend.h
(inlined in kernel32 all three sites); pseudo
handle exact prior, guarded systems untouched,
phases 121-184 kept, phase120 undone.

Host: metal_backend_test PASS incl phase185 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
