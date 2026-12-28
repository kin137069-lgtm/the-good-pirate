# Phase229 — 1.18 verdict (2026-12-28 00:38 Africa/Casablanca)

Hamza: "Still the same but some little improvment in quality" + 4 pics + logs
(session/bake/stage/crash/ac4/marker; no stderr in set). No IPA built/sent.

## Pics first (judged before logs, pics govern)
1. Dark scene, diagonal stripes, blown-white centre light, teal/grey vertical
   bands right. ram1325MB cap2048 fps4.5 presents2476 draws56118
   indexed103157 dispatch0 pipelines337.
2. Huge flat grey block most of screen, small scene strips left/top-right.
   ram1315 fps4.0 presents2462 draws54092 indexed96479 pipes337.
3. White/grey staircase blocks, teal water strip top-right, small black
   triangles bottom. ram1322 fps0.5 presents2354 draws49924 indexed82722
   pipes336.
4. Animus menu visible: single-player Abstergo 0% completion
   26/12/2026 20:42:44, multiplayer/options/exit cards. ram727 fps16.0
   presents1766 draws23623 indexed26676 pipes335.
Verdict: menu works, scene still flat white/grey blocks + 0.5-4.5fps.
Blocks NOT fixed. Little quality improvement is real (below) and guarded.

## Log numbers (1.18 run 00:34:01-00:36:45, session log also holds 1.17 tail)
- Census ALL_THERE: forge22/22 pck3/3 bk2 11/11 bik24/24 exe5/5
  msl14194/14194 sidecar full, shader_built14194/14194 fail0, swap640x360.
- Wholegame: resident reload built10279 bad0 resident639MB cache5324
  evicted4955 build_ms7984; adoption wgadopt179 adoptmb~6-7,
  missdims32 missnoentry~150; pressure evict wgcache1218->348 wgmb141->35
  at scene collapse (pressevict9752 total). Adopted guest textures are
  separate Res objects, eviction does not free them.
- Save: story_seed=1 pulse_cap6, pulses1-5 then manual input cancelled
  (normal menu fallback guarded), getsg1 lastgetsg3, open6/close6 read9
  write3 setname3. Menu pic shows Abstergo 0% single-player card; Continue
  to playing NOT proven (scene reached is opening/loading path, 0% card).
- Menu: fps16-25.5 (pic16.0) ram727-734 gpu avg5-6ms max14ms err0 disc0
  soundOK controlOK. Intro/logo fps36.5-58 ram1192-1363 gpu_max3ms.
- Scene collapse presents2323-2475: fps3.0-4.5 (pic0.5 transient),
  frame p50 107-174ms p95 349-417ms, gpu avg1851-3335ms max7138ms,
  worst CB seq2336 pres2396 gpu7138ms passes111 draws899 attach139mb
  binds11502; earlier worst pres2323 111/539/112mb/9666 gpu1237ms,
  pres2355 109/680/103mb/9662 gpu3102ms. pf (skip-diluted) passes21-62
  draws31-89 binds2078-5757 maps2057-3017 attach22-64mb.
  cpu encode_us_pf4359-16979 commit_wait1074-2028ms/interval.
- err/disc/tout: err1 total (1.17: err47-48) disc19 (1.17:81)
  tout19-21 stage (1.17:41) tornskip19 (1.17:40) skipfr109 hold90/rel18
  skip_pipe45-55 (GS rain-ripple pipe fail eecff886/8cb796e6 only,
  fragment locn1/2 mismatch, known) sync_pipe2.
  THE little quality improvement, proven: single GPU page fault
  seq1892 pres1891 code3 last_op kind1 a=2ff7cec1 b=47447975,
  first_err pres1891 code3 topkey8c664d1c35bcaa61 fault dist47 top11,
  then err_new0 for rest of run. Phases122-151 fault-guard stack WORKED
  partially (err48->1, disc81->19): GUARD it, do not undo. Remaining
  fps/blocks are NOT fault recovery now (err stays1 while gpu seconds).
- oob vb16 excess1047268 (guard skipping, working), ibhit89596
  ibsaved339908853, ring_full104515 ovf53114 back50255 maps_pf3017.
- DontCare thrash (census part2c final): dc26707/6443mb learn1125
  unlearn1023; storedc5684/3022mb learn1066 unlearn997 waste6866/4975mb;
  stencildc2695/592mb learn2695 unlearn1063. topps35bcaa61:2853,
  toppsidx a9e2847b:124656k 1f6cf1b0:65737k (terrain/water indices).

## Proven remaining cause fixed (one issue)
Learned DontCare (0.99 load / 1.00 store+stencil) is speculative with a
known wrong-frame contract in code comments. Load sig was attachment
pointers ONLY: fullscreen-quad pass learns sig, next scene pass on same
RTs applies Load DontCare, prior contents discarded = flat white/grey
blocks in pics, then unlearns; repeat learn1125/unlearn1023. Store DC
same class: applied store DontCare then texture read unlearns
(learn1066/unlearn997) = contents lost before read. Traffic saved is
small (dc6443MB + storedc3022MB over 2475 presents ~3.8MB/pf vs
attach64mb/pf), so correctness wins.
Fix phase229: (a) dc_sig mixes first-draw identity (PS fnv +
blend/depth/raster handles + nvp/nsc + vp/sc rects) so quad and scene
passes on same RTs never share a sig; clear-only pass simply misses to
Load (exact prior safe path). (b) Blacklist permanently after first
contradiction: dc/stencil sig unlearn -> blacklist, never relearn;
store texture unlearn after apply (read or Load cycle) -> blacklisted,
never relearn (shape/pointer-reuse reset unchanged). Stable menu/post
passes keep DontCare; scene thrash stops after first contradiction.
Helpers ac4_metal_dc_sig_mix/ac4_metal_dc_learn_ok in metal_backend.h.

## Guarded / not touched
Launch, all-14194 building, census ALL_THERE, disclaimer/logos, smooth
intro, sound, menu/control, bundled msl, AC4LOG113, ASTC, depth,
swizzles, CB-at-draw, pipeline cache/prebuild, OM/CS UAV split,
segment-commit undo, bind-plan, OOB guard, IB cache, pad trim,
autostart manual-cancel, inert skip, torn-blit, hazard ring, 640x360,
save seed restore/no-overwrite, wholegame residency, AND phases122-228
fault-guard stack (proven err48->1 quality improvement). Phase120
compute bind cache stays undone. Dirty tools files untouched.
Storage 91,407,409,003B (~91.41GB/100GB), nothing deleted, derived
local only, nothing pushed, NO IPA until 1000% sure / Hamza named test.

## Host proof
metal_backend_test PASS incl 5 phase229 asserts; apple.mm clang++
-fsyntax-only (metal+ios shims) rc0.

## Honest blocker
Phone proof pending: blocks/fps fix unproven until Hamza test/logs.
Even with DontCare thrash stopped, worst CB is 111 passes/899 draws/
139MB attach/11502 binds at gpu7138ms and maps_pf3017 ring_full104515:
pass/bind/map traffic may still cap scene fps low. Next evidence needed:
dc/storedc learn/unlearn counts collapse toward 0 new unlearns, blocks
gone/reduced in pics, err stays ~1, frame p95/gpu avg fall. If blocks
unchanged on test, undo phase229 exactly and find another way.
