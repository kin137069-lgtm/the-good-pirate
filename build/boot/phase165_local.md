# phase165 local - Steam/audio required-out gate - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 89767374833B (~89.77GB/100GB)
at start, under limit, nothing deleted. Latest was
phase164 6893ff3. Dirty tools/build_fast.sh +
untracked join tools untouched.

Proven mismatch (phase161-164 class, missed paths):
Steam dispatch returned true (1) even when a
required out pointer ended before its span fit
guest memory (nothing written, guest reads garbage
as success), including second outs (achievement
unlock time, GetAPICallResult failed flag,
GetImageSize height, GetCSERIPPort port); audio
scalar/struct getters returned S_OK the same way
when the out struct was truncated.

Fix: ac4_metal_second_out_ok in metal_backend.h
(inlined via gok in bootshims); Steam kind-0
methods with an out now return 0 when any required
out does not fit, audio scalar getters return
E_POINTER (0x80004003). Normal path exact prior,
guarded systems untouched, phases 121-164 kept,
phase120 stays undone.

Host: metal_backend_test PASS incl phase165 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
