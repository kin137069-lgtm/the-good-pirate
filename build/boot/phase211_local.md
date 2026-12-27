# phase211 local - UnregisterClass atom bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90,714,567,900 B (~90.71GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase210 867db1d. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: RegisterClass returns atoms
0xc001+i, but UnregisterClassA formatted a passed
atom as "#49153" and matched it against class
names, so the atom it had just issued could never
unregister its class.

Fix: ac4_metal_unregister_atom_match in
metal_backend.h (inlined in bootshims); an atom now
matches the class atom it was issued for, with the
has-windows check covering windows created by name
or by atom, while unknown/zero atoms still fail
ERROR_CLASS_DOES_NOT_EXIST (1411) and the string
path is exact prior. Guarded systems untouched,
phases 121-210 kept, phase120 undone.

Host: metal_backend_test PASS incl phase211 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
