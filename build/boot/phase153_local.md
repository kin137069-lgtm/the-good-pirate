# phase153 local - indexed arg-array gok wrap - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88872179332B (~88.87GB/100GB)
at start. Latest was phase152 476e181 (1.18/118
delivered, Hamza phone test/logs pending). Dirty
tools/build_fast.sh + untracked join tools untouched.

Proven mismatch: 17 indexed checks of form
gok(c,arg(c,N)+elem*i,elem) remained after phases
147/151 (their greps missed arg(c,N) bases). The
uint32 base+offset wraps for an array pointer near
2^32 (e.g. 0xfffffff8+4=0), so the head check passed
and mem_r32/mem_w32/memcpy read/wrote low guest
memory. Sites: d3d11trace cam37 CB census, VB
strides/offs forward, pix45 ctx snapshot cb/srv/
samp/uav/vb/rtv/uav + viewport/scissor copies, DXGI
QueryResourceResidency + ReclaimResources writes;
bootshims D3D11CreateDevice feature-level log.

Fix: span form gok(c,arg(c,N),elem*ull i+elem) at
all 17 sites. Normal pointers exact prior; wrap/
truncated arrays take existing zero/skip paths.
Guarded systems untouched, phases 121-152 kept,
phase120 undone.

Host: metal_backend_test PASS incl phase153 asserts
(exact-fit ok, wrap bases 0xfffffff8/0xfffffff0
rejected for 4/16/24B elems in 8KB guest),
bootshims.c + d3d11trace.c syntax-only rc0. Phone
FPS/frames NOT proven, 1.18 test/logs still pending,
occurrence unproven, no IPA until sure.

Integrated 2026-12-27 on top of phase154 da39d14
(concurrent work had landed first); diff re-verified
17 sites, metal_backend_test PASS re-run,
bootshims/d3d11trace syntax rc0, storage
88873230260B (~88.87GB/100GB). No IPA.
