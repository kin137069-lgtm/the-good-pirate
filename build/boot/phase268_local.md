# phase268 local - VirtualProtect old-protect out bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent, nothing
pushed; private test 1.19/119 delivered, Hamza test still
pending. Storage 91,625,418,723B (~91.63GB/100GB) checked
first, under limit, nothing deleted. Dirty
tools/build_fast.sh + untracked join tools/phase101_budget.py
untouched. Tasked next after phase266; parallel phase267
(7eac308, WideCharToMultiByte) had landed first, so this
renumbered to phase268 on top, no sweep/collision.

Guarded: 1.18/1.19 gains (err1, menu/sound/control,
wholegame10279, save seed/manual fallback, 640x360,
census ALL_THERE, all-14194 building), phase229 DontCare
fix, phase231 traffic logging, phases233-267 bounds kept
exactly; phase120 stays undone. VirtualProtect with a
NULL lpflOldProtect (counted, kept working) or a readable
out, and the bad-size/bad-prot failures (0/87), are exact
prior.

Proven mismatch from code: ac4_k32_VirtualProtect wrote
the old protection only `if(ok&&guest_ok(c,oldp,4))`,
after already changing a->protect, then returned success
even when a non-NULL lpflOldProtect did not fit guest
memory, so the caller never learned the previous
protection it must restore - the same optional-out
pattern phases263-267 fixed.

Fix: ac4_metal_old_protect_ok in metal_backend.h
(inlined in kernel32); non-NULL unreadable lpflOldProtect
now 0/ERROR_INVALID_PARAMETER(87) before any protection
change, nothing written, checked after the bad-size/
bad-prot paths so their errors stay exact.

Host: metal_backend_test PASS incl 5 phase268 asserts
(NULL/readable/unreadable combinations), kernel32.c
syntax-only rc0 (gnu11). Phone FPS/blocks NOT proven,
occurrence in 1.18/1.19 unproven, no IPA until sure it
works / Hamza named test.
