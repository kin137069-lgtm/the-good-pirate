# phase187 local - console flush handle bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90002871245B (~90.00GB/100GB)
measured, under limit, nothing deleted. Latest was
phase186 a42f27d. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch: FlushConsoleInputBuffer returned
TRUE for every handle, including NULL, file/event
handles and garbage, but Windows requires a console
input handle and fails ERROR_INVALID_HANDLE
otherwise, so the guest believed input was flushed
on a handle that is not console input. The only
console input handle this runtime issues is std-in.

Fix: ac4_metal_console_flush_ok in metal_backend.h
(inlined in kernel32); std-in exact prior TRUE,
anything else FALSE/ERROR_INVALID_HANDLE. Guarded
systems untouched, phases 121-186 kept, phase120
undone.

Host: metal_backend_test PASS incl phase187 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
