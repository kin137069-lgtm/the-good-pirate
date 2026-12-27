# phase140 local - SysAllocStringLen guest bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88,740,215,457B (~88.74GB/100GB)
at start. Latest was phase139 a8016d2. Dirty
tools/build_fast.sh + untracked join tools untouched.

Proven mismatch: SysAllocStringLen allocated
4+(len+1)*2 and memcpy'd len*2 from an unchecked
guest pointer, all uint32. len near 2^31 wrapped the
allocation small while the copy ran past guest memory.

Fix: ac4_metal_bstr_len_ok (len*2+6 fits guest, 64-bit)
in metal_backend.h; bootshims checks it plus source
span gok(src,2*len) before allocating. Normal lengths
exact prior; impossible lengths return NULL, the
existing failure path. Guarded systems untouched;
121-139 kept, 120 undone.

Host: metal_backend_test PASS incl phase140 asserts
(0/100 ok, 0xffd boundary ok / 0xffe fail in 8KB,
2^31 and 2^32-1 fail). bootshims.c syntax-only rc0.
Phone FPS/frames NOT proven, 1.17 faulting resource
still unisolated, occurrence unproven, no IPA until sure.
