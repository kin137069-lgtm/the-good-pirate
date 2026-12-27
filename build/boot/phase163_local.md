# phase163 local - fixed-string/info out gate - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works; 1.18 test/logs pending, do not rebuild.
Storage ~89.51GB/100GB at phase162 start, under limit,
nothing deleted. Latest was phase162 4f95eef. Dirty
tools/build_fast.sh + untracked join tools untouched.

Proven mismatch (phase161/162 class, missed paths):
SHGetSpecialFolderPathW returned TRUE even when the
out buffer ended before "C:\AC4\save"+NUL (24 guest
bytes) fit, and gethostname returned 0 when its
declared length was >=8 but the guest span ended
before "iphone"+NUL fit; bounded put wrote a partial
string the guest then used as save path / host name.
GetUserObjectInformationW returned TRUE, needed=0,
even for a truncated pvInfo span or needed pointer.

Fix: ac4_metal_wstr_out_bytes / ac4_metal_info_out_ok
in metal_backend.h (inlined via gok in bootshims);
SHGet requires the 24B span else FALSE/87, gethostname
requires the 7B guest span else WSAEFAULT, info query
requires pvInfo span (NULL only with zero length) and
optional needed pointer to fit else FALSE/87.
Normal path exact prior, guarded systems untouched,
phases 121-162 kept, phase120 stays undone.

Host: metal_backend_test PASS incl phase163 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
