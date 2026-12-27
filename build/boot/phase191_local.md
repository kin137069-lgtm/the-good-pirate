# phase191 local - free env strings bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90003317433B (~90.00GB/100GB)
measured, under limit, nothing deleted. Latest was
phase190 a5d4455. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch: FreeEnvironmentStringsW returned
TRUE for every pointer and never freed the block
GetEnvironmentStringsW allocated, so NULL/garbage
was reported freed and real blocks leaked.

Fix: ac4_metal_free_env_strings_ok in metal_backend.h
(inlined in kernel32 via ac4_heap_free); success
needs a valid heap block, which is actually freed,
else FALSE/ERROR_INVALID_PARAMETER like HeapFree
here. Freeing a real block returns exact prior TRUE.
Guarded systems untouched, phases 121-190 kept,
phase120 undone.

Host: metal_backend_test PASS incl phase191 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
