# phase226 local - PeekMessageA wRemoveMsg bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 91,374,835,626 B (~91.37GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase225 ff2ffc4. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: PeekMessageA only tested
wRemoveMsg&1, so any flag word with bit0 set still
removed and returned a message, and the guest
believed flags that do not exist had been honoured.
Only PM_NOREMOVE(0), PM_REMOVE(1), PM_NOYIELD(2)
exist in the low bits, plus PM_QS_INPUT/PAINT/
POSTMESSAGE/SENDMESSAGE ((QS_INPUT 0x0407 |
QS_PAINT 0x0020 | QS_POSTMESSAGE 0x0008 |
QS_SENDMESSAGE 0x0040) << 16 = 0x046f0000).

Fix: ac4_metal_peek_remove_msg_ok in
metal_backend.h (inlined in bootshims) now requires
no bits outside 0x046f0003; valid flags exact prior,
anything else fails FALSE with
ERROR_INVALID_PARAMETER (87) and consumes no
message. Buffer bound exact prior. Guarded systems
untouched, phases 122-225 guard stack kept,
phase120 undone.

Host: metal_backend_test PASS incl 11 phase226
asserts, bootshims.c syntax-only rc0 (gnu11).
Phone FPS/frames NOT proven, 1.17/1.18 faulting
resource still unisolated, occurrence unproven,
no IPA until sure it works.
