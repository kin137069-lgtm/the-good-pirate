# phase242 local - GetStringTypeW dwInfoType bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 (phase232, built from
phase230) delivered, Hamza test still pending. Storage
91,348,789,425B (~91.35GB/100GB) checked first, under
limit, nothing deleted. Dirty tools/build_fast.sh +
untracked tools/Join-TheGoodPirate.exe, tools/join_parts.c,
tools/phase101_budget.py untouched. HEAD verified
phase241 c5f8a3c before and during the run, no collision.

Guarded: 1.18/1.19 gains and phase229 DontCare fix,
phase231 traffic logging, phases233-241 bounds kept
exactly; skip-hold/autostart/inert-skip/torn-blit and
sound/menu/control/all-shader paths untouched. This
shim is not in the render/menu/save path; every valid
CT_CTYPE1/2/3 call is exact prior.

Proven mismatch from code: ac4_k32_GetStringTypeW
never read arg0 (dwInfoType), so 0, 4 and any garbage
value returned TRUE and wrote CTYPE1-style results to
the output buffer. Documented dwInfoType is
CT_CTYPE1(1), CT_CTYPE2(2) or CT_CTYPE3(3) only.

Fix: ac4_metal_string_type_info_ok in metal_backend.h
(inlined in kernel32) requires 1<=dwInfoType<=3,
checked before any scan or write. Invalid now returns
FALSE with ERROR_INVALID_PARAMETER (87), no writes.

Host: metal_backend_test PASS incl 6 phase242 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
