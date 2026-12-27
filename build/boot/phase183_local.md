# phase183 local - wow64 process handle bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90002027119B (~90.00GB/100GB)
measured, under limit, nothing deleted. Latest was
phase182 801ef44. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch: IsWow64Process returned TRUE for
every handle, including NULL, file/thread handles
and garbage, but the only process handle this
runtime issues is the GetCurrentProcess pseudo
handle; Windows fails ERROR_INVALID_HANDLE for a
non-process handle, so the guest believed it had
queried a process that does not exist.

Fix: ac4_metal_wow64_process_ok in metal_backend.h
(inlined in kernel32 IsWow64Process); pseudo handle
+ fitting out (phase167) exact prior, guarded
systems untouched, phases 121-182 kept, phase120
undone.

Host: metal_backend_test PASS incl phase183 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
