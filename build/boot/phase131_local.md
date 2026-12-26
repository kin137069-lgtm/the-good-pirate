# phase131 local - resolve mip/slice range - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88,752,694,740B (~88.75GB/100GB).
Dirty tools/build_fast.sh + untracked join tools untouched.

Proven code mismatch (audit, same class 125-130):
MSAA resolve destination mip/slice unchecked.
impl_resolve_tex set resolveLevel/resolveSlice with no
range check, and tex->tex copy called it BEFORE its
phase130 range check: out-of-range guest subresource
encoded a resolve Metal validation discards (whole
command buffer). Now ac4_metal_resolve_range_ok guards
impl_resolve_tex (both callers); in-range exact prior,
out-of-range logs + skips (impl_resolve then falls to
range-checked copy path, which also skips).

Guarded systems untouched; 121-130 kept, 120 undone.
Host: metal_backend_test PASS incl phase131 asserts.
Apple .mm not host-compilable here; edit mirrors
existing range shapes, tex_slice_count already defined
above impl_resolve_tex. Phone FPS/frames NOT proven,
1.17 faulting resource still unisolated, occurrence
in 1.17 unproven, no IPA until sure it works.
