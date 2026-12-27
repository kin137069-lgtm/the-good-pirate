# phase167 local - kernel32 string-out guest bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90008940115B (~90.01GB/100GB)
measured, under limit, nothing deleted. Latest was
phase166 40ac72d. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch (phase161-166 class, missed paths):
IsWow64Process returned TRUE even when its required
BOOL out was null or truncated at guest end, and
GetCurrentDirectoryA/W, GetModuleFileNameA/W,
GetFullPathNameA/W, GetTempPathA/W and
GetLogicalDriveStringsA returned the length even
when the out buffer ended before the copied string
+ NUL fit guest memory, so the bounded put wrote a
partial string the guest then used as a path.
GetLogicalDriveStringsA also returned 4 (success)
for a too-small buffer instead of the required 5.

Fix: ac4_metal_str_out_bytes in metal_backend.h
(inlined via guest_ok in kernel32); those calls now
fail (0/FALSE, INVALID_PARAMETER) when the copied
span, or a non-NULL GetFullPathName filepart out,
does not fit; too-small drive-strings returns the
required 5. Normal path exact prior, guarded
systems untouched, phases 121-166 kept, phase120
stays undone.

Host: metal_backend_test PASS incl phase167 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
