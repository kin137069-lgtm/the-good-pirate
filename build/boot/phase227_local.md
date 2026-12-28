# phase227 local - SystemParametersInfoA fWinIni bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage ~91.37GB/100GB checked first,
under limit, nothing deleted. Latest was phase226
5ddabbd. Dirty tools/build_fast.sh + untracked join
tools/phase101_budget.py untouched.

Proven mismatch: SystemParametersInfoA never read
arg(c,3) fWinIni, so any flag word still returned
TRUE and the guest believed profile-update/broadcast
flags that do not exist had been honoured. Only
SPIF_UPDATEINIFILE(0x0001) and SPIF_SENDCHANGE
(0x0002, alias SPIF_SENDWININICHANGE) exist.

Fix: ac4_metal_spi_winini_ok in metal_backend.h
(inlined in bootshims) now requires no bits outside
0x3, checked before the action switch so a reject
writes nothing to pvParam; valid flags exact prior,
anything else fails FALSE with
ERROR_INVALID_PARAMETER (87). Action/buffer bounds
exact prior. Guarded systems untouched, phases
122-226 guard stack kept, phase120 undone.

Host: metal_backend_test PASS incl 10 phase227
asserts, bootshims.c syntax-only rc0 (gnu11).
Phone FPS/frames NOT proven, 1.17/1.18 faulting
resource still unisolated, occurrence unproven,
no IPA until sure it works.
