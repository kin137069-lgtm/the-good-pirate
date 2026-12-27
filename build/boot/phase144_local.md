# phase144 local - ID3DBlob this guest bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88.748GB/100GB at start.
Latest was phase143 f7bcb40. Dirty tools/build_fast.sh
+ untracked join tools untouched.

Proven mismatch (same class as phase141-143):
bootshims blob_dispatch GetBufferPointer and
GetBufferSize read this+4 / this+8 with no guest
check at all (mem_r32 unchecked cpu.h). Real blob
is a 64B heap alloc, so normal path exact; a this
ending at guest end read 4B / 8B past guest memory.

Fix: fields require gok(this,8) / gok(this,12);
helper comment in metal_backend.h. Normal blob
exact prior; truncated this returns existing zero.
Guarded systems untouched; 121-143 kept, 120 undone.

Host: metal_backend_test PASS incl phase144 asserts
(0x1ff8 ok / 0x1ff9 fail span8, 0x1ff4 ok /
0x1ff5 fail span12, 0x1ffc guest-end fail in 8KB).
bootshims.c syntax-only rc0 (pre-existing warnings).
Phone FPS/frames NOT proven, 1.17 faulting resource
still unisolated, occurrence unproven, no IPA.
