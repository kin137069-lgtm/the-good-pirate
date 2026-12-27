# phase155 local - vtable alloc-failure guest bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works; 1.18 test/logs pending, do not rebuild.
Storage 89165732013B (~89.17GB/100GB) at start.
Latest was phase153 0df113a on phase154 da39d14.
Dirty tools/build_fast.sh + untracked join tools
untouched.

Proven mismatch: Steam/COM/audio/DirectInput/D3D9/
blob vtables (bootshims) and D3D vtables
(d3d11trace) were filled with mem_w32 without
checking ac4_heap_alloc. On alloc failure (returns
0, phase154 class) the fill wrote method VAs over
low guest memory (mem_w32 is a raw memcpy, cpu.h)
and the object was still handed out with a null
vtable. 7 sites.

Fix: return 0 before the fill when the vtable alloc
fails; normal path exact prior, guarded systems
untouched, phases 121-154 kept, phase120 undone.

Host: metal_backend_test PASS incl phase155 asserts
(null vtable rejected for 48*4/128*4/5*4 spans,
exact-fit ok), bootshims.c + d3d11trace.c
syntax-only rc0. Phone FPS/frames NOT proven, 1.17
faulting resource still unisolated, occurrence
unproven, no IPA until sure it works.
