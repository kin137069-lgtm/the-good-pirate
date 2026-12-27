# phase225 local - SHGetSpecialFolderPathW csidl bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 91,375,887,195 B (~91.37GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase224 06094bc. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: SHGetSpecialFolderPathW ignored
csidl, so any folder id still returned TRUE with
C:\AC4\save and the guest believed a special folder
that does not exist had been resolved. Classic CSIDL
ids end at COMPUTERSNEARME(0x3d); only flag bits
PER_USER_INIT(0x0800), NO_ALIAS(0x1000),
DONT_VERIFY(0x4000), CREATE(0x8000) exist.

Fix: ac4_metal_special_folder_csidl_ok in
metal_backend.h (inlined in bootshims) now requires
id<=0x3d and no flag bits outside 0xd800; valid
ids/flags exact prior, anything else fails FALSE
with ERROR_INVALID_PARAMETER (87) and writes no
path. Buffer bound (phase163) exact prior. Guarded
systems untouched, phases 122-224 guard stack kept,
phase120 undone.

Host: metal_backend_test PASS incl 11 phase225
asserts, bootshims.c syntax-only rc0 (gnu11).
Phone FPS/frames NOT proven, 1.17/1.18 faulting
resource still unisolated, occurrence unproven,
no IPA until sure it works.
