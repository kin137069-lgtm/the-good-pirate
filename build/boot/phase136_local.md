# phase136 local - chain-bytes guest mip/array bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88,739,266,134B (~88.74GB/100GB)
at start. Latest was phase135 11fd157.
Dirty tools/build_fast.sh + untracked join tools untouched.

Proven mismatch: create_texture2d_subs budget estimate
passed RAW guest mip_levels/array_size into
ac4_metal_tex_chain_bytes, before the maxmips clamp
(mips=min(mip_levels,maxmips)) and arrayLength cap
(2048, cube-array 2048x6) applied later for the real
MTL texture. The chain loop shifts uint32 w/h by
m<mips, so mip_levels>32 is shift UB plus a
near-unbounded loop; a huge array_size could wrap
the uint64 estimate past the budget gate. Other chain
callers already pass clamped MTL mips (resident bytes,
1D, 3D); those exact prior, untouched.

Fix: chain helpers (tex/ASTC/tex3d) clamp mip count
to 32; create estimate clamps to real geometry
min(mip_levels,maxmips(w,ht)) and min(array_size,
12288). In-range exact prior, incl. mip_levels=0
still estimating 1 level as before.
Guarded systems untouched; 121-135 kept, 120 undone.

Host: metal_backend_test PASS incl phase136 asserts
(chain/ASTC/tex3d mips=33 and 2^32-1 equal mips=32;
existing 1024x1024/11 exact values unchanged).
Apple .mm not host-compilable here; edits mirror
existing shapes. Phone FPS/frames NOT proven, 1.17
faulting resource still unisolated, occurrence
unproven, no claim, no IPA until sure it works.
