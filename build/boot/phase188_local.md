# phase188 local - write console bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90003119295B (~90.00GB/100GB)
measured, under limit, nothing deleted. Latest was
phase187 436554a. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch: WriteConsoleW returned TRUE for
every handle and reported the full length even when
the buffer was truncated at guest end (bounded loop
wrote only a prefix), so the guest believed text was
written to a console that does not exist. The only
console output handles this runtime issues are
std-out and std-err.

Fix: ac4_metal_write_console_ok in metal_backend.h
(inlined in kernel32); success needs std-out/std-err,
whole buffer fitting guest memory (zero length needs
no buffer), and reserved argument NULL as documented,
else FALSE/ERROR_INVALID_HANDLE or
ERROR_INVALID_PARAMETER. Normal writes exact prior.
Guarded systems untouched, phases 121-187 kept,
phase120 undone.

Host: metal_backend_test PASS incl phase188 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
