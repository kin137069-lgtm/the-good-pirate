# phase415 - 1.21 evidence: swap-write census, local only
Hamza 1.21 pics+Drive logs judged phase414: blocks/FPS
not fixed, err17 vs 1.20 err33 but disc/torn/tout133
vs 64/64/65, pres391 presented source never changes
(same swap tex fmt70 640x360), so corruption is inside
swap contents and/or stale tornskip drawable. NO IPA
until sure/Hamza asks. Storage 93,275,962,913 bytes
(~93.28GB/100GB), dirty tools/build_fast.sh + untracked
join tools/phase101_budget.py untouched, no push.

Unproven split (never guess): (a) learned DontCare
load (dc_apply, phase229-guarded) reaches a swap pass
whose first quad does not cover every pixel that frame;
(b) blit of a swap never written this frame (skip/inert
frames re-blit stale contents); (c) blit queued after a
committed frame CB that then faults (err17; tornskip
only covers timeout-discarded frames, state2, and whole-
frame commit means a discarded frame never wrote swap).
Menu torn pres2166 before first err2303 favours (a)/(b)
for menu, scene blocks may be any of the three.

Fix (logging only, every pass kept, no behaviour
change): swap-attached pass census by load action
(load/clear/dc) in ensure_render_encoder, per-present
class ac4_metal_swap415_class (blitdc / blitnowrite /
blitfaultnear<=2 presents / torndc) + lastpasses,
census part2e/9 (8 args; 2c91/2d94 unchanged from
phase414 split). Phase229 and phases368-414 guarded,
zero-counter undos stay undone, menu/sound/control/
all14194/wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 7 phase415 asserts;
census 2c91/2d94/2e8 args; apple.mm shim 94 errors =
HEAD a1c478a zero new. Judge on a later test Hamza
asks for: swap415 dc/blitdc vs blocks, nowrite,
faultnear; whichever class is zero is ruled out, the
nonzero class names the sink for the next fix; if all
zero with blocks unchanged, undo phase415 exactly and
log deeper inside the swap pass. Phone unproven.
