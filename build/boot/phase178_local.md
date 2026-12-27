# phase178 local - std handle selector bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90001205838B (~90.00GB/100GB)
measured, under limit, nothing deleted. Latest was
phase177 c15ca28. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch: SetStdHandle returned TRUE for
every selector, but Windows accepts only
STD_INPUT_HANDLE(-10), STD_OUTPUT_HANDLE(-11) or
STD_ERROR_HANDLE(-12); any other selector fails
ERROR_INVALID_PARAMETER and changes nothing.

Fix: ac4_metal_std_handle_ok in metal_backend.h
(inlined in kernel32 SetStdHandle). Valid selectors
exact prior, guarded systems untouched, phases
121-177 kept, phase120 stays undone.

Host: metal_backend_test PASS incl phase178 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
