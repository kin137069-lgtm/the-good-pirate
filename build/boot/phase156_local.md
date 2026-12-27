# phase156 local - ini name-list guest bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works; 1.18 test/logs pending, do not rebuild.
Storage 89166142084B (~89.17GB/100GB) at start.
Latest was phase155 057a265.
Dirty tools/build_fast.sh + untracked join tools
untouched.

Proven mismatch: kernel32 ini_put_names (used by
GetPrivateProfileStringW name lists and
GetPrivateProfileSectionNamesW) trusted the guest
cap in WCHARs with no guest check at all, so a buf
near/past guest end wrote the double-null name list
past guest memory host-side.

Fix: cap clamped to the WCHARs that fit in guest
(ac4_metal_wchar_cap in metal_backend.h, mirrored
inline in kernel32); normal buf/cap exact prior,
bad buf writes nothing, existing 0 return.
Guarded systems untouched, phases 121-155 kept,
phase120 stays undone.

Host: metal_backend_test PASS incl phase156 asserts
(cap100 exact, near-end clamp 8/1, at-end/null 0,
huge cap clamped to fit), kernel32.c syntax-only
rc0. Phone FPS/frames NOT proven, 1.17 faulting
resource still unisolated, occurrence unproven,
no IPA until sure it works.
