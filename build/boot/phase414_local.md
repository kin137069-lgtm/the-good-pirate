# phase414 - 1.21 verdict: census part2c split, local only
Hamza 1.21 pics + Logs on drive 2026-12-29 02:43.
Pics first: menu 17.5fps 1406MB torn (pres2166);
Animus 0.5fps 765MB; UBISOFT grey 3fps 1422MB;
Cape Bonavista 2-5fps 1431-1436MB good frames +
magenta/grey/black blocks; full grey/purple 3fps
1487MB; reach-the-ship's-wheel black with cyan/
yellow/green blocks 1fps 1557MB; grey/green 1fps
1574MB. Blocks/FPS NOT fixed, pics govern.
NO further IPA until sure/Hamza asks. Storage
93,276,328,565 bytes (~93.28GB/100GB), dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, no push.

Logs (Drive 02:39, ver1.21/121, built14194,
sound/control OK, 640x360): final verdict pres3477
err17 disc133 tornskip133 tout133 ram1642MB
(max1682) fps2.5, stage pres3485 err18 tout134.
Vs 1.20 err33/disc64/torn64/tout65: err halved,
disc/torn/tout doubled, menu 17.5 vs 26.5fps,
scene 1-5 vs 2.5-6.5fps, RAM worse; run reached
ship's-wheel objective. First err pres2303 code3
topkey8c664d1c35bcaa61 (1.20: pres2084); fault
dist95 top259 key028ab90024cb6659; worst pres3034
gpu7501ms passes127 draws1133 binds14655
(1.20: 6477ms/128/1135/14583).

pres391 proof: 66 AC4PRES391 lines, source NEVER
changes: always h=swap_h=268587456 uid0 kind6
fmt70 640x360 same tex content_gen1, blit or
tornskip (disc from pres2732, frame_state2).
Glyph/cyan/staircase is NOT a wrong texture being
presented; corruption is inside swap contents
before present and/or stale drawable on tornskip.
Menu torn at pres2166 is before first err2303.

Counters phases381-400: ABSENT, not zero. Census
part2c missing every cycle, AC4LOG-FORMAT-NIL x24;
parts 2a/2b/3-9 present. 1.20 part2c 124 args
worked, 1.21 part2c 159 args nil, other parts ~90
args. So no phase381-400 counter can be judged
zero/ineffective and none is undone on absent data.

Fix (logging only, every pass kept): split census
part2c at clrscan into part2c 91 args + part2d
94 args, identical counters/order. Phase229 and
phases356/360/361/363-366/368-413 guarded, zero
undos stay undone. Judge on a later test Hamza
asks for: part2c+2d present, no FORMAT-NIL, then
judge 381-413 counters; zero/ineffective then
undone exactly. Phone unproven, no IPA.
