# phase271 local - ReadFile bytes-read out bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,625,676,217B (~91.63GB/100GB) checked
under limit, nothing deleted. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched. Tasked
as phase270; a parallel phase was editing the same files
at start, so this waited for its commit (phase270
7faf24b, RegCreateKeyExA disposition) and renumbered to
phase271 on top, no sweep/collision; the conflicting
first attempt was undone exactly before waiting.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-270 bounds kept
exactly; phase120 stays undone. ReadFile with a NULL or
readable lpNumberOfBytesRead and the bad-buffer/handle/
dir/access/overlapped failures are exact prior.

Proven mismatch from code: ac4_k32_ReadFile wrote the
bytes-read count only `if(guest_ok(c,outp,4))`, after
already transferring (file pointer moved), then returned
TRUE even when a non-NULL lpNumberOfBytesRead did not
fit guest memory, so the caller never learned how many
bytes were read - the same optional-out pattern
phases263-270 fixed. The stdin EOF path likewise
returned TRUE with an unreadable out.

Fix: ac4_metal_bytes_read_ok in metal_backend.h (inlined
in kernel32); non-NULL unreadable lpNumberOfBytesRead
now FALSE/ERROR_INVALID_PARAMETER(87) before any
transfer, nothing written, checked after the
bad-buffer/handle/dir/access/overlapped paths (and on
the stdin EOF path) so their errors stay exact.

Host: metal_backend_test PASS incl 5 phase271 asserts
(NULL/readable/unreadable combinations), kernel32.c
syntax-only rc0 (gnu11). Phone FPS/blocks NOT proven,
occurrence in 1.18/1.19 unproven, no IPA until sure it
works / Hamza named test.
