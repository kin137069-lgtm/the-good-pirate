# phase141 local - DI struct guest bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88,740,436,671B (~88.74GB/100GB)
at start. Latest was phase140 3890dd6. Dirty
tools/build_fast.sh + untracked join tools untouched.

Proven mismatch: DirectInput GetObjectInfo checked
gok(out,32) then memset min(sz,0x208)=520B;
GetDeviceInfo checked gok(out,40) then memset
min(sz,0x244)=580B. Struct ending at guest end
passed the head check and memset ran 488B / 540B
past guest memory (put_str bounded, memset not;
mem_w32 unchecked cpu.h). Same guest-bound class
as phases139-140.

Fix: ac4_metal_capped_span_ok in metal_backend.h;
both bootshims sites require gok(out,n) for the
capped span before memset. Normal structs exact
prior; truncated-at-guest-end takes existing
DIERR_INVALIDPARAM. Guarded systems untouched;
121-140 kept, 120 undone.

Host: metal_backend_test PASS incl phase141 asserts
(0x1df8 ok / 0x1df9 fail cap0x208, 0x1dbc ok /
0x1dbd fail cap0x244 in 8KB, guest-end heads fail,
sz32 exact, huge sz capped ok, addr0 fail).
bootshims.c syntax-only rc0. Phone FPS/frames NOT
proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure.
