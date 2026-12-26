# phase126 local - Map/IB guest len capped - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88.74GB/100GB (88742361805B).
Phase125 verified first: diff read, metal_backend_test
PASS re-run at a6a2f53. tools/build_fast.sh modified +
untracked join tools left untouched.

Proven code mismatches (audit, same class as 125):
1. ac4_metal_map bytes = raw bdesc.byte_width; backing
   path returns b.contents, so a buffer declared
   >256MB (allocation clamped at create) let the guest
   Map-write past the allocation. Ring rename also sized
   by raw width.
2. Non-ring IB guest_len = ib.length (pad-inclusive),
   so indices clamped into the 4KB pad and scan read
   pad zeros; ring IB already guest-capped in 125.

Fix: Map bytes = ac4_metal_guest_len(byte_width,
b.length); IB cache stores ib_cache_guest_len on miss
(cleared at all 3 invalidation sites), hit path uses
it, miss computes guest_len from owner byte_width.
Normal exact prior: alloc = byte_width+pad, so guest
len = byte_width; zero width = alloc exact prior.
Guarded systems untouched; 121-125 kept, 120 undone.

Host: metal_backend_test PASS incl phase126 asserts;
apple .mm clang++ -fsyntax-only (metal+ios shim) rc0.
Phone FPS/frames NOT proven, 1.17 faulting resource
still unisolated, occurrence unproven, no IPA.
