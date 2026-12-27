# phase137 local - ASTC geometry guest bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88,739,504,639B (~88.74GB/100GB)
at start. Latest was phase136 34856e9.
Dirty tools/build_fast.sh + untracked join tools untouched.

Proven mismatch: ASTC subresource geometry ran on RAW
guest mip_levels/array_size/width/height before any MTL
clamp (create passes vmips/vslices unclamped into
ac4_metal_astc_validate_subs; sidecar decide/hash the
same values earlier). nsubs==mips*slices in uint32 wraps
(mips=2^31+1, slices=2, nsubs=2 passed, then hash/
validate loops read subs far out of bounds), w>>m is
shift UB at m>=32 (entry mips is uint8, can exceed 31),
row wraps for w near 2^32 so a tiny sub validated, and
hash bound only tight row*rows while striding rows by
guest pitch (pitch span read past supplied bytes).

Fix: 64-bit product/row/span + ac4_metal_mip_dim in
validate (metal_format.c), hash/chain/lookup/decide
(astc_sidecar.c); chain tail past mip32 added exactly
(16B/level) so huge mips cannot spin. In-range exact
prior (tight/padded hash, 64x64 chain 2656 unchanged).
Guarded systems untouched; 121-136 kept, 120 undone.

Host: metal_backend_test PASS incl phase137 asserts
(tight chain 2656, product-wrap reject, w=2^32-1
reject); astc_sidecar_test PASS incl phase137 asserts
(wrap reject, pitch-span reject, chain33=3184, huge
mips=0). No .mm change, Apple syntax check n/a.
Phone FPS/frames NOT proven, 1.17 faulting resource
still unisolated, occurrence unproven, no claim,
no IPA until sure it works.
