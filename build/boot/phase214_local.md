# phase214 local - RegisterDeviceNotification bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90,954,640,184 B (~90.95GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase213 d04cb44. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: RegisterDeviceNotificationA/W issued
a handle for a NULL recipient, a NULL/guest-truncated
filter, and any Flags value, so the guest believed
device notifications were armed on no window with no
filter. Only DEVICE_NOTIFY_WINDOW_HANDLE(0)/
SERVICE_HANDLE(1)/ALL_INTERFACE_CLASSES(4) exist.

Fix: ac4_metal_device_notify_register_ok in
metal_backend.h (inlined in bootshims) now requires a
real window recipient, a filter block fitting guest
at its declared size (>=12B header), and flags subset
of 0/1/4; otherwise NULL with ERROR_INVALID_WINDOW_
HANDLE (1400) or ERROR_INVALID_PARAMETER (87). Valid
calls exact prior, guarded systems untouched, phases
121-213 kept, phase120 undone.

Host: metal_backend_test PASS incl 8 phase214 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
