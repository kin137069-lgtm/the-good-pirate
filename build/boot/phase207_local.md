# phase207 local - CreateDC driver name bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90,623,274,294 B (~90.62GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase206 ffa4596. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: CreateDCA read a present but
guest-unreadable or unterminated driver name as
empty, so it created the display DC and succeeded,
while NULL/empty/"DISPLAY" were the only names
meant to create it and other readable names already
failed ERROR_INVALID_PARAMETER.

Fix: ac4_metal_create_dc_driver_ok in
metal_backend.h (inlined in bootshims CreateDCA);
NULL/empty/DISPLAY exact prior, present unreadable/
unterminated or other readable names fail 87 with
no DC created. Guarded systems untouched, phases
121-206 kept, phase120 undone.

Host: metal_backend_test PASS incl phase207 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
