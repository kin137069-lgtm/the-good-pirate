# phase240 local - IsValidLocale flags bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 (phase232, built from
phase230) delivered, Hamza test still pending. Storage
91,340,369,961B (~91.34GB/100GB) checked first, under
limit, nothing deleted. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Guarded: 1.18/1.19 gains and phase229 DontCare fix,
phase231 traffic logging, phases233-239 bounds kept
exactly; phase120 stays undone. This shim is not in the
render/menu/save path; valid IsValidLocale calls
(dwFlags a nonempty combination of LCID_INSTALLED=1
and LCID_SUPPORTED=2) are exact prior.

Proven mismatch from code: ac4_k32_IsValidLocale never
read arg(c,1) dwFlags, so flags 0 or with unknown bits
returned TRUE for a known LCID instead of FALSE as
documented (dwFlags is LCID_INSTALLED and/or
LCID_SUPPORTED only).

Fix: ac4_metal_valid_locale_flags_ok in metal_backend.h
(inlined in kernel32) requires flags!=0 and
(flags&~3)==0. Invalid flags return FALSE; the LCID
set itself is unchanged.

Host: metal_backend_test PASS incl 6 phase240 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
