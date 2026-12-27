# phase148 local - Bink plane guest bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88749158738B (~88.75GB/100GB)
at start. Latest was phase147 0901cf4. Dirty
tools/build_fast.sh + untracked join tools untouched.

Proven mismatch: BinkDoFrame gated decode on
gok(ptr,1) per plane, then decoder memcpy'd w bytes
at pitch stride for h rows into c->mem+ptr: plane
near guest end / huge pitch wrote past the guest
allocation host-side. bink_fill_black checked
gok(p+row*pitch,w) in uint32, row offset wrapped and
memset hit low guest memory.

Fix: ac4_metal_plane_span_ok (pitch*(h-1)+w fits
guest, 64-bit) in metal_backend.h; DoFrame requires
full Y/cR/cB plane spans + pitch>=width before
decode; fill-black checks span form gok(p,off+w)
with 64-bit off. Normal planes exact prior; bad
planes take existing fill-black/no-decode path.
Guarded systems untouched; phases121-147 kept,
phase120 stays undone.

Host: metal_backend_test PASS incl phase148 asserts
(normal/exact-fit ok, near-end/huge/negative/short
pitch/null rejected). bootshims.c syntax-only rc0.
Phone FPS/frames NOT proven, 1.17 faulting resource
still unisolated, occurrence unproven, no IPA.
