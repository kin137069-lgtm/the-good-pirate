# phase275 local - GetDeviceData count out bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,626,811,535B (~91.63GB/100GB) checked
under limit, nothing deleted. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched. Tasked
after phase273; phase274 (8d77ff8) had already landed, so
this is phase275 on top, no renumber/collision.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-274 bounds kept
exactly; phase120 stays undone. GetDeviceData with a
readable pdwInOut is exact prior (0 events, DI_OK);
GetDeviceState polling path untouched.

Proven mismatch from code: DirectInput GetDeviceData
(iface1 method10) wrote the event count only
`if(gok(c,arg(c,3),4))` and otherwise returned DI_OK
with nothing written, so a NULL/unreadable required
pdwInOut left the caller reading its own garbage as the
event count - the same out pattern phases263-274 fixed,
except this out is required, not optional.

Fix: ac4_metal_di_data_count_ok in metal_backend.h
(inlined in bootshims); NULL/unreadable pdwInOut now
DIERR_INVALIDPARAM (0x80070057), nothing written.

Host: metal_backend_test PASS incl 5 phase275 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, no IPA
until sure it works / Hamza named test.
