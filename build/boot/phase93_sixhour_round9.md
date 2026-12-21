# Phase93 — six-hour fix round 9 (input/lifecycle/settings, NO IPA)
Started 2026-12-21 ~23:34 UTC. No IPA before 03:25 UTC Dec 22;
code+host/CI only, Drive untouched, artifact NOT downloaded,
device unproven. Storage 98.15GB/100GB (own trash only, nothing
deleted). Rounds 1-8 f3b1f94..ed07695.
CI 50926316647 (round8 ed07695) still QUEUED at round9 start and
end checks (batched, 2 views); no compile result yet, so no
round8 compile failure to fix first. Guard sound/menu/control/
census/14194/save/guest-Low/Bink/content fixes.

## 1. Touch pad audit
- FIX touch LT/RT never reached XInput: _lt/_rt were declared
  and pushed but never set anywhere; LT/RT buttons drove only
  mouse buttons 1/0. Now trig field in TouchBtn table ->
  setTriggerLeft:right: 255/0, verdict trig= proves.
- FIX touch look-drag never moved XInput right stick (mouse
  delta only): pad-mode camera dead from touch. lookPan now
  also feeds setRightStickTouchX (drag velocity axes, zero on
  end/cancel/fail); mouse delta kept (phase72 both-shapes).
- FIX lookPan left-zone early return accumulated translation:
  crossing 40% applied the whole backlog as a camera jump.
  Translation always consumed now.
- FIX multi-touch: look pan (superview) had
  cancelsTouchesInView=YES default and no simultaneous
  recognition, so hold-button+look and stick+look fought.
  Both pans cancelsTouchesInView=NO + delegate simultaneous
  YES. Buttons keep UIControl multi-touch.
- FIX deadzone: none anywhere (GC drift / touch centre jitter
  went straight to axes). 8% rescaled deadzone in AC4Input
  for both sticks; WASD 0.4 / d-pad 0.55 thresholds unchanged.
- FIX hiding touch controls mid-hold never fired btnUp ->
  stuck key/pad. Hide now clearTransient.
- Audited exact: A=Space+Return+A, B=Esc+Backspace+B,
  X=E+X, Y=Q+Y, LB=Shift+LB, RB=F+RB, Start=Return+Start,
  Back=Tab+Back, M, d-pad=arrows+WASD+d-pad, stick WASD/
  arrows/d-pad shaping (phase72, host menu proof stands).
  Stick release/cancel zeroed (+Failed now). Overlay: gear/
  perf above touch layer, bake label/bar below it (visible,
  non-interactive); touch layer full-screen intercepts taps
  (no tap-to-confirm; A button is confirm, noted open).
  D-pad cluster overlaps stick ring zone on short screens
  (buttons win z-order; noted open, layout unproven).

## 2. Keyboard/mouse/gamepad
- FIX source clobber (core): input_state had ONE pad/key/mouse
  state. GC valueChanged overwrote touch pad wholesale; next
  touch push restored stale ivars; GC disconnect called
  set_pad_connected(0) killing the phase72 touch pad; GC
  Space-up cleared touch-held A. Now source 0 touch/legacy +
  source 1 GC/keyboard/mouse merged (OR buttons/keys/mouse,
  max triggers, larger-magnitude axis). Legacy setters =
  source 0, host injection/census unchanged (default
  disconnected). Host-tested merge/disconnect/key sources.
- FIX controller connected before monitoring never got a
  valueChangedHandler (notification-only). Existing
  controllers/keyboard/mouse installed at start; disconnect
  clears GC source only + reinstalls remaining controller.
- FIX GC B bypassed Uplay cancel suppression (direct pad bit
  + LCTRL). B masked while suppressed, counted.
- FIX GC right-stick mouse delta fired on ANY element change
  (button press with stick held = camera jump). Delta only
  when rx/ry actually changed.
- GC mapping completed: LB=Shift (was nothing), RB=F,
  d-pad=arrows (was pad bits only); A/X/Y/B/LT/RT/Menu/
  Options/thumbstick buttons audited. Start=Menu, Back=
  Options. Rumble SetState accepted, no haptics (open).
