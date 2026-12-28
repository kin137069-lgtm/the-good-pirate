# phase371 - keep passes, speed them: cached clear/hazard res_key - NO IPA before 380
Hamza 2026-12-28: "Keep the pases and speed them up",
test IPA at phase380. No pass removed/merged/skipped;
371 of the road to 380. Storage checked first
92,062,629,127 B (~92.06GB/100GB), nothing deleted,
dirty tools untouched.

Evidence (code + 1.19 worst CB 113 passes/1084 draws/
13018 binds gpu7761ms): pending-clear draw scan
res_key'd 192 VS/PS SRV + OM UAV slots (find_res each)
whenever a clear was pending, dispatch clear scan
res_key'd twice per hit, CS hazard scan up to 96 slots
every dispatch, although SRV/OM/CS UAV Res are already
cached (362/366/368, cleared release/phase361 replace).

Fix: cached_res_key derives the identical key from the
cached Res (view+resource -> resource, else handle,
ac4_metal_clear_res_key host-tested), zero hash finds
on hit, miss exact prior res_key. Counter clearres
census part2c next to rt. Identical clear-flush and
hazard-barrier verdicts by construction.
Phase229/356-370 + menu/sound/control/all14194/
wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 6 phase371 asserts.
No IPA built/packaged/uploaded/sent, nothing pushed,
derived local only, phone unproven; judge clearres>0
err/disc same-or-better on phase380 test, else undo
exactly. Encode CPU only.
