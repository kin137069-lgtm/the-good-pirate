# phase190 local - enum locales bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90003699523B (~90.00GB/100GB)
measured, under limit, nothing deleted. Latest was
phase189 2b53af0. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch: EnumSystemLocalesA returned TRUE
even when its locale-string alloc failed (no
callback ran, guest believed locales enumerated)
and for dwFlags 0 / unknown bits; documented flags
are LCID_INSTALLED(1)|LCID_SUPPORTED(2)|
LCID_ALTERNATE_SORTS(4).

Fix: ac4_metal_enum_locales_ok in metal_backend.h
(inlined in kernel32); success needs callback,
valid flags and the alloc, else FALSE with
ERROR_INVALID_PARAMETER / ERROR_NOT_ENOUGH_MEMORY.
Normal documented calls exact prior. Guarded
systems untouched, phases 121-189 kept,
phase120 undone.

Host: metal_backend_test PASS incl phase190 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
