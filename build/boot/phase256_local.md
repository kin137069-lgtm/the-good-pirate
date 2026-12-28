# phase256 local - GetStartupInfoW cb bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,380,314,129B (~91.38GB/100GB) checked
first, under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-255 bounds kept
exactly; phase120 stays undone. cb==0 and cb>=68
GetStartupInfoW calls are exact prior.

Proven mismatch from code: ac4_k32_GetStartupInfoW read
the guest cb but always memset the full 68-byte 32-bit
STARTUPINFOW and wrote at +60, so a declared cb of
1..67 was overwritten past the declared struct.

Fix: ac4_metal_startup_info_write_len in metal_backend.h
(inlined in kernel32); write length is 68 for cb==0 or
cb>=68 (exact prior), otherwise the declared cb, and the
cb/+60 fields are written only when inside that length.

Host: metal_backend_test PASS incl 6 phase256 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/blocks NOT
proven, occurrence in 1.18/1.19 unproven, no IPA until sure
it works / Hamza named test.
