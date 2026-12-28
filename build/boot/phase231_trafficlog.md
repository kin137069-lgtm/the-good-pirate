# Phase231 — scene traffic decisive logging (2026-12-28, NO IPA)

Respawn note: task named phase230, but a parallel agent committed
phase230 (9da2328, GetRawInputDeviceList bound) at 00:49 UTC while
this work was in flight, on top of phase229 21bc81e. This work was
renumbered phase231 exactly; phase230 commit untouched.

## What 1.18 logs + code prove, and what they do not
Proven (phase229 notes): worst CB 111 passes/899 draws/139MB
attach/11502 binds, gpu7138ms; scene gpu avg1851-3335ms, frame
p50 107-174ms, cpu encode_us_pf4359-16979, commit_wait
1074-2028ms/interval, maps_pf3017, ring_full104515 ovf53114
back50255, err1 (fault-guard stack guarded, phase229 DontCare
fix guarded, phone proof pending).
Proven from code: binds are bc-cache desired-state encodes
(bind_api_calls counts actual encoder calls only); CPU encode
4-17ms/pf cannot explain GPU seconds. 139MB attach load/store
is single-digit ms of A13 bandwidth, so attach volume alone
cannot explain 7.1s either. Ring exhaustion is real
(ovf+back ~= ring_full) but it is a consequence of GPU lag
(segments/chunks recycle only after CB completion + 3
presents; alloc_ring_slice), and backing-map CPU writes are
inside the same small encode/map CPU budget class.
NOT proven: which GPU work class fills the seconds — vertex
indices, fragment pass-pixels (RT size x passes, MSAA, shadow
atlas), copies/genmips, compute dispatch, or one VS/PS pair
dominating indices. The 1.18 worst-CB record carried none of
indices/dispatch/copy/pass-pixels/top-op, and AC4LOG113 pf=
carried no pass-pixel, bind-class, map-byte or pass-break
split. Guessing a fix (RT downscale, pass merging, shader
quarantine, bigger ring — phase111 already proved bigger ring
fixed nothing) would break Hamza's NEVER GUESS red line.

## Change (counters/logging only, zero behaviour change)
- Stats appended: log231_worst_{indices,dispatch,copy_mb,
  passpix_k,maps,ring_kb,topkey,top_draws,top_indices},
  bind_{buf,tex,samp}_calls, map_{rename,backing}_bytes.
- Per-CB snapshots for maps/ring_alloc_bytes/pass_pixels at
  ensure_cb (same pattern as phase93 composition snapshot);
  completion handler fills worst231 fields on a new worst CB,
  top op key by summed indices via new pure helper
  ac4_metal_op_top (op ring n<=1024, key0 never wins, tie =
  first-seen); slow-CB stderr line gains passpix_k/maps/ring_kb.
- bc_set_buf/tex/samp count actual encodes by class;
  Map rename (incl. noov-lag rename) and backing fallthrough
  count bytes.
- AC4LOG113 gains v231= interval deltas pf: passpix_kpf,
  empty/msaa/atlas/rt1024/rt2048/rtgt pass pf, brk rt/copy/disp
  pf, bind buf/tex/samp + bind-plan skip/miss pf, map ren/back
  KB pf, ring KB pf, attach load/store MB pf, worst231 full
  composition. Format/arg count verified 29/29 by hand.

## How one run names it
- worst231 idx huge + topidx/topkey share high = one shader
  pair / vertex class; idx modest + passpix_k huge = fragment
  RT area (rt2048/rtgt/atlas/msaa pf split says which);
  copy_mb/disp large = blit/compute class; empty_pf/brk_*
  high = backend pass splitting; bind class + bpskip/bpmiss
  and mapkb ren/back + ringkb judge CPU traffic honestly
  against encode_us/commit_wait on the same line.

## Guarded / not touched
Launch, all-14194 shader building, census, intro/logos, sound,
menu/control, save seed, wholegame residency, fault-guard stack
(err48->1), phase229 DontCare sig+blacklist, phase230 bound,
640x360, ring/overflow policy, bind-plan, pass creation/load/
store actions. No draw/pass/bind/map decision changed; only
counter increments on existing paths + log fields. Dirty
tools/build_fast.sh and untracked tools files untouched.
Derived/game data local only, nothing pushed, NO IPA.

## Host proof
metal_backend_test PASS incl 8 phase231 asserts (op_top sum/
tie/key0/empty/NULL). metal_backend_apple.mm clang++
-fsyntax-only with metal+ios shims rc0. AC4Perf.m host syntax
check cannot run: shim Foundation lacks NS_ASSUME_NONNULL/
NS_ENUM (pre-existing, errors in untouched AC4Perf.h/
AC4Settings.h before any phase231 line); format/args counted
manually instead. Storage 91,407,942,708B (~91.41GB/100GB) at
start, nothing deleted.

## Honest blocker / next evidence
Phone proof pending for phase229 and this logging. Next test
logs must show v231=/worst231= on the scene-collapse interval;
that names the GPU hog class, and only then is a fix proven
enough to build. If v231 shows none of the classes large
(idx/passpix/copy/disp all modest while gpu stays seconds),
the remaining class is per-shader GPU cost (translated MSL
loops/sampling) and the topkey names the pair to inspect.
