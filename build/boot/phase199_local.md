# phase199 local - create directory path bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90,112,567,828 B (~90.11GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase198 2b9534f. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: SHCreateDirectoryExW returned
ERROR_SUCCESS (0) for every path, including NULL,
empty and guest-unreadable/unterminated paths, so
the guest believed a directory was created at a
path that does not exist.

Fix: ac4_metal_create_dir_path_ok in
metal_backend.h (inlined in bootshims); success now
needs a readable non-empty NUL-terminated wide path
(a path longer than the local 512-char read cap
still counts, exact prior), anything else fails
ERROR_BAD_PATHNAME (161). Valid paths exact prior.
Guarded systems untouched, phases 121-198 kept,
phase120 undone.

Host: metal_backend_test PASS incl phase199 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
