# phase179 local - file attributes existence bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90001278569B (~90.00GB/100GB)
measured, under limit, nothing deleted. Latest was
phase178 e66a128. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch: SetFileAttributesA returned TRUE
for every path, including nonexistent files and
unreadable guest strings, but Windows fails
ERROR_FILE_NOT_FOUND / ERROR_PATH_NOT_FOUND when
the file does not exist, exactly as
GetFileAttributesA already reports here.

Fix: ac4_metal_file_attrs_ok in metal_backend.h
(inlined in kernel32 SetFileAttributesA, reusing
file_attrs_common so the error matches
GetFileAttributesA). Existing file/dir exact prior
(TRUE), guarded systems untouched, phases 121-178
kept, phase120 stays undone.

Host: metal_backend_test PASS incl phase179 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
