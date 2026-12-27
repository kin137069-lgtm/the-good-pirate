# phase164 local - required-out success gate - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works; 1.18 test/logs pending, do not rebuild.
Storage 89757490405B (~89.76GB/100GB) at start, under
limit, nothing deleted. Latest was phase163 3d76acf.
Dirty tools/build_fast.sh + untracked join tools
untouched.

Proven mismatch (phase161-163 class, missed paths):
GFSDK Shadow_AddBuffer/FinalizeBuffer/RemoveBuffer,
Godrays_GetVersion and GSA_GetResolution, Uplay
GetOverlappedOperationResult, GetCdKeys,
GetAchievements, SAVE_Open and SAVE_GetSavegames,
and getaddrinfo returned success even when a
required out pointer ended before its 4-byte span
fit guest memory (nothing written, guest then
dereferences garbage); Shadow_AddBuffer also
succeeded when its id alloc failed (*out=0), and
SAVE_Open consumed an open slot whose handle the
guest never received.

Fix: ac4_metal_required_outs_ok in metal_backend.h
(inlined via gok in bootshims); success now needs
every required out to fit (and the AddBuffer id
to exist), SAVE_Open checks the out before taking
a slot, callers take their existing failure values
(GFSDK 1, Uplay 0, getaddrinfo 11001). Normal path
exact prior, guarded systems untouched, phases
121-163 kept, phase120 stays undone.

Host: metal_backend_test PASS incl phase164 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
