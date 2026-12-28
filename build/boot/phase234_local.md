# phase234 local - RegOpen/Create arg2 bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 (phase232, from phase230
9da2328) delivered, Hamza test pending. Storage
91,237,845,115B (~91.24GB/100GB) checked, under limit,
nothing deleted. Pre-existing dirty tools/build_fast.sh +
untracked tools files untouched. PLAN/README tail was at
phase231; 232/233/234 entries added from existing notes.

Concurrency: a second phase234 agent briefly had ExtEscape
bound edits in the same files; those edits were withdrawn
before this commit and are NOT included here. This phase
is the registry bound only.

Guarded: 1.18 gains, phase229 DontCare sig+blacklist,
phase230/231/232/233 kept exactly (undo phase229 only if
Hamza 1.19 test says blocks unchanged - not yet);
phase120 stays undone. This shim is not in the
render/menu/save path; valid calls exact prior.

Proven mismatch from code: reg_open_common never read
arg(c,2) - RegOpenKeyExA ulOptions (0 or
REG_OPTION_OPEN_LINK=8 only) and RegCreateKeyExA
Reserved (documented must be 0) - so invalid values
succeeded, created keys and issued handles.

Fix: ac4_metal_reg_open_arg2_ok in metal_backend.h,
inlined in bootshims.c. Reject returns
ERROR_INVALID_PARAMETER (87) before any key creation,
handle or disposition write; valid ulOptions/Reserved
exact prior.

Host: metal_backend_test PASS incl 9 phase234 asserts
(pre-existing misleading-indentation warnings only),
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks
NOT proven, occurrence in 1.18/1.19 unproven, faulting
resource still unisolated, no IPA until sure it works /
Hamza named test.
