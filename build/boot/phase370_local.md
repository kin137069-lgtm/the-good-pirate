# phase370 - keep passes, speed them: RT/DSV Res+owner cache - NO IPA before 380
Hamza 2026-12-28: "Keep the pases and speed them up",
test IPA at phase380. No pass removed/merged/skipped;
370 of the road to 380. Storage checked first
91,718,879,648 B (~91.72GB/100GB), nothing deleted,
dirty tools untouched. Note: parallel phase369 landed
mid-work (0b69552, same lens idea); this renumbered to
370 and swept none of its work.

Evidence (code + 1.19 worst CB 113 passes/1084 draws/
13018 binds gpu7761ms): effective_rt runs per draw and
tex_of'd up to 8 RTV + DSV (1-2 hash finds each)
although targets change per pass, not per draw. SRV
(366), OM UAV (362/369), CS UAV (368), sampler (365),
IB owner (367) cached; RT/DSV never did.

Fix: per-ctx rt_res/rt_owner/rt_res_h[9] (8 RTV + DSV
slot8), lazy-filled in effective_rt via rt_tex_of,
cleared on release + phase361 replace sweeps, hit
decision ac4_metal_rt_cache_hit host-tested, nil entry
re-resolves, owner-is-view falls back to tex_of
recursion exact prior. Tex derived fresh from Res each
draw, so a wg-adopted texture is never stale; identical
attachment tex/fallback verdict by construction.
Counter rt hits/miss census part2c next to csuav.
Phase229/356-369 + menu/sound/control/all14194/
wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 5 phase370 asserts;
apple.mm shim syntax errors 23 at HEAD -> 23, zero new
at phase370 sites. No IPA built/packaged/uploaded/
sent, nothing pushed, derived local only, phone
unproven; judge rt hits>>miss err/disc same-or-better
on phase380 test, else undo exactly. Encode CPU only.
