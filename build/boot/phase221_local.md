# phase221 local - EnumDisplayDevices flags bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 91,398,686,688 B (~91.40GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase220 correction 7e08db8. Dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched.

Proven mismatch: EnumDisplayDevicesA ignored
dwFlags, so any flags value still returned
DISPLAY1, and the guest believed a query mode
that does not exist had run. Only 0 and
EDD_GET_DEVICE_INTERFACE_NAME(1) exist.

Fix: ac4_metal_enum_display_flags_ok in
metal_backend.h (inlined in bootshims) now
requires flags 0/1; valid flags exact prior,
anything else fails FALSE with
ERROR_INVALID_PARAMETER (87). Guarded systems
untouched, phases 122-218 guard stack kept,
phase120 undone.

Host: metal_backend_test PASS incl 5 phase221
asserts, bootshims.c syntax-only rc0 (gnu11).
Phone FPS/frames NOT proven, 1.17/1.18 faulting
resource still unisolated, occurrence unproven,
no IPA until sure it works.
