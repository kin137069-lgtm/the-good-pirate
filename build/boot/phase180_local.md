# phase180 local - filetime optional-pointer bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90001628826B (~90.00GB/100GB)
measured, under limit, nothing deleted. Latest was
phase179 1e99b7a. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch: GetFileTime/SetFileTime FILETIME
pointers are optional (NULL legal), but a non-NULL
pointer truncated at guest end was silently
skipped/ignored while TRUE was returned, leaving
the guest to read garbage times or believe a time
was applied.

Fix: ac4_metal_filetime_ptrs_ok in metal_backend.h
(inlined via guest_ok in kernel32 GetFileTime /
SetFileTime); success now needs every non-NULL
pointer's 8-byte span to fit guest memory, else
FALSE/ERROR_INVALID_PARAMETER. NULL/valid pointers
exact prior, guarded systems untouched, phases
121-179 kept, phase120 stays undone.

Host: metal_backend_test PASS incl phase180 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
