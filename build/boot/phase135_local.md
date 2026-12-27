# phase135 local - mip dim shift-UB guard - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88,738,912,585B (~88.74GB/100GB)
at start. Latest was phase134 c8df892.
Dirty tools/build_fast.sh + untracked join tools untouched.

Proven mismatch: guest mip_levels is retained raw in
tdesc (create clamps only the MTL chain to maxmips),
so subresource decode can yield mip>=32. impl_update
and texture Map shifted uint32 guest width/height by
that mip BEFORE any range check: shift UB, in practice
garbage region/staging geometry. Copy/resolve/readback
already range-check first (131/134), upload loop mips
are clamped at create; those exact prior, untouched.

Fix: ac4_metal_mip_dim(dim,mip) = mip>=32 ? 1 :
max(1,dim>>mip); used in impl_update (guest+MTL dims)
and texture Map staging geometry. In-range exact
prior; out-of-range then hits existing range skip.
Guarded systems untouched; 121-134 kept, 120 undone.

Host: metal_backend_test PASS incl phase135 asserts
(640/0,640/1,641/9,16384/14,640/31,640/32,2^32-1/100).
Apple .mm not host-compilable here; edits mirror
existing shapes. Phone FPS/frames NOT proven, 1.17
faulting resource still unisolated, occurrence
unproven, no claim, no IPA until sure it works.
