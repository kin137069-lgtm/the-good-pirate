# phase389 - keep passes, speed them: CS tail-plan skip, local only
Hamza 2026-12-28: "Keep the pases and speed them up";
phase380 private test 1.20/120 sent and tested, NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Storage
92,876,671,137 bytes (~92.88GB/100GB) checked, nothing
deleted, dirty tools untouched.

Evidence (code): phase388 skipped the four CS main
bind loops on a repeat dispatch, but the tail still
re-ran every dispatch: missing-only placeholder
masks + cc_set compares, bufinfo count re-derive,
class-placeholder slot scans (srv/uav/sampler
re-resolve + tex class checks) and buf_lens fill
(15 SRV + 7 UAV view lengths), although on a cs-plan
hit the live compute encoder already holds the exact
tail state from the previous dispatch.

Fix: ac4_metal_cstail_plan_hit + ac4_metal_cstail_
covered in the header. Hit requires the phase388
cs-plan hit (main inputs + bound masks proven
identical, live compute encoder only, cleared in
end_encoders/shutdown) plus an exact tail snapshot
(CS slot masks/parsed/bufinfo/lens/placeholder
flags, class masks, placeholder identities, bound
masks, view NumElements inputs the cs-plan does not
snapshot, sampler comparison flags) + res_gen: skip
placeholder/bufinfo/class/lens tail, replay the
repeat census (cc hits, bufinfo, ph class counts,
wrong-class, uav-missing, srv/samp/csuav/class-mask
cache hits, lens clamp). Filled only on a cs-plan-
hit dispatch whose tail was pure desired-state hits
(zero encodes/placeholder binds/cache misses, so a
repeat's census is identical), every class slot
inside the cs-plan-covered ranges (tex class slot
<31 = SRV31/UAV15, cmp sampler <16), bufinfo slot
<15, and bufinfo/lens resolved via cached owner+buf
(never the buf_of fallback): any other shape re-runs
the exact prior tail, so a later create / wider slot
is still picked up. Hazard barrier, fog/dispatch
census and encode still run exact prior. Throttled
diagnostic log attempts drop on a hit (phase388
precedent); final encoder state identical. Counter
cstail skip/miss census part2c next to csplan.
Phase229/356-388 guarded.

Host metal_backend_test PASS incl 11 phase389
asserts; census part2c format/args 142/142; apple.mm
shim syntax 94 errors = same count/message set as
HEAD under the same invocation (-fblocks,
-ferror-limit=0), zero in new code (phase388 note's
85 was a different invocation). Encode CPU only,
phone unproven; judge cstail skip>>miss with
err/disc same-or-better on a later test Hamza asks
for, else undo phase389 exactly. No IPA built/
packaged/uploaded/sent, nothing pushed.
