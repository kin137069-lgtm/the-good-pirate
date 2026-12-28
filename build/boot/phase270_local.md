# phase270 local - RegCreateKeyExA disposition out bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,626,015,575B (~91.63GB/100GB) checked
first, under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked next after phase268; parallel phase269
(017a8b3, WriteConsoleW) had landed first, so this is
phase270 on top. A parallel ReadFile edit briefly appeared
in the working tree and vanished uncommitted, so this
phase took a distinct function, no sweep/collision.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-269 bounds kept
exactly; phase120 stays undone. RegCreateKeyExA with a
NULL or readable lpdwDisposition, RegOpenKeyExA, and the
bad-out/subkey/path/arg2 failures are exact prior.

Proven mismatch from code: reg_open_common wrote the
disposition only `if(create&&gok(c,arg(c,8),4))`, after
already adding the key and issuing a handle, then
returned ERROR_SUCCESS even when a non-NULL
lpdwDisposition did not fit guest memory, so the caller
never learned whether the key was created or opened
existing - the same optional-out pattern phases263-269
fixed.

Fix: ac4_metal_reg_disposition_ok in metal_backend.h
(inlined in bootshims); non-NULL unreadable
lpdwDisposition now returns 87 before any key/handle
creation, nothing written, checked after the bad-out/
subkey/path/arg2 paths so their errors stay exact.

Host: metal_backend_test PASS incl 5 phase270 asserts
(NULL/readable/unreadable combinations), bootshims.c
syntax-only rc0 (gnu11). Phone FPS/blocks NOT proven,
occurrence in 1.18/1.19 unproven, no IPA until sure it
works / Hamza named test.
