# phase230 local - GetRawInputDeviceList cbSize bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 91,407,940,161B (~91.41GB/100GB)
checked first, under limit, nothing deleted. Latest
was phase229 21bc81e (DontCare thrash fix from 1.18
pics/logs). Dirty tools/build_fast.sh + untracked
tools/Join-TheGoodPirate.exe, tools/join_parts.c,
tools/phase101_budget.py untouched.

Guarded from 1.18 verdict: little quality improvement
err48->1 (phases122-151 fault-guard stack), menu
fps16-25.5 ram727-734 sound/control OK, wholegame
10279 bad0 resident639MB adoption179, save seed
restore + manual menu fallback, 640x360, census
ALL_THERE, all-14194 building. None touched; this
shim is not in the render/menu/save path. Phase229
DontCare fix kept untested (undo exactly if blocks
unchanged on Hamza test), phase120 stays undone.

Proven mismatch: GetRawInputDeviceList never read
arg(c,2) cbSize, so any cbSize succeeded returning
count 0 and the guest believed a device list of a
shape that does not exist had been enumerated.
Documented cbSize is sizeof(RAWINPUTDEVICELIST),
HANDLE + DWORD = 8 bytes on 32-bit.

Fix: ac4_metal_raw_input_list_ok in metal_backend.h
(inlined in bootshims) now requires cbSize==8;
valid calls exact prior (count 0, return 0), anything
else fails (UINT)-1 with ERROR_INVALID_PARAMETER
(87) and the count pointer untouched. Guarded
systems untouched, phases122-229 kept.

Host: metal_backend_test PASS incl 5 phase230
asserts, bootshims.c syntax-only rc0 (gnu11).
Phone FPS/blocks NOT proven, occurrence in 1.18
unproven, faulting resource still unisolated,
no IPA until sure it works / Hamza named test.
