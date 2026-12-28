# phase375 - keep passes, speed them: GS/HS shader Res cache - NO IPA before 380
Hamza 2026-12-28: "Keep the pases and speed them up",
test IPA at phase380. No pass removed/merged/skipped;
375 of the road to 380. Storage checked first
92,064,853,022 B (~92.06GB/100GB), nothing deleted,
dirty tools untouched.

Evidence (code + 1.19 worst CB 113 passes/1084 draws/
13018 binds gpu7761ms): every GS/HS-bound draw did
find_res(GS) + find_res(HS) hash finds in draw_common
to read fnv/topology census, although the round14
shader_res[6] handle-checked cache already exists for
all six stages and is cleared on release and phase361
replace; VS/PS/CS used it, GS/HS never did. Pass
first-draw scissor check likewise find_res(raster)
although raster_res cache exists (used 4528/4807).

Fix: stage_res_of(c, stage) direct slot read of
shader_res[GS/HS] (ac4_metal_stage_res_hit host-tested,
0 handle never hits), lazy-fill miss is exact prior
find_res, round14 res_cache_hits not inflated; raster
first-draw reads raster_res cache same pattern as
note_scene_draw. Identical Res/fnv/census by
construction. Counter gshs hits/miss census part2c
next to guard (format/args +2/+2).
Phase229/356-374 + menu/sound/control/all14194/
wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 4 phase375 asserts;
apple.mm shim syntax rc0. No IPA built/packaged/
uploaded/sent, nothing pushed, derived local only,
phone unproven; judge gshs hits>>miss err/disc
same-or-better on phase380 test, else undo exactly.
Encode CPU only.
