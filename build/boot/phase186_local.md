# phase186 local - drive type bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90002763341B (~90.00GB/100GB)
measured, under limit, nothing deleted. Latest was
phase185 42273fd. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch: GetDriveTypeA/W returned
DRIVE_FIXED (3) for every root, including a
non-NULL root string unreadable in guest memory,
but Windows returns DRIVE_UNKNOWN (0) when it
cannot determine the drive type, so the guest
believed a bogus root was a fixed drive. NULL
means the root of the current directory and is
legal.

Fix: ac4_metal_drive_type in metal_backend.h
(inlined via guest_str/guest_wstr in kernel32);
NULL and readable roots exact prior DRIVE_FIXED,
unreadable non-NULL root DRIVE_UNKNOWN. Guarded
systems untouched, phases 121-185 kept, phase120
undone.

Host: metal_backend_test PASS incl phase186 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
