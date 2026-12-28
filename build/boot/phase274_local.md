# phase274 local - RegQueryValueExA data-size out bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,626,559,742B (~91.63GB/100GB) checked
under limit, nothing deleted. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched. No
parallel phase274 was editing at start (HEAD phase273
65f5254), no renumber needed.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-273 bounds kept
exactly; phase120 stays undone. RegQueryValueExA with a
NULL or readable lpcbData, bad-handle/name failures and
the not-found path are exact prior.

Proven mismatch from code: ac4_boot_RegQueryValueExA
read capacity only `if(gok(c,arg(c,5),4))` (else 0) and
wrote the value size only under the same check on a
value hit, after writing the type, then returned
ERROR_SUCCESS when lpData was NULL (size query) or the
value was zero-length, even when a non-NULL lpcbData
did not fit guest memory, so the caller never learned
the value size - the same optional-out pattern
phases263-273 fixed.

Fix: ac4_metal_reg_data_size_ok in metal_backend.h
(inlined in bootshims); non-NULL unreadable lpcbData
now 87 before any type/size/data write on the hit
path, nothing written, checked after the bad-handle/
name and phase273 lpType paths (and only on a hit) so
those and not-found errors stay exact.

Host: metal_backend_test PASS incl 5 phase274 asserts
(NULL/readable/unreadable combinations), bootshims.c
syntax-only rc0 (gnu11). Phone FPS/blocks NOT proven,
occurrence in 1.18/1.19 unproven, no IPA until sure it
works / Hamza named test.
