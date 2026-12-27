# phase200 local - shell execute file bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90,112,861,780 B (~90.11GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase199 bc5a769. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: ShellExecuteA returned 33 (success,
>32) for every lpFile, including NULL, empty and
guest-unreadable/unterminated names, so the guest
believed a file was opened that does not exist; for
an unreadable name gstr wrote nothing, so the log
also printed an uninitialised stack buffer.

Fix: ac4_metal_shell_execute_file_ok in
metal_backend.h (inlined in bootshims); success now
needs a readable non-empty NUL-terminated file name
(a name longer than the local 256-char read cap
still counts, exact prior), anything else fails
SE_ERR_FNF (2). Valid names exact prior.
Guarded systems untouched, phases 121-199 kept,
phase120 undone.

Host: metal_backend_test PASS incl phase200 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
