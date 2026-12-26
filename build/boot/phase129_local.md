# phase129 local - copy-region depth clamp - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88,770,976,587B (~88.77GB/100GB).
Dirty tools/build_fast.sh + untracked join tools untouched.

Proven code mismatch (audit, same class 125-128):
tex->tex impl_copy_region clamped w/h to both mip
extents but depth = max(1, z1-z0) unclamped, origins
z0/dz unchecked: a box past the mip depth (or empty
box, forced depth 1) encoded an out-of-range blit;
Metal validation discards the whole command buffer.
Non-3D copies also passed guest box z as origin.

Fix: ac4_metal_copy_depth(src,dst,z0,dz,z1) clamps to
both mip depths, 0 (skip) when origin at/past depth or
empty box; non-3D depth 1 origins 0. Normal in-range
box / 2D box z=0 exact prior. Guarded systems
untouched; 121-128 kept, 120 undone.

Host: metal_backend_test PASS incl phase129 asserts
(in-range 4; past src 2; past dst 2; origin past 0;
empty 0). Apple .mm not host-compilable here; edits
mirror existing shapes. Phone FPS/frames NOT proven,
1.17 faulting resource still unisolated, occurrence
in 1.17 unproven, no IPA until sure it works.
