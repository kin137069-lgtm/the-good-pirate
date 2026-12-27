# phase181 local - env variable name bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90001649043B (~90.00GB/100GB)
measured, under limit, nothing deleted. Latest was
phase180 a74c63d. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch: SetEnvironmentVariableA returned
TRUE for every name, including an unreadable guest
string, an empty name, and a name containing '='
(documented as not allowed in the name), so the
guest believed a variable was set/deleted when
Windows fails ERROR_INVALID_PARAMETER.

Fix: ac4_metal_env_name_ok in metal_backend.h
(inlined via guest_str in kernel32
SetEnvironmentVariableA); success now needs a
readable non-empty name with no '=', else
FALSE/ERROR_INVALID_PARAMETER. NULL value (delete)
stays legal, valid names exact prior, guarded
systems untouched, phases 121-180 kept, phase120
stays undone.

Host: metal_backend_test PASS incl phase181 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
