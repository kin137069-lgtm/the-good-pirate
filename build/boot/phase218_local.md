# phase218 local - ShowWindow cmd bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 91,007,463,483 B (~91.01GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase217 1964544. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: ShowWindow accepted every nCmdShow,
so a command past SW_FORCEMINIMIZE(11) still showed
the window, and the guest believed a show command
that does not exist had run.

Fix: ac4_metal_show_window_cmd_ok in metal_backend.h
(inlined in bootshims) now requires cmd 0..11;
valid commands exact prior, anything else changes
no state, sets ERROR_INVALID_PARAMETER(87) and
returns the previous visibility. Guarded systems
untouched, phases 121-217 kept, phase120 undone.

Host: metal_backend_test PASS incl 7 phase218 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
