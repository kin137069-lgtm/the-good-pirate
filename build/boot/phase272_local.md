# phase272 local - WriteFile bytes-written out bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,625,937,186B (~91.63GB/100GB) checked
under limit, nothing deleted. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched. Tasked
next after phase270; parallel phase271 63deb7f (ReadFile
bytes-read) had already landed, so this is phase272 on top.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-271 bounds kept
exactly; phase120 stays undone. WriteFile with NULL or
readable lpNumberOfBytesWritten and bad-buffer/handle/
dir/access/overlapped failures are exact prior.

Proven mismatch from code: ac4_k32_WriteFile wrote the
bytes-written count only `if(guest_ok(c,outp,4))`, after
already writing (file pointer moved), then returned TRUE
even when non-NULL lpNumberOfBytesWritten did not fit
guest memory, so caller never learned bytes written -
same optional-out pattern phases263-271 fixed. The
stdout/stderr path likewise returned TRUE unreadable.

Fix: ac4_metal_bytes_written_ok in metal_backend.h
(inlined in kernel32); non-NULL unreadable out now
FALSE/ERROR_INVALID_PARAMETER(87) before any write,
nothing written, checked after bad-buffer (and after
handle/dir/access/overlapped on file path) so those
errors stay exact.

Host: metal_backend_test PASS incl 5 phase272 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/blocks NOT
proven, occurrence in 1.18/1.19 unproven, no IPA until
sure it works / Hamza named test.
