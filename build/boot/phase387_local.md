# phase387 - keep passes, speed them: effective-RT plan skip, local only
Hamza 2026-12-28: "Keep the pases and speed them up";
phase380 private test 1.20/120 sent and tested, NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Storage
92,634,714,783 bytes (~92.63GB/100GB) checked, nothing
deleted, dirty tools untouched.

Evidence (code): after the phase356-386 plan skips,
effective_rt still ran on every draw (1084 draws worst
1.19 CB): rt_tex_of per RTV/DSV slot (ResPtr atomic
copies of Res+owner) plus an ObjC pixelFormat call and
format-class switch per bound target, although targets
repeat across consecutive draws in a pass (phase370:
targets change per pass, not per draw; 113 passes/
1084 draws worst CB).

Fix: ac4_metal_eff_plan_hit + ac4_metal_eff_plan_slot_ok
in the header. Exact snapshot (ctx uid, rtv[8]/nrtv/dsv
handles, per-called-slot rt cache handle + Res/owner
identity + derived tex identity) + res_gen: hit returns
the identical EffRT, re-reading derived tex from held
Res/owner fields only (no ResPtr copies, no
pixelFormat calls), repeat census replayed (rt-cache
hits + eff-tex-reuse). Filled only when no swapchain
fallback was taken, a color/DS target resolved (so the
fallback verdict cannot flip under identical inputs),
and every called slot's resolution is complete: null-
Res, view-without-owner and owner-is-view slots never
fill and still re-resolve exact prior, so a later
create is picked up. Derived-tex identity catches
Res->tex mutation (wg adopt / view re-derive) under
the same Res; release/phase361-replace bump res_gen
and sweep rt caches, so handle reuse never hits stale.
Counter effplan skip/miss census part2c next to setres.
Phase229/356-386 + menu/sound/control/all14194/
wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 10 phase387 asserts;
census part2c format/args 138/138; apple.mm shim syntax
21 errors = same pre-existing count as phase384, zero
in new code. Encode CPU only, phone unproven; judge
effplan skip>>miss with err/disc same-or-better on a
later test Hamza asks for, else undo phase387 exactly.
No IPA built/packaged/uploaded/sent, nothing pushed.
