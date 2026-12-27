# phase208 local - MessageBox type/string bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90,674,507,151 B (~90.67GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase207 4cdab1d. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: MessageBoxA/W returned IDOK for
button types 7..15 (only 0..6 MB_OK..
MB_CANCELTRYCONTINUE exist) as if the user clicked,
and a present guest-unreadable text/caption printed
an uninitialised stack buffer (gstr/gwstr write
nothing on failure).

Fix: ac4_metal_msgbox_ok in metal_backend.h (inlined
in bootshims MessageBoxA/W); NULL strings and types
0..6 exact prior, long strings truncated exact
prior, invalid type or present unreadable/
unterminated string fails 0/ERROR_INVALID_PARAMETER.
Guarded systems untouched, phases 121-207 kept,
phase120 undone.

Host: metal_backend_test PASS incl phase208 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
