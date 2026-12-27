# phase206 local - registry name bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90,382,197,553 B (~90.38GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase205 606cbc9. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: RegOpenKeyExA/RegCreateKeyExA and
RegQueryValueExA/RegSetValueExA read a present but
guest-unreadable or unterminated subkey/value name as
empty, so they silently opened the root key or hit
the default value and succeeded, and Set could write
the default value the guest never named.

Fix: ac4_metal_reg_name_ok in metal_backend.h
(inlined in bootshims reg_name_ok); NULL/empty names
(root/default, documented) and readable names exact
prior, long names truncated exact prior, present
unreadable/unterminated names fail
ERROR_INVALID_PARAMETER (87) with no key/value
touched. Guarded systems untouched, phases 121-205
kept, phase120 undone.

Host: metal_backend_test PASS incl phase206 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
