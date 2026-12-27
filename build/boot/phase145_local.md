# phase145 local - DirectInput this guest bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88746237008B (~88.75GB/100GB)
at start. Latest was phase144 017f6ca. Dirty
tools/build_fast.sh + untracked join tools untouched.

Proven mismatch (same class as phase141-144):
bootshims dinput_dispatch read/wrote this+4 kind
(6 sites), this+8 acquired, this+12 data size and
this+20 buffer size with no guest check at all
(mem_r32/mem_w32 unchecked cpu.h). Real iface is a
64B heap alloc (dinput_new_iface), so normal path
exact; a this ending at guest end read/wrote up to
20B past guest memory. GetProperty DIPROP_BUFFERSIZE
also read hdr+16 via gok(hdr+16,4), whose offset
addition can wrap; now gok(hdr,20).

Fix: fields require gok(this,8/12/16/24); helper
comment in metal_backend.h. Normal iface exact
prior; truncated this reads existing zero / skips
the write. Guarded poll path unchanged; 121-144
kept, 120 undone.

Host: metal_backend_test PASS incl phase145 asserts
(0x1ff8 ok/0x1ff9 fail span8, 0x1ff4 span12,
0x1ff0 span16, 0x1fe8 ok/0x1fe9 fail span24,
0x1ffc guest-end fail in 8KB). bootshims.c
syntax-only rc0.
Phone FPS/frames NOT proven, 1.17 faulting resource
still unisolated, occurrence unproven, no IPA.
