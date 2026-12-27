# phase223 local - GetUserObjectInformation index bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 91,399,542,322 B (~91.40GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase222 aff558a. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: GetUserObjectInformationW ignored
nIndex, so any index still returned TRUE and the
guest believed information of a kind that does not
exist had been read. Only UOI_FLAGS(1)..UOI_IO(6)
exist.

Fix: ac4_metal_user_object_index_ok in
metal_backend.h (inlined in bootshims) now requires
index 1..6; valid indexes exact prior, anything
else fails FALSE with ERROR_INVALID_PARAMETER (87).
Guarded systems untouched, phases 122-222 guard
stack kept, phase120 undone.

Host: metal_backend_test PASS incl 7 phase223
asserts, bootshims.c syntax-only rc0 (gnu11).
Phone FPS/frames NOT proven, 1.17/1.18 faulting
resource still unisolated, occurrence unproven,
no IPA until sure it works.
