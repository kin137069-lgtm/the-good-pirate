# phase161 local - COM object publish gate - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 89510648615B (~89.51GB/100GB)
at end. Latest was phase160 5e2523d. Dirty
tools/build_fast.sh + untracked join tools untouched.

Proven mismatch: CoCreateInstance and the audio/
DirectInput/D3D9 out-interface paths (plus audio/D3D9
QueryInterface) returned S_OK even when the guest out
pointer did not fit guest memory (nothing written,
guest dereferences garbage) or the object alloc
failed (*out=0 published as success, phase155/159
class; DirectInput CreateDevice already gated both).

Fix: ac4_metal_com_publish_ok in metal_backend.h
(inlined via gok/obj in bootshims, which does not
include the Metal header); out span must fit and
object must exist, else E_POINTER 0x80004003 /
E_OUTOFMEMORY 0x8007000e with *out=0 when writable.
Normal path exact prior, guarded systems untouched,
phases 121-160 kept, phase120 stays undone.

Host: metal_backend_test PASS incl phase161 asserts,
bootshims.c syntax-only rc0. Phone FPS/frames NOT
proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
