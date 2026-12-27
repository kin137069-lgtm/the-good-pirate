# phase146 local - gok offset-wrap guest bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88744236776B (~88.74GB/100GB)
at start. Latest was phase145 cd26ccb. Dirty
tools/build_fast.sh + untracked join tools untouched.

Proven mismatch (same class as phase141-145):
bootshims checked gok(c,ptr+off,4) at 7 sites; the
uint32 offset addition wraps for ptr near 2^32
(e.g. DI obj 0xfffffffc+16=12), so the head check
passed and mem_r32/mem_w32 read/wrote low guest
memory instead of the field. Sites: audio fmt mask
fmt/f+20 (2), DirectInput AddRef/Release refcount
obj+16 read+write, state38 vm+0x40 (also reads
vm+0x1c/vm+0x23), getaddrinfo hints+8/hints+12.

Fix: span form gok(c,ptr,off+4) - fmt/f 24, obj 20,
vm 0x44, hints 12/16. Normal pointers exact prior;
wrap/truncated pointers take existing zero/skip
path. Guarded systems untouched; 121-145 kept,
120 undone.

Host: metal_backend_test PASS incl phase146 asserts
(0x1fe8/24 ok, 0x1fe9 fail, 0x1fec/20 ok, 0x1fed
fail, 0xfffffffc/20 and 0xfffffff0/24 wrap rejected,
0x1fbc/0x44 ok, 0x1fbd fail in 8KB). bootshims.c
syntax-only rc0.
Phone FPS/frames NOT proven, 1.17 faulting resource
still unisolated, occurrence unproven, no IPA.
