# phase128 local - buffer UAV clear view-length - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage ~88.77GB/100GB (stuck-check).
Dirty tools/build_fast.sh + untracked join tools untouched.

Proven code mismatch (audit, same class 125-127):
impl_clear_uav_inner honoured the buffer view offset
(FirstElement) but cleared len = guest_buf_len - off,
ignoring NumElements: a subrange UAV clear overwrote
everything past the view to the end of the buffer, and
fillBuffer/staging-copy traffic covered the whole tail.
FirstElement at/past guest end also fell through the
shader bind-0 offset fallback and cleared from 0.

Fix: ac4_metal_view_clear_len(guest, first, num, stride)
= min(num*stride, guest-first*stride), 0 when first is
at/past guest end; view_num_stride extraction shared
with view_len_clamped (exact prior there). Normal exact
prior: full view / NumElements 0 / non-view handle clear
guest-off as before; num past end clamps to guest end.
Guarded systems untouched; 121-127 kept, 120 undone.

Host: metal_backend_test PASS incl phase128 asserts
(64KB guest, first10/num100/stride16: 1600B not 65376B;
num0 65376B; num100000 clamps 65376B; first at end 0;
non-view 1600B). Apple .mm not host-compilable here;
edits mirror existing shapes. Phone FPS/frames NOT
proven, 1.17 faulting resource still unisolated,
subrange-clear occurrence in 1.17 unproven, no IPA
until sure it works.
