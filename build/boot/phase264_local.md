# phase264 local - CreateThread thread-id out bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,624,223,884B (~91.62GB/100GB) checked
first, under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched. Tasked next after phase262;
parallel phase263 (f39296a, ReleaseSemaphore) had already
landed, so this is phase264 on top, no sweep/collision.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-263 bounds kept
exactly; phase120 stays undone. CreateThread with a NULL
or readable lpThreadId, and thread-creation failure
(NULL/ERROR_NOT_ENOUGH_MEMORY), are exact prior.

Proven mismatch from code: ac4_k32_CreateThread wrote the
thread id only `if(guest_ok(c,tidp,4))`, after creating
the thread, then returned its handle even when a non-NULL
lpThreadId did not fit guest memory, so the caller never
got the thread id it asked for - the same optional-out
pattern phase263 fixed in ReleaseSemaphore.

Fix: ac4_metal_create_thread_id_ok in metal_backend.h
(inlined in kernel32); non-NULL unreadable lpThreadId
now NULL/ERROR_INVALID_PARAMETER(87) before any thread
creation, so no thread/handle is created on failure.

Host: metal_backend_test PASS incl 5 phase264 asserts
(NULL/readable/unreadable combinations), kernel32.c
syntax-only rc0 (gnu11). Phone FPS/blocks NOT proven,
occurrence in 1.18/1.19 unproven, no IPA until sure it
works / Hamza named test.
