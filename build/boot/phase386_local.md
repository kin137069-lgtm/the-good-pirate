# phase386 - keep passes, speed them: set-time re-resolve skip, local only
Hamza 2026-12-28: "Keep the pases and speed them up";
phase380 private test 1.20/120 sent and tested, NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Storage
92,634,109,845 bytes (~92.63GB/100GB) checked, nothing
deleted, dirty tools untouched.

Evidence (code): after the phase356-385 draw/dispatch
plan skips, replay set handlers still re-resolved every
slot of every set: CT_CB find_res, CT_SRV/CT_UAV/
CT_RT_UAV find_res + owner find_res for views,
CT_SAMPLER find_res, CT_VB/CT_IB buf_of (find + view
recursion), each with ResPtr atomic copies, even when
the guest re-set the identical handle already resolved
in the per-ctx cache. Guest state-cache applies
max-size arrays (phase59 note) and phase382 already
proves VS/PS SRV/sampler/OM handles usually do not
change between applies (bind_input_gen).

Fix: ac4_metal_set_res_skip(same_handle, resolved,
owner_ok) in the header. Skip the re-resolve only when
the handle is unchanged AND the cached resolution is
complete (Res present, or handle 0 with clean null
cache; owner_ok = non-view, owner present, or view
with no resource). Null-cache handles (Res/owner did
not exist at first set) still re-resolve exact prior,
so a later create is picked up. Release and phase361
replace sweeps null the cached Res/owner, so a reused
handle value can never skip on the stale object. CB
ring fields still refresh from the held Res, VB
stride/offset and IB format/offset still write,
bind_input_gen and OM clobber census unchanged: final
ctx state identical. Counter setres skip/miss census
part2c next to guardplan. Phase229/356-385 + menu/
sound/control/all14194/wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 5 phase386 asserts;
census part2c format/args 136/136; apple.mm shim
headers absent in this session (same pre-existing gap
as phase385, no syntax verdict claimed for apple.mm
beyond diff review). Encode/set CPU only, phone
unproven; judge setres skip>>miss with err/disc
same-or-better on a later test Hamza asks for, else
undo phase386 exactly. No IPA built/packaged/
uploaded/sent, nothing pushed.
