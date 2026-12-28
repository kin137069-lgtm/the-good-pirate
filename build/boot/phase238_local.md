# phase238 local - LockFileEx flags/reserved bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 (phase232, built from
phase230) delivered, Hamza test still pending. Storage
91,095,274,781B (~91.10GB/100GB) checked first, under
limit, nothing deleted. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Guarded: 1.18/1.19 gains and phase229 DontCare fix,
phase231 traffic logging, phases233-237 bounds kept
exactly; phase120 stays undone. This shim is not in the
render/menu/save path; valid LockFileEx calls (flags
subset of 1|2, reserved 0) are exact prior, including
exclusive/fail-immediately lock semantics and the
overlapped status write on success.

Proven mismatch from code: ac4_k32_LockFileEx read only
flags bits 1 and 2 and never read arg(c,2) dwReserved,
so unknown flag bits were silently dropped and any
reserved value was accepted while a lock was taken,
instead of failing as documented (dwFlags only
LOCKFILE_FAIL_IMMEDIATELY|LOCKFILE_EXCLUSIVE_LOCK,
dwReserved must be zero).

Fix: ac4_metal_lockfileex_args_ok in metal_backend.h
(inlined in kernel32) requires reserved==0 and
(flags&~3)==0. Rejects return FALSE with
ERROR_INVALID_PARAMETER (87) before any lock attempt,
so no lock is taken and overlapped is untouched.

Host: metal_backend_test PASS incl 8 phase238 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
