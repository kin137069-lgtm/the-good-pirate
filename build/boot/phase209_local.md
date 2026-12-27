# phase209 local - CreateWindow class/title bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90,684,414,760 B (~90.68GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase208 557d36d. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: CreateWindowExA created a window
for a NULL/empty/guest-unreadable or unterminated
class name (read as empty or "#0") and for a present
guest-unreadable/unterminated title, so the guest
believed a window of a class that does not exist
was on screen.

Fix: ac4_metal_create_window_ok in metal_backend.h
(inlined in bootshims CreateWindowExA); nonzero
atom or readable non-empty class name and NULL or
readable title exact prior, long strings truncated
exact prior, bogus class or present unreadable
title fails NULL/ERROR_INVALID_PARAMETER with no
window created. Guarded systems untouched, phases
121-208 kept, phase120 undone.

Host: metal_backend_test PASS incl phase209 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
