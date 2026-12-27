# phase222 local - RegSetValueExA type bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 91,399,099,449 B (~91.40GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase221 4779f34. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: RegSetValueExA stored any dwType,
so a type past REG_QWORD(11) still succeeded and a
later RegQueryValueExA returned that invented type,
and the guest believed a value of a type that does
not exist was in the registry. Only REG_NONE(0)..
REG_QWORD(11) exist.

Fix: ac4_metal_reg_value_type_ok in metal_backend.h
(inlined in bootshims) now requires type 0..11;
valid types exact prior, anything else fails with
ERROR_INVALID_PARAMETER (87) and stores nothing.
Guarded systems untouched, phases 122-221 guard
stack kept, phase120 undone.

Host: metal_backend_test PASS incl 7 phase222
asserts, bootshims.c syntax-only rc0 (gnu11).
Phone FPS/frames NOT proven, 1.17/1.18 faulting
resource still unisolated, occurrence unproven,
no IPA until sure it works.
