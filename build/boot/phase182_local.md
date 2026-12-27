# phase182 local - thread priority boost handle bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90001980480B (~90.00GB/100GB)
measured, under limit, nothing deleted. Latest was
phase181 59812cf. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch: SetThreadPriorityBoost returned
TRUE for every handle, including NULL, file/event
handles and garbage, but Windows requires a thread
handle (GetCurrentThread pseudo handle counts) and
fails ERROR_INVALID_HANDLE otherwise, so the guest
believed boost was set on a nonexistent thread.

Fix: ac4_metal_thread_boost_ok in metal_backend.h
(inlined via handle_get/H_THREAD + pseudo check in
kernel32 SetThreadPriorityBoost); valid thread /
pseudo handles exact prior, guarded systems
untouched, phases 121-181 kept, phase120 undone.

Host: metal_backend_test PASS incl phase182 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
