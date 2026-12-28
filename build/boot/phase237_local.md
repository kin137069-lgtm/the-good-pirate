# phase237 local - ReleaseSemaphore count bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 (phase232, built from
phase230) delivered, Hamza test still pending. Storage
91,094,892,121B (~91.09GB/100GB) checked first, under
limit, nothing deleted. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Guarded: 1.18/1.19 gains and phase229 DontCare fix,
phase231 traffic logging, phases233-236 bounds kept
exactly; phase120 stays undone. This shim is not in the
render/menu/save path; valid semaphore releases are
exact prior (previous-count write, count increase,
waiter broadcast, TRUE).

Proven mismatch from code: ac4_k32_ReleaseSemaphore
never validated arg(c,1) lReleaseCount, so a zero or
negative release shrank the semaphore count and a
release past lMaximumCount was silently clamped, both
returning TRUE instead of failing as documented.

Fix: ac4_metal_semaphore_release_ok in metal_backend.h
(inlined in kernel32) requires release>0 and
count+release<=maximum. Release<=0 now returns FALSE
with ERROR_INVALID_PARAMETER (87); over-maximum returns
FALSE with ERROR_TOO_MANY_POSTS (298); rejects write
nothing (count and previous-count out-param untouched).
Note: a parallel phase237 attempt had already added the
same helper to metal_backend.h uncommitted; that helper
was adopted as-is and the duplicate removed, so there
is exactly one phase237.

Host: metal_backend_test PASS incl 10 phase237 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
