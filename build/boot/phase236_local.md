# phase236 local - CreateSemaphore counts bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent; private
test 1.19 (phase232, from phase230) delivered, Hamza test
pending. Storage 91,089,629,855B (~91.09GB/100GB) checked
first, under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked tools files untouched.

Guarded: 1.18 gains (err48->1, menu fps16-25.5 sound/
control OK, wholegame 10279 bad0, save seed + manual
fallback, 640x360, census ALL_THERE, all-14194 building)
and phase229 DontCare sig+blacklist kept exactly; undo
phase229 only if Hamza 1.19 test says blocks unchanged
(not yet). Phases231/233/234/235 kept, phase120 stays
undone. This shim is not in render/menu/save path; valid
semaphore creation is exact prior.

Proven mismatch from code: ac4_k32_CreateSemaphoreA never
validated arg(c,1) lInitialCount or arg(c,2)
lMaximumCount, so negative counts, a zero/negative
maximum, or initial above maximum issued a handle whose
count could never satisfy a wait correctly, instead of
failing as documented.

Fix: ac4_metal_semaphore_counts_ok in metal_backend.h
(inlined in kernel32) requires initial>=0, maximum>0 and
initial<=maximum; anything else returns NULL with
ERROR_INVALID_PARAMETER (87) and issues no handle.

Host: metal_backend_test PASS incl 8 phase236 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/blocks NOT
proven, occurrence in 1.18/1.19 unproven, faulting
resource still unisolated, no IPA until sure it works /
Hamza named test.
