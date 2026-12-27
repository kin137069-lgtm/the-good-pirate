# phase151 local - remaining indexed guest bound wrap - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88749662435B (~88.75GB/100GB)
at start. Latest was phase150 d65f052. Dirty
tools/build_fast.sh + untracked join tools untouched.

Proven mismatch: remaining indexed checks of form
guest_ok/gok(c,base+idx*elem,elem) wrapped in uint32
for a base near 2^32, so the head check passed and
reads/writes landed in low guest memory. Sites:
kernel32 TLS clear-all slots, MultiByteToWideChar /
WideCharToMultiByte dst, LCMapStringW/CompareStringW
length scans, GetStringTypeW out, WriteConsoleW buf,
RaiseException args; d3d11trace cam37 OM RTV census
and RS viewport census. kernel32 guest_ok span was
also uint32 (bootshims/d3d11trace widened phase139).

Fix: guest_ok widened to uint64 span; all sites span
form guest_ok(c,base,idx*elem+elem). Normal pointers
exact prior; wrap/truncated take existing zero/skip/
error paths. Guarded systems untouched, phases
121-150 kept, phase120 undone.

Host: metal_backend_test PASS incl phase151 asserts,
kernel32.c + d3d11trace.c syntax-only rc0. Phone
FPS/frames NOT proven, 1.17 faulting resource still
unisolated, occurrence unproven, no IPA until sure.
