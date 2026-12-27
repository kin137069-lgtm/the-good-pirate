# phase171 local - find-data required-out guest bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90009752294B (~90.01GB/100GB)
measured, under limit, nothing deleted. Latest was
phase170 27c3d17. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch (phase164-170 class, missed path):
fill_find_data writes nothing unless the whole
318-byte WIN32_FIND_DATAA fits guest, but
FindFirstFileA still returned a handle and
FindNextFileA still returned TRUE, both consuming
the entry, so the guest read garbage as a found
file. FindFirstFileExA forwards to FindFirstFileA.

Fix: ac4_metal_find_data_ok in metal_backend.h
(inlined via guest_ok in kernel32); FindFirst now
fails INVALID_HANDLE_VALUE/INVALID_PARAMETER and
FindNext fails 0/INVALID_PARAMETER without
consuming the entry when the out does not fit.
Normal path exact prior, guarded systems
untouched, phases 121-170 kept, phase120 undone.

Host: metal_backend_test PASS incl phase171 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
