# phase374 - keep passes, speed them: layout guard/used derived cache - NO IPA before 380
Hamza 2026-12-28: "Keep the pases and speed them up",
test IPA at phase380. No pass removed/merged/skipped;
374 of the road to 380. Storage checked first
92,064,459,025 B (~92.06GB/100GB), nothing deleted,
dirty tools untouched. Note: tasked as phase373;
parallel phase373 was editing the same files, waited
for it to land (4fee42d, eff-stride state_fnv cache),
this renumbered to 374 and swept none of its work.

Evidence (code + 1.19 worst CB 113 passes/1084 draws/
13018 binds gpu7761ms): apply_render_state re-walked
every layout elem per draw for the used19 VB mask and
fetch_oob_guard re-derived need_v/need_i/step_i per
draw (vertex_format + format bytes + dxgi bytes +
append-next tracking per elem, phase122/123 rules),
although elems are assigned once in
ac4_metal_create_input_layout_elems on a fresh Res,
append-resolved before publish, and grep shows elems
never mutated after publish. Pipeline need/eff cached
372/373; guard/used derivations never were.

Fix: guard_need_v/need_i/step_i[16] + guard_used_mask
lazy-cached inside the layout Res itself
(ensure_layout_guard_cache; ac4_metal_guard_need_update
/ guard_append_next / guard_used_update host-tested),
identical guard verdicts and placeholder binds by
construction. Cache dies with the Res, so release/
replace (new Res, valid=false) can never serve stale
and no sweep is needed. Generic layout-less path
(phase359) and per-draw slot caps exact prior.
Counter guard hits/miss census part2c next to effhash
(format/args +2/+2 vs HEAD).
Phase229/356-373 + menu/sound/control/all14194/
wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 6 phase374 asserts;
apple.mm shim syntax 0 errors. No IPA built/packaged/
uploaded/sent, nothing pushed, derived local only,
phone unproven; judge guard hits>>miss err/disc
same-or-better on phase380 test, else undo exactly.
Encode CPU only.
