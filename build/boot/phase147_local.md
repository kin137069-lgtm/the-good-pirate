# phase147 local - indexed gok offset-wrap guest bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88748844169B (~88.75GB/100GB)
at start. Latest was phase146 e2b3969. Dirty
tools/build_fast.sh + untracked join tools untouched.

Proven mismatch (same class as phase146, remaining
sites): indexed checks gok(c,base+idx*elem,elem)
wrap in uint32 for base near 2^32, so the head check
passed and mem_r32/mem_w16 read/wrote low guest
memory. Sites: bootshims audio vt slots, audio esp
args, audiocb vt slot, Bink info words, WSA fd_set;
d3d11trace put_wstr, metal_handles, UAV init counts,
input-layout elem (e=base+28*i) and semantic name.

Fix: span form gok(c,base,idx*elem+elem) everywhere
above. Normal pointers exact prior; wrap/truncated
pointers take existing zero/skip path. Guarded
systems untouched; phases121-146 kept, 120 undone.

Host: metal_backend_test PASS incl phase147 asserts
(exact-fit 32/256/30B spans ok, one-past and wrap
bases 0xfffffff0/0xffffff00 rejected in 8KB guest).
bootshims.c and d3d11trace.c syntax-only rc0.
Phone FPS/frames NOT proven, 1.17 faulting resource
still unisolated, occurrence unproven, no IPA.
