# phase134 local - readback mip/slice range guard - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88,738,726,052B (~88.74GB/100GB)
at start. Latest was phase133 19c49f3.
Dirty tools/build_fast.sh + untracked join tools untouched.

Audit: viewport/scissor, dispatch groups/tg, texture
views, draw zero/instances, copy/resolve/mips/clearUAV,
render-pass attachment size/sample, sampler/depth
creation all guarded exact prior. guest_buf_len pad
leak only for >256MB buffers (pad-inclusive cap, safe
zero pad) - not claimed, left alone.

Proven mismatch: ac4_metal_readback_data texture path
was the last subresource path without a range check
(update/copyRegion/resolve phase131 all guard).
sub_mip_slice decodes mip against guest desc mip count,
but MTL texture may hold fewer mips (mip-drop, maxmips
clamp, MSAA 1 mip) and slice is unbounded, so getBytes
was called with out-of-range mip/slice and threw
(caught, returned 0). Occurrence in 1.17 unproven,
NOT claimed as the scene fault.

Fix: reuse ac4_metal_resolve_range_ok(mip,
t.mipmapLevelCount, slice, tex_slice_count(t)) before
getBytes; out-of-range logs + returns 0, same result
as the caught exception without the throw. In-range
exact prior. Guarded systems untouched; 121-133 kept,
120 stays undone.

Host: metal_backend_test PASS incl phase134 asserts
(desc10/MTL7 mip9 rejected, cube slice5 ok/6 rejected).
Apple .mm not host-compilable here; edit mirrors
phase131 resolve guard shape. Phone FPS/frames NOT
proven, 1.17 faulting resource still unisolated, no
claim, no IPA until sure it works.
