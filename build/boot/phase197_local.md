# phase197 local - monitor info handle bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage ~90.11GB/100GB latest measured
(phase196), under limit, nothing deleted. Latest was
phase196 d11651e. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch: GetMonitorInfoA ignored its
hMonitor entirely, returning TRUE for NULL/garbage,
but the only monitor handle this runtime issues is
0x50001 (MonitorFromWindow, DXGI output desc), so
the guest believed a bogus monitor had real info.

Fix: ac4_metal_monitor_info_ok in metal_backend.h
(inlined in bootshims); success needs the issued
0x50001 handle, otherwise FALSE with
ERROR_INVALID_MONITOR_HANDLE (1461). Issued-handle
path exact prior. Guarded systems untouched,
phases 121-196 kept, phase120 undone.

Host: metal_backend_test PASS incl phase197 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
