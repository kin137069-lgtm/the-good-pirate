# phase273 local - RegQueryValueExA type out bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,626,244,833B (~91.63GB/100GB) checked
under limit, nothing deleted. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched. Tasked
as phase272; a parallel phase272 (348c524, WriteFile
bytes-written) was editing the same files at start, so
this waited for its commit and renumbered to phase273 on
top, no sweep/collision.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-272 bounds kept
exactly; phase120 stays undone. RegQueryValueExA with a
NULL or readable lpType, bad-handle/name failures and
the not-found path are exact prior.

Proven mismatch from code: ac4_boot_RegQueryValueExA
wrote the value type only `if(gok(c,arg(c,3),4))` on a
value hit, then wrote size/data and returned
ERROR_SUCCESS (or ERROR_MORE_DATA) even when a non-NULL
lpType did not fit guest memory, so the caller never
learned the value type - the same optional-out pattern
phases263-272 fixed.

Fix: ac4_metal_reg_type_ok in metal_backend.h (inlined
in bootshims); non-NULL unreadable lpType now 87 before
any size/data write on the hit path, nothing written,
checked after the bad-handle/name paths (and only on a
hit) so those and not-found errors stay exact.

Host: metal_backend_test PASS incl 5 phase273 asserts
(NULL/readable/unreadable combinations), bootshims.c
syntax-only rc0 (gnu11). Phone FPS/blocks NOT proven,
occurrence in 1.18/1.19 unproven, no IPA until sure it
works / Hamza named test.
