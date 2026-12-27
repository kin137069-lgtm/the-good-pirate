# phase139 local - guest span 64-bit - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88,739,849,881B (~88.74GB/100GB)
at start. Latest was phase138 df54936. Dirty
tools/build_fast.sh + untracked join tools untouched.

Proven mismatch: RSSetViewports/ScissorRects checked
gok(ptr,24*n / 16*n) in uint32. n=2^29 viewports wraps
byte count to 0, gok passes, backend reads min(n,16)
entries (384B) from unchecked guest pointer; scissors
n=2^28 wraps to 0 (256B read). Same class bootshims
SetChannelVolumes gok(ptr,4*n) x2, n=2^30 wraps to 0
before capped 2-float read.

Fix: ac4_metal_span_bytes/guest_span_ok 64-bit in
metal_backend.h; both gok() widened to uint64_t span;
VP/SC and channel-volume sites pass 64-bit spans.
In-range exact prior; huge counts fail check and take
existing NULL/skip path. Guarded systems untouched;
121-138 kept, 120 undone.

Host: metal_backend_test PASS incl phase139 asserts
(16x24=384, wrap counts stay 12.88GB/4GB/4GB, boundary
0x1e80 ok / 0x1e81 fail, addr0 fail). d3d11trace.c and
bootshims.c syntax-only rc0. Phone FPS/frames NOT
proven, 1.17 faulting resource still unisolated,
occurrence unproven, no claim, no IPA until sure.
