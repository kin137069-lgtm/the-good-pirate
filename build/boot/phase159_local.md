# phase159 local - D3DCompile blob alloc-failure publish - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 89267311598B (~89.27GB/100GB)
at start. Latest was phase158 992003d. Dirty
tools/build_fast.sh + untracked join tools untouched.

Proven mismatch (phase154/155/157/158 class):
blob_new published an ID3DBlob with buf=0,size>0
when the buffer heap alloc failed, and D3DCompile
returned S_OK even when the obj alloc failed
(*out=0), so the guest dereferenced null.

Fix: publish only a complete blob
(ac4_metal_blob_ok in metal_backend.h, inlined in
bootshims); D3DCompile returns E_OUTOFMEMORY
0x8007000e when no blob. Normal path exact prior,
guarded systems untouched, phases 121-158 kept,
phase120 stays undone.

Host: metal_backend_test PASS incl phase159 asserts,
bootshims.c syntax-only rc0. Phone FPS/frames NOT
proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
