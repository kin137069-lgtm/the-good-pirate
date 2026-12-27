# phase205 local - event source name bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90,381,903,240 B (~90.38GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase204 74ab6bf. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: RegisterEventSourceA returned the
issued handle 0x70002 for every server/source name,
including a NULL, empty or guest-unreadable/
unterminated source name, so the guest believed an
event source existed that does not (phase192 bound
the issued handle's use, not its creation).

Fix: ac4_metal_event_source_name_ok in
metal_backend.h (inlined in bootshims); the server
name may be NULL (local computer, documented) but
must be readable non-empty NUL-terminated when
present, and the source name must be readable
non-empty NUL-terminated, otherwise NULL with
ERROR_INVALID_PARAMETER (87). Valid names exact
prior. Guarded systems untouched, phases 121-204
kept, phase120 undone.

Host: metal_backend_test PASS incl phase205 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
