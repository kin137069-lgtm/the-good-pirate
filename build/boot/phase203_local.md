# phase203 local - wgl context handle bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90,354,336,992 B (~90.35GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase202 8da32ea. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: wglCreateContext returned the context
handle 0x80001 for every HDC including NULL/garbage,
and wglMakeCurrent/wglDeleteContext returned TRUE for
every context, so the guest believed a GL context
existed on no DC. The only DCs this runtime issues are
the GetDC/CreateDC table entries and the only context
is the issued 0x80001.

Fix: ac4_metal_wgl_ok in metal_backend.h (inlined in
bootshims via dc_find); create needs a known DC,
make-current needs the issued context on a known DC
(NULL context deselect stays legal), delete needs the
issued context; anything else fails FALSE/NULL with
ERROR_INVALID_HANDLE (6). Valid calls exact prior.
Guarded systems untouched, phases 121-202 kept,
phase120 undone.

Host: metal_backend_test PASS incl phase203 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
