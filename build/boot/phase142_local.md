# phase142 local - user32 struct guest bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88.740637477GB/100GB at start.
Latest was phase141 17e684b. Dirty tools/build_fast.sh
+ untracked join tools untouched.

Proven mismatch (same class as phase141): bootshims
SPI_GETNONCLIENTMETRICS checked gok(pv,4) then wrote
fields to pv+16 (20B span, ui>=40); EnumDisplay-
DevicesA checked gok(dev,4) then mem_w32(dev+164)
when cb>=168 (put_str/memset bounded, that write
not); GetMonitorInfoA checked gok(mi,4) then wrote
fields to mi+36 (40B span, cb>=40). Struct ending
at guest end passed the head check and wrote 16B /
164B / 36B past guest memory (mem_w32 unchecked
cpu.h).

Fix: sites require full field span gok(pv,20) /
gok(dev,168) for that field / gok(mi,40); helper
comment in metal_backend.h. Normal structs exact
prior; truncated-at-guest-end takes existing error
87 (SPI/monitor) or skips that one field (display,
strings/success exact prior). Guarded systems
untouched; 121-141 kept, 120 undone.

Host: metal_backend_test PASS incl phase142 asserts
(0x1fec ok / 0x1fed fail span20, 0x1f58 ok /
0x1f59 fail span168, 0x1fd8 ok / 0x1fd9 fail
span40 in 8KB, guest-end heads fail).
bootshims.c syntax-only rc0. Phone FPS/frames NOT
proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure.
