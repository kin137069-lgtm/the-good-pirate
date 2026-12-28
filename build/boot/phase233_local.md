# phase233 local - SetPixelFormat ppfd bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent; private
test 1.19 (phase232, from phase230) delivered, Hamza test
pending. Storage 91,080,146,486B (~91.08GB/100GB) checked
first, under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked tools files untouched.

Guarded: 1.18 gains (err48->1, menu fps16-25.5 sound/
control OK, wholegame 10279 bad0, save seed + manual
fallback, 640x360, census ALL_THERE, all-14194 building)
and phase229 DontCare sig+blacklist kept exactly; undo
phase229 only if Hamza 1.19 test says blocks unchanged
(not yet). Phase231 traffic logging kept, phase120 stays
undone. This shim is not in render/menu/save path.

Proven mismatch from code: ac4_boot_SetPixelFormat never
read arg(c,2) ppfd, so NULL/truncated/wrong-version
PIXELFORMATDESCRIPTOR succeeded and burned the DC's
one-shot pixel_set slot, after which the guest's real
descriptor could never be set. ChoosePixelFormat already
requires readable 40B, nSize>=40, nVersion==1; the same
documented shape applies to SetPixelFormat's ppfd.

Fix: ac4_metal_pixel_format_desc_ok in metal_backend.h
(inlined in bootshims) requires readable 40B descriptor,
nSize>=40, nVersion==1. Valid calls exact prior (return 1,
slot set, second set fails); invalid ppfd fails 0 with
ERROR_INVALID_PARAMETER (87) and leaves slot unset so a
valid retry still succeeds.

Host: metal_backend_test PASS incl 6 phase233 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/blocks NOT
proven, occurrence in 1.18/1.19 unproven, faulting
resource still unisolated, no IPA until sure it works /
Hamza named test.
