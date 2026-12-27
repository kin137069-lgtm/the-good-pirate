# phase189 local - memory status bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90003287456B (~90.00GB/100GB)
measured, under limit, nothing deleted. Latest was
phase188 d26c1bd. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch: GlobalMemoryStatus filled the
32-byte MEMORYSTATUS for a valid buffer but still
returned FALSE for every call, so the guest believed
the query failed and discarded the values just
written, unlike GlobalMemoryStatusEx here which
returns TRUE on success.

Fix: ac4_metal_memory_status_ok in metal_backend.h
(inlined in kernel32); success needs the whole
struct fitting guest memory with dwLength>=32 as
documented, else FALSE/ERROR_INVALID_PARAMETER.
Valid calls return TRUE, contents exact prior.
Guarded systems untouched, phases 121-188 kept,
phase120 undone.

Host: metal_backend_test PASS incl phase189 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
