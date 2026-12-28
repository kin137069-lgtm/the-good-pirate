# phase358 - keep the passes, speed them up: color-unused DontCare - NO IPA
Hamza 2026-12-28: "Keep the pases and speed them up".
No pass removed/merged/skipped. Tasked as phase357;
parallel phase357 c6f8833 (short-CB placeholder) landed
mid-work, waited and renumbered, none of its work swept.

Evidence (code + 1.19 logs, phase355/356): attachment
planes with unused-sig DontCare were stencil (saved
3611 passes/793MB in 1.19) and depth (phase356). Color
had only fullscreen-quad dc-load + store-dc learning;
a color RT index whose every draw carries blend write
mask 0 is never written (render_desc builds PSO
writeMask from exactly that mask, independent blend
selects rt[i] else rt[0]), yet its load+store traffic
was unconditional apart from clear/dc/store-dc. That
is the last attachment plane without an unused sig.

Fix: color-unused sig learning per RT index, exact
mirror of depth/stencil. Draw consumes color i iff
write mask for i nonzero (no blend state = D3D default
0xf used; unknown blend handle = used). Pass sig
(phase229 first-draw identity) x index, 2 consecutive
drawn passes never writing i learn; next identical
pass load+store DontCare for i only, pending clear
vetoes and marks used, swapchain/fallback/MSAA
excluded, contradiction unlearns + blacklists
permanently (phase229 contract), empty passes never
teach, store-track pending still evaluated exactly
(eligible=false, no double DontCare). Every pass/draw
kept; only that plane's attachment traffic cut.
Counters colordc passes/MB/learn/unlearn in census
part2c v100 line. Normal/mask-nonzero path exact
prior; phase229 + phase356 depthdc + phase357 cbshort
+ menu/sound/control/all14194/wholegame guarded.

Host metal_backend_test PASS incl 8 phase358 asserts;
metal_backend_apple.mm clang++ -fsyntax-only (metal+
ios shims) rc0. Storage 91,699,657,197 B
(~91.70GB/100GB) checked first, nothing deleted,
dirty tools untouched, no IPA built/packaged/
uploaded/sent, nothing pushed, derived local only.
Phone FPS/blocks unproven until Hamza explicitly asks
a named private test; judge colordc learn/passes/MB:
if colordc never learns or blocks/FPS unchanged or
worse, undo phase358 exactly. Attach traffic alone
was already proven single-digit ms/pf class
(phase231), so this speeds passes at the margin, it
does not claim to fix scene fps/blocks.
