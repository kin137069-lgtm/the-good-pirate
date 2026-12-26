# phase125 local - guard guest len capped at allocation - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88.74GB/100GB at start
(88741939163B). Phase124 (3c9eee9, VB15->buffer14
lens collision) landed concurrently; this is next.

Proven code mismatch (audit, not guess):
create_buffer clamps allocation to 256MB
(bytes=min(max(16,byte_width),256MB)+4KB pad), but
fetch_oob_guard capped fetch by raw bdesc.byte_width,
so a VB declared >256MB passed the guard for fetches
past the clamped allocation. guest_buf_len already
minned byte_width vs b.length for lens; guard/VB-bind/
IB-ring did not. Ring slices likewise used raw
byte_width, not bytes avail from ring_offset to ring
end. Page-fault class (1.17 err48 code3); >256MB VB
occurrence in that run unproven, NOT claimed as fault.

Fix: ac4_metal_guest_len(byte_width,alloc)=min (0
width = alloc, exact prior) + ac4_metal_ring_avail
(buf_len-ring_offset, saturating 0) in header; used
in fetch_oob_guard, VB bind guest_len, IB ring
guest_len. Normal buffers exact prior: byte_width<=
allocation (pad only grows it), ring avail>=byte_width.
Guarded systems untouched; phase121-124 kept,
phase120 stays undone, top-key quarantine stays undone.

Host: metal_backend_test PASS incl phase125 asserts
(512MB declared/256MB+4KB alloc -> alloc; 1600/pad
exact; ring avail 1000/0/0; capacity alloc/16).
Apple .mm shim syntax check clean (clang++ -fsyntax-
only, metal-shim+ios-shim, no errors).
Phone FPS/frames NOT proven, faulting resource still
unisolated, no claim, no IPA.
