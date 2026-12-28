# phase235 local - ExtEscape buffer bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent; private
test 1.19 (phase232, from phase230) delivered, Hamza test
pending. Storage 91,237,856,018B (~91.24GB/100GB) checked
first, 91,238,125,811B at host proof, under limit, nothing
deleted. Dirty tools/build_fast.sh + untracked tools files
untouched. Collision handled: a parallel stuck-check agent
committed phase234 (2845478, RegOpen/Create arg2) while this
work was in flight in the same files; this work was pulled
back out exactly, then reapplied as phase235 on top of
phase234, so nothing was swept or duplicated.

Guarded: 1.18 gains (err48->1, menu fps16-25.5 sound/
control OK, wholegame 10279 bad0, save seed + manual
fallback, 640x360, census ALL_THERE, all-14194 building)
and phase229 DontCare sig+blacklist kept exactly; undo
phase229 only if Hamza 1.19 test says blocks unchanged
(not yet). Phase231 traffic logging and phase234 kept,
phase120 stays undone. This shim is not in render/menu/
save path.

Proven mismatch from code: ac4_boot_ExtEscape never read
arg(c,2) cbInput, arg(c,3) lpszInData, arg(c,4) cbOutput
or arg(c,5) lpszOutData, so negative sizes or a nonzero
size with a NULL/unreadable buffer returned 0 ("escape
not implemented") instead of an error (<0), and the guest
could believe a malformed escape was merely unsupported.

Fix: ac4_metal_ext_escape_args_ok in metal_backend.h
(inlined in bootshims) requires both sizes non-negative
and a readable guest span for any nonzero size; zero
sizes need no buffer. Valid calls exact prior (return 0,
not implemented, invalid DC still -1 first); invalid
buffer shapes fail -1 with ERROR_INVALID_PARAMETER (87).

Host: metal_backend_test PASS incl 7 phase235 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks NOT
proven, occurrence in 1.18/1.19 unproven, faulting
resource still unisolated, no IPA until sure it works /
Hamza named test.
