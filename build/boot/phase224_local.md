# phase224 local - ReportEventA wType bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 91,375,448,148 B (~91.38GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase223 791c420. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: ReportEventA ignored wType, so any
event type still returned TRUE and the guest believed
an event of a kind that does not exist had been
logged. Only EVENTLOG_SUCCESS(0), ERROR(1),
WARNING(2), INFORMATION(4), AUDIT_SUCCESS(8) and
AUDIT_FAILURE(16) exist.

Fix: ac4_metal_report_event_type_ok in
metal_backend.h (inlined in bootshims) now requires
one of those types; valid types exact prior,
anything else fails FALSE with
ERROR_INVALID_PARAMETER (87). Issued-handle bound
(phase192) exact prior. Guarded systems untouched,
phases 122-223 guard stack kept, phase120 undone.

Host: metal_backend_test PASS incl 10 phase224
asserts, bootshims.c syntax-only rc0 (gnu11).
Phone FPS/frames NOT proven, 1.17/1.18 faulting
resource still unisolated, occurrence unproven,
no IPA until sure it works.
