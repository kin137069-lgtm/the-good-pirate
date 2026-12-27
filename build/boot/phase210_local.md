# phase210 local - RegisterClass class-name bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90,714,279,769 B (~90.71GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase209 6a2f1de. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: RegisterClassExA/RegisterClassA
registered atom 0 as the bogus class "#0" and a
guest-unreadable or unterminated class-name prefix
as its truncated prefix, so the guest believed a
class that does not exist was registered.

Fix: ac4_metal_register_class_ok in metal_backend.h
(inlined in bootshims both RegisterClass entry
points); nonzero atom or readable non-empty class
name exact prior, long names truncated exact prior,
atom 0 or unreadable/empty/unterminated class name
fails 0/ERROR_INVALID_PARAMETER with no class
registered. Guarded systems untouched, phases
121-209 kept, phase120 undone.

Host: metal_backend_test PASS incl phase210 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
