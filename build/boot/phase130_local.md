# phase130 local - empty copy box / buf-tex range - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88,752,429,200B (~88.75GB/100GB).
Dirty tools/build_fast.sh + untracked join tools untouched.

Proven code mismatches (audit, same class 125-129):
1. Empty/inverted copy box fell back to full resource:
   buf->buf copied whole tail, buf<->tex full w/h,
   overwriting destination + full blit traffic.
   ac4_metal_copy_extent: empty box 0 (skip), normal
   box / no box exact prior.
2. buf<->tex copy had no mip/slice range check (tex->tex
   had it) and passed guest z origin on non-3D / past
   3D mip depth: out-of-range blit, Metal validation
   discards whole command buffer. Now range-checked,
   non-3D z forced 0, 3D z past depth skips. Normal
   in-range exact prior.

Guarded systems untouched; 121-129 kept, 120 undone.
Host: metal_backend_test PASS incl phase130 asserts
(box 10..110=100, empty/inverted=0, no-box=640).
Apple .mm not host-compilable here; edits mirror
existing shapes. Phone FPS/frames NOT proven, 1.17
faulting resource still unisolated, occurrence in
1.17 unproven, no IPA until sure it works.
