# phase127 local - view offset/bufinfo guest-bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage ~88.77GB/100GB (stuck-check).

Proven code mismatches (audit, same class 125/126):
1. buf_view_offset bound by pad-inclusive b.length:
   FirstElement into 4KB/64KB pad bound pad bytes
   while lens=0. Now guest_buf_len bound; normal
   off<guest exact prior, pad offset binds 0+log.
2. ac4_metal_bufinfo_count returned raw NumElements
   even when clamped view bytes held fewer elements
   (256MB clamp/view offset): count loops overran
   real elements. Now min(num, view_len/stride);
   exact prior when num fits or stride unknown.

Guarded systems untouched; 121-126 kept, 120 undone.
Host: metal_backend_test PASS incl phase127 asserts
(num100/1600B/16=100, 100/800B=50, 0/800B=50,
stride0 keeps 100). Phone FPS/frames NOT proven,
1.17 faulting resource still unisolated, occurrence
unproven, no IPA until sure it works.
