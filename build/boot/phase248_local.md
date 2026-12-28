# phase248 local - VirtualFree dwFreeType bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 (built from phase230)
delivered, Hamza test still pending. Storage
91,579,113,778B (~91.58GB/100GB) checked, under limit,
nothing deleted. Dirty tools/build_fast.sh + untracked
join tools/phase101_budget.py untouched. A parallel
phase247 landed first (3294d53); this is phase248 on top.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229
DontCare fix, phase231 traffic logging, phases233-247
bounds kept exactly; phase120 stays undone. Valid
VirtualFree calls are exact prior.

Proven mismatch from code: ac4_k32_VirtualFree only ever
tested the MEM_DECOMMIT(0x4000)/MEM_RELEASE(0x8000)
bits, so combined (0xc000) or unknown-bit dwFreeType
values still decommitted or released a real reservation.
Documented dwFreeType is exactly one of those two.

Fix: ac4_metal_virtual_free_type_ok in metal_backend.h
(inlined in kernel32) gates VirtualFree; invalid now
FALSE/87 ERROR_INVALID_PARAMETER, no decommit/release.

Host: metal_backend_test PASS incl 7 phase248 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
