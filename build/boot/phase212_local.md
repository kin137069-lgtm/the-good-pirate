# phase212 local - GetWindowLong index bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90,954,490,960 B (~90.95GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase211 5c6a9fb. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: GetWindowLongW returned 0 with no
error for every index, including indexes that do not
exist, so the guest could not tell a real stored 0
from a bogus index; SetWindowLongW already failed
those same indexes.

Fix: ac4_metal_window_long_index_ok in
metal_backend.h (inlined in bootshims); documented
negative indexes (-21/-20/-16/-12/-6/-4) and stored
slots 0..15 exact prior, other indexes fail 0 with
ERROR_INVALID_PARAMETER (87). Guarded systems
untouched, phases 121-211 kept, phase120 undone.

Host: metal_backend_test PASS incl 7 phase212 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
