# phase228 local - LoadImageA fuLoad bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 91,406,028,112B (~91.41GB/100GB)
checked first, under limit, nothing deleted. Latest
was phase227 c4936d1. Dirty tools/build_fast.sh +
untracked tools/Join-TheGoodPirate.exe,
tools/join_parts.c, tools/phase101_budget.py untouched.

Proven mismatch: LoadImageA never read arg(c,5)
fuLoad, so any flag word still returned a handle and
the guest believed load flags that do not exist had
been honoured. Documented fuLoad values are only
LR_MONOCHROME(0x0001), LR_LOADFROMFILE(0x0010),
LR_LOADTRANSPARENT(0x0020), LR_DEFAULTSIZE(0x0040),
LR_VGACOLOR(0x0080), LR_LOADMAP3DCOLORS(0x1000),
LR_CREATEDIBSECTION(0x2000), LR_SHARED(0x8000), with
LR_DEFAULTCOLOR=0; LR_COLOR/LR_COPY* are CopyImage
flags, not LoadImage. Mask is 0xb0f1.

Fix: ac4_metal_load_image_flags_ok in metal_backend.h
(inlined in bootshims) now requires no bits outside
0xb0f1; valid flags exact prior (same handle), type
and phase204 name bounds exact prior, anything else
fails NULL with ERROR_INVALID_PARAMETER (87).
Guarded systems untouched, phases 122-227 guard
stack kept, phase120 undone.

Host: metal_backend_test PASS incl 12 phase228
asserts, bootshims.c syntax-only rc0 (gnu11).
Phone FPS/frames NOT proven, 1.17/1.18 faulting
resource still unisolated, occurrence unproven,
no IPA until sure it works.
