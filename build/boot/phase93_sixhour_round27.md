# Phase93 six-hour round27 — shell UI/settings/launch/icon/entitlements/bundle audit

NO IPA before 03:25 UTC. Storage 98.18/100 GB, nothing downloaded,
derived local only, never public. Base 9ad98cd (checkpoint26);
its CI run 50948883007 = success at that HEAD (checked this round).

## Overlay perf (proven, fixed)
- perfTick 1 Hz on MAIN thread called AC4StageSet: open+write+fsync+
  close ac4-stage.txt PLUS AC4Log (NSLog+seek+write+synchronizeFile)
  every second. New AC4StageHeartbeat: coalesced serial utility
  queue (drop if pending), generation-guarded so a queued heartbeat
  never overwrites a newer real boot stage. ~1 s evidence kept,
  main-thread fsync x2/s gone.
- Race proven by code: g_stage strncpy + NSDateFormatter use raced
  (main heartbeat vs boot-thread stage sets; AC4LogBake/SessionAppend
  formatted outside g_mutex). Stage writes now serialize on
  g_stage_mutex (lock order stage->g only), stamps via ac4_stamp_now
  under g_mutex.
- Perf line (~40 fields, stats+footprint+avail+pipelines) built
  every second even when overlay hidden; now only when visible.
  Heartbeat still runs either way.
- applyDrawableSize re-set contentsScale/drawableSize on every
  layoutSubviews (alert/safe-area too) = CAMetalLayer pool drop;
  equality-guarded like present already was.
- Bake progress: shader build fires every 16/14194 (~887 main
  blocks); label shows whole percent only, so same stage+percent
  coalesced. Stage change / f<0 / 100% always through, monotonic
  guard untouched.
- Per-second bringSubviewToFront x3 removed; z-order fixed once in
  buildChrome (bake above touch, perf above bake; non-interactive,
  gear tappable). Stick view cached (was viewWithTag search per
  layout). Perf timer tolerance 0.25. Bake label leading/trailing
  >=16 constraints (long stage text could overflow).

## Settings (proven, fixed)
- showPerfOverlay persisted/default YES but NO UI anywhere: perf
  line could never be turned off. Live toggle added to settings
  sheet (perfTick re-reads each second), persisted via save.
- applyPreset out-of-range persisted verbatim, self-healed only next
  launch; clamped to Auto like init. <5GB Medium/High clamp, Low
  proven values (scale60/tex1/fx0), next-launch truth, fpsCap
  uncapped: all guarded, untouched.
- iPad action-sheet popover anchor was zero rect at origin;
  sourceRect = gear frame now.

## Launch / icon / entitlements / bundle (audited)
- LaunchBackground was navy (0.043/0.133/0.224) vs phase60 black
  view/letterbox: navy flash. Now black; window background black.
- Icon proven good, untouched: 1024x1024 RGB no-alpha, single-size
  universal (Xcode generates), CFBundleIconName=AppIcon.
- Entitlements exactly increased-memory-limit, wired to Full +
  FullArchive only, shell unsigned. extended-virtual-addressing NOT
  added (signing/App-ID risk unproven, guard).
- Info.plist: landscape-only, metal+arm64, file-sharing/Documents
  staging intentional, scene manifest + AppDelegate window proven
  on device (guard, untouched). Added UIRequiresFullScreen (iPad
  split/slide-over resize guard, iPhone no-op). Version stays
  0.90/90: bump is final step after 03:25 only.
- Bundle: src/ios/README.md + src/runtime/{AUDIO,BINK}_DESIGN.md sat
  in target sources; "*.md" excluded in ios+runtime for all 3
  targets so design docs cannot ship in the .app.
- No privacy keys needed: no mic/camera/location/Bluetooth use in
  shell (audio playback + GameController only).

## Tests (host, NO IPA)
- NEW tools/shell27_audit_test.py PASS all 26 checks (plist/version/
  fullscreen/orientations/caps, launch black, icon shape, exact
  entitlements, md excludes x6, entitlements wiring x2, overlay
  guards, heartbeat gen/coalesce, stamp serialization, preset
  clamp, window black).
- ac4_log_trim_test PASS 8; project.yml YAML OK; plists parse OK.
- phase93_package --self-test PASS; --dry-run PASS entries14204,
  PENDING plist 0.91 (expected pre-final).
- Real-SDK compile of AC4Log.m/AC4ViewController.mm/AC4Settings.m/
  AppDelegate.m = round27 CI (dispatched at commit, device unproven).

## Open list (numbered)
1. Round27 CI result (real-SDK proof for this round).
2. Final after 03:25 UTC only: plist 0.90->0.91/90->91, commit,
   push, dispatch, wait success at that HEAD, phase93_package.py
   --ci-run <that id>, verify, Drive replace same file.
3. Device judges: heartbeat stage freshness, perf toggle, no navy
   launch flash, settings sheet on iPad, all round1-26 fields.
