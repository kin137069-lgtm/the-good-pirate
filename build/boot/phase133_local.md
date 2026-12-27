# phase133 local - tex-init bytesPerImage guest-bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88,738,486,375B (~88.74GB/100GB)
at start. Latest was phase132 2b2d4a5.
Dirty tools/build_fast.sh + untracked join tools untouched.

Audit of remaining replaceRegion/bytesPerImage/copy paths:
- 6521 ASTC placeholder grey fill: buffer length =
  pitch*chunk_rows = bytesPerImage exactly, region rows
  <= chunk_rows. Bound exact, untouched.
- 6632 texture-init subs: PROVEN mismatch (below), fixed.
- 7818 readback getBytes: pitch*h <= guest bytes checked
  before, bytesPerImage = pitch*h. Exact, untouched.
- 8418 whole-game ASTC upload: off+bytes <= blob_bytes
  checked, bytesPerImage = bytes. Exact, untouched.
- Copy paths re-checked: buf->tex / tex->buf pitch*h
  inside guest_buf_len checks, buf->buf min guest lens,
  tex->tex/present min dims/slices/mips. No fix.

Proven mismatch (same class as phase132): caller
(d3d11trace CreateTexture2D) sets sub bytes = tight span
pitch*(rows-1)+row and validates only that span, but the
init upload declared bytesPerImage = slice_pitch (raw
guest SysMemSlicePitch, normally pitch*rows) or pitch*mh
when slice_pitch==0. With padded pitch the driver was
told the image extends pitch-row bytes past the validated
guest span. Occurrence in 1.17 unproven, NOT claimed as
the scene fault.

Fix: ac4_metal_init_image_bytes(declared, guest) =
min(declared, guest); guest = sub bytes, or downsampled
buffer size on the downgrade path. Declared <= guest
(full data, tight ASTC slice_pitch==bytes, downsample
up_pitch*mh == buffer size) exact prior; tight last row
uploads identical texels (row pitch/region unchanged).
Guarded systems untouched; 121-132 kept, 120 undone.

Host: metal_backend_test PASS incl phase133 asserts
(declared 4096*360=1474560 clamps to span
4096*359+2560=1473024; exact/smaller declared kept).
Apple .mm not host-compilable here; edit mirrors
existing shapes. Phone FPS/frames NOT proven, 1.17
faulting resource still unisolated, no claim, no IPA
until sure it works.
