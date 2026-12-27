# phase196 local - monitor from window bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90111593696B (~90.11GB/100GB)
measured, under limit, nothing deleted. Latest was
phase195 2941ae4. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch: MonitorFromWindow returned the
monitor for every hwnd, including NULL/garbage, even
with MONITOR_DEFAULTTONULL (0), which documentedly
returns NULL when no monitor intersects the window,
so the guest believed a bogus window was on-screen.

Fix: ac4_metal_monitor_from_window_ok in
metal_backend.h (inlined in bootshims); success
needs a real window (desktop or win_find) or a
nonzero default flag (primary/nearest), otherwise
NULL/ERROR_INVALID_HANDLE. Real window and
default-flag paths exact prior. Guarded systems
untouched, phases 121-195 kept, phase120 undone.

Host: metal_backend_test PASS incl phase196 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
