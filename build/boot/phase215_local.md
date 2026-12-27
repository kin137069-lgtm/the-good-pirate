# phase215 local - glGetString name bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90,955,205,747 B (~90.96GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase214 d0e45bb. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: glGetString returned the string for
every name, including enums that do not exist, so the
guest believed a bogus query had a real answer. Only
GL_VENDOR(0x1f00)/RENDERER(0x1f01)/VERSION(0x1f02)/
EXTENSIONS(0x1f03)/SHADING_LANGUAGE_VERSION(0x8b8c)
exist.

Fix: ac4_metal_gl_string_name_ok in metal_backend.h
(inlined in bootshims) now requires a documented GL
string name; anything else fails NULL. Valid names
exact prior, guarded systems untouched, phases
121-214 kept, phase120 undone.

Host: metal_backend_test PASS incl 8 phase215 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
