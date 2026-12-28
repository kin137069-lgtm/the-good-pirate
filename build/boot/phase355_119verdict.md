# phase355 - 1.19 verdict: improvement, phase229 KEPT/guarded - NO IPA
Hamza 1.19 test 2026-12-28: 6 pics + logs in chat, then
correction "But there is some improvments". Pics first:
menu Abstergo 0% single-player 33fps ram730MB presents1723
(horizontal line glitches, still 0% not story playing);
UBISOFT Presents clean black 5.5fps ram1319 presents2355;
Cape Bonavista June1715 alternating: flat grey 2.5fps
ram1372 presents2457, one good Edward/ship rain frame
5fps ram1380 presents2463, flat grey 5fps ram1382
presents2464 (one present after the good frame), torn/noise
staircase top-right blown white 2fps ram1236 presents2502.
Blocks still there, scene 2-5.5fps, still opening cutscene.

Logs (session ver=1.19/119, presents to 2494, stderr to
2517): phase229 mechanism WORKED, thrash collapsed vs 1.18:
dc learn158/unlearn0 (1.18 learn1125/unlearn1023),
storedc learn72/unlearn4 (1066/997), stencildc
learn30/unlearn0 (2695/1063). Menu 33fps vs 1.18 16fps.
Guarded gains hold: sound/control OK, swap640x360,
built14194, wholegame reloaded10279 adopt179, save
open6/read9/write3.
Worse/other: err10 session (13 stderr tail) vs 1.18 err1,
first err pres2244 code3 topkey8c664d1c35bcaa61, fault
dist104/top94 key028ab90024cb6659; disc37 vs19,
tornskip25 vs19, tout28 stderr; worst CB seq2297
pres2358 gpu7761ms passes113 draws1084 attach141mb
binds13018 (1.18 111/899/139mb/11502 gpu7138ms);
frame p50 145-231ms p95 368-494ms scene fps2.5-6.5.

Decision: phase229 partially worked (proven by unlearn
collapse + Hamza improvement + menu fps), so it is KEPT
and guarded, NOT undone. A revert started on pics alone
was aborted exactly (git revert --abort, tree back to
phase354 bf414d4, only dirty tools untouched). No code
change in phase355, no IPA built/packaged/uploaded/sent,
nothing pushed, derived local only. Storage
91,697,407,416 B (~91.70GB/100GB) checked first.

Next proven sink (no guessing): GPU page faults returned
(err10-13, first pres2244, top fault key
028ab90024cb6659 94/104 distinct) with disc/tornskip up
and worst CB 113 passes/1084 draws/13018 binds gpu7761ms;
good frame pres2463 then flat grey pres2464 = contents
lost on alternate present. Isolate faulting draw/resource
for that key and the alternate-present loss from logs/code
before any fix; do not stack on phase229.
