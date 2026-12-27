# phase168 local - remaining string-out guest bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90009324796B (~90.01GB/100GB)
measured, under limit, nothing deleted. Latest was
phase167 5d24381. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch (phase167 class, missed paths):
GetEnvironmentVariableA/W, GetLocaleInfoA/W,
ExpandEnvironmentStringsA and FormatMessageA
(non-alloc) returned the success length even when
the declared buffer was truncated at guest end, so
the bounded put left a partial string the guest
used as whole (path/env/locale/error text).

Fix: ac4_metal_str_out_ok in metal_backend.h
(inlined via guest_ok in kernel32); those calls now
fail 0/INVALID_PARAMETER when the copied span
(need chars, 2*need wide) does not fit guest.
Too-small declared cap keeps exact prior required-
size return. Normal path exact prior, guarded
systems untouched, phases 121-167 kept, phase120
stays undone.

Host: metal_backend_test PASS incl phase168 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
