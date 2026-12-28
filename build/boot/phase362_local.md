# phase362 - keep passes, speed them: OM UAV Res cache - NO IPA
Hamza 2026-12-28: "Keep the pases and speed them up".
No pass removed/merged/skipped. Tasked after phase360;
parallel phase361 cc3fd9c (res-replace guard) landed
mid-work, waited and renumbered, none of its work swept.
NO IPA: Hamza choice pending (asked when next IPA;
standing rule no IPA until sure works / named test).

Evidence (code + 1.19): worst CB 113 passes/1084 draws/
13018 binds gpu7761ms. PS UAV loop in apply_render_state
runs EVERY draw, bind-plan hit or miss (only SRV/sampler
skip on hit), and per slot tex_of + buf_of +
buf_view_offset did 3-5 unordered_map finds (view
recursion included) x15 slots = up to ~75 finds/draw,
~80k finds/worst CB, pure encode CPU. VB/CB got Res
caches round14, OM UAV never did.

Fix: per-ctx om_uav_res/owner/handle cache filled at
CT_RT_UAV set time (find_res once per set, sets << draws),
cleared in release sweep and phase361 note_res_replace
sweep (handle/resource/owner match). Draw derives
tex (view own tex else owner tex, exact tex_of), buf
(owner buf, exact buf_of) and view offset via shared
host-tested ac4_metal_buf_view_off (phase127 guest-len
bound, OOB binds 0 + same throttled log) with zero
hash finds on hit; miss resolves exactly as before and
fills cache. Counters omuav hits/miss census part2c.
Identical final encoder state by construction;
phase229/356/357/358/359/360/361 + menu/sound/control/
all14194/wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 6 phase362 asserts.
Storage 91,735,939,100 B (~91.74GB/100GB) checked,
nothing deleted, dirty tools untouched, no IPA built/
packaged/uploaded/sent, nothing pushed, derived local
only. Phone unproven until Hamza explicitly asks a
named private test; judge omuav hits>>miss with
err/disc same or better = encode saving real; hits=0
or any visual regression = undo phase362 exactly.
Encode CPU only: no scene-fps/blocks claim (GPU-bound
worst CB); next sink faulting draw/resource isolation
for err10-13 if 357/359/361 counters come back zero.
