# phase192 local - event source handle bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90071853708B (~90.07GB/100GB)
measured, under limit, nothing deleted. Latest was
phase191 a8c304c. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch: DeregisterEventSource and
ReportEventA returned TRUE for every handle,
including NULL/garbage, but the only event-source
handle this runtime issues is 0x70002 from
RegisterEventSourceA, so the guest believed events
were reported/deregistered on a source that does
not exist.

Fix: ac4_metal_event_source_ok in metal_backend.h
(inlined in bootshims); success needs the issued
0x70002 handle, else FALSE/ERROR_INVALID_HANDLE.
Issued handle returns exact prior TRUE. Guarded
systems untouched, phases 121-191 kept, phase120
undone.

Host: metal_backend_test PASS incl phase192 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
