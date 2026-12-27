# phase162 local - graphics creation publish gate - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works; 1.18 test/logs pending, do not rebuild.
Storage 89508020267B (~89.51GB/100GB) at start.
Latest was phase161 582f454. Dirty tools/build_fast.sh
+ untracked join tools untouched.

Proven mismatch (phase161 class, missed paths):
D3D11CreateDevice, CreateDXGIFactory1, D3DCompile
and ID3DBlob::QueryInterface returned S_OK even when
a required out pointer did not fit guest memory
(nothing written, guest dereferences garbage) or the
device/context/factory alloc failed (*out=0 published
as success). D3D11 ppDevice/pFeatureLevel/ppContext
and D3DCompile ppErrorMsgs are optional, NULL legal.

Fix: ac4_metal_optional_out_ok /
ac4_metal_optional_publish_ok in metal_backend.h
(inlined via gok in bootshims); required outs reuse
phase161 gate, optional outs ok when NULL or fitting,
requested objects must exist, else E_POINTER
0x80004003 / E_OUTOFMEMORY 0x8007000e with writable
outs zeroed. Normal path exact prior, guarded systems
untouched, phases 121-161 kept, phase120 stays undone.

Host: metal_backend_test PASS incl phase162 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
