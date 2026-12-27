# phase143 local - Bink end-flag guest bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88.740878328GB/100GB at start.
Latest was phase142 a82c3a8. Dirty tools/build_fast.sh
+ untracked join tools untouched.

Proven mismatch (same class as phase141/142):
bootshims BinkNextFrame and BinkGoto checked
gok(h,20) then read/wrote the end-flag at h+200
(204B span). Real handle is a 256B heap alloc, so
normal path exact; a handle ending at guest end
passed the 20B head check and touched 184B past
guest memory (mem_r32/mem_w32 unchecked cpu.h).
Three sites: NextFrame loop-wrap write, NextFrame
end-flag read+write, Goto flag clear.

Fix: h+200 accesses require gok(h,204); helper
comment in metal_backend.h. Head frame advance/
seek exact prior; truncated handle skips only
that flag (and its end log). Guarded systems
untouched; 121-142 kept, 120 undone.

Host: metal_backend_test PASS incl phase143 asserts
(0x1f34 ok / 0x1f35 fail span204, 0x1fec guest-end
20B head fail in 8KB). bootshims.c syntax-only rc0.
Phone FPS/frames NOT proven, 1.17 faulting resource
still unisolated, occurrence unproven, no IPA.
