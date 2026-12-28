# phase368 - keep passes, speed them: CS UAV Res+owner cache - NO IPA before 380
Hamza 2026-12-28: "Keep the pases and speed them up", keep
fixing locally, test IPA at phase380. No pass removed/
merged/skipped; this is 368 of the road to 380.

Evidence (code + 1.19 worst CB 113 passes/1084 draws/13018
binds gpu7761ms): CS UAV was the last per-dispatch Res
re-resolved by hash finds - main UAV loop tex_of+buf_of+
buf_view_offset x15 slots, bufinfo buf_of+2x find_res+
view_len_clamped (~8 finds), tex3d/ms/cube/array class
loops tex_of, fog u0 tex_of, fill_buf_lens CS UAV branch
buf_of+view_len_clamped. OM UAV (362), sampler (365),
SRV (366), IB owner (367) already cached; CS UAV never did.

Fix: per-ctx cs_uav_res/owner/h[64] filled at CT_UAV set,
lazy-fill miss exact prior, cleared on release + phase361
replace sweeps. cs_uav_res_of/tex_of/tex_buf mirror the
phase366 SRV contract (owner-is-view falls back to
tex_of/buf_of recursion, nil entry re-resolves);
view_len_from_res derives identical num/stride/guest/
offset for bufinfo + lens. Counter csuav hits/miss census
part2c next to ibown. Identical tex/buf/offset/lens/count
bound by construction; phase229/356-367 + menu/sound/
control/all14194/wholegame/save/640x360 guarded.

Also fixed ARC ownership on srv_tex_buf/cs_uav_tex_buf
out-params (__strong &): shim syntax errors 83 at HEAD ->
81, the 2 removed are phase366's srv_tex_buf call sites,
zero new errors at phase368 sites; remaining 81 are
pre-existing metal-shim gaps (dispatch/GPUTime etc).

Host metal_backend_test PASS incl 4 phase368 asserts.
Storage 91,718,363,110 B (~91.72GB/100GB) checked first,
nothing deleted, dirty tools untouched, no IPA/push,
derived local only. Phone unproven; judge csuav hits>>miss
err/disc same-or-better on the phase380 test IPA Hamza
ordered, else undo exactly. Encode CPU only.