- NEW GCKeyboard (WASDEQFM/1/Esc/Space/Shift/Ctrl/Enter/Tab/
  Backspace/arrows) + GCMouse (move delta, L/R/M buttons),
  source 1, connect/disconnect + already-connected install.
  iOS14 deployment target covers the APIs. Mouse deltaY sign
  assumed GC up-positive -> inverted to DInput down-positive;
  device-unproven (open).
- FIX XInputGetCapabilities Gamepad was all-zero (no buttons/
  triggers/sticks/vibration advertised). Truthful 0xF3FF/
  255/32767/255. GetState/SetState/user-index audited.
- FIX GetAsyncKeyState: VK_BACK + VK_L/R/MBUTTON missing.
  Low bit (pressed-since-last-call) still never set (open).
- FIX DirectInput GetDeviceData returned DI_OK with count
  left as guest garbage; now reports 0 buffered events.
  GetDeviceState kb/mouse shapes + EnumDevices/Objects
  audited; no WM_KEYDOWN/mouse-move posting from touch
  (guest menu path is DI/XInput, host-proven; open).

## 3. Lifecycle
- FIX stuck input on resign/background: willResignActive and
  didEnterBackground now clearTransient (keys/mouse/sticks/
  triggers/buttons zero, connected mask kept) -- bazomba
  resume lesson. Counters in lifecycle log + verdict clears.
- FIX audio interruption-ended without ShouldResume left
  engine paused forever (sink clock frozen, guest parked, no
  retry). UIApplicationDidBecomeActive observer restarts when
  started and not interrupted. Interruption/route/config
  handling otherwise audited exact.
- Drawable: becomeActive re-asserts drawableSize; present
  re-asserts vs swap tex + pool3/bound2 (round6/7) audited;
  background present discard+33ms pace audited, no change.
- Thermal: observer + counter + verdict thermal=; NO
  behaviour change (no proven throttle to apply).
- Memory warning counted/logged + pressure(1); dispatch
  pressure warn/critical audited. Guest threads keep running
  in background until iOS suspends (present discards, audio
  playback category); GetForegroundWindow always fake so
  guest never self-pauses (WM_ACTIVATEAPP dispatch risky,
  open). Focus loss = resign path above.

## 4. Settings truthfulness
- FIX fpsCap fiction removed: Low claimed 30, AC4_FPS_CAP
  had NO consumer anywhere (round7 audit re-verified). All
  presets fpsCap=0 uncapped, saved values normalised,
  summary/UI say uncapped present-bound. No pacing cap added
  (phase86/89/90/92 disasters; bound2+pool3+vsync pace).
  Verdict fpscap= proves 0. Sharpen NOT added (later).
- FIX preset change fiction: handler re-exported env +
  resized drawable as if live; bootshims caches display
  size, metal cfg is init-time, present re-asserts drawable
  from swapchain. UI now says applies next launch, persists
  only, logs it. Medium/High on <5GB were silently clamped
  to Low (phase78): now labelled needs-6/8GB and disabled.
- FIX persisted tex/fx/scale unclamped (stale defaults fed
  uint32 cfg casts). Clamped tex/fx 0..2, scale 50..100.
- Consumer audit: scale = guest display env (bootshims,
  cached) + drawable (present-overridden); tex = metal cfg
  mip-drop (env AC4_TEX_QUALITY no consumer); fx = cfg fx0
  skips/MSAA-off + guest-Low ini at fx0 only, fx1 vs fx2
  identical consumers (Medium/High still differ scale/tex
  budget/pipelines/ring; fx distinction open); appBudget =
  advisory verdict cap only (env no consumer, summary now
  says cap(advisory)); textureBudget/maxLivePipelines/
  cbRing = real cfg consumers; cfg.render_scale_pct field
  itself unused in Apple backend (env path is real).
  Guest-Low interaction unchanged (fx0 Low only, round4/5).
  Custom preset unreachable in UI (open); showPerfOverlay
  has no UI toggle (open); first-launch values unsaved until
  a save (re-auto each launch, harmless, noted).

