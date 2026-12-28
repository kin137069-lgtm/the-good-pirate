# phase381 - keep passes, speed them: CB plan skip, local only
Hamza 2026-12-28: "Keep the pases and speed them up";
phase380 private test 1.20/120 sent, NO further IPA
until sure it works or Hamza explicitly asks again.
No pass removed/merged/skipped. Storage ~92.62GB/100GB
checked, nothing deleted, dirty tools untouched.

Evidence (code + 1.19 worst CB 113 passes/1084 draws/
13018 binds gpu7761ms): bind_cb ran both stages on
every draw (phase118 took CB out of the bind-plan
hash because ring slices change most draws), so even
on a bind-plan hit each declared CB slot re-ran
cb_latest (ResPtr copy + stale check) + cb_short
check + bc_set_buf (note_ring_bind + bc compare),
although consecutive draws often repeat the exact
same CB set and the live encoder already holds those
binds. CB slots 0-13 are written by nothing else
in-encoder (SRV/UAV/VB/lens/placeholder write 14-30).

Fix: snapshot shader identity (declared mask +
cb_bytes) + placeholder identity + per declared slot
handle/Res/Res ring buf+offset+valid/CbBind ring
snapshot; hit only identical inputs + res_gen match
in the live encoder, cleared in end_encoders with
bind/uav/vb plans. Ring-slice change (Map/Unmap
between draws) changes the snapshot = exact prior
bind. Declared slot with handle but no cached Res
never fills (find_res could resolve later). Census
deltas that would repeat (res-cache hits, cb stale,
cbshort, redundant binds) replayed on hit; ring-note
touches already noted at fill (phase379/380 class).
Counter cbplan skip/miss census part2c next to
vbplan. Phase229/356-380 + menu/sound/control/
all14194/wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 4 phase381 asserts;
apple.mm shim syntax rc0, zero errors. Encode CPU
only, phone unproven; judge cbplan skip>>miss with
err/disc same-or-better on Hamza's 1.20 logs (cbplan
itself only in a later test he asks for) or a later
named test, else undo phase381 exactly. No IPA
built/packaged/uploaded/sent, nothing pushed.
