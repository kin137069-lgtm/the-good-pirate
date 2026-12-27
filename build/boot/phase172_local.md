# phase172 local - wide-span guest bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90010077197B (~90.01GB/100GB)
measured, under limit, nothing deleted. Latest was
phase171 2e2de89. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch (phase164-171 class, missed paths):
LCMapStringW checked the source span and declared
dst cap but never that dst itself fit guest, then
mem_w16 wrote past the guest allocation for a dst
truncated at guest end and returned the length as
success. GetStringTypeW scanned a NUL-terminated
source with unbounded mem_r16 and wrote its type
array the same way, returning TRUE for truncated
src/out (mem_r16/mem_w16 are unchecked memcpy).

Fix: ac4_metal_wide_span_ok in metal_backend.h
(inlined via guest_ok in kernel32); LCMapStringW
fails 0/INVALID_PARAMETER when the 2*slen dst span
does not fit, GetStringTypeW bounded-scans and
fails 0/INVALID_PARAMETER when src (incl. NUL) or
out span does not fit. Normal path exact prior,
guarded systems untouched, phases 121-171 kept,
phase120 stays undone.

Host: metal_backend_test PASS incl phase172 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
