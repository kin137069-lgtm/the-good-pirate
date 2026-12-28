# phase376 - keep passes, speed them: shader class-slot mask cache - NO IPA before 380
Hamza 2026-12-28: "Keep the pases and speed them up",
test IPA at phase380. No pass removed/merged/skipped;
376 of the road to 380. Storage checked first
92,065,365,778 B (~92.06GB/100GB), nothing deleted, dirty tools untouched.
Note: tasked as phase375; parallel phase375 landed first
(238fffb, GS/HS shader Res cache) while inspecting,
this renumbered to 376 and swept none of its work.

Evidence (code + 1.19 worst CB 113 passes/1084 draws/
13018 binds gpu7761ms): class_tex_owned linear-scanned
up to 5 shader class vectors (depth/tex3d/ms/cube/array)
per unbound PS-UAV/SRV slot, bind_srv_sampler re-scanned
all 5 per bound SRV slot for the wrong-class verdict
plus cmp per sampler slot, and the CS placeholder scan
re-scanned all 5 + cmp per dispatch slot, although the
vectors only change at parse (clear+push, slots bounded
0..30 tex / 0..15 cmp) and meta restore (assign of parse
output) -- grep-proven only two mutation sites.

Fix: depth/cmp/tex3d/ms/cube/array slot masks
lazy-cached in the shader Res itself
(ensure_class_masks; ac4_metal_class_mask_add/has
host-tested, out-of-range no-op/0 exact for every
reachable slot), invalidated at both mutation sites,
dies with the Res. Placeholder existence still read
fresh per call, so class/wrong-class/cmp verdicts and
placeholder binds identical by construction; class
placeholder loops still iterate the vectors exact
prior. Counter classmask hits/miss census part2c next
to gshs (format/args +2/+2).
Phase229/356-375 + menu/sound/control/all14194/
wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 8 phase376 asserts;
apple.mm shim syntax errors 21 at HEAD -> 21, zero new
(documented APPLE_BUILD.md command). No IPA built/
packaged/uploaded/sent, nothing pushed, derived local
only, phone unproven; judge classmask hits>>miss
err/disc same-or-better on phase380 test, else undo
exactly. Encode CPU only.
