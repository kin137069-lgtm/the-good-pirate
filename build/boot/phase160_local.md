# phase160 local - display/monitor struct truncated - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 89510206949B (~89.51GB/100GB)
at start. Latest was phase159 c97d331. Dirty
tools/build_fast.sh + untracked join tools untouched.

Proven mismatch: EnumDisplayDevicesA/GetMonitorInfoA
capped the memset at min(cb,424/104) and skipped it
when that span did not fit guest memory, but still
wrote fields/strings past the remaining guest bytes
and returned success.

Fix: capped span must fit before any field write
(ac4_metal_capped_struct_ok in metal_backend.h,
inlined via gok in bootshims); truncated struct
takes existing error 87 / return 0. Normal path
exact prior, guarded systems untouched, phases
121-159 kept, phase120 stays undone.

Host: metal_backend_test PASS incl phase160 asserts,
bootshims.c syntax-only rc0. Phone FPS/frames NOT
proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
