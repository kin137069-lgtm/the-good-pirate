# phase132 local - update bytesPerImage guest-bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88,752,988,285B (~88.75GB/100GB)
at start. Latest was phase131 e8ffee9 (task context
said 127; 128-131 already landed, verified in git log).
Dirty tools/build_fast.sh + untracked join tools untouched.

Proven code mismatch (audit, same class 125-131):
impl_update_inner pitch/bytes check admits a tight last
row (bytes = pitch*(h-1)+w*bpp, normal guest packing),
but both upload paths passed bytesPerImage = pitch*hgt:
private staging blit (staging buffer length = guest
bytes exactly) and replaceRegion on the guest pointer.
Driver was told the image extends up to pitch-row bytes
past the allocation it may read. Occurrence in 1.17
unproven, NOT claimed as the scene fault.

Fix: ac4_metal_update_image_bytes(pitch,h,guest) =
min(pitch*h, guest); both paths use it. Full pitch*h
guest data exact prior; tight last row uploads the
identical texels (row pitch/region unchanged).
Guarded systems untouched; 121-131 kept, 120 undone.

Host: metal_backend_test PASS incl phase132 asserts
(full 2560x360 exact; padded pitch4096 tight-last-row
clamps 1474560 -> 1473024). Apple .mm not host-
compilable here; edits mirror existing shapes.
Phone FPS/frames NOT proven, 1.17 faulting resource
still unisolated, no claim, no IPA until sure it works.
