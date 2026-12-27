# phase217 local - GetAsyncKeyState VK bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90,941,441,891 B (~90.94GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase216 3574dab. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: GetAsyncKeyState masked its argument
with &0xff, so a virtual-key code past 255 (or a
negative one) wrapped onto a real key -- 0x11b read
as ESC -- and reported it pressed, so the guest
believed a key that does not exist was down.

Fix: ac4_metal_async_vk_ok in metal_backend.h (inlined
in bootshims) now requires vk 0..255; valid codes
exact prior, anything else reads not pressed (0).
Guarded systems untouched, phases 121-216 kept,
phase120 undone.

Host: metal_backend_test PASS incl 6 phase217 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
