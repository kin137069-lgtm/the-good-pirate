# phase269 local - WriteConsoleW chars-written out bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,625,758,443B (~91.63GB/100GB) checked
first, under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked as phase268; parallel phase268 (774a8b0,
VirtualProtect) was editing the same files at start, so
this waited for its commit and renumbered to phase269 on
top, no sweep/collision.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-268 bounds kept
exactly; phase120 stays undone. WriteConsoleW with a
NULL or readable lpNumberOfCharsWritten and the phase188
bad-handle/buffer/reserved failures are exact prior.

Proven mismatch from code: ac4_k32_WriteConsoleW wrote
the chars-written count only
`if(guest_ok(c,arg(c,3),4))`, after already writing the
characters to stderr, then returned TRUE even when a
non-NULL lpNumberOfCharsWritten did not fit guest memory,
so the caller never learned how many characters were
written - the same optional-out pattern phases263-268
fixed.

Fix: ac4_metal_chars_written_ok in metal_backend.h
(inlined in kernel32); non-NULL unreadable
lpNumberOfCharsWritten now FALSE/
ERROR_INVALID_PARAMETER(87) before any character is
written, nothing written, checked after the phase188
handle/buffer/reserved paths so their errors stay exact.

Host: metal_backend_test PASS incl 5 phase269 asserts
(NULL/readable/unreadable combinations), kernel32.c
syntax-only rc0 (gnu11). Phone FPS/blocks NOT proven,
occurrence in 1.18/1.19 unproven, no IPA until sure it
works / Hamza named test.
