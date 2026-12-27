# phase169 local - profile string guest bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90009468463B (~90.01GB/100GB)
measured, under limit, nothing deleted. Latest was
phase168 226f2e8. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch (phase167/168 class, missed path):
GetPrivateProfileStringW default paths returned
strlen(default) even when cap truncated the copy or
the buffer was truncated at guest end, so the bounded
put left a partial ini value reported whole; only the
found-value path used the Win32 cap-1 truncation
return, and it too ignored guest fit. The guest-Low
"0" paths likewise returned 1 without guest fit.

Fix: ac4_metal_profile_str_chars/_ok in
metal_backend.h (inlined via guest_ok in kernel32
profile_put_wstr); copied chars min(len,cap-1) must
fit guest with NUL or return 0, no-buffer/cap-0
returns exact prior per path, name-list path
(phase156) untouched. Normal path exact prior,
guarded systems untouched, phases 121-168 kept,
phase120 stays undone.

Host: metal_backend_test PASS incl phase169 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
