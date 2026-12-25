# phase113 1.12/112 - Video_70 + 1.11 logs, 100000% log first
Video_70 frames (254s): 0:05 building shaders, 0:35 disclaimer
normal, 0:50 logo, 1:05 Animus, 1:20 menu cards, 1:35-1:50
Animus, 2:05 black saving, 2:20 UBISOFT Presents, 2:35 ship
magenta striped staircase, 2:50 Cape Bonavista magenta
staircase fps~3.5, 3:05 white blocks, 3:20 character normal-ish,
3:35 grey blocks. Blocks NOT fixed, colour now magenta/grey.
Logs 1.11: inert skip WORKED mechanically (hold381 vs 9,
skipcb423, clearpend18215, disc79 vs 246, tout68) KEEP, not
undone. But err30 (vs 12), scene fps3-6.5 p50~223 p95~423,
ram1339 under cap, sound/control OK, swap1152x648, slow CB
passes~127 draws~1300 indices~4.4M attach~320MB binds~15k
gpu 2-9.5s, fault top 028ab900/24cb6659 ~100/1024 distinct~105.
Audit: verdict+census92(9 parts)+session already cover most;
gaps filled phase113: AC4LOG113 interval line every ~10s
(frame p50/p95/max, encode CPU us/pf, commit/lock wait, gpu
avg/max/frame-last, worst CB named seq/present/passes/draws/
attach/binds, per-frame passes/draws/indexed/dispatch/indices/
binds/maps/attach/copy, err/disc/tout/skip/hold new, torn-skip,
stale age, first-err present/code/topkey, fault dist/top/q,
pipe hits/sync/fail named/evict/live, ram/avail/cap/tex/rt/samp/
buf/gpu/budget/pressure, ring full/ovf/back, IB hit/miss/saved/
unscan, OOB vb/excess/inst, shaders built/cs/skip_pipe, swap,
sound underrun-new/drift, control, thermal, lowpower, blits/
retry/drawable-skip/committed/discarded) + session v113.
Cheap: counters + one line/10s + encode timer per draw
(clock only, no string formatting hot path). Honest gap:
autostart pulses still only in ac4.log pulse lines (not in
LOG113), census ALL_THERE/shader_built14194 in bake/census
lines not LOG113, top-PS in census2c. Not claimed 100%.
Fix one try: torn-blit guard. Frame CB timeout-discarded ->
present blit read partially written swapchain (magenta/grey
staircase). Now discarded frame does not blit; freeze last
good; skip frames still blit last good; next committed blits.
Counter log113_torn_blit_skipped. Guard all already fixes.
Host metal_backend_test PASS, package dry-run PASS.

CI 51801912782 success head 90f742c. IPA 110441355 md5 fb6bd607ca8c7a9ee734d4c772791f4f entries14204 msl14194 game0 plist1.12/112 expanded signature14027/14027 increased-memory. Drive private replaced.
