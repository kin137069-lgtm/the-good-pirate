# phase363 - keep passes, speed them: VB cached-Res use - NO IPA
Hamza 2026-12-28: "Keep the pases and speed them up".
No pass removed/merged/skipped. NO IPA: Hamza choice
pending (asked when next IPA; standing rule no IPA
until sure works / named test only).

Evidence (code + 1.19): worst CB 113 passes/1084 draws/
13018 binds gpu7761ms, err10-13 disc37 tornskip25.
vb[].res owner cached at CT_VB set (round14, cleared
on release + phase361 replace sweep) but non-ring VB
path in apply_render_state and fetch-guard slot_cap
still buf_of(h) every draw/slot (find_res + view
recursion) to re-derive the same owner buf/bdesc the
cache already holds. Pure encode CPU, same class as
phase362 OM UAV cache.

Fix: ac4_metal_vb_use_cached_res(has_res, ring_valid)
host-tested; cached owner serves buf + guest_len in
both sites, zero hash finds. Ring VB keeps latest-
slice path exact prior; no cached Res falls back to
buf_of exact prior. Counter vbres in census part2c
next to omuav. Identical bound buffer/capacity by
construction; phase229/356-362 + menu/sound/control/
all14194/wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 4 phase363 asserts.
Storage 91,711,354,116 B (~91.71GB/100GB) checked
first, nothing deleted, dirty tools untouched, no IPA
built/packaged/uploaded/sent, nothing pushed, derived
local only. Phone unproven until Hamza explicitly
asks a named private test; judge vbres>>0 with
err/disc same or better = encode saving real; vbres=0
or any visual regression = undo phase363 exactly.
Encode CPU only: no scene-fps/blocks claim (GPU-bound
worst CB); next sink faulting draw/resource isolation
for err10-13 if 357/359/361 counters come back zero.
