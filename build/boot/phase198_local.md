# phase198 local - device notify handle bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90,112,437,870 B (~90.11GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase197 d1eed3d. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: UnregisterDeviceNotification
returned TRUE for every handle >=0x40001, including
0x40001-0x40004 (never issued: first issued is
0x40005, stepping by 4), future/garbage handles and
repeats, so the guest believed a notification that
does not exist was unregistered.

Fix: ac4_metal_device_notify_handle_ok in
metal_backend.h (inlined in bootshims) plus an
issued-handle table (256 slots) in bootshims;
register stores the issued handle, unregister
removes it and only then returns TRUE, anything
else fails FALSE with ERROR_INVALID_HANDLE (6).
First unregister of an issued handle and register
handle sequence are exact prior. Guarded systems
untouched, phases 121-197 kept, phase120 undone.

Host: metal_backend_test PASS incl phase198 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
