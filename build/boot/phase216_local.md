# phase216 local - InternetSetCookieExA bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90,941,264,234 B (~90.94GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase215 91c17ff. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: InternetSetCookieExA returned
success for any non-NULL url/name, including empty
and guest-unreadable/unterminated strings, and for
a present unreadable data string, so the guest
believed a cookie was stored that does not exist.

Fix: ac4_metal_cookie_ok in metal_backend.h (inlined
in bootshims) now requires url and name readable
non-empty NUL-terminated and present data readable
NUL-terminated; long strings truncated exact prior,
NULL/empty data exact prior, otherwise FALSE with
ERROR_INVALID_PARAMETER (87). Valid calls exact
prior, guarded systems untouched, phases 121-215
kept, phase120 undone.

Host: metal_backend_test PASS incl 5 phase216 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
