# phase213 local - MonitorFromWindow flag bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90,954,376,452 B (~90.95GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase212 90f394c. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: MonitorFromWindow returned the
monitor for dwFlags past NEAREST(2) too, including
for a non-window, as if a default-to-primary/nearest
flag had been asked; only DEFAULTTONULL(0),
DEFAULTTOPRIMARY(1) and DEFAULTTONEAREST(2) exist.

Fix: ac4_metal_monitor_from_window_ok in
metal_backend.h (inlined in bootshims) now requires
flags<=2; flags 0/1/2 exact prior, other flags fail
NULL with ERROR_INVALID_PARAMETER (87). Guarded
systems untouched, phases 121-212 kept, phase120
undone.

Host: metal_backend_test PASS incl 3 phase213 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