## 5. Launch flow
- FIX Uplay suppression clock started at viewDidLoad:
  first-launch 14194-shader building (minutes) ate the 30s
  window before guest entry. noteGuestEntry at guest entry
  clears building-time touches (held buttons/look drag) and
  starts the 30s window there. Confirm windows (20s x4)
  unchanged. Disclaimer/press-any-key/Uplay guest-side;
  A confirms, cancel suppressed, phase72/74 logic guarded.
- FIX mouse-delta accumulation unbounded while guest not
  polling (building/menus) -> one giant spin at first poll.
  Clamped +-4096/axis, clamp counter in verdict.
- FIX pad dwPacketNumber incremented on every identical
  re-push (valueChanged storms looked like new input). Now
  only on merged-state change. Host-tested.
- Building progress/census audited: bake->recorded->14194
  shaders->recipes->census->guest, markers round7, progress
  hides at 1.0/draws>0, perf 1s + AC4Perf 2s timers only.
  Menu entry timing guest-side, no shell timer gates it.

## 6. Verdict / counters
- control verdict now counts pad-only input (was kb/mouse
  only: pad-only read POLLING). New ctrl2=pad fills/nonzero
  conn btn trig supp conf clears clamp gc thermal fpscap.

## Tests
- input_state_test PASS incl round9 (source merge, GC
  disconnect keeps touch, packet-on-change, clamp,
  clear_transient keeps connected, stats2, key sources).
- kernel32_test 554/554 fx0, 554/554 unset, 464/464
  persist0+fx0 (bootshims caps/GetAsync/GetDeviceData in).
- metal_backend_test PASS; astc_sidecar_test PASS;
  audio_backend_test PASS; pix45 self-test PASS.
- Shim syntax: AC4Perf/AC4Game 20 = baseline 20; AC4Input
  with /tmp GameController stub: no syntax errors beyond
  shim-missing Foundation types; VC fatal UIKit-missing
  (shim stale, pre-existing). CI real SDK is proof --
  GCKeyboard/GCMouse API names are the compile risk.

## Changes (round9, code only, unproven on device)
1. input_state source merge + packet-on-change + mouse
   clamp + clear_transient + stats2 + host tests.
2. AC4Input touch triggers/right-stick, deadzone, GC
   install/suppression/delta-on-change, GCKeyboard/GCMouse,
   clearTransient/noteGuestEntry/counters.
3. VC lifecycle clear/thermal/drawable, multi-touch pans,
   lookPan consume+axes, settings next-launch truth.
4. Settings fpsCap=0 truthful, clamps, advisory cap label.
5. bootshims XInput caps, GetAsync VK_BACK/mouse,
   GetDeviceData count=0. Audio foreground restart.
6. AC4Game noteGuestEntry; verdict ctrl2 + control pad.
NOT done: sharpen, fps pacing cap, thermal throttle,
haptics, WM posting, tap-to-confirm (all later/device).

## Open list (numbered)
1. CI round8 50926316647 result (queued) + round9 CI after
   push; artifact NOT downloaded, no IPA before 03:25 UTC
   Dec22. GCKeyboard/GCMouse names = compile risk.
2. Device after 03:25 only: ctrl2 trig/btn/supp/conf/
   clears/clamp/gc/thermal/fpscap, touch LT/RT + look-drag
   pad camera, GC disconnect keeps touch, Control Center
   resume no stuck input, Uplay window from guest entry.
3. GCMouse deltaY sign, d-pad/stick overlap layout,
   tap-to-confirm, fx1-vs-fx2 distinction, Custom preset
   UI, perf-overlay toggle: device/design decisions.
4. GetAsyncKeyState low bit, WM_ACTIVATEAPP/background
   guest pause, rumble haptics: only with device proof.
5. Final: bump 0.90 -> 0.91, build IPA after 03:25 UTC.
