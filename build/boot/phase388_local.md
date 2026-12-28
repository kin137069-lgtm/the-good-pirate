# phase388 - keep passes, speed them: CS bind-plan skip, local only
Hamza 2026-12-28: "Keep the pases and speed them up";
phase380 private test 1.20/120 sent and tested, NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Storage
92,635,204,923 bytes (~92.64GB/100GB) checked, nothing
deleted, dirty tools untouched.

Evidence (code): render got a bind plan (1.00) + CB
plan (381); compute only got the cc_* desired-state
cache (360), so impl_dispatch still re-ran all four
main bind loops on every dispatch: CB14 cb_latest +
SRV31 srv_tex_buf + sampler16 sampler_res_of + UAV15
cs_uav_tex_buf (ResPtr atomic copies, derived
tex/buf/offset, cc_set compares, note_tex_read),
although consecutive dispatches repeat the binds and
the live compute encoder already holds them.

Fix: ac4_metal_cs_plan_hit + ac4_metal_cs_plan_slot_ok
in the header. Exact snapshot (ctx uid, CS Res +
cb_bytes, placeholder/default-sampler identity,
per-slot handle + cached Res/owner identity + derived
tex/buf/sampler identity + view-offset inputs, CB
ring/bind fields) + res_gen, live compute encoder
only (cleared in end_encoders with cc_valid): hit
skips the four loops, reuses the stored bound masks
for the placeholder block, and replays the repeat
census (res-cache/stale/cbshort/srv/samp/csuav hits +
srv-buf/uav-tex/uav-buf logical binds) plus the
note_ring_bind/note_tex_read side effects from the
stored bound objects in loop order. Placeholder,
bufinfo, class-placeholder, lens and hazard blocks
still run exact prior, so final encoder state is
identical. Filled only when every slot resolution is
complete (CB handle needs its Res and a
field-derivable buffer; SRV/UAV null-Res /
view-without-owner / owner-is-view never fill): those
still re-resolve exact prior, so a later create is
picked up. Derived identity catches Res->tex/buf
mutation; release/phase361-replace bump res_gen, so
handle reuse never hits stale. cs_bind_encodes/hits
and placeholder counts stay actual-encode counts and
drop on a hit by construction. Counter csplan
skip/miss census part2c next to effplan.
Phase229/356-387 + menu/sound/control/all14194/
wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 10 phase388 asserts;
census part2c format/args 140/140; apple.mm shim
syntax 85 errors = same count/set as HEAD with
-ferror-limit=0 (21 at default limit, as phase387),
zero in new code. Encode CPU only, phone unproven;
judge csplan skip>>miss with err/disc same-or-better
on a later test Hamza asks for, else undo phase388
exactly. No IPA built/packaged/uploaded/sent, nothing
pushed.
