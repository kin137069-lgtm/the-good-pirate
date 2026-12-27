# phase204 local - load resource name bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90,381,615,878 B (~90.38GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase203 dea5a04. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: LoadIconA/LoadCursorA returned a
handle for every resource name and LoadImageA for
every name with type<=2, including NULL and guest-
unreadable/unterminated strings, so the guest
believed an icon/cursor/image existed that does not.

Fix: ac4_metal_load_resource_name_ok in
metal_backend.h (inlined in bootshims); a name must
be a nonzero integer resource id (<=0xffff) or a
readable non-empty NUL-terminated string, otherwise
NULL with ERROR_INVALID_PARAMETER (87). Valid names
exact prior. Guarded systems untouched, phases
121-203 kept, phase120 undone.

Host: metal_backend_test PASS incl phase204 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
