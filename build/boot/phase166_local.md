# phase166 local - kernel32 required-out gate - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90008726959B (~90.01GB/100GB)
measured, under limit, nothing deleted. Latest was
phase165 bac96d5. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch (phase161-165 class, missed paths):
GetDiskFreeSpaceA/W returned TRUE even when one of
its four required [out] DWORDs (not optional, unlike
the Ex form) was null or truncated at guest end, and
GetProcessAffinityMask did the same for its two mask
outs, so nothing was written there and the guest read
garbage as success. FormatMessageA ALLOCATE_BUFFER
returned the length even when the buf out did not fit
(losing the alloc) or the alloc failed. UPLAY_
GetNextEvent already returns 0, so it is not this.

Fix: ac4_metal_required_outs4_ok in metal_backend.h
(inlined via guest_ok in kernel32); those calls now
fail (FALSE/0, INVALID_PARAMETER, or NOT_ENOUGH_
MEMORY on alloc failure, checked before allocating)
when a required out does not fit. Normal path exact
prior, guarded systems untouched, phases 121-165
kept, phase120 stays undone.

Host: metal_backend_test PASS incl phase166 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
